[CmdletBinding()]
param([switch]$Test,[string]$JavaBuildDirectory)
$ErrorActionPreference='Stop'
$root=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$oldLocation=Get-Location
$previousJavaHome=$env:JAVA_HOME
$previousPath=$env:PATH
try {
    Set-Location -LiteralPath $root
    $candidates=@()
    if($env:JAVA_HOME){$candidates+=$env:JAVA_HOME}
    foreach($vendor in @('Eclipse Adoptium','Microsoft','Java','Zulu')){
        $directory=Join-Path $env:ProgramFiles $vendor
        if(Test-Path -LiteralPath $directory){$candidates+=Get-ChildItem -LiteralPath $directory -Directory | ForEach-Object FullName}
    }
    $jdk=$null
    foreach($candidate in $candidates){
        if((Test-Path -LiteralPath (Join-Path $candidate 'bin\javac.exe')) -and (Test-Path -LiteralPath (Join-Path $candidate 'release')) -and ((Get-Content -LiteralPath (Join-Path $candidate 'release')) -match '^JAVA_VERSION="21(?:\.|"|-)')){$jdk=$candidate;break}
    }
    if(!$jdk){throw 'Install a Windows x64 JDK 21 and set JAVA_HOME to its folder.'}
    $env:JAVA_HOME=$jdk;$env:PATH=(Join-Path $jdk 'bin')+';'+$previousPath
    $vswhere=Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if(!(Test-Path -LiteralPath $vswhere)){throw 'Install Visual Studio Build Tools with Desktop development with C++, a Windows SDK and CMake tools.'}
    $installations=(& $vswhere -all -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -format json)|ConvertFrom-Json
    $vs=$installations|Where-Object {$_.installationVersion -like '17.*'}|Select-Object -First 1
    if(!$vs){$vs=$installations|Where-Object {$_.installationVersion -like '18.*'}|Select-Object -First 1}
    if(!$vs){throw 'Visual Studio 2022 or 2026 C++ tools were not found.'}
    $cmake=Join-Path $vs.installationPath 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
    if(!(Test-Path -LiteralPath $cmake)){$cmake=(Get-Command cmake -ErrorAction Stop).Source}
    $generator=if($vs.installationVersion -like '17.*'){'Visual Studio 17 2022'}else{'Visual Studio 18 2026'}
    if(!$JavaBuildDirectory){
        $buildKey=[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData([Text.Encoding]::UTF8.GetBytes($root))).Substring(0,12)
        $JavaBuildDirectory=Join-Path $env:LOCALAPPDATA ('RAIN-Build\'+$buildKey+'\java')
    }
    $JavaBuildDirectory=[IO.Path]::GetFullPath($JavaBuildDirectory)
    & .\gradlew.bat --project-cache-dir .gradle-rain-ui --no-daemon "-PjavaBuildDirectory=$JavaBuildDirectory" build
    if($LASTEXITCODE -ne 0){throw 'Java UI agent build failed.'}
    [IO.Directory]::CreateDirectory((Join-Path $root 'build\rain-java\libs')) | Out-Null
    foreach($jar in Get-ChildItem -LiteralPath (Join-Path $JavaBuildDirectory 'libs') -Filter '*.jar'){
        Copy-Item -LiteralPath $jar.FullName -Destination (Join-Path $root ('build\rain-java\libs\'+$jar.Name)) -Force
    }
    & $cmake -S . -B build/rain -G $generator -A x64
    if($LASTEXITCODE -ne 0){throw 'Native CMake configuration failed.'}
    & $cmake --build build/rain --config Release --parallel
    if($LASTEXITCODE -ne 0){throw 'Native UI build failed.'}
    if($Test){
        & (Join-Path (Split-Path -Parent $cmake) 'ctest.exe') --test-dir build/rain -C Release --output-on-failure
        if($LASTEXITCODE -ne 0){throw 'Module registry/runtime tests failed.'}
        $defaults=Join-Path $root 'build\rain\test-module-data\module-defaults.json'
        & .\gradlew.bat --project-cache-dir .gradle-rain-ui --no-daemon "-PjavaBuildDirectory=$JavaBuildDirectory" "-PmoduleDefaultsFile=$defaults" gameplaySelfTest
        if($LASTEXITCODE -ne 0){throw 'Native-to-Java module settings contract tests failed.'}
        & (Join-Path $PSScriptRoot 'Test-Integration.ps1') -JavaPath (Join-Path $jdk 'bin\java.exe')
    }
    # Preserve the previous executable/JAR before updating the former output paths.
    $backup=Join-Path $root 'build\backups\fabricbridge-before-rain-ui'
    [IO.Directory]::CreateDirectory($backup) | Out-Null
    foreach($entry in @(@('build\native\Frontend\FabricBridge.exe','FabricBridge-original.exe'),@('build\libs\fabric-bridge-agent-0.1.0.jar','fabric-bridge-agent-original.jar'))){
        $source=Join-Path $root $entry[0];$destination=Join-Path $backup $entry[1]
        if((Test-Path -LiteralPath $source) -and !(Test-Path -LiteralPath $destination)){Copy-Item -LiteralPath $source -Destination $destination}
    }
    [IO.Directory]::CreateDirectory((Join-Path $root 'build\native\Frontend')) | Out-Null
    [IO.Directory]::CreateDirectory((Join-Path $root 'build\libs')) | Out-Null
    Copy-Item -LiteralPath '.\build\bin\RAIN Loader.exe' -Destination '.\build\native\Frontend\FabricBridge.exe' -Force
    Copy-Item -LiteralPath '.\build\rain-java\libs\rain-ui-agent-0.2.0.jar' -Destination '.\build\libs\rain-ui-agent-0.2.0.jar' -Force
    Copy-Item -LiteralPath '.\build\rain-java\libs\rain-ui-agent-0.2.0.jar' -Destination '.\build\libs\fabric-bridge-agent-0.1.0.jar' -Force
    Write-Output 'Built: build/bin/RAIN Loader.exe (embedded UI DLL, Java agent and preview host)'
    Write-Output 'Built: build/bin/rain-ui-internal.dll and build/bin/rain-ui-preview.exe'
    Write-Output 'Updated the former FabricBridge.exe output with the three-module client.'
} finally {
    $env:JAVA_HOME=$previousJavaHome;$env:PATH=$previousPath;Set-Location -LiteralPath $oldLocation
}
