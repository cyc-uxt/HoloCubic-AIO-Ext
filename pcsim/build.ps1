<#
.SYNOPSIS
    Configure and build the HoloCubic DeepSeek LVGL 8.3 PC simulator.

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File pcsim\build.ps1
#>
$ErrorActionPreference = 'Stop'

$root       = Split-Path -Parent $PSScriptRoot
$buildDir   = Join-Path $PSScriptRoot 'build'
$cmake      = 'E:\cmake-4.2\bin\cmake.exe'
$gcc        = 'E:/MSYS2/mingw64/bin/gcc.exe'
$make       = 'E:/mingw64/bin/mingw32-make.exe'

if (-not (Test-Path $cmake)) { throw "cmake not found: $cmake" }
if (-not (Test-Path $gcc)) { throw "gcc not found: $gcc" }
if (-not (Test-Path $make)) { throw "make not found: $make" }

# GCC's runtime DLLs live next to the compiler; make sure they are found while
# CMake probes and while the compiler driver runs.
$env:PATH = "E:\MSYS2\mingw64\bin;E:\mingw64\bin;" + $env:PATH

# Native tools write progress/warnings to stderr; do not let PowerShell 5.1
# turn those into terminating errors. Exit codes are checked explicitly.
$ErrorActionPreference = 'Continue'

Write-Host "[build] configuring in $buildDir"
# NOTE: the -D values must be quoted. In PowerShell an unquoted parameter-like
# token such as -DCMAKE_C_COMPILER=$gcc is passed through literally ("$gcc"),
# which makes CMake fail with "The C compiler identification is unknown".
& $cmake -S $PSScriptRoot -B $buildDir -G "MinGW Makefiles" --fresh `
    "-DCMAKE_C_COMPILER=$gcc" `
    "-DCMAKE_MAKE_PROGRAM=$make" `
    "-DCMAKE_BUILD_TYPE=Release"
if ($LASTEXITCODE -ne 0) {
    Write-Error "[build] configure failed with exit code $LASTEXITCODE"
    exit $LASTEXITCODE
}

Write-Host "[build] compiling"
& $cmake --build $buildDir -j 8
if ($LASTEXITCODE -ne 0) {
    Write-Error "[build] build failed with exit code $LASTEXITCODE"
    exit $LASTEXITCODE
}

Write-Host "[build] ok: $buildDir\pcsim.exe"
exit 0
