# Architecture

## Context

GoodByDpi is a native Windows x64 desktop app. WinUI 3 renders the interface; C++ services manage settings, ISP presets, domain resolution, ping checks, packet processing via WinDivert, connection display, localization, and optional updates. A small native launcher embeds the compiled app output so users receive one EXE.

```text
User -> GoodByDpi.exe launcher -> embedded WinUI app (local AppData runtime)
                                -> WinDivert packet service
                                -> optional GitHub Releases HTTPS GET
```

## Main components

| Area | Responsibility |
| --- | --- |
| `MainWindow.xaml(.cpp)` | Main screen, controls, dialogs, and view wiring |
| `ViewModels/MainViewModel` | UI state and commands |
| `Services/DpiEngine` | WinDivert driver loading and local packet processing |
| `Services/SettingsManager` | Local settings persistence |
| `Services/TrafficLogger` | In-memory connection entries shown in the UI |
| `Services/CrashLogger` | Local diagnostic log in `%APPDATA%\GoodByDpi` |
| `Services/UpdateService` | User-triggered HTTPS GitHub release check/download |
| `GoodByDpi_Launcher` | Extracts embedded Release files and starts the GUI |
| `scripts/build_single_exe.py` | Packages output and invokes MSBuild for launcher |

## Data and network behavior

Settings and crash diagnostics stay in the current Windows user's AppData folder. Traffic entries are held in memory. There is no telemetry or crash-report upload code. The engine's packet handling and DNS/ping probes are the network functionality requested by the user. Update checks make an HTTPS GET to the GitHub Releases API; downloading an asset requires a separate UI action.

## Build constraints

The supported packaging target is x64 Release. The app project must copy `WinDivert.dll` and `WinDivert64.sys` to its output because the launcher packages all required files from that output. The app is configured self-contained for Windows App SDK. Build paths must be mapped or omitted from release binaries.

## Risks

WinDivert requires administrator rights and changes packet handling while active. Update assets are executables and must be downloaded only from HTTPS URLs supplied by the GitHub release API. The launcher validates relative payload paths before extraction. Each embedded payload is extracted to its own versioned folder under `%APPDATA%\\GoodByDpi`. Launching a different payload asks the old app to close, waits for its single-instance mutex to disappear, then starts the new payload from its separate folder. This avoids failing when Windows or another process still holds files from the previous runtime. Settings and logs in the parent AppData folder are preserved. Launching the same payload restores the current window.
