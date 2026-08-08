# Build (if needed) and create SpriteMage-Windows-Portable.zip
$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
Set-Location $Root

$MingwBin = "C:\ProgramData\mingw64\mingw64\bin"
if (Test-Path $MingwBin) { $env:Path = "$MingwBin;" + $env:Path }

Write-Host "Building..."
& powershell -ExecutionPolicy Bypass -File (Join-Path $Root "build.ps1")
if ($LASTEXITCODE -ne 0) { throw "build.ps1 failed" }

# Ensure launcher in dist
Copy-Item -Force (Join-Path $Root "dist\Run-SpriteMage.bat") (Join-Path $Root "dist\Run-SpriteMage.bat") -ErrorAction SilentlyContinue
if (-not (Test-Path (Join-Path $Root "dist\Run-SpriteMage.bat"))) {
    @"
@echo off
cd /d "%~dp0"
start "" "%~dp0SpriteMage.exe"
"@ | Set-Content -Encoding ASCII (Join-Path $Root "dist\Run-SpriteMage.bat")
}

# Re-copy assets (patched sidebar)
Copy-Item -Force -Recurse (Join-Path $Root "assets\*") (Join-Path $Root "dist\assets\")

$zipName = "SpriteMage-Windows-Portable.zip"
$zipPath = Join-Path $Root $zipName
if (Test-Path $zipPath) { Remove-Item -Force $zipPath }

$stage = Join-Path $Root "build\portable-stage"
if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
New-Item -ItemType Directory -Force -Path $stage | Out-Null

Copy-Item -Force (Join-Path $Root "dist\SpriteMage.exe") $stage
Copy-Item -Force (Join-Path $Root "dist\Run-SpriteMage.bat") $stage
Copy-Item -Force (Join-Path $Root "dist\SDL2.dll") $stage
foreach ($dll in @("libwinpthread-1.dll", "libgcc_s_seh-1.dll", "libstdc++-6.dll")) {
    $p = Join-Path $Root "dist\$dll"
    if (Test-Path $p) { Copy-Item -Force $p $stage }
}
Copy-Item -Force -Recurse (Join-Path $Root "dist\assets") (Join-Path $stage "assets")

# README for end users
@"
SpriteMage — portable Windows build
===================================

1. Unzip this folder anywhere
2. Double-click  Run-SpriteMage.bat

Or double-click SpriteMage.exe

Do not separate the .exe from the assets\ folder or the DLL files.
"@ | Set-Content -Encoding UTF8 (Join-Path $stage "README-PORTABLE.txt")

Compress-Archive -Path (Join-Path $stage "*") -DestinationPath $zipPath -Force
Write-Host "OK: $zipPath"
Get-Item $zipPath | Format-List Name, Length, FullName
