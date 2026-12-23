---
name: project-setup
description: Set up a new project from this starter template, or onboard to an existing one. Use when the user starts a project, asks to initialize, bootstrap or customize the template, or asks how the repo is organized.
---

# Project setup

## New project from the template

1. Ask for (or infer from the request) the project name, purpose, primary language and framework. Ask in one message, not many.
2. Fill the TODOs in `AGENTS.md`: Project section and the Commands table. Keep it short.
3. Fill `docs/ARCHITECTURE.md` (context, components, data flow) and `docs/ROADMAP.md` (first milestone).
4. Language setup:
   - Python: keep `pyproject.toml`, rename the package in `[project]`, create `src/<package>/__init__.py`.
   - Other languages: keep `tests/` for pytest-based checks or replace with the native runner, then update the Commands table, CI workflow and `.pre-commit-config.yaml` to match.
5. Remove template-only content: `tests/test_example.py` once real tests exist, and this checklist's done items.
6. Record the stack choice as `docs/decisions/0002-<stack>.md` (copy `0000-template.md`).
7. Run `python -m pytest` and report the result.
8. Add a `docs/PROGRESS.md` entry.

## Onboarding to an existing repo

1. Read `AGENTS.md`, `docs/ARCHITECTURE.md`, the last entries of `docs/PROGRESS.md` and `docs/decisions/`.
2. Map the code with `git ls-files | head -200` and targeted greps, not by reading everything.
3. Summarize in under 15 lines: purpose, layout, how to run and test, open work.
