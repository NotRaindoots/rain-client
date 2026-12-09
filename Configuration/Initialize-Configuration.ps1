[CmdletBinding()]
param(
    [string]$Path = (Join-Path $env:LOCALAPPDATA 'FabricBridge\bridge.properties'),
    [ValidateRange(1024, 65535)][int]$Port = 39847
)
$ErrorActionPreference = 'Stop'
$configPath = [System.IO.Path]::GetFullPath($Path)
if (Test-Path -LiteralPath $configPath) {
    Write-Output "Configuration already exists: $configPath"
    Write-Output 'Existing token and port preserved. Pass --config to both components when using a custom path.'
    return
}
$directory = [System.IO.Path]::GetDirectoryName($configPath)
[System.IO.Directory]::CreateDirectory($directory) | Out-Null
$identity = [System.Security.Principal.WindowsIdentity]::GetCurrent().User
$security = [System.Security.AccessControl.FileSecurity]::new()
$security.SetOwner($identity)
$security.SetAccessRuleProtection($true, $false)
$rule = [System.Security.AccessControl.FileSystemAccessRule]::new($identity, 'FullControl', 'Allow')
$security.AddAccessRule($rule)
$bytes = New-Object byte[] 32
$random = [System.Security.Cryptography.RandomNumberGenerator]::Create()
try { $random.GetBytes($bytes) } finally { $random.Dispose() }
$token = [System.BitConverter]::ToString($bytes).Replace('-', '').ToLowerInvariant()
$content = [System.Text.Encoding]::ASCII.GetBytes("port=$Port`ntoken=$token`n")
$stream = $null
try {
    # Apply an owner-only DACL at creation, before writing the secret.
    if ($PSVersionTable.PSVersion.Major -ge 7) {
        $stream = [System.IO.FileSystemAclExtensions]::Create(
            [System.IO.FileInfo]::new($configPath), [System.IO.FileMode]::CreateNew,
            [System.Security.AccessControl.FileSystemRights]::FullControl,
            [System.IO.FileShare]::None, 4096, [System.IO.FileOptions]::None, $security)
    } else {
        $stream = [System.IO.FileStream]::new($configPath, [System.IO.FileMode]::CreateNew,
            [System.Security.AccessControl.FileSystemRights]::FullControl,
            [System.IO.FileShare]::None, 4096, [System.IO.FileOptions]::None, $security)
    }
    $stream.Write($content, 0, $content.Length)
    $stream.Flush()
} finally {
    if ($null -ne $stream) { $stream.Dispose() }
    [Array]::Clear($bytes, 0, $bytes.Length)
    [Array]::Clear($content, 0, $content.Length)
}
Write-Output "Created owner-only configuration: $configPath"
Write-Output "Local endpoint: 127.0.0.1:$Port"
