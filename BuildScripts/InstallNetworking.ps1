# Downloads and builds Valve's GameNetworkingSockets, with OpenSSL, Protobuf and Abseil, for the engine's networking. Also
# libdatachannel, which lets friends in a browser join.
# Needed once per PC, and again after changing Engine/Code/ThirdParty/GameNetworkingSockets/vcpkg.json.
# Uses the vcpkg that comes with Visual Studio. Nothing here goes into git.

$ErrorActionPreference = "Stop"

$repoRoot = Split-Path -Parent $PSScriptRoot
$libraryDir = Join-Path $repoRoot "Engine\Code\ThirdParty\GameNetworkingSockets"
$tempDir = Join-Path $repoRoot "Engine\Temporary\vcpkg"

$vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
$visualStudio = & $vswhere -latest -property installationPath
$vcpkg = Join-Path $visualStudio "VC\vcpkg\vcpkg.exe"
if (-not (Test-Path $vcpkg))
{
    Write-Host "Couldn't find vcpkg. Add it under Individual components in the Visual Studio Installer."
    exit 1
}

New-Item -ItemType Directory -Force "$tempDir\downloads" | Out-Null
$env:VCPKG_DISABLE_METRICS = "1"
$env:VCPKG_ROOT = Split-Path -Parent $vcpkg

# static-md: everything goes into the game's exe, so there are no extra DLLs to ship
& $vcpkg install `
    "--x-manifest-root=$libraryDir" `
    "--x-install-root=$libraryDir\installed" `
    "--x-buildtrees-root=$tempDir\buildtrees" `
    "--x-packages-root=$tempDir\packages" `
    "--downloads-root=$tempDir\downloads" `
    "--overlay-triplets=$libraryDir\triplets" `
    "--triplet=x64-windows-static-md" `
    "--host-triplet=x64-windows-static-md" `
    "--clean-after-build" `
    "--binarysource=clear"
$exitCode = $LASTEXITCODE

if ($exitCode -eq 0)
{
    Remove-Item -Recurse -Force $tempDir # Over a GB of downloads and build files
}
exit $exitCode
