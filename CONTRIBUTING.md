# Contributing

## Setup

```bash
python -m venv .venv && source .venv/bin/activate   # Windows: .venv\Scripts\activate
python -m pip install -e ".[dev]"
pre-commit install
python -m pytest
```

## Workflow

1. Create a branch: `feat/<name>`, `fix/<name>` or `chore/<name>`.
2. Make small, focused commits using Conventional Commits.
3. Add or update tests; keep `python -m pytest`, `ruff check .` and `mypy` green.
4. Update docs, `CHANGELOG.md` (Unreleased) and ADRs where relevant.
5. Open a pull request using the template.

## Working with AI agents

Agents follow `AGENTS.md` (and `CLAUDE.md` for Claude Code). Review AI-generated
changes like any other contribution: read the diff, run the tests, check the
Definition of done.
