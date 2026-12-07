# GitiNext

GitiNext is a native Windows desktop browser written in C++ using Microsoft Edge WebView2 (Chromium-based rendering) and a custom Liquid Glass interface.

## Requirements

- Windows 10/11
- Visual Studio 2026 or another compatible Visual Studio version supporting the project's `v145` platform toolset
- **Desktop development with C++** workload
- Windows 10/11 SDK
- NuGet package restore
- Microsoft Edge WebView2 Runtime

## Build

1. Open `GitiNext.slnx` in Visual Studio.
2. Select **Release** and **x64**.
3. Restore NuGet packages (right-click the solution → **Restore NuGet Packages**).
4. Build using **Build → Build Solution**.
5. Run with **Ctrl+F5**.

The project uses `Microsoft.Web.WebView2` version `1.0.4370.26`. The package is restored by NuGet into `packages/` and should not be committed.

## Command line

Run from a Developer PowerShell for Visual Studio:

```powershell
nuget restore .\GitiNext.slnx -PackagesDirectory .\packages
msbuild .\GitiNext.slnx /p:Configuration=Release /p:Platform=x64
```

The WebView2 Evergreen Runtime is required at run time.

## Source layout

The C++ application and Visual Studio project files are in the repository root. The browser UI is embedded in `GitiNext.cpp`.
