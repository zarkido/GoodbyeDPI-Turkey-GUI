---
name: feature-development
description: Build a new feature or user-visible change end to end. Use when asked to add, implement or build functionality.
---

# Feature development

1. **Clarify:** restate the goal and acceptance criteria in 2-4 bullets. Ask only if the goal itself is unclear.
2. **Explore:** find the entry points with grep/glob. For broad searches, delegate to the `researcher` subagent.
3. **Plan:** list files to change, approach, risks and the test plan. For changes over ~5 files or touching public APIs, show the plan and wait for approval. Check `docs/ARCHITECTURE.md` boundaries; use the `architecture` skill if the feature adds a module or crosses layers.
4. **Test first where practical:** write a failing test that captures the acceptance criteria.
5. **Implement:** smallest change that passes, following `docs/CONVENTIONS.md`.
6. **Verify:** run the tests (`/test`), lint and type checks.
7. **Review:** run `/review-changes` and fix findings.
8. **Record:** update docs if behavior changed, add an ADR for significant decisions, add a `docs/PROGRESS.md` entry, and a CHANGELOG line under Unreleased.
9. **Report:** what changed, how it was verified, anything left open. Keep it short.
