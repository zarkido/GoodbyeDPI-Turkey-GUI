---
paths:
  - "GoodByDpi_App/**/*.cpp"
  - "GoodByDpi_App/**/*.h"
---

# C++ change guidance

- Keep Win32 handles and COM interfaces under RAII ownership.
- Update the Visual C++ project file when adding source, header, XAML, or asset files.
- Build the x64 Release solution when the Windows toolchain is available.
- Do not add network upload behavior for settings, traffic logs, or diagnostics.
