[CmdletBinding()]
param([string]$JavaPath='java')
$ErrorActionPreference='Stop'
$root=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$report=[Collections.Generic.List[string]]::new()
$children=[Collections.Generic.List[Diagnostics.Process]]::new()
$testDirectory=Join-Path $root ('build\test-results\ui-integration-'+[Guid]::NewGuid().ToString('N'))
[IO.Directory]::CreateDirectory($testDirectory) | Out-Null
$jar=Join-Path $root 'build\drip-java\libs\drip-ui-agent-0.2.0.jar'
$loader=Join-Path $root 'build\bin\DRIP Loader.exe'
function Start-Child([string]$Executable,[string[]]$Arguments){
    $info=[Diagnostics.ProcessStartInfo]::new($Executable);$info.UseShellExecute=$false;$info.CreateNoWindow=$true
    $info.RedirectStandardInput=$true;$info.RedirectStandardOutput=$true;$info.RedirectStandardError=$true
    foreach($argument in $Arguments){$info.ArgumentList.Add($argument)}
    $child=[Diagnostics.Process]::new();$child.StartInfo=$info;[void]$child.Start();$children.Add($child);return $child
}
function Assert-That([bool]$Condition,[string]$Message){if(!$Condition){throw $Message}}
function Pass([string]$Message){$report.Add('PASS '+$Message);Write-Output ('PASS '+$Message)}
function Read-Line($Stream){$builder=[Text.StringBuilder]::new();while($true){$byte=$Stream.ReadByte();if($byte -lt 0){throw 'Peer closed the session.'};if($byte -eq 10){return $builder.ToString()};if($builder.Length -ge 512){throw 'Oversized response.'};[void]$builder.Append([char]$byte)}}
function Send-Line($Stream,[string]$Line){$bytes=[Text.Encoding]::ASCII.GetBytes($Line+"`n");$Stream.Write($bytes,0,$bytes.Length)}
function Mac([string]$Token,[string]$Text){$hash=[Security.Cryptography.HMACSHA256]::new([Convert]::FromHexString($Token));try{return [Convert]::ToHexString($hash.ComputeHash([Text.Encoding]::ASCII.GetBytes($Text))).ToLowerInvariant()}finally{$hash.Dispose()}}
try {
    foreach($artifact in @(@('--extract-agent',$jar),@('--extract-internal',(Join-Path $root 'build\bin\drip-ui-internal.dll')))){
        $child=Start-Child $loader @($artifact[0]);$out=$child.StandardOutput.ReadToEndAsync();$err=$child.StandardError.ReadToEndAsync()
        Assert-That ($child.WaitForExit(15000)) 'Payload extraction did not finish.'
        $path=$out.GetAwaiter().GetResult().Trim();$errorText=$err.GetAwaiter().GetResult()
        Assert-That ($child.ExitCode -eq 0 -and (Test-Path -LiteralPath $path)) ("Embedded payload extraction failed: $errorText")
        Assert-That ((Get-FileHash -LiteralPath $path).Hash -eq (Get-FileHash -LiteralPath $artifact[1]).Hash) 'Embedded payload differs from its build output.'
    }
    Pass 'Loader extracted and verified the exact Java agent and native internal GUI payloads'
    $listener=[Net.Sockets.TcpListener]::new([Net.IPAddress]::Loopback,0);$listener.Start();$port=([Net.IPEndPoint]$listener.LocalEndpoint).Port;$listener.Stop()
    $bytes=[Security.Cryptography.RandomNumberGenerator]::GetBytes(32);$token=[Convert]::ToHexString($bytes).ToLowerInvariant()
    $config=Join-Path $testDirectory 'configuration with spaces.properties'
    [IO.File]::WriteAllText($config,"port=$port`ntoken=$token`n",[Text.UTF8Encoding]::new($false))
    $server=Start-Child $JavaPath @('-jar',$jar,'--standalone','--config',$config)
    $serverOut=$server.StandardOutput.ReadToEndAsync();$serverErr=$server.StandardError.ReadToEndAsync()
    $ready=$false;$deadline=[DateTime]::UtcNow.AddSeconds(15)
    while([DateTime]::UtcNow -lt $deadline -and !$server.HasExited){$probe=[Net.Sockets.TcpClient]::new();try{$probe.Connect([Net.IPAddress]::Loopback,$port);$ready=$true;break}catch{Start-Sleep -Milliseconds 100}finally{$probe.Dispose()}}
    Assert-That $ready 'UI-only server did not start.'
    $peer=[Net.Sockets.TcpClient]::new();$peer.Connect([Net.IPAddress]::Loopback,$port);$stream=$peer.GetStream();$stream.ReadTimeout=5000
    try {
        $challenge=(Read-Line $stream).Split("`t");$nonce=[Convert]::ToHexString([Security.Cryptography.RandomNumberGenerator]::GetBytes(32)).ToLowerInvariant()
        Send-Line $stream ("HELLO`t1`tfrontend`t$nonce`t"+(Mac $token ('client|1|'+$challenge[2]+'|'+$nonce)))
        $hello=(Read-Line $stream).Split("`t");Assert-That ($hello[0] -eq 'HELLO' -and $hello[3] -eq 'standalone-ui' -and $hello[4] -ceq (Mac $token ('server|1|'+$challenge[2]+'|'+$nonce+'|standalone-ui'))) 'Mutual authentication failed.'
        Send-Line $stream "IDENTIFY`t1";$identity=(Read-Line $stream).Split("`t")
        Assert-That ($identity[2] -eq [string]$server.Id -and $identity[3] -ceq (Mac $token ('identity|1|'+$challenge[2]+'|'+$nonce+'|'+$server.Id))) 'Process identity proof failed.'
        Send-Line $stream "STATUS`t1";$state=(Read-Line $stream).Split("`t");Assert-That ($state[0] -eq 'UI' -and $state[3] -eq '0') 'A module exists in the UI-only protocol.'
        Send-Line $stream "PING`t1";Assert-That ((Read-Line $stream) -eq "PONG`t1") 'Heartbeat failed.'
        Send-Line $stream "BYE`t1";Assert-That ((Read-Line $stream) -eq "BYE`t1") 'Graceful disconnect failed.'
    }finally{$peer.Dispose()}
    Pass 'Authenticated protocol, nonce-bound PID verification, zero-module status, heartbeat and disconnect passed'
    $peer=[Net.Sockets.TcpClient]::new();$peer.Connect([Net.IPAddress]::Loopback,$port);$stream=$peer.GetStream();$stream.ReadTimeout=5000
    try{[void](Read-Line $stream);Send-Line $stream ("HELLO`t1`tfrontend`t"+('1'*64)+"`t"+('0'*64));Assert-That ((Read-Line $stream).StartsWith("ERROR`tAUTH`t")) 'An invalid token was accepted.'}finally{$peer.Dispose()}
    Pass 'UI bridge rejected a client with an invalid authentication proof'
    $server.StandardInput.WriteLine('');$server.StandardInput.Flush();Assert-That ($server.WaitForExit(8000) -and $server.ExitCode -eq 0) 'UI server did not stop cleanly.'
    Pass 'UI-only server shut down cleanly'
    $report.Add('ALL UI-ONLY INTEGRATION CHECKS PASSED')
} finally {
    foreach($child in $children){try{if(!$child.HasExited){$child.Kill();[void]$child.WaitForExit(3000)}}catch{}finally{$child.Dispose()}}
    [IO.File]::WriteAllLines((Join-Path $root 'build\test-results\ui-only-integration.txt'),$report,[Text.UTF8Encoding]::new($false))
}
