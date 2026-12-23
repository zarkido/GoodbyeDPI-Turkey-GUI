---
name: refactoring
description: Restructure code without changing behavior, such as extracting functions, renaming, removing duplication or splitting modules.
---

# Refactoring

1. Confirm tests cover the code you will touch. If not, add characterization tests first.
2. State the goal (e.g. "split payment logic out of views") and keep scope to it.
3. Move in small steps; run tests after each step.
4. Keep behavior identical: same inputs, outputs, errors and side effects. Public APIs change only if asked.
5. Commit refactors separately from behavior changes (`refactor(scope): ...`).
6. If the refactor changes architecture, record an ADR.
