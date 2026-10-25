<#
.SYNOPSIS
    Run the PC simulator and write docs/pcsim/page0.png .. page3.png.

.DESCRIPTION
    Runs headless with SDL_VIDEODRIVER=dummy and the SDL software renderer,
    reading pixels back with SDL_RenderReadPixels. If the dummy driver cannot
    create a renderer, it retries once with the normal Windows driver and a
    hidden window.

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File pcsim\run.ps1
    powershell -ExecutionPolicy Bypass -File pcsim\run.ps1 -Windowed
#>
param(
    [switch]$Windowed
)

$ErrorActionPreference = 'Stop'

$root     = Split-Path -Parent $PSScriptRoot
$buildDir = Join-Path $PSScriptRoot 'build'
$exe      = Join-Path $buildDir 'pcsim.exe'
$outDir   = Join-Path $root 'docs\pcsim'

if (-not (Test-Path $exe)) { throw "pcsim.exe not found, run pcsim\build.ps1 first: $exe" }

$env:PATH = "E:\MSYS2\mingw64\bin;E:\mingw64\bin;" + $env:PATH
$env:SDL_AUDIODRIVER = 'dummy'

Copy-Item 'E:\MSYS2\mingw64\bin\SDL2.dll' $buildDir -Force
New-Item -ItemType Directory -Force $outDir | Out-Null

# The simulator may print diagnostics to stderr; keep PowerShell from turning
# them into terminating errors.
$ErrorActionPreference = 'Continue'

if ($Windowed) {
    Remove-Item Env:SDL_VIDEODRIVER -ErrorAction SilentlyContinue
    & $exe $outDir
    exit $LASTEXITCODE
}

$env:SDL_VIDEODRIVER = 'dummy'
$env:SDL_RENDER_DRIVER = 'software'
& $exe $outDir
$code = $LASTEXITCODE

if ($code -ne 0) {
    Write-Host '[run] dummy SDL driver failed; retrying with the normal hidden window'
    Remove-Item Env:SDL_VIDEODRIVER -ErrorAction SilentlyContinue
    & $exe $outDir
    $code = $LASTEXITCODE
}

if ($code -eq 0) {
    Get-ChildItem $outDir -Filter 'page*.png' |
        Select-Object FullName, Length |
        Format-Table -AutoSize
}
exit $code
