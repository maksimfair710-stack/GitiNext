$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
$solution = Join-Path $root "GitiNext.slnx"
if (!(Test-Path $solution)) { throw "GitiNext.slnx was not found. This repository checkout does not yet contain the complete application project." }

$vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
if (!(Test-Path $vswhere)) { throw "Visual Studio Installer (vswhere.exe) was not found. Install Visual Studio with Desktop development with C++." }
$vs = & $vswhere -latest -products * -requires Microsoft.Component.MSBuild -property installationPath
if (!$vs) { throw "MSBuild was not found. Install the Visual Studio C++ workload." }
$msbuild = Join-Path $vs "MSBuild\Current\Bin\MSBuild.exe"
if (!(Test-Path $msbuild)) { throw "MSBuild.exe was not found at $msbuild." }

Write-Host "Building GitiNext (Release | x64)..." -ForegroundColor Cyan
& $msbuild $solution /m /p:Configuration=Release /p:Platform=x64 /verbosity:minimal
if ($LASTEXITCODE -ne 0) { throw "Build failed with exit code $LASTEXITCODE." }
Write-Host "Build completed." -ForegroundColor Green
