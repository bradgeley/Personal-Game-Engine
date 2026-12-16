# ServeWeb.ps1
# Bradley Christensen - 2022-2026
#
# Serves the Daley web build at http://localhost:8000/Daley.html (run DaleyEmscriptenBuild.ps1 first).
#
# Usage: .\ServeWeb.ps1 [-Port 8000]

param(
    [int]$Port = 8000
)

$projectRoot = Split-Path -Parent $PSScriptRoot
$webDir = Join-Path $projectRoot "build-wasm\Daley\Code\Game"
$emsdkDir = if ($env:EMSDK) { $env:EMSDK } else { "C:\dev\emsdk" }

if (-not (Test-Path (Join-Path $webDir "Daley.html"))) {
    throw "No web build found in $webDir. Run DaleyEmscriptenBuild.ps1 first."
}

# Prefer emsdk's bundled Python, so no system Python is needed
$python = Get-ChildItem "$emsdkDir\python\*\python.exe" -ErrorAction SilentlyContinue | Select-Object -First 1
$pythonExe = if ($python) { $python.FullName } else { "python" }

& $pythonExe (Join-Path $PSScriptRoot "ServeWeb.py") $webDir $Port
