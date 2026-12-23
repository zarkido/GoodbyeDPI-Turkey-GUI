# Progress

- Imported the updated GUI source from `GoodbyeDPI-Turkey-GUI-main.zip` into a clean Claude Starter project directory.
- Preserved the native single-file launcher, payload builder, and licensing files from the existing project.
- Removed Python template packaging and configuration because the application is C++/WinUI.
- Removed automatic recursive deletion of `%LOCALAPPDATA%\GoodByDpi` from both app path setup and launcher startup.
- Added WinDivert runtime files as app output content so they are included in the embedded single-file payload.
- Updated build instructions and project guidance for Windows x64 Release.
- Added `Build.bat` to find MSBuild, rebuild the app, and package the standalone EXE with one double-click. It reports missing build prerequisites.
- Verified by running `Build.bat`: the x64 Release app and launcher built successfully, the package was created, and the final profile-path/username scan passed.
- Updated app version to v1.3.0 and rebuilt the single-file output at `GoodByDpi.exe` in the project root.
- Launcher restores the current window for an identical payload. For a different payload, it closes the old app and extracts the new build into a version-specific runtime folder so locked files from the old build cannot block startup.
- GitHub update check uses an unauthenticated public Releases API endpoint; the configured repository returned HTTP 404 during verification, so private-repository update checks cannot work without a public endpoint or a separate authenticated distribution design.
- Translated the remaining Turkish documentation and build messages into English, renamed the build script to `Build.bat`, and removed machine-specific paths from the documentation.
