# Build SpriteMage Overhaul (Windows / MinGW)
$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $MyInvocation.MyCommand.Path
Set-Location $Root

$MingwBin = "C:\ProgramData\mingw64\mingw64\bin"
if (Test-Path $MingwBin) {
    $env:Path = "$MingwBin;" + $env:Path
}

$gpp = Get-Command g++ -ErrorAction SilentlyContinue
if (-not $gpp) { throw "g++ not found. Install MinGW-w64." }

New-Item -ItemType Directory -Force -Path build, dist, dist\assets | Out-Null

$includes = @(
    "-Isrc",
    "-Ithird_party/SDL2/include",
    "-Ithird_party/stb",
    "-Idepends/tinyfd",
    "-I."
)
$cxxflags = @("-std=c++17", "-O2", "-Wall", "-Wno-unused-variable", "-Wno-unused-function", "-m64", "-D_WIN32") + $includes
$ldflags = @("-Lthird_party/SDL2/lib")
$libs = @(
    "-lmingw32", "-lSDL2main", "-lSDL2",
    "-lcomdlg32", "-lole32", "-lshell32", "-luuid", "-luser32", "-lgdi32",
    "-static-libgcc", "-static-libstdc++"
)

Write-Host "Compiling main.cc..."
& g++ @cxxflags -c src/main.cc -o build/main.o
if ($LASTEXITCODE -ne 0) { throw "Compile main.cc failed" }

Write-Host "Compiling tinyfiledialogs.c..."
& g++ @cxxflags -x c -c depends/tinyfd/tinyfiledialogs.c -o build/tinyfiledialogs.o
if ($LASTEXITCODE -ne 0) { throw "Compile tinyfiledialogs failed" }

Write-Host "Linking..."
& g++ build/main.o build/tinyfiledialogs.o @ldflags @libs -mwindows -o dist/SpriteMage.exe
if ($LASTEXITCODE -ne 0) { throw "Link failed" }

Copy-Item -Force third_party/SDL2/SDL2.dll dist/
Copy-Item -Force -Recurse assets/* dist/assets/
foreach ($dll in @("libwinpthread-1.dll", "libgcc_s_seh-1.dll", "libstdc++-6.dll")) {
    $src = Join-Path $MingwBin $dll
    if (Test-Path $src) { Copy-Item -Force $src dist/ }
}

Write-Host "OK: dist\SpriteMage.exe"
Get-Item dist\SpriteMage.exe | Format-List Name, Length, LastWriteTime
