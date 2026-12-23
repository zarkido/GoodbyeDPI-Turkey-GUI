# Token efficiency: why the template is laid out this way

Every token in always-loaded files is paid on every request. This template keeps
the always-on context small and loads detail only when it is needed.

| Choice | Why |
| --- | --- |
| `CLAUDE.md` + `AGENTS.md` together under ~100 lines | Claude Code docs recommend under 200 lines; shorter files cost less and are followed more reliably. Imports are not free: an imported file loads with the file that imports it. |
| Maintainer notes in block HTML comments | Claude Code strips block-level HTML comments from CLAUDE.md before sending it, so they cost no tokens. |
| Workflows in skills, not CLAUDE.md | Only a skill's short description is in context until the skill is used; the body loads on demand. Descriptions are kept to one or two sentences. |
| Path-scoped rules in `.claude/rules/` | Rules with `paths:` load only when Claude works on matching files. |
| Subagents for verbose work | Test runs, broad searches, reviews and audits happen in a separate context; only a summary returns. Cheap tasks use `haiku`, reviews `sonnet`, planning inherits the main model. |
| `Read` deny rules for secrets and build output | `.claudeignore` has no effect in Claude Code. Deny rules keep `.env`, keys, `node_modules`, `.venv`, `dist` and coverage out of context. |
| Concise pytest defaults (`-q --tb=short -ra`) | Short failure output instead of long tracebacks. |
| Ruff hook after edits | Formatting is fixed by a tool, not by spending model turns on style. |
| `ARCHITECTURE-GUIDE.md` with a contents line | Agents read only the section they need. |
| Compact instructions in `CLAUDE.md` | Tells auto-compaction what to keep, so summaries stay useful. |
| Prefer CLI tools over MCP servers | CLIs add no tool listings to context. |

## Habits that save the most

1. `/clear` between unrelated tasks; `/compact <focus>` in long ones.
2. Give specific prompts with file names and acceptance criteria.
3. Plan first (plan mode or `/plan-task`) for complex work to avoid rework.
4. Press Esc early when Claude heads the wrong way; use `/rewind`.
5. Check `/context` and `/usage` occasionally; disable unused MCP servers with `/mcp`.
6. Lower `/effort` for simple tasks.
7. Keep stable content (CLAUDE.md, rules) stable during a session; editing it mid-session invalidates the prompt cache.

Sources: Claude Code docs on memory, skills, subagents, permissions and costs
(code.claude.com/docs).
