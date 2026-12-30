<#
.SYNOPSIS
    Собирает компактные Release-архивы для GitHub Releases и сайта (website/downloads/):
      1. ShardsOfThePast.novel               — первичный файл сценария (~0.22 MB)
      2. ShardsOfThePast_TestPack.zip        — первичный .novel + Assets + QA_CHECKLIST.md (~11 MB)
      3. MyGameNovella_Editor_v0.9.4_Win64.zip — компактный Release-пакет Редактор + Плеер в общей папке Bin/
                                                 (без дублирования DLL и без лишних runtimes для macOS/Linux)
      4. ShardsOfThePast_Demo_Win64.zip      — автономная self-contained демо-версия (не требует .NET 9 Runtime!)
#>
param(
    [ValidateSet("Release", "Debug")]
    [string]$Configuration = "Release"
)

$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.IO.Compression.FileSystem

function New-FastZip([string]$SourceDir, [string]$ZipPath) {
    if (Test-Path $ZipPath) { Remove-Item $ZipPath -Force }
    [System.IO.Compression.ZipFile]::CreateFromDirectory(
        $SourceDir,
        $ZipPath,
        [System.IO.Compression.CompressionLevel]::Fastest,
        $false
    )
}

$root = Split-Path -Parent $PSScriptRoot
$downloadsDir = Join-Path $root "website\downloads"
New-Item -ItemType Directory -Force -Path $downloadsDir | Out-Null

# Удаляем устаревший тяжёлый Debug-архив, если остался
$legacyZip = Join-Path $downloadsDir "MyGameNovella_Editor_Package.zip"
if (Test-Path $legacyZip) { Remove-Item $legacyZip -Force }

$novelSrc = Join-Path $root "ShardsOfThePast.novel"
if (-not (Test-Path $novelSrc)) {
    throw "Не найден файл игры: $novelSrc"
}

# 1. Чистый первичный файл игры .novel
$novelDst = Join-Path $downloadsDir "ShardsOfThePast.novel"
Copy-Item $novelSrc $novelDst -Force
Write-Host "[1/4] Скопирован первичный файл: $novelDst"

# 2. Тестовый набор ShardsOfThePast_TestPack.zip (.novel + Assets + QA + README_TEST.txt)
$testStage = Join-Path $env:TEMP ("mgn_testpack_" + [Guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Force -Path $testStage | Out-Null
try {
    Copy-Item $novelSrc (Join-Path $testStage "ShardsOfThePast.novel") -Force
    Copy-Item (Join-Path $root "Assets") (Join-Path $testStage "Assets") -Recurse -Force
    if (Test-Path (Join-Path $root "docs\QA_CHECKLIST.md")) {
        Copy-Item (Join-Path $root "docs\QA_CHECKLIST.md") (Join-Path $testStage "QA_CHECKLIST.md") -Force
    }
    @"
====================================================================
  ОСКОЛКИ ПРОШЛОГО — ПЕРВИЧНЫЙ ТЕСТОВЫЙ ПАКЕТ (v0.9.4)
====================================================================

Содержимое архива:
  • ShardsOfThePast.novel — файл сценария игры (102 узла, 3 2D-головоломки, 4 концовки)
  • Assets/               — спрайты, фоны, CG-арты, музыка и звуки
  • QA_CHECKLIST.md       — чеклист для тестировщиков

Как запустить:
  1. Распакуйте архив в отдельную папку.
  2. Откройте ShardsOfThePast.novel через MyGameNovella Editor (Open_Editor.bat)
     или запустите через EnginePlayer.exe.

Управление:
  • Новелла: ЛКМ / Пробел — дальше, N — Блокнот, F5/F9 — Сохранить/Загрузить, Esc — Меню
  • 2D-головоломки: WASD / Стрелки — ходить, E / Пробел — осмотреть предмет / выход
"@ | Set-Content -Path (Join-Path $testStage "README_TEST.txt") -Encoding UTF8

    $testZip = Join-Path $downloadsDir "ShardsOfThePast_TestPack.zip"
    New-FastZip $testStage $testZip
    Write-Host "[2/4] Собран тестовый пакет: $testZip"
}
finally {
    if (Test-Path $testStage) { Remove-Item $testStage -Recurse -Force }
}

# 3. Компактный Release-пакет Редактор + Плеер (общая папка Bin/, только win-x64 runtimes, без .pdb и Debug SFML)
$editorBin = Join-Path $root "EngineEditor\bin\$Configuration\net9.0"
$playerBin = Join-Path $root "EnginePlayer\bin\$Configuration\net9.0"
if (-not (Test-Path (Join-Path $editorBin "EngineEditor.exe"))) {
    throw "Не найдена сборка EngineEditor.exe в $editorBin. Сначала выполните dotnet build -c $Configuration."
}
if (-not (Test-Path (Join-Path $playerBin "EnginePlayer.exe"))) {
    throw "Не найдена сборка EnginePlayer.exe в $playerBin. Сначала выполните dotnet build -c $Configuration."
}
if (-not (Test-Path (Join-Path $editorBin "EngineCore.dll"))) {
    throw "Не найдена нативная библиотека EngineCore.dll в $editorBin."
}

$pkgStage = Join-Path $env:TEMP ("mgn_editorpkg_" + [Guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Force -Path $pkgStage | Out-Null
try {
    # EnginePlayer ссылается на EngineEditor, поэтому они могут делить одну папку Bin/ без дублирования DLL!
    $binDst = Join-Path $pkgStage "Bin"
    New-Item -ItemType Directory -Force -Path $binDst | Out-Null

    Get-ChildItem $editorBin -File | Where-Object {
        $_.Extension -ne ".pdb" -and $_.Name -notlike "*-d-3.dll"
    } | ForEach-Object {
        Copy-Item $_.FullName (Join-Path $binDst $_.Name) -Force
    }

    # Добавляем только файлы самого EnginePlayer (exe, dll, deps.json, runtimeconfig.json)
    Get-ChildItem $playerBin -File | Where-Object {
        $_.Name -like "EnginePlayer.*" -and $_.Extension -ne ".pdb"
    } | ForEach-Object {
        Copy-Item $_.FullName (Join-Path $binDst $_.Name) -Force
    }

    # Оставляем только нативные зависимости Windows x64 (убираем macOS, Linux, arm64, x86)
    $win64Runtime = Join-Path $editorBin "runtimes\win-x64"
    if (Test-Path $win64Runtime) {
        $rtDst = Join-Path $binDst "runtimes\win-x64"
        New-Item -ItemType Directory -Force -Path (Split-Path -Parent $rtDst) | Out-Null
        Copy-Item $win64Runtime $rtDst -Recurse -Force
        Get-ChildItem $rtDst -Recurse -Filter "*.pdb" | Remove-Item -Force -ErrorAction SilentlyContinue
    }
    if (Test-Path (Join-Path $editorBin "Fonts")) {
        Copy-Item (Join-Path $editorBin "Fonts") (Join-Path $binDst "Fonts") -Recurse -Force
    }

    Copy-Item $novelSrc (Join-Path $pkgStage "ShardsOfThePast.novel") -Force
    Copy-Item (Join-Path $root "Assets") (Join-Path $pkgStage "Assets") -Recurse -Force
    if (Test-Path (Join-Path $root "docs")) {
        Copy-Item (Join-Path $root "docs") (Join-Path $pkgStage "docs") -Recurse -Force
    }

    @"
@echo off
chcp 65001 >nul
cd /d "%~dp0"
start "" "%~dp0Bin\EnginePlayer.exe" --play "%~dp0ShardsOfThePast.novel"
"@ | Set-Content -Path (Join-Path $pkgStage "Play_ShardsOfThePast.bat") -Encoding ASCII

    @"
@echo off
chcp 65001 >nul
cd /d "%~dp0"
start "" "%~dp0Bin\EngineEditor.exe" "%~dp0ShardsOfThePast.novel"
"@ | Set-Content -Path (Join-Path $pkgStage "Open_Editor.bat") -Encoding ASCII

    @"
====================================================================
  MYGAMENOVELLA v0.9.4 (RELEASE) — РЕДАКТОР + «ОСКОЛКИ ПРОШЛОГО»
====================================================================

Быстрый старт:
  • Play_ShardsOfThePast.bat — запустить игру сразу (без редактора)
  • Open_Editor.bat          — открыть визуальный редактор MyGameNovella

Требования:
  • Windows 10 / 11 (x64)
  • .NET 9 Desktop Runtime (https://dotnet.microsoft.com/download/dotnet/9.0)
  (Если не хотите ставить .NET 9, скачайте автономную версию ShardsOfThePast_Demo_Win64.zip)

Документация и чеклист тестирования:
  • docs\INDEX.md
  • docs\EDITOR_GUIDE.md
  • docs\QA_CHECKLIST.md
"@ | Set-Content -Path (Join-Path $pkgStage "README.txt") -Encoding UTF8

    $pkgZip = Join-Path $downloadsDir "MyGameNovella_Editor_v0.9.4_Win64.zip"
    New-FastZip $pkgStage $pkgZip
    Write-Host "[3/4] Собран компактный Release-пакет редактора: $pkgZip"
}
finally {
    if (Test-Path $pkgStage) { Remove-Item $pkgStage -Recurse -Force }
}

# 4. Автономная self-contained демо-версия (если собрана через build_demo.ps1)
$demoDir = Join-Path $root "dist\ShardsOfThePast_Demo"
if (Test-Path (Join-Path $demoDir "EnginePlayer.exe")) {
    $demoZip = Join-Path $downloadsDir "ShardsOfThePast_Demo_Win64.zip"
    New-FastZip $demoDir $demoZip
    Write-Host "[4/4] Собрана автономная демо-версия (без .NET): $demoZip"
}
else {
    Write-Warning "[4/4] Пропущена автономная демо-версия: сначала запустите build_demo.ps1."
}

Get-ChildItem $downloadsDir | Select-Object Name, @{Name='SizeMB';Expression={[math]::Round($_.Length / 1MB, 2)}} | Format-Table -AutoSize
