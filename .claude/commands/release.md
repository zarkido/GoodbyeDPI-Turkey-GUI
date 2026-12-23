---
description: Prepare a versioned release (no push without confirmation)
argument-hint: <major|minor|patch>
disable-model-invocation: true
---

Prepare a $ARGUMENTS release following the `git-workflow` skill:

1. Confirm the tree is clean and `python -m pytest` passes.
2. Compute the next version from the current one in `pyproject.toml`.
3. Move CHANGELOG "Unreleased" items under the new version with today's date.
4. Bump the version, commit `chore(release): vX.Y.Z`, and create tag `vX.Y.Z`.
5. Stop and ask before pushing the commit and tag.
