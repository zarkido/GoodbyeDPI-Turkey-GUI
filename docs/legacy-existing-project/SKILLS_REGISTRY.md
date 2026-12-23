# SKILL ACCESS AND USAGE GUIDE (SKILLS REGISTRY)

This document defines where the special agent skills that may be needed during development are located, when to consult them and how to use them.

---

## 1. SKILL LOCATIONS AND ACCESS PROTOCOL

Before using a skill, the agent must always read that skill's `SKILL.md` file with the `view_file` tool.

### Main Skill Directories:
1. **Global user skills:** `%USERPROFILE%\.gemini\config\skills\<skill-name>\SKILL.md`
2. **Built-in Antigravity skills:** `%USERPROFILE%\.gemini\antigravity\builtin\skills\<skill-name>\SKILL.md`

---

## 2. SKILLS THAT APPLY TO THIS PROJECT

| Skill Name | Location | Use Case / Purpose |
|---|---|---|
| **accidental-data-loss-prevention** | `%USERPROFILE%\.gemini\config\skills\accidental-data-loss-prevention\SKILL.md` | Safety check and user approval protocol before deleting files, overwriting source files or other irreversible operations. |
| **antigravity-guide** | `%USERPROFILE%\.gemini\antigravity\builtin\skills\antigravity_guide\SKILL.md` | When reference is needed on the Antigravity IDE, CLI, slash commands and integration settings. |
| **generative_ui** | `%USERPROFILE%\.gemini\antigravity\builtin\skills\generative_ui\SKILL.md` | When interactive visual interface demos, diagrams or rich HTML widgets are to be shown to the user. |
| **agy-customizations** | `%USERPROFILE%\.gemini\antigravity\builtin\skills\agy-customizations\SKILL.md` | When custom rules, hooks or environment plugins are to be configured. |
| **skill-repair** | `%USERPROFILE%\.gemini\config\skills\skill-repair\SKILL.md` | For repair when any skill error occurs. |

---

## 3. SKILL USAGE RULES

1. **Mandatory Read:** When a relevant skill is identified, its `SKILL.md` is read with `view_file` before any action.
2. **Project Rules Come First:** Instructions in a skill cannot violate the main rules of the project (e.g. never writing comment lines in code, the MVVM structure). The main project rules always have the highest priority.
3. **Subagent Delegation:** If a subagent is called (invoke_subagent), the task description clearly states the location of the relevant skill and that it must be read.
