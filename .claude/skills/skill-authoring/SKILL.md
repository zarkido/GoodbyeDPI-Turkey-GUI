---
name: skill-authoring
description: Create a new project skill when you notice a repeatable, project-specific procedure (done twice, likely to recur, or the user says "every time" / "always"). Also use when asked to write or improve a skill.
---

# Skill authoring

Turn recurring, project-specific work into a skill so future sessions do it right
without re-exploring. Skills cost only their description until used.

## When to create one

Create a skill when **all** hold:

- The procedure has come up at least twice, or the user says it will recur.
- It is specific to this project (its commands, files, services, conventions) or a
  multi-step routine that is easy to get wrong.
- No existing skill covers it. Check `ls .claude/skills/` and read the matching
  descriptions first; extend an existing skill instead of duplicating it.

Don't create one for one-off tasks, generic knowledge Claude already has, or rules
that belong in `AGENTS.md` (always-on facts) or `.claude/rules/` (file-type rules).

## How to write it

1. Pick a short kebab-case name for the job, e.g. `db-migration`, `deploy-staging`.
2. Create `.claude/skills/<name>/SKILL.md` from `TEMPLATE.md` in this folder.
3. Frontmatter:
   - `name`: same as the folder.
   - `description`: one or two sentences, under ~300 characters: what it does and
     the words or situations that should trigger it. This line is always in context,
     so make it precise, not long.
   - Add `disable-model-invocation: true` for anything with side effects the user
     should start themselves (deploys, releases, data changes).
   - Add `allowed-tools` only for safe, read-only or test commands.
4. Body: numbered steps with exact commands and file paths, the checks that prove
   success, and known pitfalls. Aim for under ~60 lines.
5. Progressive disclosure: put long references, examples or scripts in separate
   files next to `SKILL.md` and link them, so they load only when needed.
6. No secrets, tokens or personal data in a skill.
7. Run `python -m pytest tests/test_template.py -q` to validate frontmatter.

## After creating it

- Tell the user in one line: "I added the `<name>` skill for <job>; it will load
  automatically next time."
- Note it in `docs/PROGRESS.md`. Leave committing to the normal git workflow.
- When a skill turns out wrong or stale, fix it in the same task.
