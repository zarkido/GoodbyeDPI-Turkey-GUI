# Threat model

- Scope: source, build packaging, update flow, and local runtime behavior for GoodByDpi on Windows.
- Assets: local settings, local crash diagnostics, downloaded update executable, and network traffic handled by the DPI engine.
- Trust boundaries: embedded payload extraction; GitHub release metadata and redirected update asset hosts; WinDivert driver interface.

| Threat | Mitigation |
| --- | --- |
| Payload path traversal | Launcher rejects absolute paths, parent traversal, and drive separators before extraction. |
| Update downgrade or cleartext | Update service requires HTTPS and refuses HTTPS-to-HTTP redirects. |
| Local data exfiltration | No telemetry or upload code; settings and crash logs are written locally. |
| Machine-specific build paths | MSBuild path mapping and packager checks for profile paths/usernames. |
| Unintended local data loss | Startup must not recursively delete user data. |

The DPI engine intentionally handles local packets and can make DNS/ping requests for connectivity features. The optional update flow contacts GitHub only when requested through the app.
