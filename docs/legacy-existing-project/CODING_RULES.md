# CODING RULES AND STANDARDS (CODING_RULES.MD)

## 1. STRICT AND UNCHANGEABLE CORE RULES

### 1.1. ZERO COMMENT POLICY
The most basic and uncompromising rule of this project: **CODE FILES MAY NOT CONTAIN ANY COMMENT LINES**.
- Descriptions, notes, TODOs or disabled code in the form of `//`, `/* ... */` or `<!-- ... -->` MUST NOT BE WRITTEN in C++ header (`.h`), source (`.cpp`), IDL (`.idl`) or XAML (`.xaml`) files.
- **Reason:** The code must be extremely clean, professional and self-documenting.
- **When an explanation is needed:** What the code does, function parameters, architectural connections and algorithm details are NOT written IN THE CODE but directly in [CODE_MAP.md](CODE_MAP.md).

---

## 2. OOP (OBJECT-ORIENTED PROGRAMMING) PRINCIPLES

All C++ code strictly follows these object-oriented programming rules:

### 2.1. S.O.L.I.D Principles
1. **Single Responsibility:** Each class serves only one purpose. For example, `NetworkDnsService` only manipulates DNS; it does not manage the DPI engine process.
2. **Open/Closed:** Classes must be open for extension and closed for modification. When a new DPI mode is added, existing code is not broken; a new `IPresetStrategy` or model object is added.
3. **Liskov Substitution:** Derived classes must fully meet all contracts of their base interfaces.
4. **Interface Segregation:** Small, focused interfaces (`IDpiEngineService`, `INetworkDnsService`, `ILogService`) are used instead of bloated ones.
5. **Dependency Inversion:** High-level modules (ViewModels) depend on abstract interfaces (`IDpiEngineService`), not directly on concrete classes.

### 2.2. Encapsulation and Data Hiding
- Class members (member variables) must always be `private` or `protected`.
- Outside access is given only through the necessary `getter` and `setter` methods or `property` definitions.
- Defining public variables directly is forbidden.

---

## 3. DRY (DON'T REPEAT YOURSELF) PRINCIPLE

- **Single Source of Truth:**
  - Turkey mode parameters, command line arguments and DNS IP lists are defined in one configuration pool and are not repeated as strings in different parts of the project.
- **Common Utilities:**
  - Generic tools under the `Common/` folder are used for process launching (`ProcessLauncher`), Win32 error conversion, registry operations and string formatting.
- **ViewModel Base Class:**
  - The `INotifyPropertyChanged` implementation is not repeated in every ViewModel; it is inherited from a common `BindableBase` or CRTP base class.

---

## 4. MODERN C++ AND WINUI 3 / C++/WinRT STANDARDS

### 4.1. Memory and Resource Management (RAII)
- Owning resources through raw pointers is strictly forbidden (`new` / `delete` are not used).
- `std::unique_ptr` and `std::shared_ptr` are preferred for dynamic objects.
- RAII wrappers (`wil::unique_handle` or custom `UniqueHandle` classes) are used for Win32 handles (`HANDLE`, `SC_HANDLE`).

### 4.2. Naming Conventions
- **Classes and Structs:** PascalCase (`DpiEngineService`, `MainViewModel`)
- **Interfaces:** PascalCase with an 'I' prefix (`IDpiEngineService`, `ILogService`)
- **Methods and Functions:** PascalCase (`StartDpiEngine()`, `UpdateDnsSettings()`)
- **Member Variables:** camelCase with an `m_` prefix (`m_engineService`, `m_isRunning`)
- **Local Variables:** camelCase (`processHandle`, `serviceStatus`)
- **Constants:** UPPER_SNAKE_CASE or PascalCase with a `k` prefix (`DEFAULT_TURKEY_DNS`, `kDefaultPort`)
- **XAML Components:** PascalCase with a component type suffix (`StartStopButton`, `StatusTextBlock`, `ModeSelectionComboBox`)

### 4.3. WinUI 3 & C++/WinRT Specific Rules
- `DispatcherQueue` is used for UI thread synchronization. XAML UI components are not accessed directly from background threads.
- `winrt::fire_and_forget` or `winrt::Windows::Foundation::IAsyncAction` is used for asynchronous operations.
- Errors are handled with C++/WinRT exceptions (`winrt::hresult_error`) or expected-result wrappers (`std::expected` / `HRESULT`).
