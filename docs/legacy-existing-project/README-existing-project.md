# GoodByDpi

A modern, lightweight, high-performance DPI bypass client based on WinUI 3.

---

## Features

- **Advanced Bypass Engine:** WinDivert-based DNS redirection (Yandex DNS), TCP fragmentation (frag/reverse frag), fake packet injection and QUIC blocking.
- **ISP Profiles:** Ready-made modes optimized for Turk Telekom, Turkcell Superonline and Vodafone.
- **Modern Interface:** WinUI 3 (Windows App SDK), smooth neon animations and a dark theme.
- **Whitelist:** Dynamic exception list management by domain and IP.
- **Live Connection Log (Traffic Logger):** Real-time packet monitoring and one-click adding to the whitelist.
- **System Tray & Low Memory Use:** Process memory trimming when minimized or sent to the tray.
- **One-Piece Portable File:** Standalone `GoodByDpi.exe` executable with no external dependency.

---

## Build and Installation

### Requirements
- Windows 10 (Build 17763+) or Windows 11
- Visual Studio 2022 (v143 toolset, C++/WinRT, Windows 10/11 SDK)
- Python 3.8+ (for the single-file packager)

### Step-by-Step Build

1. Build the solution with Visual Studio or MSBuild:
```powershell
MSBuild GoodByDpi_App\GoodByDpi_App.sln /p:Configuration=Release /p:Platform=x64
```

2. Run the packaging script to create the standalone single file (`GoodByDpi.exe`):
```powershell
python scripts\build_single_exe.py
```

3. `GoodByDpi.exe` is created in the root directory as the output.

---

## Credits

- Logo and icons sourced from [Flaticon](https://www.flaticon.com/).
