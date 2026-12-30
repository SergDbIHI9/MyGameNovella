$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$distDir = Join-Path $root 'dist\ShardsOfThePast_Demo'
$contentDir = Join-Path $distDir 'Content'

Write-Host "=== 1. Building EnginePlayer + Native EngineCore (Release) ===" -ForegroundColor Cyan
dotnet build-server shutdown | Out-Null
dotnet build (Join-Path $root 'EnginePlayer\EnginePlayer.csproj') -c Release -m:1 -nr:false -p:UseSharedCompilation=false -p:EnableSourceControlManagerQueries=false
if ($LASTEXITCODE -ne 0) { throw "Release build failed with exit code $LASTEXITCODE" }

Write-Host "=== 2. Publishing Self-Contained Win-x64 Demo Package ===" -ForegroundColor Cyan
if (Test-Path $distDir) { Remove-Item -Recurse -Force $distDir }
New-Item -ItemType Directory -Force -Path $contentDir | Out-Null

dotnet publish (Join-Path $root 'EnginePlayer\EnginePlayer.csproj') `
    -c Release -r win-x64 --self-contained true `
    -p:EnableNativeEngineBuild=false `
    -p:PublishSingleFile=false `
    -p:DebugType=None -p:DebugSymbols=false -p:EnableSourceControlManagerQueries=false `
    -o $distDir -m:1 -nr:false -p:UseSharedCompilation=false
if ($LASTEXITCODE -ne 0) { throw "Self-contained publish failed with exit code $LASTEXITCODE" }

Write-Host "=== 3. Copying Native EngineCore.dll, SFML DLLs, Novel & Assets ===" -ForegroundColor Cyan
$nativeBin = Join-Path $root 'EngineEditor\bin\Release\net9.0'
$nativeFiles = Get-ChildItem (Join-Path $nativeBin '*') -Include 'EngineCore.dll', 'sfml-*-3.dll', 'arial.ttf' -File |
    Where-Object { $_.Name -notlike '*-d-3.dll' }
if ($nativeFiles.Count -lt 5) {
    throw "Expected EngineCore.dll and release SFML DLLs in $nativeBin, found only $($nativeFiles.Count)"
}
$nativeFiles | Copy-Item -Destination $distDir -Force

Copy-Item (Join-Path $root 'ShardsOfThePast.novel') (Join-Path $contentDir 'game.novel') -Force
Copy-Item (Join-Path $root 'Assets') (Join-Path $contentDir 'Assets') -Recurse -Force
if (Test-Path (Join-Path $root 'docs\QA_CHECKLIST.md')) {
    Copy-Item (Join-Path $root 'docs\QA_CHECKLIST.md') (Join-Path $distDir 'QA_CHECKLIST.md') -Force
}

$launcherBat = "@echo off`r`ncd /d `"%~dp0`"`r`nstart `"`" `"%~dp0EnginePlayer.exe`"`r`n"
[System.IO.File]::WriteAllText((Join-Path $distDir 'Play_ShardsOfThePast.bat'), $launcherBat, [System.Text.Encoding]::ASCII)

Write-Host "=== DONE! Demo build ready at: $distDir ===" -ForegroundColor Green
