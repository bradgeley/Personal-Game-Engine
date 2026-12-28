# Builds a game, then runs the static analysis (clang-tidy, which comes with Visual Studio) on its code. Claude uses this instead of
# calling MSBuild, and fixes whatever it finds. The checks are in .clang-tidy, at the root of the repo.
#
#   BuildScripts\BuildAndCheck.ps1 -Game Daley
#   BuildScripts\BuildAndCheck.ps1 -Game Daley -CheckOnly
#
# Exits with 1 if the build fails or if the analysis finds anything.
param(
	[Parameter(Mandatory = $true)][string]$Game,
	[string]$Configuration = "Release",
	[switch]$CheckOnly
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$gameDir = Join-Path $root $Game
$vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
$visualStudio = & $vswhere -latest -property installationPath

if (-not $CheckOnly)
{
	$solution = Get-ChildItem $gameDir -Filter *.sln | Select-Object -First 1
	& "$visualStudio\MSBuild\Current\Bin\amd64\MSBuild.exe" $solution.FullName "/p:Configuration=$Configuration" "/p:Platform=x64" /m /v:minimal /nologo
	if ($LASTEXITCODE -ne 0)
	{
		exit 1
	}
}

$clangTidy = "$visualStudio\VC\Tools\Llvm\x64\bin\clang-tidy.exe"
$compileArgs = @("-x", "c++", "-std=c++17", "--target=x86_64-pc-windows-msvc", "-Wall", "-Wextra", "-D_DEBUG", "-D_WINDOWS",
	"-I", "$gameDir\Code", "-I", "$root\Engine\Code", "-I", "$env:VULKAN_SDK\Include")

# Headers that the build writes, such as GameBuildNumber.h
$temporary = Join-Path $gameDir "Temporary"
if (Test-Path $temporary)
{
	foreach ($header in Get-ChildItem $temporary -Directory | Get-ChildItem -Filter *.h | Sort-Object Name -Unique)
	{
		$compileArgs += @("-I", $header.DirectoryName)
	}
}

# One clang-tidy per file, several at a time, leaving some of the processor for everything else
$maxRunning = [Math]::Max(1, [int]($env:NUMBER_OF_PROCESSORS / 2))
$running = @()
$findings = New-Object System.Collections.Generic.HashSet[string]
$files = New-Object System.Collections.Queue
Get-ChildItem (Join-Path $gameDir "Code") -Recurse -Filter *.cpp | Sort-Object Length -Descending | ForEach-Object { $files.Enqueue($_.FullName) }
$numFiles = $files.Count

while ($files.Count -gt 0 -or $running.Count -gt 0)
{
	while ($files.Count -gt 0 -and $running.Count -lt $maxRunning)
	{
		$arguments = @("--quiet", "--config-file=$root\.clang-tidy", $files.Dequeue(), "--") + $compileArgs
		$info = New-Object System.Diagnostics.ProcessStartInfo $clangTidy
		$info.Arguments = ($arguments | ForEach-Object { "`"$_`"" }) -join " "
		$info.UseShellExecute = $false
		$info.CreateNoWindow = $true
		$info.RedirectStandardOutput = $true
		$info.RedirectStandardError = $true
		$process = [System.Diagnostics.Process]::Start($info)
		try { $process.PriorityClass = "BelowNormal" } catch {} # It may be done already
		$running += [PSCustomObject]@{ Process = $process; Output = $process.StandardOutput.ReadToEndAsync(); Errors = $process.StandardError.ReadToEndAsync() }
	}

	$stillRunning = @()
	foreach ($job in $running)
	{
		if (-not $job.Process.HasExited)
		{
			$stillRunning += $job
			continue
		}
		foreach ($line in $job.Output.Result -split "`r?`n")
		{
			# The same header is checked with every file that includes it, sometimes with other slashes in its path
			if ($line -match "^(.+?):(\d+):(\d+): (warning|error): (.+)$")
			{
				$path = [System.IO.Path]::GetFullPath($Matches[1]).Replace("$root\", "")
				[void]$findings.Add("${path}:$($Matches[2]): $($Matches[5])")
			}
		}
	}
	$running = $stillRunning
	Start-Sleep -Milliseconds 20
}

$findings | Sort-Object
Write-Host "Static analysis: $($findings.Count) found in $numFiles files."
if ($findings.Count -gt 0)
{
	exit 1
}
exit 0
