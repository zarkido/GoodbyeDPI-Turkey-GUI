# Changelog

## v1.3.0

- Updated the displayed and updater-reported application version to v1.3.0.
- Fixed one-click build discovery and automatic NuGet restore.
- When a different embedded payload is launched, close the previous app, refresh only its `.runtime` folder, and start the new payload. Launching the same payload still restores the current window.
- Verified the standalone EXE build and local profile-path scan.
- Renamed the one-click build script to `Build.bat` and translated the documentation and build messages into English.

## v1.2.0

- Imported the updated WinUI application source into a Claude Starter based project.
- Preserved the x64 Release single-file launcher build flow.
- Removed startup cleanup that recursively deleted the previous local app-data folder.
- Added WinDivert DLL and driver to app output content for inclusion in the embedded payload.
