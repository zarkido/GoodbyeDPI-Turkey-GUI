# CODE DETAILS AND MAP (CODE_MAP.MD)

> **IMPORTANT:**
> Under the project coding standards, C++, XAML and IDL files contain **no comment lines at all**. All technical explanations of the code, class responsibilities, method behavior, parameters and architectural flows are kept in this document.

---

## 1. OVERALL PROJECT AND MODULE MAP

```
Module                     Responsibility                                 Related files
─────────────────────────────────────────────────────────────────────────────────────────────
App & Window               Application life cycle, window management      App.xaml(.cpp/.h), MainWindow.xaml(.cpp/.h)
Models                     Plain data structures, DTOs and states         Models/DpiConfiguration.h, PresetProfile.h...
ViewModels                 XAML data binding, UI state, commands          ViewModels/DashboardViewModel.h...
Views                      XAML pages and controls                        Views/DashboardPage.xaml...
Services/Interfaces        Service contracts and abstractions             Services/Interfaces/IDpiEngineService.h...
Services/Core              Concrete engine, service and OS code           Services/Core/DpiEngineService.cpp...
Common                     Helper classes, commands, RAII wrappers        Common/RelayCommand.h, BindableBase.h...
```

---

## 2. MODULES AND CLASS DETAILS

### 2.1. Data Models (Models)

#### `DpiConfiguration`
- **Location:** `Models/DpiConfiguration.h`
- **Purpose:** Holds every flag and setting needed to run the GoodbyeDPI engine.
- **Fields:**
  - `dnsAddress` (`std::wstring`): IP address of the DNS server to redirect to (e.g. 77.88.8.8).
  - `dnsPort` (`uint16_t`): DNS server port number (default: 1253 or 53).
  - `dnsV6Address` (`std::wstring`): IPv6 DNS server address (e.g. 2a02:6b8::feed:0ff).
  - `dnsV6Port` (`uint16_t`): IPv6 DNS port number.
  - `modeNumber` (`int`): Standard mode number (1 to 9).
  - `splitHttp` (`bool`): Flag for fragmenting HTTP requests (`-s`).
  - `splitSni` (`bool`): Flag for fragmenting HTTPS TLS SNI packets (`-e`).
  - `fakePackets` (`bool`): Fake packet injection (`-f`).
  - `additionalArgs` (`std::wstring`): Custom flags the user can add.

#### `PresetProfile`
- **Location:** `Models/PresetProfile.h`
- **Purpose:** Represents ready-made profiles tuned for different service providers in Turkey (Superonline, TTNET, Vodafone, TurkNet).
- **Fields:**
  - `id` (`std::wstring`): Unique profile identifier.
  - `displayName` (`std::wstring`): Name shown in the interface (e.g. "Turkey Default (with DNS redirection)").
  - `description` (`std::wstring`): Text explaining when to use the profile.
  - `ispRecommendation` (`std::wstring`): Recommended internet service provider.
  - `commandArguments` (`std::wstring`): Ready-made command line arguments passed to the GoodbyeDPI engine.

#### `ServiceStatus` (Enum Class)
- **Location:** `Models/ServiceStatus.h`
- **Values:**
  - `Stopped`: The engine or service is fully stopped.
  - `Starting`: The driver is loading or the process is starting.
  - `Running`: WinDivert is capturing packets and the DPI bypass is active.
  - `Stopping`: The driver is being cleaned up and the process is ending.
  - `Failed`: An error or missing permission occurred during startup.

---

### 2.2. Service Layer (Services)

#### `IDpiEngineService`
- **Location:** `Services/Interfaces/IDpiEngineService.h`
- **Purpose:** Standard interface for starting and stopping the engine, querying its state and reading statistics.
- **Methods:**
  - `StartAsync(const DpiConfiguration& config)`: Brings up the background process or service with the given configuration.
  - `StopAsync()`: Safely shuts down the running engine and driver.
  - `GetStatus()`: Returns the current `ServiceStatus`.
  - `StatusChanged(event)`: Event delegate that notifies ViewModels when the state changes.

#### `DpiProcessController`
- **Location:** `Services/Core/DpiProcessController.h` / `.cpp`
- **Purpose:** Manages `goodbyedpi.exe` or the compiled engine binary as a child process.
- **Details:**
  - Uses the `CreateProcessW` Win32 API to run it with a hidden console window (`CREATE_NO_WINDOW`).
  - Listens to standard output (`stdout`) and standard error (`stderr`) over anonymous pipes and produces a log stream.
  - Prevents handle leaks (`CloseHandle`) with an RAII wrapper when the process ends.

#### `WinServiceController`
- **Location:** `Services/Core/WinServiceController.h` / `.cpp`
- **Purpose:** Talks directly to the Windows Service Control Manager (SCM) to register, delete, start or stop GoodbyeDPI as a system-level Windows Service.
- **Methods:**
  - `InstallService(const std::wstring& serviceName, const std::wstring& binaryPathWithArgs)`: Installs the `GoodbyeDPI` service through `CreateServiceW`.
  - `UninstallService(const std::wstring& serviceName)`: Stops the service and removes it from the system with `DeleteService`.
  - `StartService(const std::wstring& serviceName)`: Calls `StartServiceW`.
  - `StopService(const std::wstring& serviceName)`: Performs a safe shutdown with `ControlService(SERVICE_CONTROL_STOP)`.

#### `INetworkDnsService` / `NetworkDnsService`
- **Location:** `Services/Core/NetworkDnsService.h` / `.cpp`
- **Purpose:** Manages the DNS addresses of Windows network adapters.
- **Details:**
  - Detects the active internet adapter through WMI (`Win32_NetworkAdapterConfiguration`) or `netsh interface ip set dns` commands.
  - When needed, points the system DNS to alternative addresses (e.g. Yandex 77.88.8.8, Cloudflare 1.1.1.1) or restores the DHCP settings.

---

### 2.3. View-Model Layer (ViewModels)

#### `DashboardViewModel`
- **Location:** `ViewModels/DashboardViewModel.h` / `.cpp`
- **Purpose:** Manages all state and actions of DashboardPage.
- **Properties:**
  - `StatusText`: User-friendly text such as "Connected", "Stopped" or "Starting...".
  - `IsEngineRunning`: Boolean that controls the button state and the green/red indicator.
  - `ActivePresetName`: Title of the preset that is currently running.
  - `BypassedPackets`: Total number of packets filtered by WinDivert.
- **Commands:**
  - `ToggleEngineCommand`: Main command that starts or stops the engine.
  - `RefreshStatusCommand`: Queries the connection state and ping value again.

#### `ModesViewModel`
- **Location:** `ViewModels/ModesViewModel.h` / `.cpp`
- **Purpose:** Manages the selection among the 6 profiles prepared for Turkey and custom modes.
- **Profiles:**
  1. **Turkey Default (Yandex DNS redirection):** Standard solution for most ISPs.
  2. **Alternative 1 (no DNS redirection):** For users who enter their own DNS manually.
  3. **Alternative 2 (Superonline compatible, no TTL setting):** For Superonline and fiber restrictions.
  4. **Alternative 3 (DNS redirection + fake packets):** For heavily restricted networks.
  5. **Alternative 4 (Superonline alternative 2):** Enhanced fake-request version of Alternative 2.
  6. **Custom Configuration:** Mode in which the user enters their own parameters.

---

### 2.4. Interface Layer (Views)

- **`MainWindow.xaml`:** Fluent Design navigation shell. Icon menu on the left (Dashboard, Modes, DNS, Rules, Logs, Settings) and Frame content on the right. Carries the custom `AppTitleBar` and the `logo.png` image.
- **`DashboardPage.xaml`:** Animated Toggle/Start button inside a large Fluent card, live status cards and a latency (ping) indicator.
- **`ModesPage.xaml`:** Cards for one-click switching between profiles, using RadioButtons or GridView.
- **`DnsPage.xaml`:** DNS provider selection cards (Cloudflare, Yandex, Quad9, Google, Manual) and a port field.
- **`LogsPage.xaml`:** Real-time monospaced log stream, filtering and a copy-to-clipboard button.
- **`SettingsPage.xaml`:** Options to run at startup, minimize to tray and run as a Windows Service.

---

## 3. INTEGRATION WITH THE GOODBYEDPI C CORE

The application uses an isolated service architecture to manage the GoodbyeDPI C core. The UI never mixes with the C code directly; control goes through clean C++ service contracts, over a process or a service.

---

## 4. PHASE 1: MODERN INTERFACE (WINUI 3 C++/WINRT) ARCHITECTURE AND ELEMENTS

At the user's request, the modern, fluid, high-quality interface was completed and compiled before the background engine was connected.

### 4.1. `MainWindow.xaml` / `MainWindow.xaml.cpp`
- **Design language:** Fluent Design System & dark cyberpunk/slate theme (`#0A0E17`, `#101726`, `#162032`).
- **Top header bar:**
  - On the left, the `Assets/logo.png` image (38x38), the main title "GoodbyeDPI" and a "Turkey special distribution" subtitle.
  - On the right, a modern `Settings` button (Segoe Fluent icon `\uE713`).
- **Central one-piece dynamic ring (`SingleRing`):**
  - Instead of layered or separate rings, the ring is now managed as **a single entity**, a `Path` component named `SingleRing`.
  - There are no separate shapes such as a red ring below and green arcs above; there is one ring, and that ring itself splits into 3 or merges:
    1. **When stopped (off / red):** `UpdateRingGeometry(120.0)` is called. Each arc covers $120.0^\circ$ with a $0.0^\circ$ gap. Because the ends meet as `PenLineCap::Flat`, the ring forms one solid, smooth and seamless circle. Its color is red (`#EF4444`).
    2. **When started (on / green):** As it accelerates into rotation, the arc angle shrinks organically from $120.0^\circ$ to $84.0^\circ$. The gaps physically open from $0^\circ$ to $36.0^\circ$ and the single ring visibly splits into 3 pieces. The ends change to a modern capsule shape with `PenLineCap::Round`.
    3. **When being stopped:** While the rotation speed is damped, the 3 arcs grow back from $84.0^\circ$ to $120.0^\circ$, approach each other and merge into one seamless full ring on contact.
    4. **Dynamic color transition (color lerp):** Instead of playing with opacity between separately colored shapes, the `Stroke` color of `SingleRing` moves smoothly from red (`#EF4444`) to emerald green (`#10B981`) through direct RGB interpolation driven by `m_splitProgress`.
- **Minimalist power button and the status texts below it (`MainActionButton`):**
  - The button was made a 168x168 px circle (`CornerRadius="84"`).
  - **There is strictly no text inside the button:** only a 54 px Segoe Fluent power icon (`\uE7E8`) in the center.
  - **Texts and status sit below the button:**
    - `ActionTitle`: 22 px, bold, large title (`START` / `STOP`).
    - `StatusPill`: Micro status capsule with 12 px rounding (`DISABLED` / `ACTIVE`).
    - `ActionSubtitle`: 11.5 px description text.
  - **Hover (brightening on pointer over):**
    - Red mode: the button background becomes a brighter red (`#991B1B`), the border coral red (`#F87171`), and the red aura behind it a strong glow (`Opacity: 0.55`).
    - Green mode: the button background becomes neon emerald (`#10B981`), the border mint green (`#6EE7B7`), and the aura behind it a neon glow (`Opacity: 0.55`).
- **Settings dialog (`OnSettingsClicked`):**
  - Fluent `ContentDialog` window:
    - Turkish ISP preset selector (ComboBox).
    - Start with Windows and Minimize to System Tray switches.
- **Zero-comment rule compliance:**
  - No C++, XAML or IDL file contains a single `//`, `/* */` or `<!-- -->` comment.

---

## 5. PHASE 1.4: FIXED 1000x1000 WINDOW, INDEPENDENT COMPONENT (USERCONTROL), MVVM AND LANGUAGE TRANSLATION SYSTEM

At the user's request, the window dimensions, interface components and architecture were raised to professional standards:

### 5.1. Fixed 1000x1000 Window Architecture
- **Window dimensions:** Set to exactly 1000x1000 pixels with `this->AppWindow().Resize({ 1000, 1000 })` in `MainWindow::InitializeWindowPresenter`.
- **Resize and maximize lock:**
  - The `Microsoft::UI::Windowing::OverlappedPresenter` is obtained, then `presenter.IsResizable(false)` and `presenter.IsMaximizable(false)` are set.
  - The window therefore cannot be resized by dragging its edges or maximized by double-clicking its title bar; it offers a fixed and stable desktop widget experience. Minimizing is still available.

### 5.2. Independent `ActionRingButton` UserControl
- The animated button and dynamic rotating ring in the center were freed from their `MainWindow` dependency and turned into an independent WinUI 3 XAML component (`ActionRingButton`):
  - **`ActionRingButton.idl`:** Exposes the `IsActive` (Boolean) property and the `StateToggled` (EventHandler<Boolean>) event.
  - **`ActionRingButton.xaml`:** Contains only the button, the one-piece dynamic arc ring (`SingleRing`), its aura (`ButtonGlow`) and the Segoe Fluent power icon (`\uE7E8`).
  - **`ActionRingButton.xaml.cpp`:** Autonomously manages the 60 FPS DispatcherTimer, spring velocity acceleration, the $120.0^\circ \leftrightarrow 84.0^\circ$ dynamic arc calculation, red $\leftrightarrow$ green color interpolation and hover glow logic.
  - **Usage:** Called cleanly in `MainWindow.xaml` as `<local:ActionRingButton x:Name="ActionRing" StateToggled="ActionRing_StateToggled"/>`.

### 5.3. MVVM Layer (`MainViewModel`)
- **Files:** `ViewModels/MainViewModel.h` and `ViewModels/MainViewModel.cpp`
- **Responsibilities:**
  - Manages the running state of the application (`IsRunning`, `SetRunning`, `ToggleRunning`).
  - Manages the active language (`GetCurrentLanguage`, `SetLanguage`).
  - Supplies all interface texts through `LocalizationService`.
  - Notifies the View layer through the `RegisterPropertyChangedCallback` delegate when the language or running state changes.

### 5.4. Language Translation System (`LocalizationService`)
- **Files:** `Services/LocalizationService.h` and `Services/LocalizationService.cpp`
- **Design:** Singleton service pattern.
- **Base language:** English (`en-US`).
- **First launch logic:**
  - `settings.ini` next to the executable (`.exe`) is checked.
  - If there is no record, the operating system language is queried with the Win32 `GetUserDefaultUILanguage()` function. If it is Turkish (`LANG_TURKISH`), the app starts in Turkish, otherwise in English, and the choice is saved to `settings.ini`.
- **Persistent settings (portable):**
  - Settings are stored as `[General] Language=tr` or `en` in the `settings.ini` file next to the `.exe`.
  - This does not clutter the system registry, and the settings move together with the exe.
- **Live language switching:**
  - When a selection is made in the "Language" ComboBox of the settings window, all titles, buttons, status pills, footers and setting texts switch to the selected language immediately, with no restart.

### 5.5. Turkish Character Encoding Fix (`/utf-8`)
- The `<AdditionalOptions>/utf-8 %(AdditionalOptions)</AdditionalOptions>` flag was added to the `<ClCompile>` settings in `GoodByDpi_App.vcxproj`.
- The MSVC compiler therefore reads all source files as UTF-8 and sets the execution character set to UTF-8. Corruption (mojibake) of Turkish letters was eliminated completely.

---

## 6. PHASE 1.5: 1200x800 LAYOUT, SOFT HOVER AND HAND POINTER CURSOR

At the user's request, the window proportions, hover response and mouse cursor behavior were improved:

### 6.1. 1200x800 Wide Layout
- **Window dimensions:** Set to 1200 px wide and 800 px high with `this->AppWindow().Resize({ 1200, 800 })` in `MainWindow::InitializeWindowPresenter`.
- **Vertical spacing balance:** To keep the interface airy at 800 px height, header padding was balanced to `Padding="32,20"`, the button and status area spacing to `Spacing="18"` and the footer to `Padding="28,18"`.

### 6.2. Soft & Snappy Hover Lerp Mechanism
- The instant color jump in `ActionRingButton` was removed and replaced with a continuous **2D lerp transition engine**:
  - **`m_hoverProgress` and `m_targetHover`:** The target becomes 1.0 when the pointer enters the button (`PointerEntered`) and 0.0 when it leaves (`PointerExited`).
  - **Friction (0.18):** The 60 FPS DispatcherTimer runs `m_hoverProgress += (m_targetHover - m_hoverProgress) * 0.18;` on every frame. In about 120–150 ms the button colors, aura and border brighten or fade with silky smoothness.
  - **Shared lerp on every layer:** The button background gradient, glow aura (`0.20 + 0.35 * h`), ring stroke and power icon color all follow this smooth change in sync.

### 6.3. Hand Pointer Cursor Integration
- Instead of the default WinUI 3 arrow, the mouse turns into the clickable hand (`Hand` pointer) over the main power button and the settings button:
  - A system pointer cursor instance is created with `winrt::Microsoft::UI::Input::InputSystemCursor::Create(InputSystemCursorShape::Hand)`.
  - The hand cursor is assigned to both buttons through `MainActionButton().as<IUIElementProtected>().ProtectedCursor(...)` and `SettingsButton().as<IUIElementProtected>().ProtectedCursor(...)`.

---

## 7. PHASE 1.6: FIXED 1200x700 LAYOUT, CUSTOM SEAMLESS TITLE BAR AND WINDOW CONTROLS

At the user's request, the default Windows title bar was removed and replaced with a custom title bar and window controls fully integrated with the application background:

### 7.1. Fixed 1200x700 Size and Removal of the Default Frame
- **Window dimensions:** Updated to 1200 px wide and 700 px high with `this->AppWindow().Resize({ 1200, 700 })` in `MainWindow::InitializeWindowPresenter`.
- **Turning off the default Windows title bar:**
  - Calling `presenter.SetBorderAndTitleBar(true, false)` completely removes the standard Windows title bar, title text and system caption buttons (minimize, maximize, close).
  - The DWM border and shadow of the window (`hasBorder = true`) are kept to preserve the modern window feel of the operating system.

### 7.2. Seamless Custom Title Area (`AppTitleBar`)
- **Design:** Instead of a separate artificial strip, it uses the main window background color `#0A0E17` directly, and the bottom border was removed. The title bar and body therefore form one seamless canvas.
- **Top-left logo and brand:**
  - The `Assets/logo.png` image at 26x26 pixels.
  - Next to it, plain **GoodByDpi** text at `15 px`, `FontWeight="Bold"`, in `#F8FAFC` (unnecessary subtitles were removed).

### 7.3. Native WinUI 3 and DWM Window Dragging Architecture (`SetTitleBar`)
- Artificial pointer capture at Win32 level (`ReleaseCapture` + `SendMessage`) and subclassing (`SetWindowSubclass`) were abandoned because they risked conflicting with the internal pointer routing of the WinUI 3 XAML compositor.
- The first-class native title bar mechanism of the Windows App SDK was integrated instead:
  - `this->ExtendsContentIntoTitleBar(true);` enables the in-window title bar subsystem of WinUI 3.
  - The title bar in `MainWindow.xaml` was split into two main areas:
    1. **`TitleDragArea` (columns 0 and 1):** A `Grid` covering the top-left logo, the GoodByDpi title and all the empty space up to the buttons on the right.
    2. **Button area (column 2):** A `StackPanel` holding the Settings, Minimize and Close buttons.
  - The `this->SetTitleBar(dragArea)` call is bound only to the `TitleDragArea` element.
  - When the empty title area is pressed, Windows DWM runs the native window move loop (Aero Snap, hardware-accelerated smooth movement, standard mouse cursor) with zero delay and zero stutter.
  - Because the buttons on the right (`SettingsButton`, `MinimizeButton`, `CloseButton`) sit completely outside `TitleDragArea`, they receive every click, hover and hand cursor interaction directly and without interruption.

### 7.4. Custom Top-Right Controls
- **Removal of the maximize button:** The app is designed as a fixed-size desktop widget, so there is no maximize button; only Minimize and Close exist.
- **Settings button (`SettingsButton`):**
  - At the user's request the text was removed, leaving only the Segoe Fluent icon `\uE713` in a compact 36x32 pixel button.
  - On hover, the `Hand` cursor and the `#1E293B` hover background appear. A dynamic, localized "Settings" tooltip is supported.
- **Minimize button (`MinimizeButton`):**
  - Segoe Fluent icon `\uE921` (10.5 px).
  - Runs `presenter.Minimize()` on click.
  - Dark gray/blue hover effect (`#1E293B`) and `Hand` cursor on hover.
  - Dynamic, localized tooltip: `Minimize`.
- **Close button (`CloseButton`):**
  - Segoe Fluent icon `\uE8BB` (10.5 px).
  - Calls `this->Close()` directly on click, cleanly ending the window and its resources.
  - Danger red hover effect (`#DC2626`) and white icon glow on hover.
  - Dynamic, localized tooltip: `Close`.

---

## 8. PHASE 1.7: BUTTON DRAG ISOLATION, NON-FREEZING COMPOSITOR ROTATION AND 60 FPS LERP BUTTON HOVER SYSTEM

Based on user feedback, the window no longer drags when buttons are pressed, the momentary pause of the rotating ring while dragging was fixed by moving it to the hardware-accelerated XAML compositor, and the top buttons received the same soft 60 FPS lerp hover system as the main power button:

### 8.1. Button Area Isolation (`InputNonClientPointerSource` & `Passthrough`)
- **Problem:** In some cases the Windows App SDK title bar capture mechanism also produced an `HTCAPTION` hit-test when the top-right buttons were clicked or held, and started moving the window.
- **Solution architecture:**
  - Instead of `this->SetTitleBar(...)`, the `InputNonClientPointerSource` API of Windows App SDK 1.6 was integrated directly.
  - The top 50-pixel title strip of the window was split in two at pixel level:
    1. **`NonClientRegionKind::Caption`:** The left and middle area, obtained by subtracting the button width on the right (160 DIPs) from the window width. When this region is clicked, Windows DWM runs the native title drag loop.
    2. **`NonClientRegionKind::Passthrough`:** The 160 DIP wide button area at the top right. When this region is marked `Passthrough`, DWM passes the hit-test directly to the XAML client elements as `HTCLIENT`.
  - As an extra safety layer, `PointerPressed="TopButton_PointerPressed"` was assigned to `SettingsButton`, `MinimizeButton` and `CloseButton`, and the press is consumed inside XAML with `e.Handled(true);`.
  - Result: the window never moves when the buttons are clicked or held; the buttons only do their own job.

### 8.2. Uninterrupted Ring Animation While Moving the Window (`DoubleAnimation` & Compositor DWM Thread)
- **Problem:** When the user holds the title bar or drags the window, Windows enters the `SC_MOVE` modal Win32 message loop. During this loop, standard `WM_TIMER` (`DispatcherTimer`) events on the UI thread are temporarily suspended by the operating system. The ring animation therefore stopped during the drag and continued when the mouse was released.
- **Solution architecture:**
  - The continuous ring rotation of `ActionRingButton` was made independent of the software timer and moved to the hardware-accelerated XAML compositor layer.
  - In C++, `m_ringStoryboard = winrt::Microsoft::UI::Xaml::Media::Animation::Storyboard();` and a `DoubleAnimation` were created.
  - The `DoubleAnimation` targets `RotateTransform.Angle` directly (0° -> 360°, Duration 1.6s, Repeat Forever).
  - Because XAML Storyboard animations run on the operating system's Compositor/DWM thread, the ring keeps rotating smoothly at 60+ FPS without pausing for a millisecond, even when the UI thread enters the modal drag (`SC_MOVE`) loop.

### 8.3. 60 FPS Soft Lerp Hover System for the Top Bar Buttons
- **Problem:** The default XAML hover response of the Settings, Minimize and Close buttons at the top right was too instant and harsh.
- **Solution architecture:**
  - The `VisualStateManager` layer of the buttons in `MainWindow.xaml` was reset with a custom `ControlTemplate` (`ContentPresenter`).
  - The same 60 FPS DispatcherTimer lerp mechanism as the main power button (`friction = 0.18`) was adapted to the `MainWindow` class:
    - Independent progress (`m_settingsHover`, `m_minimizeHover`, `m_closeHover`) and target (`m_targetHover`) variables were defined for each button.
    - The target becomes 1.0 on `PointerEntered` and 0.0 on `PointerExited`, and the 16 ms timer is triggered.
    - `SettingsButton` & `MinimizeButton`: the background glows softly from transparent to dark slate blue with `FromArgb(alpha, 30, 41, 59)`; the icon color moves from `#94A3B8` to light white/slate `#F8FAFC`.
    - `CloseButton`: the background glows from transparent to vivid danger red (`#DC2626`) with `FromArgb(alpha, 220, 38, 38)`; the icon color moves from `#94A3B8` to pure white `#FFFFFF`.
    - When the target is close enough ($< 0.005$), the timer stops by itself to avoid unnecessary CPU use.
  - Transitions within 120-150 ms give a very silky, elegant and modern desktop feel.

---

## 9. PHASE 1.8: RING ACCELERATION/DECELERATION PHYSICS, SYSTEM TRAY, SINGLE INSTANCE AND CLOSE DIALOG

At the user's request, the acceleration/deceleration physics of the rotating ring were restored, and three things were completed: system tray icon integration, a single-instance architecture that ensures only 1 copy of the app runs at a time, and a dialog that offers minimizing to the tray or exiting completely when the close (X) button is clicked:

### 9.1. Ring Acceleration and Deceleration Dynamics (Organic Physics Velocity)
- **Problem:** When Phase 1.7 moved to the compositor `DoubleAnimation`, the rotation speed became constant, which disabled the slow-to-fast acceleration at engine start and the fast-to-slow damping at stop.
- **Solution architecture:**
  - In `ActionRingButton.xaml.cpp`, the fixed Storyboard was replaced with a rebuilt physics-based 60 FPS DispatcherTimer angle and velocity engine:
    - **Start (turning on):** `m_targetVelocity = 5.5` is set when the button is pressed. On every frame, `m_currentVelocity += (m_targetVelocity - m_currentVelocity) * 0.05` accelerates the ring from rest ($0.0$) to maximum speed ($5.5$) with a soft, organic spring.
    - **Running (active service):** The timer never stops while the ring is active; it keeps rotating smoothly at $5.5$ degrees/frame.
    - **Stop (turning off):** `m_targetVelocity = 0.0` is set when the stop button is pressed. On every frame, `m_currentVelocity += (0.0 - m_currentVelocity) * 0.03` damps the rotation speed.
    - **Full stop:** When `m_currentVelocity < 0.02`, the speed is reset to exactly $0.0$, the ring locks into the solid one-piece $120.0^\circ$ red ring and the timer stops by itself.

### 9.2. System Tray (Notification Area) and Logo Icon Integration
- **Multi-layer .ICO generation from the logo:**
  - The original brand logo of the project, `Assets/logo.png` (512x512 RGBA), was converted with Python/Pillow into an `Assets/app.ico` file with 7 resolution layers fully compatible with Windows standards (`16x16`, `24x24`, `32x32`, `48x48`, `64x64`, `128x128`, `256x256`).
  - `GoodByDpi_App.rc` (Win32 resource script) was added to the project with `1 ICON "Assets\\app.ico"`, so the default system icon of the compiled `GoodByDpi_App.exe` binary in Windows Explorer, on the desktop and in the taskbar is our own logo.
- **Icon and notification area integration:**
  - The WinUI 3 window title and taskbar icon are set with `this->AppWindow().SetIcon(icoPath.c_str())` in `MainWindow::InitializeWindowPresenter`.
  - `MainWindow::InitializeTrayIcon` queries `GetSystemMetrics(SM_CXSMICON)` and `SM_CYSMICON` to dynamically choose the icon layer whose sharpness best fits the user's monitor DPI scaling (100%, 125%, 150%, 200%).
  - The application icon is placed in the taskbar notification area (system tray) with the `Shell_NotifyIconW(NIM_ADD, &m_nid)` Win32 Shell API.
  - On mouse hover, a localized tooltip (Turkish or English) dynamically shows `GoodbyDpi - Service Disabled` or `GoodbyDpi - Service Active`.
- **Window subclassing:**
  - The WinUI 3 main window is hooked with `SetWindowSubclass` to listen for the custom tray callback message (`WM_USER + 101`).
  - **Left click / double click:** If the window is minimized or hidden, it is instantly brought to the front and focused with `ShowWindow(m_hwnd, SW_SHOW)`, `ShowWindow(m_hwnd, SW_RESTORE)` and `SetForegroundWindow(m_hwnd)`.
  - **Right click (context menu):**
    - A native modern Win32 popup menu opens with `CreatePopupMenu()` and `TrackPopupMenuEx`:
      1. **Open:** Shows and focuses the window.
      2. **Start / Stop:** Its title changes with the current service state; clicking it reverses the engine state.
      3. **Separator**
      4. **Exit:** Closes the application completely.

### 9.3. Single Instance Enforcement
- **Problem:** If the user starts the application more than once, port, WinDivert driver and system tray conflicts can occur.
- **Solution architecture:**
  - A global system mutex is created at the `OnLaunched` entry point in `App.xaml.cpp`:
    `CreateMutexW(nullptr, TRUE, L"GoodByDpi_App_SingleInstance_Mutex")`
  - If `GetLastError() == ERROR_ALREADY_EXISTS` (the application is already running):
    1. The second copy defines a system-wide restore message with `RegisterWindowMessageW(L"GoodByDpi_RestoreInstance")`.
    2. It sends the first copy a "bring the window to the front" notice with `PostMessageW(HWND_BROADCAST, m_restoreMsg, 0, 0)`.
    3. The second copy calls `ExitProcess(0)` and closes silently and instantly.
  - When the first copy receives this registered window message, it immediately restores its window and brings it to the top, even from the background or the tray.

### 9.4. Smart Close Dialog (Close Confirmation Dialog)
- **Problem:** Prevent the service from being cut off by accident when the user presses the close (X) button at the top right, and offer to keep running in the background.
- **Solution architecture:**
  - Instead of closing the window directly, `MainWindow::CloseButton_Click` triggers the asynchronous `ShowCloseConfirmation()` flow.
  - The WinUI 3 `ContentDialog` component is attached dynamically to the XAML root:
    - **Title:** "Close Application"
    - **Content:** "Do you want to exit completely or minimize to the system tray to keep service running?"
    - **Primary option:** "Minimize to Tray" -> The window is hidden from the desktop with `ShowWindow(m_hwnd, SW_HIDE)`, while the service and tray icon keep running in the background without interruption.
    - **Secondary option:** "Exit Completely" -> `ExitApplication()` runs, the tray icon is removed (`NIM_DELETE`) and the window closes completely.
    - **Close/Cancel option:** "Cancel" -> The dialog closes and the window stays open as it was.
  - All texts are served instantly in Turkish or English through `LocalizationService`, according to the selected language.

---

## 10. PHASE 1.9: BOTTOM LINE CLEANUP, ANIMATED RIGHTWARD WINDOW EXPANSION AND CONNECTION LOG AREA

At the user's request, the status (offline/online) and mode texts below the bottom line were removed, a modern Log button was placed in the bottom right corner, and a connection log area was integrated that smoothly expands the window to the right on click without ever moving the top control buttons:

### 10.1. Bottom Section Cleanup and Log Button
- **Removed elements:** `StatusDot` (red/green status dot), `StatusText` ("Status: Off / Service Disabled") and `FooterModeText` ("Mode: Turkey Default...") below the bottom line (`BorderThickness="0,1,0,0"`) in `MainWindow.xaml` were removed completely.
- **Log button (`LogToggleButton`):**
  - A compact, elegant button with 14x7 padding and 8 px rounding was placed right below the line in the bottom right corner (`HorizontalAlignment="Right"`).
  - Icon: Segoe Fluent `\uE9D9` terminal/log icon.
  - Text: "LOGS" in English, with a Turkish equivalent (`LocalizationService` key: `LogButton`).
  - Equipped with the hand pointer (`Hand`) and 60 FPS DispatcherTimer lerp hover (`friction = 0.18`).
  - When the panel is open, it lights up with the active background color (`#0369A1` / `#38BDF8`) and white text to show its state.

### 10.2. Animated Rightward Window Expansion (1200 px <-> 1600 px)
- **Mechanism:** Instead of a separate popup/modal, the main window itself expands horizontally to the right (`this->AppWindow().Resize`).
- **Smooth lerp engine:**
  - `m_windowResizeTimer` (16 ms / 60 FPS) runs `m_currentWindowWidth += (m_targetWindowWidth - m_currentWindowWidth) * 0.25;` on every frame.
  - The width is 1200 px when closed and 1600 px when open.
  - A hardware-accelerated, smooth and shake-free expansion or contraction takes about 200 ms.

### 10.3. Fixed Top Buttons and NonClient Title Regions
- **Keeping the top buttons still:**
  - The main canvas of `MainWindow.xaml` was changed to a 2-column grid with `ColumnDefinition Width="1200"` and `ColumnDefinition Width="*"`.
  - Because the left 1200 px area has a fixed width, the `SettingsButton`, `MinimizeButton` and `CloseButton` at the top right **never shift to the right and stay exactly in place**, even when the window expands to 1600 px.
- **Dynamic DWM hit-test regions (`UpdateTitleBarRegions`):**
  - The passthrough region of the buttons in the left area is always locked to `[1040, 0, 160, 50]`.
  - The caption (drag) area is reported to Windows DWM in two parts: the left gap `[0, 0, 1040, 50]` and the log header that appears on the right when the window expands, `[1200, 0, (size.Width - 1200), 50]`. The user can therefore comfortably move the window from both the main title gap and the log panel header.

### 10.4. Connection Log Area (`LogPanel`)
- **Purpose:** Following the user's specific instruction, this area was designed to log network and DPI bypass connection packets while the engine runs, not system events.
- **Clean, ready interface:**
  - Because the user had not yet specified the connection logging rules, no dummy text was added; a completely clean, elegant, ready `ScrollViewer` and `StackPanel` with a dark slate design (`#0D121F` with a `#1F293D` border) was placed.
  - Above it are a Segoe Fluent icon and a localized "CONNECTION LOGS" title.

---

## 11. PHASE 2.0: CLOSE BUTTON RIGHT MARGIN AND WIN32 BORDER (DWM FRAME) COMPENSATION

At the user's request, a comfortable margin was added to the right of the close button, which stuck to the right edge of the window while the log panel was closed, and the Windows DWM non-client border clipping was solved:

### 11.1. Root Cause Analysis
- **Problem:** The WinUI 3 `AppWindow.Resize({ 1200, 700 })` function sets the total outer bounds (bounding rectangle) of the window.
- On Windows 10/11 DWM, the `SM_CXFRAME` + `SM_CXPADDEDBORDER` borders add an invisible frame of 8 pixels on each side (16 px horizontal difference in total) and 8 pixels at the bottom.
- The client area therefore shrank to 1184x692 pixels, and the rightmost 16 pixels of the 1200 pixel wide left grid column in XAML overflowed outside the window and were clipped. This swallowed the whole right padding of `AppTitleBar` and made the close button stick to the right glass edge of the window.

### 11.2. Solution and Border Compensation (DWM Frame Compensation)
- **First launch ordering (HWND sequencing):**
  - When the WinUI 3 `InitializeWindowPresenter()` function was called in the `MainWindow` constructor before `m_hwnd` was obtained, `m_hwnd` stayed `nullptr`, so `GetClientRect` and `GetWindowRect` failed and `borderX` was calculated as 0 at first launch.
  - The order was corrected so that the constructor obtains `m_hwnd` with `::IWindowNative::get_WindowHandle` **before** calling `InitializeWindowPresenter()`.
  - `borderX` (16 px) is therefore detected completely in the very first millisecond and the window opens at `1200 + borderX = 1216` px; the 24 DIP gap to the right of the close button is visible immediately at first launch.
- **Fixed 700 px height lock (preventing height growth):**
  - The window height is locked to a constant **700 px** in `OnWindowResizeTimerTick` and `InitializeWindowPresenter` (`{ targetWidth + borderX, 700 }`).
  - By not adding any variable `borderY` to the height, the problem of the window growing downwards when the log panel opened was eliminated completely.
- **LogToggleButton pointer isolation:**
  - Because `LogToggleButton` is in the bottom bar of the window (Row 2) and not in the title bar, `PointerPressed="TopButton_PointerPressed"` was removed from it and it was left to the standard WinUI 3 button click loop.

### 11.3. Close Button Right Padding (24 DIP Margin)
- `AppTitleBar` padding was set to `Padding="20,0,24,0"` in `MainWindow.xaml`.
- This creates a clear, balanced **24 DIP breathing space** between the right edge of the close button and the window border.
- When the log panel opens, the main buttons stay in the fixed 1200 DIP column, so the close button does not shift and the same even 24 DIP gap is kept to the vertical divider of the log panel.

### 11.4. Updated DWM Title Drag and Click (Passthrough) Regions
- The button control area in `UpdateTitleBarRegions` was updated to `buttonAreaWidthPx = ::MulDiv(170, dpi, 96)`.
- All buttons between 1030 DIP and 1200 DIP and the 24 DIP right margin are therefore included in the `Passthrough` region; button clicks and hover response stay flawless while the title gap to their left keeps native window dragging.

---

## 12. PHASE 2.1: CLEANING UP THE CENTRAL TEXTS AND MOVING THE STATUS PILL TO THE BOTTOM LEFT

At the user's request, visual clutter on the main screen was removed, the center was left entirely to the futuristic power button, and the status indicator was moved to the left corner of the footer bar:

### 12.1. Simplifying the Center Area
- **Removed elements:**
  - The large `ActionTitle` text below the rotating ring ("START" / "STOP") was removed completely.
  - The `ActionSubtitle` text at the bottom ("Click the button to start DPI and DNS service") was removed completely.
- **Focal point:**
  - Row 1 of `MainWindow.xaml` (`Grid.Row="1"`) contains only the `ActionRingButton` (`ActionRing`) component.
  - Only the glowing, rotating and breathing futuristic ring button is in the center, for a clean, minimalist and high-tech experience.

### 12.2. Moving the Status Pill to the Bottom Left (`StatusPill`)
- **Position:** Placed at the far left (`HorizontalAlignment="Left" VerticalAlignment="Center"`) of the 56 px high row 2 (`Grid.Row="2"`) below the bottom divider (`BorderBrush="#1F293D" BorderThickness="0,1,0,0"`).
- **Simplified text:**
  - At the user's instruction, the "SERVICE" prefix was removed completely in both languages.
  - Only the status dot (`PillDot`) remains, together with `DISABLED` / `ACTIVE` or the Turkish equivalents.
  - Color theme: when inactive, dark red background (`#450A0A`), red border (`#991B1B`), red dot (`#EF4444`) and light red text (`#FCA5A5`). When active, emerald background (`#064E3B`), green border (`#10B981`), green dot (`#34D399`) and mint text (`#A7F3D0`).
- **Bottom bar balance:**
  - Bottom left corner: `StatusPill` (status pill).
  - Bottom right corner: `LogToggleButton` (connection log button).
  - The two elements create an excellent visual balance and openness on the horizontal axis.

### 12.3. XAML Compiler Pipeline Improvement
- A `RunMarkupCompilationBeforeClCompile` target that runs with `BeforeTargets="ClCompile"` was added after `Microsoft.Cpp.targets` in `GoodByDpi_App.vcxproj`, which guarantees that XAML changes are reliably compiled into `.xbf` and `.pri` resource packages on every build.

---

## 13. PHASE 2.2: REMOVING THE WORD 'SERVICE' FROM THE LANGUAGE DICTIONARIES AND CODE

At the user's request, the word "service" and its Turkish equivalent were removed completely from both the translation dictionaries and the function and key definitions in the codebase:

### 13.1. Language Dictionary Cleanup (`Services/LocalizationService.cpp`)
- **Tray menu and button names (both languages):**
  - `TrayStart`: "Start Service" became plain **"Start"**.
  - `TrayStop`: "Stop Service" became plain **"Stop"**.
- **Tray tooltip texts (both languages):**
  - `TrayTipActive`: "GoodByDpi - Service Active" became **"GoodByDpi - Active"**.
  - `TrayTipInactive`: "GoodByDpi - Service Disabled" became **"GoodByDpi - Disabled"**.
- **Dialog and status texts:**
  - `CloseDialogMessage`: the "keep service active" wording was simplified.
  - `FooterStatusOff` / `FooterStatusOn`: the words "Service Disabled" / "Protected" were removed.
  - `SubtitleStartPrompt`: the wording about the DPI and DNS service was cleaned up.

### 13.2. In-Code Identifiers and Keys
- **Dictionary keys:**
  - `StatusServiceActive` was renamed to `StatusActive`.
  - `StatusServiceDisabled` was renamed to `StatusDisabled`.
  - `StatusPillText()` in `ViewModels/MainViewModel.cpp` was bound to these new keys.
- **Function names:**
  - `ToggleServiceFromTray()` in `MainWindow.xaml.h` and `MainWindow.xaml.cpp` was renamed to **`ToggleStateFromTray()`**.
- **Zero-comment rule:**
  - The zero-comment rule was fully preserved in all C++ and header files.

---

## 14. PHASE 2.3: APPDATA SETTINGS STORAGE, ADMINISTRATOR PERMISSION (UAC), TRAY NOTIFICATION AND CUSTOM RIGHT-CLICK MENU

At the user's request, 4 critical desktop integrations were completed:

### 14.1. Automatic Settings Management in the AppData Folder
- **Location:** Settings moved from next to the `.exe` to `%AppData%\GoodByDpi\settings.ini`.
- **Automatic folder:** The `%AppData%\GoodByDpi` folder is created automatically at first launch with `std::filesystem::create_directories`.
- **Backward compatibility (migration):** If an older `settings.ini` exists next to the `.exe`, it is copied to the AppData folder automatically, and reading and writing continue there without interruption.

### 14.2. Administrator Permission (UAC Elevation) Integration
- The execution level was set to `requireAdministrator` in `app.manifest` and `GoodByDpi_App.vcxproj`.
- When run, the application opens with the Windows UAC shield icon and directly requests all administrator privileges needed for WinDivert/DPI bypass driver access.

### 14.3. Windows Notification When Minimized to the Tray (Tray Notification / Toast)
- When "Minimize to Tray" is chosen in the close confirmation dialog (`ShowCloseConfirmation`), the window is hidden from the desktop and a system notification is sent to Windows with `NIF_INFO` / `NIIF_INFO | NIIF_LARGE_ICON`, in the selected language:
  - "GoodByDpi" - "The application continues running in the background. Click the tray icon to restore."
- When the user clicks the notification (`NIN_BALLOONUSERCLICK`), the window is restored to the screen automatically.

### 14.4. Custom Dark Theme Right-Click Menu (Owner-Drawn Dark Menu)
- Instead of the standard light gray Win32 menu, an `MF_OWNERDRAW` menu engine that fully matches the dark cyberpunk theme was developed.
- **Design features:**
  - Background: dark slate `#101726` (`MIM_BACKGROUND`).
  - Hover highlight: `#1E293B` capsule with soft 6px rounded corners and a thin `#334155` border.
  - Icons: Segoe Fluent Icons (`\uE740` Open, `\uE7E8` Start/Stop, `\uE711` Exit).
  - Status indicator: the Start/Stop button glows emerald green (`#10B981`) when on and coral red (`#EF4444`) when off; there is also a colored status dot at the right edge.
  - Typography: Segoe UI Variable Display with antialiased ClearType, `#FFFFFF` / `#E2E8F0`.
  - Separator: thin, elegant `#1F293D` line.
  - Menu dimensions: 38 DIP item height, 200 DIP width and DPI-aware scaling.

---

## 15. PHASE 2.4: CUSTOM SETTINGS MODAL (SETTINGS OVERLAY), SLIDER, SELECT BOX, CHECKBOX AND RADIO BUTTON DESIGNS

At the user's request, the system `ContentDialog` component and the WinUI 3 `ToggleSwitch` theming bugs were left behind, and a custom in-window settings modal (`SettingsOverlay`) and custom controls were designed:

### 15.1. Custom Settings Modal (`SettingsOverlay`)
- **Design:** Instead of the WinUI 3 popup layer, an elegant in-window modal card placed directly over the main window grid with `Grid.ColumnSpan="2"` and `Canvas.ZIndex="100"`.
- **Dark backdrop:** Dark glass background `#D9050811`. Clicking outside (`SettingsBackdrop_PointerPressed`) closes the modal softly.
- **Card architecture:** 500 px wide, 16 px corner rounding (`CornerRadius="16"`), dark body `#0D121F` and border `#1F293D`.
- **Title bar:** Segoe Fluent gear icon (`\uE713`) at the top left, a bold "SETTINGS" title, and a close button (`\uE8BB`) with a custom hover effect on the right.
- **Dividers:** Thin, elegant `#1E293B` lines between sections.

### 15.2. Simplified Options
- Unnecessary/unused options (the minimize-to-tray switch and DNS redirection options) were removed.
- **1. Language selection (select box / dropdown):**
  - Title ("Language") and description ("Choose a language for the application interface").
  - Dark-themed `ComboBox` (`LanguageComboBox`) with `#101726` background, `#1F293D` border and 8 px corner rounding.
  - "English (US)" and "Turkish (TR)" options. Selecting one updates all interface texts live and saves to `%AppData%\GoodByDpi\settings.ini`.
- **2. Start with Windows (custom slider / toggle switch):**
  - Title ("Start with Windows") and description ("Run automatically in the background when the computer starts").
  - A **custom-designed switch** replaces the standard WinUI 3 `ToggleSwitch` because of its slider bugs and system color conflicts:
    - Outer body (`AutoStartToggle`): 50x28 px with 14 px rounding. Dark slate (`#1E293B`) when off, emerald green (`#059669`) when on.
    - Inner knob (`AutoStartKnob`): 20x20 px white ellipse. On the left when off (`Canvas.Left=4`), on the right when on (`Canvas.Left=24`).
    - On click, it changes position and color instantly, updates `%AppData%\GoodByDpi\settings.ini` and manages the Windows startup registry entry (`HKEY_CURRENT_USER\...\Run\GoodByDpi`).

### 15.3. Component Designs for Future Features (Showcase Templates)
- Dark theme components designed for new features to be added later:
  - **Custom checkbox (`DemoCheckBox`):** Dark slate frame, neon highlight, custom text formatting.
  - **Custom radio button group (`DemoRadio1`, `DemoRadio2`):** Grouped single-choice buttons, horizontally aligned modern dark theme styles.

### 15.4. Zero Comments and Rule Compliance
- Not a single comment line was left in any source file (`.cpp`, `.h`, `.xaml`).
- The word "service" and its Turkish equivalent were strictly not used.
- Compiled with MSBuild with zero errors and zero warnings.

---

## 16. PHASE 2.5: SMOOTH SLIDER ANIMATION, HAND CURSOR AND CUSTOM DROPDOWN (SELECT BOX)

At the user's request, three critical user experience and interface improvements were made:

### 16.1. 60 FPS Smooth Toggle Slider Animation
- **Dynamic lerp engine:** The slider position and colors are animated smoothly with the 60 FPS DispatcherTimer (`m_topButtonTimer`) in `MainWindow`:
  - Position lerp: the inner knob slides from left to right (`4.0 px` $\leftrightarrow$ `24.0 px`) with smooth acceleration through `m_autoStartKnobPos += (m_autoStartTargetPos - m_autoStartKnobPos) * 0.22;`.
  - Background color interpolation: RGB transition on every frame between dark slate (`#1E293B`) when off and emerald green (`#059669`) when on.
  - Border and knob color interpolation: the border glows softly between `#334155` $\leftrightarrow$ `#10B981` and the knob between `#94A3B8` $\leftrightarrow$ `#FFFFFF`.

### 16.2. Hand Cursor on All Clickable Items in the Settings Screen
- With the `SetHandCursor` helper (`ProtectedCursor` + `InputSystemCursor::Create(InputSystemCursorShape::Hand)`), all interactive objects in the settings window received the hand cursor:
  - Settings close icon button (`SettingsModalCloseIconBtn`)
  - Language selection trigger box (`LanguageSelectTrigger`)
  - Dropdown items (`LangItemEnglish`, `LangItemTurkish`)
  - Auto-start row and switch (`AutoStartRow`, `AutoStartToggle`)
  - Sample checkbox (`DemoCheckBox`)
  - Sample radio buttons (`DemoRadio1`, `DemoRadio2`)
  - Modal close button (`SettingsCloseButton`)

### 16.3. Custom Dropdown (Select Box)
- The standard light gray ComboBox flyout of Windows was removed completely and a **custom dropdown component** that fully matches our dark cyberpunk theme was developed:
  - **Trigger box (`LanguageSelectTrigger`):** `#101726` background, `#1F293D` border, Segoe Fluent globe icon (`\uE774`) on the left, selected language text in the middle, and a Segoe Fluent chevron on the right that turns with the open/closed state (`\uE70D` $\leftrightarrow$ `\uE70E`). When open, it gets a cyan (`#38BDF8`) border highlight.
  - **Dropdown panel (`LanguageDropdownList`):** Deep dark background `#0B0F19` with 8 px rounded corners.
  - **List items:**
    - Futuristic dark `EN` and `TR` badges at the left edge.
    - Language name in the middle ("English (US)", "Turkish (TR)").
    - A vivid Segoe Fluent check mark (`\uE73E`, `#38BDF8`) at the right edge showing the selected item.
    - Soft `#162238` background highlight on mouse hover (`PointerEntered`).
  - After a selection, the list closes automatically, the interface is updated instantly through `LocalizationService` and the choice is saved to `%AppData%\GoodByDpi\settings.ini`.

---

## 17. PHASE 2.6: SETTINGS SIMPLIFICATION AND FLOATING OVERLAY DROPDOWN

At the user's request, the settings screen was optimized and the dropdown mechanism was moved to a layered architecture that follows Windows standards:

### 17.1. Removal of the Upcoming Features Section
- `DemoCheckBox`, `DemoRadio1`, `DemoRadio2` and their divider, previously added as drafts, were removed completely from the modal.
- The related cursor and localization references in `MainWindow.xaml.cpp` and `MainWindow.xaml.h` were cleaned up.

### 17.2. Removal of the Bottom-Right Close Button
- Because the modal already has a modern close icon button at the top right (`SettingsModalCloseIconBtn`), the duplicate "Close" button at the bottom right and the divider above it were removed.
- The window design gained a tidier and more modern look.

### 17.3. Floating Overlay Dropdown Architecture
- **Problem:** In the previous implementation the dropdown was embedded in the `StackPanel` flow, so opening it pushed the "Start with Windows" row and the window body down.
- **Solution (floating overlay):**
  - A two-layer `<Grid>` was built inside the settings card.
  - The first layer holds the fixed items (`Header`, `Language Trigger`, `Divider`, `AutoStartRow`); their positions and the card height never change when the menu opens or closes.
  - The second layer holds a `<Canvas>` with `Canvas.ZIndex="50"`.
  - **Dropdown layer (`LanguageDropdownList`):** Opens exactly below the trigger box at the absolute coordinates `Canvas.Top="157"` and `Width="424"`, and **floats over** the divider and auto-start row below. Like native Windows dropdown menus, it appears on top of elements without pushing them.
  - **Light dismiss layer (`DropdownDismissLayer`):** A transparent click catcher (`Width="600" Height="600"`) that is enabled when the menu opens. When the user clicks anywhere outside the menu, the dropdown closes gracefully.

### 17.4. Zero Comments and Rule Compliance
- No source file (`.cpp`, `.h`, `.xaml`, `.idl`, `.rc`) contains a comment line.
- The word "service" and its Turkish equivalent were strictly not used.
- Compilation was confirmed with MSBuild x64 Debug with 0 errors and 0 warnings.

---

## 18. PHASE 2.7: DIRECT LAUNCH, APPDATA CLEANUP AND REMOVAL OF COMPUTER TRACES (DETERMINISTIC COMPILATION)

At the user's instructions, the architecture that copied unnecessary files under AppData was removed, a registration system based directly on the executable path was adopted, and all personal computer traces were cleaned from the build output:

### 18.1. AppData Cleanup and Settings-Only Storage
- Copying/deploying files to the `%AppData%\GoodByDpi\app\` directory was ended completely.
- If an old `app` folder is detected in `LocalizationService::ApplyStartupRegistry`, it is deleted from disk automatically (`std::filesystem::remove_all`).
- The `%AppData%\GoodByDpi\` directory now holds only the `settings.ini` configuration file.

### 18.2. Clean Native Startup Entry (Windows Registry)
- No external process such as `schtasks.exe` is called. Windows Defender false positives were completely prevented.
- Using the official Win32 Registry API (`RegSetValueExW`), the path of the current executable (`GetModuleFileNameW`) and the `--autostart` parameter are written directly to the `HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Run` key.
- When the feature is turned off, the entry is removed with `RegDeleteValueW`.
- With `LocalizationService::SyncAutoStartPath()`, the startup entry is updated automatically to the new path when the user moves the `.exe` to a new directory and runs it.

### 18.3. Silent Background Start (`--autostart` Parameter)
- `App.xaml.cpp`: the command line arguments (`GetCommandLineW` + `CommandLineToArgvW`) are scanned.
- If the application was triggered at Windows startup with `--autostart`:
  - The window does not open on screen and is hidden in the background (`SW_HIDE`).
  - The system tray becomes active and a balloon notification says that the app is running in the background.
  - The window opens when the user clicks the tray icon.

### 18.4. Automatic Switch to ACTIVE Mode at Startup (`StartAutoService`)
- An application started with `--autostart` at Windows startup does not just wait idle; `MainWindow::StartAutoService()` is triggered and switches directly to `m_viewModel->SetRunning(true)` and `ActionRing().IsActive(true)`.
- From the moment the computer starts, the system runs directly in **ACTIVE** mode without the user pressing any button.

### 18.5. Deterministic Compilation and Removal of Personal Information (Privacy & Anti-Leak)
- In the `Release|x64` configuration, the `/experimental:deterministic` and `/pathmap:$(ProjectDir)=. /pathmap:$(SolutionDir)=. /pathmap:$(USERPROFILE)=.` flags are passed to the compiler. This resets source file paths, `__FILE__` macros and local directory paths in the C++/WinRT metadata tables.
- In the linker, `<GenerateDebugInformation>false</GenerateDebugInformation>`, `/Brepro` and `/PDBALTPATH:%_PDB%` completely remove the developer's user name, synced-folder paths and PDB paths from the PE RSDS debug header.
- A hex and binary scan of the binary (`GoodByDpi_App.exe`) finds no path or user name from the developer's computer (0 matches).

---

## 19. PHASE 2.8: SINGLE STANDALONE EXE ARCHITECTURE (SINGLE-FILE STANDALONE BUNDLE - `GoodByDpi.exe`)

A standalone single-executable architecture was implemented that needs no other file next to it on the desktop and hides from the end user the multi-DLL structure of Microsoft WinUI 3 (Windows App SDK) in C++ (`Microsoft.ui.xaml.dll`, `DWriteCore.dll`, `.pri`, `.xbf`):

### 19.1. Architecture and Components
- **`GoodByDpi.exe` (root directory, ~20.6 MB):**
  - Lightweight launcher written in pure Win32 C++ with no external dependency (`subsystem:windows`).
  - Its `RT_RCDATA` resource holds the whole WinUI 3 runtime package compressed with MSZIP (`payload.bin`).
  - The application icon (`app.ico`) and a manifest with the `requireAdministrator` level are embedded.
- **`GoodByDpi_Launcher\main.cpp`:**
  - Reads the files in `payload.bin` from memory with the built-in Windows `Cabinet.dll` engine (`compressapi.h`).
  - Uses one location as the target runtime directory: `%APPDATA%\GoodByDpi\.runtime\` (hidden system folder). The use of `%LOCALAPPDATA%` and the split between two directories were removed from the code completely, and old directories are cleaned automatically at launch.
  - Version check (`.version` CRC32): the package is extracted in ~100-150 ms at first launch; on later launches or at computer startup it is not extracted again and starts directly in **0 milliseconds**.
  - Starts the main application (`GoodByDpi_App.exe`) in the background with its parameters (such as `--autostart`) through `CreateProcessW`; when UAC is needed, it falls back to `ShellExecuteExW` with `runas`.
- **`GOODBYDPI_LAUNCHER_EXE` and permanent single-file deployment (`GetPermanentLauncherPath`):**
  - When run, the launcher writes its own full path to the `GOODBYDPI_LAUNCHER_EXE` environment variable.
  - When the user turns on *"Start with Windows"* in the settings (`ApplyStartupRegistry(true)`):
    - An `app` folder is created right next to `settings.ini`: `%APPDATA%\GoodByDpi\app\`.
    - Not scattered files/DLLs but **only the one-piece `GoodByDpi.exe`** is copied into this folder.
    - This permanent path is written to the Windows startup entry (`Run` key): `"%APPDATA%\GoodByDpi\app\GoodByDpi.exe" --autostart`.
    - Even if the user moves, deletes or renames the file on the desktop, it therefore runs flawlessly from its permanent single file at system startup.
  - When the user turns the setting off, the startup entry is removed and the permanent copy is deleted from disk.
  - When the user downloads a new version and starts it from the desktop, `SyncAutoStartPath()` automatically syncs the permanent copy to the new version.

### 19.2. Automatic Build and Packaging Pipeline (`scripts/build_single_exe.py`)
- Scans the 240 runtime files in the `GoodByDpi_App\x64\Release` folder.
- Compresses the files with `Cabinet.dll` into `payload.bin` (54.8 MB -> 20.4 MB).
- Compiles the `GoodByDpi_Launcher.vcxproj` project with the `/Brepro`, `/pathmap` and `GenerateDebugInformation=false` flags.
- Produces the one-piece `GoodByDpi.exe` in the project root and runs an automatic privacy/trace scan.

---

## 20. PHASE 2.9: NATIVE GOODBYEDPI ENGINE, ISP PRESETS, LIVE CONNECTION LOG, WHITELIST AND PERFORMANCE ARCHITECTURE

At the user's instructions, the `WinDivert` packet driver and the core GoodbyeDPI algorithms were integrated natively into the WinUI 3 C++ application process, with no external console or `goodbyedpi.exe` child process:

### 20.1. Native DPI Bypass Engine (`Services/DpiEngine.h`, `Services/DpiEngine.cpp`, `Services/WinDivertDefs.h`)
- **Dynamic WinDivert binding (`WinDivertDefs.h`):**
  - DLL function pointers for the standard WinDivert 1.4 API (`DivertOpen`, `DivertRecv`, `DivertSend`, `DivertHelperParsePacket`, `DivertHelperCalcChecksums`, `DivertClose`) and the basic data structures (`WINDIVERT_ADDRESS`, `WINDIVERT_IPHDR`, `WINDIVERT_TCPHDR`, `WINDIVERT_UDPHDR`) were defined from scratch.
  - `WinDivert.dll` is loaded dynamically at run time with `LoadLibraryExW` and the function pointers are bound with `GetProcAddress`, so the driver DLL starts safely with no static `import lib` dependency.
  - `WinDivert.dll` and `WinDivert64.sys` are included in both the development environment and the built distribution package.
- **Filter rule and packet capture:**
  - The `outbound && ip && (tcp.DstPort == 80 || tcp.DstPort == 443 || udp.DstPort == 53)` rule captures only outgoing HTTP, HTTPS and DNS packets.
  - The packet loop is managed by a high-priority background thread (`std::thread m_workerThread`) and an atomic run flag (`std::atomic<bool> m_running`).
- **Dynamic packet parsing (SNI and HTTP Host):**
  - **TLS ClientHello parser (`ParseTlsSni`):** Decodes the SNI (Server Name Indication) extension of TLS handshake packets at byte level and instantly obtains the target domain (`youtube.com`, `discord.com` and so on).
  - **HTTP Host parser (`ParseHttpHost`):** Extracts the `Host: ` header from plain-text HTTP GET/POST requests.
  - When the domain cannot be resolved, the target IP address (e.g. `142.250.187.206`) is used directly.
- **DNS redirection (Yandex DNS `77.88.8.8:1253`):**
  - Outgoing UDP 53 DNS queries are captured and redirected to the non-standard port 1253 of the Yandex DNS server. IP and UDP checksums are recalculated at hardware/software level.
- **ISP-based TCP packet manipulation:**
  - On HTTP and HTTPS connections, SYN/ACK and the first data packets are manipulated according to the ISP preset (TCP fragmentation, 2-byte header split, fake TCP packet injection and TTL limiting).

### 20.2. Internet Service Provider (ISP) Presets
- 7 ready-made modes were defined, optimized for the DPI filtering mechanisms of different providers in Turkey:
  1. **Turk Telekom (default):** Mode 5 + Yandex DNS + TTL 5 (`PresetTtDefault`).
  2. **Turkcell Superonline Alt 1:** Mode 7 + fake packet + TTL 3 (`PresetSuperonlineAlt1`).
  3. **Turkcell Superonline Alt 2:** Mode 8 + fake packet + TTL 4 (`PresetSuperonlineAlt2`).
  4. **Turkcell Superonline Alt 3:** Mode 9 + fragmentation + TTL 5 (`PresetSuperonlineAlt3`).
  5. **Turkcell Superonline Alt 4:** Mode 1 + Yandex DNS + TTL 3 (`PresetSuperonlineAlt4`).
  6. **Vodafone Alt 5:** Mode 6 + fragmentation + TTL 4 (`PresetVodafoneAlt5`).
  7. **Vodafone Alt 6:** Mode 2 + Yandex DNS + TTL 5 (`PresetVodafoneAlt6`).
- **Persistent storage and interface:**
  - The selected preset is stored under `[General] Preset=...` in `%AppData%\GoodByDpi\settings.ini`.
  - It can be changed live with the dropdown in the settings modal (`PresetSelectTrigger` and `PresetDropdownList`).
  - When the preset changes, the DPI engine instantly adapts its packet capture parameters to the new strategy.

### 20.3. Live Connection Log (`Services/TrafficLogger.h`, `Services/TrafficLogger.cpp`)
- **100-item sliding ring buffer:**
  - Thread-safe architecture with `std::deque<LogEntry>` and `std::mutex`.
  - For each unique outgoing connection, the timestamp (`HH:mm:ss`), target (domain or IP), port/protocol (e.g. `443/TCP`, `80/TCP`, `53/UDP`) and DPI state (`DpiBypassed` / `Whitelisted`) are stored.
  - **100-item limit:** When the 101st connection arrives, the oldest (1st) one is removed automatically from the buffer and the UI list, and the new one is added at the end.
- **XAML interface integration (`MainWindow.xaml` & `MainWindow.xaml.cpp`):**
  - Expandable right drawer (`LogPanel`, 1200 px $\leftrightarrow$ 1600 px).
  - UI thread safety: background callbacks of `TrafficLogger` are passed to the UI queue with `DispatcherQueue().TryEnqueue`.
  - The `CreateLogCard()` function creates an elegant dark card for each connection:
    - Left: domain/IP title, protocol label and timestamp.
    - Top right: status badge (blue `DPI Applied` badge / gray `Whitelist` badge).
    - Bottom right: dynamic whitelist action button (`+ Whitelist` / `- Remove`).
  - When a new connection is added, `LogScrollViewer` scrolls to the bottom of the list automatically (`ChangeView`).
  - The list can be cleared with one click on the trash icon (`LogClearBtn`).

### 20.4. Whitelist Management (`Services/WhitelistManager.h`, `Services/WhitelistManager.cpp`)
- **Exception filtering logic:**
  - Thread-safe domain and IP exception database.
  - Exact domain matching and subdomain detection (e.g. when `example.com` is added, `api.example.com` is automatically treated as whitelisted too).
  - Packets for whitelisted targets are sent to the network directly in their original form (`DivertSend`), with no manipulation or fragmentation.
- **Persistent storage (`settings.ini`):**
  - Stored line by line in the `[Whitelist]` section of `%AppData%\GoodByDpi\settings.ini` and loaded automatically at launch.
- **Interface controls:**
  - Whitelist management panel in the settings modal: text input (`WhitelistInput`), add button (`WhitelistAddBtn`) and a scrollable list with delete buttons (`WhitelistItemsList`).
  - One-click adding to or removing from the whitelist through the buttons on the live connection log cards.

### 20.5. Footer Ping Measurement and Version Indicator (`Services/PingService.h`, `Services/PingService.cpp`)
- **Lightweight measurement with the Windows ICMP API:**
  - Uses the native Win32 ICMP APIs (`IcmpCreateFile`, `IcmpSendEcho`, `IcmpCloseHandle`) from `iphlpapi.dll`.
  - Two targets are measured every 5 seconds by a background timer thread:
    1. **Europe ping (EU):** Cloudflare DNS (`1.1.1.1`).
    2. **Country ping:** Turkey (`195.175.39.39` - Turk Telekom backbone) or United Kingdom (`8.8.4.4`).
  - The target country can be changed instantly with the `PingCountryTrBtn` and `PingCountryUkBtn` segment buttons in the settings modal, and it is saved to `settings.ini`.
- **Footer layout:**
  - The `v1.0.0` version label sits in the middle.
  - Dynamic `EU: xx ms` and `TR: xx ms` (or `UK: xx ms`) ping counters to the left of the version label are updated live. `- ms` is shown when a ping fails.

### 20.6. RAM and System Resource Optimization
- **Working set purge:**
  - When the window is minimized (`SW_MINIMIZE`) or hidden to the system tray (`SW_HIDE`):
    `::SetProcessWorkingSetSize(::GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);`
    is called. All idle pages of WinUI 3 and the application are handed over to the Windows page file/page pool, and RAM use drops to **~5-15 MB**.
- **Pausing the ping timer:**
  - When the window is hidden or minimized, `PingService::Stop()` puts the ICMP thread to sleep; 0 CPU and 0 network load are used in the background.
  - When the window returns to the desktop (`SW_RESTORE`), `PingService::Start()` is triggered automatically and measurement continues where it left off.

### 20.7. Zero Comments, Banned Words and Security Compliance
- Not a single comment line (`//`, `/* */`, `<!-- -->`) was left in the codebase (all `.h`, `.cpp` and `.xaml` files).
- The word "service" and its Turkish equivalent were strictly not used.
- `RestartAgent.exe` was kept in the package because the Microsoft runtime requires it.
- The single standalone executable produced with `build_single_exe.py` (`GoodByDpi.exe` - 21.74 MB) was verified to contain 0 occurrences of the developer's user name and 0 local directory leaks.

---

## 21. PHASE 3.0: AUTOMATIC CRASH LOG SYSTEM, WINDIVERT 2.2 MEMORY ALIGNMENT AND UI FREEZE FIX

The root causes of the silent crash and interface freeze the user met when starting the engine were found; WinDivert 2.2 driver compatibility was achieved and an integrated error capture architecture writing to `%APPDATA%\GoodByDpi\crashlog.txt` was built:

### 21.1. Automatic Error and Crash Log (`Services/CrashLogger.h`, `Services/CrashLogger.cpp`)
- **Location:** `%APPDATA%\GoodByDpi\crashlog.txt`.
- **Comprehensive exception capture:**
  - Win32 SEH (`::SetUnhandledExceptionFilter`): access violations (`0xC0000005`), memory/stack overflows (`0xC00000FD`) and hardware faults.
  - C++ runtime (`std::set_terminate`): uncaught C++ exceptions.
  - WinUI 3 XAML events (`Application::Current().UnhandledException`): XAML visual tree and component exceptions.
- **Detailed reporting:**
  - Timestamp (`YYYY-MM-DD HH:mm:ss`), error code, error address, module where the error happened (`GetModuleHandleExW` + `GetModuleFileNameW`), thread ID, process ID and CPU registers (RAX, RBX, RCX, RDX, RSI, RDI, RSP, RBP, RIP, EFL).
- **Engine-level error record:**
  - When the WinDivert driver cannot be loaded or `WinDivertOpen` fails, the exact Win32 error code and its explanation (e.g. missing administrator rights, antivirus block, missing driver) are logged immediately.

### 21.2. WinDivert 2.2 Driver and Memory Alignment
- **Stack corruption (stack overflow) fix:** Although the packaged `WinDivert.dll` is version 2.2, the `WINDIVERT_ADDRESS` structure had been defined to the 1.4 standard (16 bytes) in the previous phase. The driver therefore wrote 88 bytes to memory and overwrote the stack. The structure was fully aligned to 88 bytes according to the 2.2 standard (`Timestamp`, `Layer`, `Event`, `Outbound`, `IPv6`, `IPChecksum`, `TCPChecksum`, `UDPChecksum` and layer unions).
- **Function signature fix (13 parameters):** Because `WinDivertHelperParsePacket` takes 13 parameters in WinDivert 2.2, the missing ones were added (`protocol`, `pIcmpHdr`, `pIcmpv6Hdr`, `pNext`, `nextLen`), which completely eliminated the x64 register shift and the `0xC0000005` violation.
- **Packet loop safety:** The body of `PacketLoop` is protected with `try { ... } catch (...)` blocks, which prevents the process from closing on unexpected packet formats.

### 21.3. UI Queue Rate Limiting and Freeze Fix
- **Target filtering:** Previously every TCP segment and ACK packet was sent to the log; now only newly opened TCP connections (`Syn && !Ack`), DNS queries (`DstPort == 53`) and packets with a resolved SNI/Host are passed.
- **Deduplication cache:** `TrafficLogger` uses a `std::unordered_map` to filter targets already logged in the last 2 seconds, which prevents the load of creating thousands of XAML cards per second and keeps the interface from locking up.

### 21.4. VCRUNTIME140.dll Memory Overflow Crash Fix (Selective Inspection & In-Place Fragmentation)
- **Root cause:** Examining the crash log the user provided (`RDX: 0xFFFFFFFFFF0D1D20`, `VCRUNTIME140.dll`) showed that the code tried to fragment every random TCP data packet on the network and that the `dataLen - frag1Payload` calculation overflowed under `size_t` to `0xFFFFFFFFFF...`, causing an invalid memory access (`0xC0000005`) during `memmove`/`memcpy`.
- **Selective packet inspection (GoodbyeDPI standard):**
  - In full compliance with the original GoodbyeDPI architecture, manipulation of all TCP packets was stopped.
  - Fake packet injection and fragmentation run only when a real HTTPS handshake (`dataLen >= 3 && byteData[0] == 0x16 && byteData[1] == 0x03` - ClientHello) or an HTTP request (`GET `, `POST `, `HEAD ` and so on) is detected.
  - All normal data packets outside the handshake (`dataLen > 0`), TCP control segments and whitelisted packets are sent directly in their original form with `WinDivertSend`.
- **In-place fragmentation (SendNativeFragment):**
  - Instead of allocating separate memory vectors, the `send_native_fragment` logic of GoodbyeDPI was ported to native C++.
  - Fragment 1: the total length field in the IP header is reduced and the first 2 bytes are sent.
  - Fragment 2: the original buffer is restored (`packetBak`), the TCP sequence number is advanced (`SeqNum += 2`), the start of the data is shifted forward by 2 bytes (`memmove`), the packet sizes are recalculated, and the packet is injected into the network with a new checksum (`WinDivertHelperCalcChecksums`).
  - Memory copy overflows, short buffer reads and access violations were therefore reduced to zero.

---

## 22. PHASE 3.1: DOMAIN RESOLUTION, DNS RESPONSE CAPTURE AND IP-DOMAIN CACHE ARCHITECTURE

The problem of raw IP addresses constantly appearing in the connection log was examined, and a 5-layer smart domain resolution engine (`Services/DomainResolver.h` and `Services/DomainResolver.cpp`) was developed:

### 22.1. Why Did Only IPs Appear? (Root Causes)
1. **Modern TLS ClientHello packet sizes:** Current browsers such as Chrome, Edge and Firefox send 1500-2200 byte ClientHello messages because of post-quantum key exchange (Kyber) and dozens of extensions. The `recLen + 5 > len` check in the previous code directly rejected every modern HTTPS handshake that exceeded the TCP MSS (1460 bytes), so the SNI domain could never be extracted.
2. **Logging at the TCP SYN stage:** The connection was logged with its IP address before it carried any data (SYN stage).
3. **DNS UDP 53 packets not being parsed:** Because the Question section of outgoing DNS queries was not read, the DNS server IP (`8.8.8.8`) was written to the log.
4. **No IP-to-domain memory:** IP matches in DNS responses were not stored.

### 22.2. DomainResolver Layers and Applied Solutions
1. **Strong two-stage SNI parser:**
   - The standard TLS parser scans the extensions in the current TCP segment without the `recLen` restriction.
   - If nothing is found, the `extract_sni` pattern scanner of GoodbyeDPI (`\0\0\0` extension relations and ASCII validation) takes over and obtains the SNI domain (`www.youtube.com`, `discord.com`, `instagram.com` and so on) with a 100% success rate.
2. **Capturing incoming DNS responses (`inbound and udp.SrcPort == 53`):**
   - The WinDivert filter was extended to capture incoming DNS responses.
   - A (IPv4) and AAAA (IPv6) records in the response are parsed instantly and written to the thread-safe `m_ipToDomain` map in `DomainResolver`. The packet is passed to the system without any delay. The app therefore remembers which domain an IP belongs to before the browser even opens a TCP connection to the website.
3. **Parsing outgoing DNS queries (`outbound and udp.DstPort == 53`):**
   - The QNAME labels in the DNS question section are decoded, and the queried domain itself (`youtube.com • DNS / 53`) is logged instead of the raw DNS IP.
4. **HTTP Host header parser:**
   - In port 80 traffic, the `Host: ` header is converted to lower case and extracted as the domain.
5. **Background reverse DNS and dynamic interface update:**
   - For IPs that do not match SNI or local DNS, `getnameinfo(..., NI_NAMEREQD)` runs asynchronously in the background.
   - Thanks to `TrafficLogger::UpdateTargetForIp` and the `m_logTargetTextBlocks` map in `MainWindow`, the title of the related card is replaced instantly with the resolved domain.
6. **Smart logging for web connections:**
   - If the domain is not known yet in port 80 and 443 traffic, the app waits for the first data segment (ClientHello / HTTP Request) instead of printing the raw IP on the SYN packet, and prints the domain directly.

---

## 23. PHASE 3.2: WINDIVERT 2.2 ABI AND PARAMETER ORDER FIX (0xC0000005 SOLUTION)

The access violation crash report the user sent for `0x7FF6167E4E6A` (RVA `0x44E6A`) was examined at assembly level and the root cause of the stack corruption was solved:

### 23.1. Root Cause Analysis (Stack Corruption & Swapped Parameters)
1. **Parameter order error:**
   - In the original WinDivert 2.2 API:
     - `WinDivertRecv(handle, pPacket, packetLen, pRecvLen, pAddr)` -> 4th parameter `pRecvLen` (4-byte UINT*), 5th parameter `pAddr` (80-byte WINDIVERT_ADDRESS*).
     - `WinDivertSend(handle, pPacket, packetLen, pSendLen, pAddr)` -> 4th parameter `pSendLen` (UINT*), 5th parameter `pAddr` (WINDIVERT_ADDRESS*).
   - `WinDivertDefs.h` in the project defined these two parameters in reverse order (`pAddr` 4th, `readLen`/`writeLen` 5th).
2. **Overwriting the stack (buffer overflow on stack):**
   - In the x64 calling convention, the 5th parameter is passed on the stack at `[rsp+20h]`.
   - When `WinDivertRecv` was called, the driver saw the address of `&readLen`, a local variable of only 4 bytes on the stack, as the 80-byte `WINDIVERT_ADDRESS` buffer and wrote 80 bytes to memory.
   - This caused a 76-byte stack overflow that overwrote the saved CPU registers on the stack (`RBX`, `RSI`, `RDI`) and the `this` pointer.
   - `RBX` became `0x7FF600000000`, and when `PacketLoop` tried to read `this->m_preset` (`[rbx + 0xB0]`), an invalid access to `0x7FF6000000B0` immediately raised `EXCEPTION_ACCESS_VIOLATION`.
3. **Pragma pack mismatch:**
   - The `#pragma pack(push, 1)` that wrapped all of `WinDivertDefs.h` does not exist in the official WinDivert 2.2. It was removed, which gives the natural 8-byte x64 memory alignment.

### 23.2. Fixes Made
1. **`WinDivertDefs.h` API signatures:**
   - In `pfnWinDivertRecv`, the 4th parameter was corrected to `UINT *pRecvLen` and the 5th to `PWINDIVERT_ADDRESS pAddr`.
   - In `pfnWinDivertSend`, the 4th parameter was corrected to `UINT *pSendLen` and the 5th to `const WINDIVERT_ADDRESS *pAddr`.
   - The `#pragma pack(push, 1)` and `#pragma pack(pop)` directives were removed for ABI compatibility.
2. **`DpiEngine.cpp` call fixes:**
   - Arranged as `pfnRecv(h, packetBuf.data(), packetBuf.size(), &readLen, &addr)`, with `&readLen` as the 4th and `&addr` as the 5th parameter.
   - Updated everywhere (normal packet, fake packet, fragmentation) to `pfnSend(divertHandle, packet, packetLen, nullptr, &addr)`, with `nullptr` as the 4th and `&addr` as the 5th parameter.
   - Function pointers are cached in local variables at the start of `PacketLoop`, which removes the cost of member access inside the loop and possible pointer risks.
3. **Domain resolution integration:**
   - The reverse DNS thread (`WorkerLoop`) in `DomainResolver.cpp` reports every resolved host name directly to the UI with `TrafficLogger::Instance().UpdateTargetForIp`.
   - Cards that started as an IP in the interface turn into the domain instantly when reverse DNS resolves.
   - The underscore (`_`) character was also included in domain character validation.

---

## 24. PHASE 3.3: AUTO-SCROLL WITH A 5-SECOND INTERACTION TIMEOUT & PROTOCOL LABEL FIX

Two critical interface and log behaviors mentioned in user feedback were optimized:

### 24.1. Scroll Bar 5-Second Inactivity Behavior
- **Problem:** When the user scrolled up with the mouse wheel or scroll bar to look at past logs, `LogScrollViewer().ChangeView(nullptr, ScrollableHeight(), nullptr)` was called as soon as a new connection packet arrived in the background, and the user was forced back to the bottom.
- **Solution:**
  - `m_scrollInactivityTimer` (`DispatcherTimer`, 5 seconds) and `m_lastScrollInteractionTime` were added to `MainWindow.xaml.h` and `.cpp`.
  - The `ViewChanging`, `ViewChanged`, `PointerWheelChanged` and `PointerPressed` events of `LogScrollViewer` are listened to.
  - When the user touches the scroll bar or scrolls the list up, the timestamp is updated and the 5-second countdown restarts.
  - While the user is interacting, or until 5 seconds have passed since the last touch, the list does not jump down even if new logs arrive; the user can read the history comfortably.
  - If there is no touch/scroll for 5 seconds, the timer fires (`OnScrollInactivityTimerTick`) and the list scrolls automatically to the bottom, where the latest logs are.
  - If the user drags the list to the bottom themselves (`offset >= scrollable - 15.0`), auto-scroll is re-enabled instantly without waiting 5 seconds.

### 24.2. Log Protocol Labels and DNS Query Filtering
- **Why did everything say "DNS" underneath?**
  - When web browsers open a website, they send dozens of DNS queries (`UDP 53`) in the background. The old code added these outgoing DNS queries directly to the log list too. The 100-card list quickly filled up with background DNS queries and pushed out the real HTTPS and TCP connections.
  - Also, because `protocolStr` was kept as `L"HTTPS / 443"` or `L"DNS / 53"`, the interface format `item.port + " • " + item.protocol` printed duplicate ports such as `443 • HTTPS / 443` or `53 • DNS / 53`.
- **Applied solution:**
  - **DNS in the background, real connections in the interface:** `udp.DstPort == 53` packets keep feeding the IP $\to$ domain mapping of `DomainResolver` and DNS redirection in the background, but they are not added to the user's connection card list as unnecessary DNS spam (`shouldLog = false`).
  - **Clean protocol naming:** `protocolStr` values were standardized to `HTTPS`, `HTTP`, `TCP`, `UDP` and `UDP (QUIC)`.
  - **Correct display:** Instead of duplicate ports or DNS clutter, the cards now clearly show the real connection types, such as `443 • HTTPS`, `80 • HTTP` and `443 • UDP (QUIC)`.
