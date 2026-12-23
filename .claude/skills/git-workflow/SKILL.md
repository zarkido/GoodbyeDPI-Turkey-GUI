---
name: git-workflow
description: Branching, committing, pull requests, versioning and releases. Use when asked to commit, open a PR, bump a version, tag or release.
---

# Git workflow

## Commit (only when asked)

1. `git status` and `git diff --staged`; stage only related files.
2. Check for secrets and debug output in the diff.
3. Message: Conventional Commits, `type(scope): imperative summary` (max ~72 chars), body explains why. Types: feat, fix, docs, test, refactor, perf, build, ci, chore. Breaking change: `feat!:` plus a `BREAKING CHANGE:` footer.

## Pull request

Title as a Conventional Commit. Body follows `.github/PULL_REQUEST_TEMPLATE.md`: what and why, how it was tested, risks. Keep PRs small and single-purpose.

## Versioning and release

Semantic Versioning: MAJOR for breaking changes, MINOR for features, PATCH for fixes.

1. Confirm `main` is green and the working tree is clean.
2. Move CHANGELOG "Unreleased" entries under the new version with today's date.
3. Bump the version in `pyproject.toml` (or the project's version file).
4. Commit `chore(release): vX.Y.Z`, tag `vX.Y.Z`.
5. Push the commit and tag only after the human confirms.

Never force-push shared branches, rewrite published history, or skip hooks (`--no-verify`) without being asked.
