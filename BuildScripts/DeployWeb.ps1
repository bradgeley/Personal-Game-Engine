# DeployWeb.ps1
# Bradley Christensen - 2022-2026
#
# Publishes the Daley web build to GitHub Pages by starting the "Deploy web build" workflow
# (.github/workflows/deploy-web.yml), then waits for it and prints the game's link.
# GitHub builds what's on origin/master, so push first: unpushed local commits aren't included.
#
# Needs the GitHub CLI (winget install --id GitHub.cli), signed in once with: gh auth login
#
# Usage: .\DeployWeb.ps1 [-NoWait]

param(
    [switch]$NoWait # Start the deploy and return without waiting for it
)

# No ErrorActionPreference=Stop: gh and git log progress to stderr, which Windows PowerShell 5.1 would turn into errors.
# Native steps are checked through $LASTEXITCODE instead.

$projectRoot = Split-Path -Parent $PSScriptRoot
$workflow = "deploy-web.yml"
$branch = "master"
Set-Location $projectRoot

# GitHub CLI: on PATH, or where winget installs it (a terminal opened before the install doesn't have it on PATH yet)
$gh = (Get-Command gh -ErrorAction SilentlyContinue).Source
if (-not $gh) {
    $gh = "$env:ProgramFiles\GitHub CLI\gh.exe"
}
if (-not (Test-Path $gh)) {
    throw "GitHub CLI not found. Install it with: winget install --id GitHub.cli"
}

& $gh auth status *> $null
if ($LASTEXITCODE -ne 0) {
    throw "GitHub CLI isn't signed in. Run: gh auth login"
}

# GitHub deploys origin/master, so say if this checkout has commits it doesn't
git fetch --quiet origin $branch 2>$null
$unpushed = git rev-list --count "origin/$branch..$branch" 2>$null
if ($unpushed -and [int]$unpushed -gt 0) {
    Write-Warning "$unpushed local commit(s) on $branch aren't pushed, so they won't be in this deploy."
}

# Start the workflow, then find its run: the first one that wasn't there before we asked
$existingRunIDs = @(& $gh run list --workflow $workflow --limit 20 --json databaseId --jq ".[].databaseId")
& $gh workflow run $workflow --ref $branch
if ($LASTEXITCODE -ne 0) {
    throw "Couldn't start the $workflow workflow."
}

$runID = $null
for ($attempt = 0; $attempt -lt 15 -and -not $runID; ++$attempt) {
    Start-Sleep -Seconds 2
    $runIDs = @(& $gh run list --workflow $workflow --limit 5 --json databaseId --jq ".[].databaseId")
    foreach ($id in $runIDs) {
        if ($existingRunIDs -notcontains $id) {
            $runID = $id
            break
        }
    }
}
if (-not $runID) {
    throw "Started the deploy, but couldn't find its run. Check the repo's Actions tab."
}

$runURL = & $gh run view $runID --json url --jq ".url"
Write-Host "Deploy started: $runURL"
if ($NoWait) {
    return
}

# Follows the run's progress (it takes a few minutes, most of it installing Emscripten)
& $gh run watch $runID --exit-status
if ($LASTEXITCODE -ne 0) {
    throw "The deploy failed. The log is at $runURL (or run: gh run view $runID --log-failed)"
}

$pagesURL = & $gh api "repos/{owner}/{repo}/pages" --jq ".html_url" 2>$null
if (-not $pagesURL) {
    $pagesURL = "the repo's GitHub Pages link (Settings -> Pages)"
}
Write-Host ""
Write-Host "Deployed. Play it at $pagesURL"
