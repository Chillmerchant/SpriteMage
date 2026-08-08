# Dev bootstrap: launch portable build, or build then launch, or print download help.
$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $MyInvocation.MyCommand.Path
Set-Location $Root

function Launch-Dist {
    $exe = Join-Path $Root "dist\SpriteMage.exe"
    if (-not (Test-Path $exe)) { return $false }
    Start-Process -FilePath $exe -WorkingDirectory (Join-Path $Root "dist")
    Write-Host "Launched $exe"
    return $true
}

if (Launch-Dist) { exit 0 }

$gpp = Get-Command g++ -ErrorAction SilentlyContinue
if (-not $gpp -and (Test-Path "C:\ProgramData\mingw64\mingw64\bin\g++.exe")) {
    $env:Path = "C:\ProgramData\mingw64\mingw64\bin;" + $env:Path
    $gpp = Get-Command g++ -ErrorAction SilentlyContinue
}

if ($gpp -and (Test-Path (Join-Path $Root "build.ps1"))) {
    Write-Host "No dist build yet — compiling..."
    & powershell -ExecutionPolicy Bypass -File (Join-Path $Root "build.ps1")
    if (Launch-Dist) { exit 0 }
}

Write-Host @"

SpriteMage is not built on this machine and a compiler was not found.

Easiest path:
  1. Download SpriteMage-Windows-Portable.zip from the GitHub Releases page
  2. Unzip it
  3. Double-click Run-SpriteMage.bat

Repo: https://github.com/Eroseion/SpriteMage
(After forking, use your fork's Releases.)

"@
exit 1
