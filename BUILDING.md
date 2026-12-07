# Build and setup guide

## Prerequisites

- Windows 10 or Windows 11 (x64)
- Visual Studio with the **Desktop development with C++** workload
- A Windows 10/11 SDK
- NuGet CLI (the setup script also checks Visual Studio's bundled NuGet executable)
- Microsoft Edge WebView2 Evergreen Runtime

The supplied Visual Studio project currently declares the **v145** platform toolset. Install a Visual Studio release that provides that toolset. If your installed Visual Studio does not provide v145, the project must be retargeted to an installed toolset before it can build.

## First-time setup

Run PowerShell from the repository root:

```powershell
Set-ExecutionPolicy -Scope Process Bypass
.\scripts\setup.ps1
```

This restores the NuGet dependencies listed in `packages.config`.

## Build Release x64

```powershell
.\scripts\build.ps1
```

The script builds the solution in Release/x64 and reports the expected executable location. If Visual Studio/MSBuild or the required C++ toolset is missing, install it through Visual Studio Installer and rerun the script.

## Visual Studio

Alternatively, open `GitiNext.slnx`, select **Release | x64**, restore NuGet packages, and choose **Build → Build Solution**.

## Runtime

GitiNext uses Microsoft Edge WebView2 for Chromium-based page rendering. The WebView2 Evergreen Runtime must be installed on the target Windows computer.
