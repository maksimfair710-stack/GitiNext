$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
$solution = Join-Path $root "GitiNext.slnx"
$packagesConfig = Join-Path $root "packages.config"
$packagesDir = Join-Path $root "packages"

if (!(Test-Path $solution)) { throw "GitiNext.slnx was not found. Run this script from a complete GitiNext source checkout." }
if (!(Test-Path $packagesConfig)) { throw "packages.config was not found." }

$nuget = Get-Command nuget.exe -ErrorAction SilentlyContinue
$nugetPath = if ($nuget) { $nuget.Source } else { $null }

if (!$nugetPath) {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path $vswhere) {
        $vs = & $vswhere -latest -products * -property installationPath
        if ($vs) {
            $candidate = Join-Path $vs "Common7\IDE\CommonExtensions\Microsoft\NuGet\NuGet.exe"
            if (Test-Path $candidate) { $nugetPath = $candidate }
        }
    }
}

if (!$nugetPath) { throw "NuGet.exe was not found. Install NuGet CLI or Visual Studio with the C++ workload." }
New-Item -ItemType Directory -Force -Path $packagesDir | Out-Null
Write-Host "Restoring NuGet packages..." -ForegroundColor Cyan
& $nugetPath restore $solution -PackagesDirectory $packagesDir
if ($LASTEXITCODE -ne 0) { throw "NuGet restore failed with exit code $LASTEXITCODE." }
Write-Host "Setup complete." -ForegroundColor Green
