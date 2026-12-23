---
name: documentation
description: Write or update docs, READMEs, docstrings, ADRs, changelogs or the progress log.
---

# Documentation

Where things go:

| Content | File |
| --- | --- |
| What the project is, how to run it | `README.md` |
| System structure, components, data flow | `docs/ARCHITECTURE.md` |
| A decision and its trade-offs | `docs/decisions/NNNN-title.md` (copy `0000-template.md`, or `/adr`) |
| Planned work | `docs/ROADMAP.md` |
| Finished work log | `docs/PROGRESS.md` (newest first) |
| User-visible changes | `CHANGELOG.md` under Unreleased |
| Code style rules | `docs/CONVENTIONS.md` |
| Instructions for agents | `AGENTS.md` (keep lean) |

Rules: write for a reader new to the project; lead with the point; short sections and lists; examples over prose; update docs in the same change as the code. Docstrings explain purpose, arguments, return value and raised errors. Don't let `AGENTS.md` or `CLAUDE.md` grow: move detail into docs or skills and link it.
