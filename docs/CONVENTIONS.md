# Conventions

- C++20 and UTF-8 source files; keep adjacent naming and formatting style.
- Use RAII for Win32, COM, and WinHTTP handles.
- Keep user settings and diagnostics local; never add telemetry or upload them.
- Keep packet processing and the UI's in-memory traffic display separate from persistent settings.
- Add new `.cpp`, `.h`, XAML, and resource files to the `.vcxproj` explicitly.
- Preserve x64 Release and deterministic/path-mapped build settings.
- Do not commit generated `x64/`, payload, object, PDB, or final EXE artifacts unless explicitly required for a release.
