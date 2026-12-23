# GoodByDpi

GoodByDpi is a WinUI 3 desktop interface for the GoodbyeDPI packet processing engine. It includes Turkish ISP presets, a live connection view, a whitelist, tray controls, and a portable single-file launcher.

## Download

1. Go to the [Releases](https://github.com/zarkido/GoodbyeDPI-Turkey-GUI/releases) section.
2. Download the latest `GoodByDpi.exe`.
3. Run as Administrator, select your ISP preset, and click Start.

## Build

Double-click `Build.bat`, or run the steps manually.

Requirements: Windows 10 build 17763 or newer, Visual Studio with the C++ desktop workload, Windows SDK 10.0.26100, Windows App SDK 1.6, and Python 3 for the packager.

```powershell
msbuild GoodByDpi_App\GoodByDpi_App\GoodByDpi_App.sln /restore /p:Configuration=Release /p:Platform=x64
python scripts\build_single_exe.py
```

The packager embeds the Release output in `GoodByDpi_Launcher/payload.bin`, rebuilds the native launcher, and writes `GoodByDpi.exe` in the project root. At launch, the one-file EXE extracts its embedded application into `%APPDATA%\GoodByDpi\.runtime` and starts it. The app keeps settings and crash logs in `%APPDATA%\GoodByDpi`. WinDivert DLL and driver are bundled into the payload.

## Network and local data

The DPI engine processes network packets on the local machine and may perform DNS or ping probes needed for the selected mode. The traffic log is in-memory UI state. Settings and diagnostic crash logs are local files. There is no telemetry or crash-log upload in the included application source. The optional update check sends an HTTPS GET to the configured GitHub Releases API; downloading an update is a separate explicit user action. GitHub's unauthenticated Releases API cannot read a private repository, so automatic update checks require a public release endpoint.

The app requires elevated privileges to install/use the WinDivert driver and modify network behavior. The launcher does not remove previous user data.

## Project structure

- `GoodByDpi_App/GoodByDpi_App/`: WinUI application, DPI services, and UI.
- `GoodByDpi_Launcher/`: native single-file launcher and embedded resource definition.
- `scripts/build_single_exe.py`: payload packaging and launcher build.
- `licenses/`: license text of the bundled WinDivert files.
- `.claude/`, `AGENTS.md`, and `docs/`: Claude Starter workflows and project guidance.

See [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md), [docs/security/THREAT-MODEL.md](docs/security/THREAT-MODEL.md), and [LICENSE](LICENSE).

## Credits

- [GoodbyeDPI](https://github.com/ValdikSS/GoodbyeDPI) by ValdikSS
- [WinDivert](https://reqrypt.org/windivert.html) by basil00
- Logo & icons sourced from [Flaticon](https://www.flaticon.com/)

## License

This project is licensed under the [Apache License 2.0](LICENSE).
