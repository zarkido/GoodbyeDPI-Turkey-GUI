# GOODBYEDPI WINUI 3 MODERN ARCHITECTURE DOCUMENT (ARCHITECTURE.MD)

## 1. ARCHITECTURE OVERVIEW

This project is developed with **WinUI 3 (Windows App SDK)** and **modern C++ (C++/WinRT, C++20)** to give the GoodbyeDPI deep packet inspection (DPI) circumvention engine a modern, elegant and professional Windows desktop interface.

The application is built on a strict **MVVM (Model - View - ViewModel)** architecture to provide clear separation of concerns, high testability and extensibility.

```
┌─────────────────────────────────────────────────────────────────────────────┐
│                          VIEW LAYER (WinUI 3 XAML)                          │
│   MainWindow  │  DashboardPage  │  ModesPage  │  DnsPage  │  SettingsPage   │
└──────────────────────────────────────┬──────────────────────────────────────┘
                                       │ Data Binding & ICommand
┌──────────────────────────────────────▼──────────────────────────────────────┐
│                            VIEWMODEL LAYER (C++/WinRT)                      │
│   MainViewModel │ DashboardViewModel │ ModesViewModel │ SettingsViewModel    │
│            (INotifyPropertyChanged, State Management, UI Logic)             │
└──────────────────────────────────────┬──────────────────────────────────────┘
                                       │ Service Invocations & Observables
┌──────────────────────────────────────▼──────────────────────────────────────┐
│                             SERVICE / ENGINE LAYER                          │
│  ┌──────────────────────┐  ┌──────────────────────┐  ┌───────────────────┐  │
│  │   IDpiEngineService  │  │  INetworkDnsService  │  │  ISettingsService │  │
│  └──────────┬───────────┘  └──────────────────────┘  └───────────────────┘  │
│             │                                                               │
│  ┌──────────▼───────────┐  ┌──────────────────────┐  ┌───────────────────┐  │
│  │ DpiProcessController │  │ WinServiceController │  │    ILogService    │  │
│  └──────────┬───────────┘  └──────────────────────┘  └───────────────────┘  │
└─────────────┼───────────────────────────────────────────────────────────────┘
              │
┌─────────────▼───────────────────────────────────────────────────────────────┐
│                             CORE ENGINE / NATIVE                            │
│       GoodbyeDPI Native Engine & WinDivert Driver                           │
└─────────────────────────────────────────────────────────────────────────────┘
```

---

## 2. LAYERS AND RESPONSIBILITIES

### 2.1. View Layer
- **Technology:** WinUI 3 XAML + C++/WinRT code-behind.
- **Responsibility:** Only drawing the interface, visual theming (Mica/Acrylic background, Dark/Light theme), animations and passing user interactions to the ViewModel.
- **Rule:** Code-behind files (`.xaml.cpp`) must NEVER contain business logic, network calls or engine control. Everything is bound to the ViewModel through `{x:Bind}`.
- **Components:**
  - `MainWindow`: Main window shell, NavigationView, custom title bar, logo and system tray integration.
  - `DashboardPage`: Quick start/stop button, live DPI state, current bypass statistics and latency (ping) indicators.
  - `ModesPage`: Turkey profiles (Default, and ready-made modes Alternative 1-6 compatible with Superonline/Turk Telekom/Vodafone/TurkNet).
  - `DnsPage`: Secure DNS selector (Yandex, Cloudflare DoH/CleanBrowsing/Quad9/custom DNS) and port configuration.
  - `RulesPage`: Blacklist/whitelist management for Discord, YouTube, Roblox and custom websites.
  - `LogsPage`: Live packet traffic, WinDivert events and engine console output.
  - `SettingsPage`: Start with Windows, run as a background Windows Service, and minimize-to-tray settings.

### 2.2. ViewModel Layer
- **Technology:** C++/WinRT classes (`winrt::implements<..., winrt::Microsoft::UI::Xaml::Data::INotifyPropertyChanged>`).
- **Responsibility:**
  - Hold the state and data the View needs.
  - Report property changes to the View (`PropertyChanged` event).
  - Manage the commands (`ICommand`) that respond to user clicks.
  - Synchronize notifications from background services to the UI thread (`winrt::Microsoft::UI::Dispatching::DispatcherQueue`).
- **Components:**
  - `MainViewModel`: Navigation state and general application notifications.
  - `DashboardViewModel`: Engine active/inactive state, number of bypassed packets and current connection health.
  - `ModesViewModel`: Selected mode profile and parameter generator (CLI args builder).
  - `DnsViewModel`: Active DNS server settings, custom port and DNS validation.
  - `SettingsViewModel`: Application settings, auto-start state and Windows service installation state.

### 2.3. Model Layer (Data Models)
- **Responsibility:** Plain data structures, configuration objects and state definitions.
- **Components:**
  - `DpiConfiguration`: GoodbyeDPI run parameters (packet fragmentation, fake requests, HTTP/HTTPS parameters).
  - `PresetProfile`: Ready-made modes predefined for Turkey (name, description, argument list, ISP compatibility).
  - `DnsServerItem`: DNS server information (name, IP, port, IPv6).
  - `ServiceStatus`: Engine running state (Stopped, Starting, Running, Stopping, Error).
  - `TrafficStats`: Bypassed packet and byte statistics.

### 2.4. Service / Engine Layer
- **Responsibility:** Communication with low-level Windows APIs, the WinDivert driver, the service manager and the GoodbyeDPI core.
- **Interfaces & Classes:**
  - `IDpiEngineService`: Contract for starting, stopping, restarting and querying the engine.
  - `DpiProcessController`: Class that manages the GoodbyeDPI executable or embedded core in the background (arguments, stdout capture).
  - `WinServiceController`: Class that installs, starts, stops and deletes GoodbyeDPI as a Windows Service (SCM - Service Control Manager).
  - `INetworkDnsService`: Class that lists network adapters and safely changes and restores system DNS settings.
  - `ISettingsService`: Class that safely stores and loads settings on the local disk (JSON).
  - `ILogService`: Central log service that keeps events in memory and streams them to the UI.

---

## 3. PROJECT DIRECTORY AND FOLDER STRUCTURE

```
GoodbyDpi_App/
│
├── STARTUP_GUIDE.md               # Agent startup and checklist guide
├── SKILLS_REGISTRY.md             # Available agent skills
├── ARCHITECTURE.md                # This architecture document
├── CODING_RULES.md                # Coding, OOP, DRY and zero-comment rules
├── CODE_MAP.md                    # Code map and function descriptions
├── logo.png                       # Original logo
│
└── GoodByDpi_App/                 # WinUI 3 C++ solution
    ├── GoodByDpi_App.sln
    └── GoodByDpi_App/
        ├── App.xaml / App.xaml.cpp / App.xaml.h
        ├── MainWindow.xaml / MainWindow.xaml.cpp / MainWindow.xaml.h
        │
        ├── Assets/                # Icons, logo variations, splash screen
        │   ├── AppIcon.ico
        │   ├── Logo.png
        │   └── StoreLogo.png
        │
        ├── Models/                # Plain data models
        │   ├── DpiConfiguration.h
        │   ├── PresetProfile.h
        │   ├── DnsServerItem.h
        │   ├── ServiceStatus.h
        │   └── TrafficStats.h
        │
        ├── ViewModels/            # MVVM ViewModels
        │   ├── MainViewModel.h / .cpp
        │   ├── DashboardViewModel.h / .cpp
        │   ├── ModesViewModel.h / .cpp
        │   ├── DnsViewModel.h / .cpp
        │   ├── LogsViewModel.h / .cpp
        │   └── SettingsViewModel.h / .cpp
        │
        ├── Views/                 # WinUI 3 XAML pages
        │   ├── DashboardPage.xaml / .cpp / .h
        │   ├── ModesPage.xaml / .cpp / .h
        │   ├── DnsPage.xaml / .cpp / .h
        │   ├── RulesPage.xaml / .cpp / .h
        │   ├── LogsPage.xaml / .cpp / .h
        │   └── SettingsPage.xaml / .cpp / .h
        │
        ├── Services/              # Service layer
        │   ├── Interfaces/
        │   │   ├── IDpiEngineService.h
        │   │   ├── INetworkDnsService.h
        │   │   ├── ISettingsService.h
        │   │   └── ILogService.h
        │   ├── Core/
        │   │   ├── DpiEngineService.h / .cpp
        │   │   ├── DpiProcessController.h / .cpp
        │   │   ├── WinServiceController.h / .cpp
        │   │   ├── NetworkDnsService.h / .cpp
        │   │   ├── JsonSettingsService.h / .cpp
        │   │   └── MemoryLogService.h / .cpp
        │   └── ServiceLocator.h / .cpp
        │
        ├── Common/                # Helper tools and converters
        │   ├── RelayCommand.h / .cpp
        │   ├── BindableBase.h / .cpp
        │   ├── ProcessLauncher.h / .cpp
        │   └── ValueConverters.h / .cpp
        │
        └── CoreEngine/            # GoodbyeDPI C bridge / build integration
            ├── WinDivert/         # WinDivert headers and libraries
            └── EngineBridge.h / .cpp
```

---

## 4. DATA FLOW AND ORDER OF OPERATION

```
User clicks the [Start] button
       │
       ▼
DashboardPage -> DashboardViewModel::StartDpiCommand is triggered
       │
       ▼
DashboardViewModel -> IDpiEngineService::StartAsync is called
       │
       ▼
DpiEngineService:
  1. Gets the active configuration arguments from ModesService
  2. Brings the engine up through WinServiceController or ProcessController
  3. Redirects DNS through NetworkDnsService if needed
  4. Updates the state to ServiceStatus::Running
       │
       ▼
DashboardViewModel catches the state change (PropertyChanged)
       │
       ▼
Passed to the UI thread through DispatcherQueue
       │
       ▼
The indicator on DashboardPage switches to GREEN [Running]
```
