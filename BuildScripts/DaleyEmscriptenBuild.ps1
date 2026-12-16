# DaleyEmscriptenBuild.ps1
# Bradley Christensen - 2022-2026
#
# Builds Daley for the web into build-wasm/. Output: build-wasm/Daley/Code/Game/Daley.html (+ .js, .wasm, .data)
# Serve it with BuildScripts/ServeWeb.ps1 (the page needs cross-origin isolation headers for threads).
#
# Usage: .\DaleyEmscriptenBuild.ps1 [-Config Release|Debug] [-Clean]

param(
    [ValidateSet("Release", "Debug")]
    [string]$Config = "Release",
    [switch]$Clean
)

# No ErrorActionPreference=Stop: emsdk and emcmake log to stderr, which Windows PowerShell 5.1 would turn into errors.
# Native steps are checked through $LASTEXITCODE instead.
$env:EMSDK_QUIET = "1"

# Paths
$projectRoot = Split-Path -Parent $PSScriptRoot
$buildDir = Join-Path $projectRoot "build-wasm"
$emsdkDir = if ($env:EMSDK) { $env:EMSDK } else { "C:\dev\emsdk" }

# Emscripten environment (emcc, emcmake, node, python)
if (-not (Get-Command emcmake -ErrorAction SilentlyContinue)) {
    if (-not (Test-Path "$emsdkDir\emsdk_env.ps1")) {
        throw "emsdk not found at $emsdkDir. Install it or set `$env:EMSDK."
    }
    . "$emsdkDir\emsdk_env.ps1" | Out-Null
}

# CMake and Ninja: use the ones on PATH, else the copies Visual Studio ships
if (-not (Get-Command cmake -ErrorAction SilentlyContinue) -or -not (Get-Command ninja -ErrorAction SilentlyContinue)) {
    $vsCMake = Get-ChildItem "C:\Program Files\Microsoft Visual Studio\*\*\Common7\IDE\CommonExtensions\Microsoft\CMake" -Directory -ErrorAction SilentlyContinue | Select-Object -First 1
    if (-not $vsCMake) {
        throw "CMake/Ninja not found on PATH or in Visual Studio."
    }
    $env:PATH = "$($vsCMake.FullName)\CMake\bin;$($vsCMake.FullName)\Ninja;$env:PATH"
}

if ($Clean -and (Test-Path $buildDir)) {
    Write-Host "Cleaning build directory..."
    Remove-Item -Recurse -Force $buildDir
}

Write-Host "Configuring ($Config)..."
emcmake cmake -S $projectRoot -B $buildDir -G Ninja -DGAME=Daley "-DCMAKE_BUILD_TYPE=$Config"
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed" }

Write-Host "Building..."
cmake --build $buildDir
if ($LASTEXITCODE -ne 0) { throw "Build failed" }

Write-Host "Build complete: $buildDir\Daley\Code\Game\Daley.html"
