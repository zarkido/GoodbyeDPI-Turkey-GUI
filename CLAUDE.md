# CLAUDE.md

@AGENTS.md

<!--
Maintainer note (stripped from context): keep this file under ~60 lines.
Imports are not free: AGENTS.md loads in full with this file.
See docs/TOKEN-EFFICIENCY.md for the reasoning behind this layout.
-->

## Claude Code

- Workflow: explore, plan, implement, test, review, record. Skills in
  `.claude/skills/` load automatically when a task matches; don't restate them here.
- Delegate verbose or broad work to subagents in `.claude/agents/` so only a
  summary returns: `researcher` (search), `test-runner` (run/triage tests),
  `code-reviewer`, `planner`, `architect`, `security-auditor`.
- Commands: `/plan-task`, `/test`, `/review-changes`, `/done-check`, `/adr`, `/release`.
- File-type rules live in `.claude/rules/` and load only for matching paths.
- When a project-specific procedure repeats, turn it into a new skill with the
  `skill-authoring` skill and tell the user in one line.
- Personal, uncommitted notes go in `CLAUDE.local.md` (gitignored).

## Context discipline

- Read only what the task needs: grep or glob first, then read the specific
  range. Don't open generated, vendored or lock files.
- Prefer CLI tools (`git`, `gh`, `pytest`) over MCP servers for routine work.
- Keep chat replies short; put long output in files.
- Suggest `/clear` when switching to unrelated work.

## Compact instructions

When compacting, keep: the current goal and plan, files changed, decisions made,
failing tests and their errors, and open TODOs. Drop exploration logs and full
file contents.
