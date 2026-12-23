# AGENT STARTUP AND PRE-FLIGHT GUIDE (STARTUP GUIDE)

> **ATTENTION (MANDATORY DIRECTIVE):**
> This file is the number 1 reference guide that the AI agent must read and verify BEFORE STARTING ANY WORK on this project.

---

## 1. PRE-FLIGHT CHECKLIST

Before moving on to any task or coding step, the agent must verify the following steps in order:

1. **Rule Check:** No code file in the project (C++, C, XAML, IDL) may contain **A SINGLE COMMENT LINE**.
2. **Documentation Sync:** Because explanations cannot be written in the code, every function, class and piece of logic that is written or changed must be recorded in [CODE_MAP.md](CODE_MAP.md) immediately.
3. **Architectural Compliance:** The code must strictly follow **WinUI 3 C++/WinRT** standards and the **MVVM (Model-View-ViewModel)** architecture.
4. **OOP & DRY Check:** Code repetition must be avoided (DRY) and S.O.L.I.D object-oriented programming principles applied.
5. **Skill Need:** If the work requires a special tool or skill, [SKILLS_REGISTRY.md](SKILLS_REGISTRY.md) must be scanned and the relevant `SKILL.md` read.
6. **User Approval:** Before moving on to major steps, the agent must talk with the user and get their approval.

---

## 2. BASIC PROJECT PARAMETERS

| Parameter | Value / Rule |
|---|---|
| **Project Name** | GoodByDpi_App (GoodbyeDPI Turkey Modern GUI) |
| **Interface Technology** | WinUI 3 (Windows App SDK) |
| **Programming Language** | C++ (C++/WinRT, Modern C++20) |
| **Architectural Model** | MVVM (Model-View-ViewModel) + Service/Engine Layer |
| **Comment Policy** | **STRICTLY ZERO COMMENT LINES** (Zero comments in code) |
| **Code Explanation Location** | [CODE_MAP.md](CODE_MAP.md) |
| **Source Engine** | GoodbyeDPI (WinDivert-based DPI circumvention engine) |
| **Visual Assets** | `logo.png` (application icon and Fluent UI assets) |

---

## 3. SUMMARY OF MANDATORY RULES

```
   ┌────────────────────────────────────────────────────────┐
   │                  VERIFY AT EVERY STEP                  │
   ├────────────────────────────────────────────────────────┤
   │ [ ] NO // or /* */ comment lines in the code           │
   │ [ ] Code explanations written to CODE_MAP.md           │
   │ [ ] MVVM layers kept apart (View/VM/Model/Service)     │
   │ [ ] DRY principle followed, no repeated code           │
   │ [ ] RAII and modern C++ smart pointers used            │
   │ [ ] UI operations run through DispatcherQueue          │
   └────────────────────────────────────────────────────────┘
```

---

## 4. RELATED DOCUMENTS

- [SKILLS_REGISTRY.md](SKILLS_REGISTRY.md): Available agent skills and access guide.
- [ARCHITECTURE.md](ARCHITECTURE.md): Detailed MVVM architecture and layer diagram.
- [CODING_RULES.md](CODING_RULES.md): Code writing rules, OOP and DRY principles.
- [CODE_MAP.md](CODE_MAP.md): Detailed technical explanation and function map kept outside the code.
