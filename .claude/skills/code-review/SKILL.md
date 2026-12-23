---
name: code-review
description: Review a diff, branch or pull request for correctness, security, design and tests. Use when asked to review code or before committing significant changes.
---

# Code review

Scope: `git diff` (unstaged), `git diff --staged`, or `git diff main...HEAD`. Review only what changed plus the code it touches. For large diffs, delegate to the `code-reviewer` subagent.

Check, in priority order:

1. **Correctness:** logic errors, edge cases (empty, null, large, unicode, concurrency), error handling, off-by-one.
2. **Security:** input validation, injection, authz checks, secrets, unsafe deserialization. See the `security-check` skill for depth.
3. **Tests:** new behavior covered, bug fixes have regression tests, tests assert something meaningful.
4. **Design:** respects module boundaries in `docs/ARCHITECTURE.md`, no needless abstraction or duplication.
5. **Readability:** names, function size, comments explain why.
6. **Performance:** obvious N+1 queries, quadratic loops on large data, needless I/O.

Output format, most severe first, one line each:

```
[blocker|major|minor|nit] path/to/file.py:42 - problem. Suggested fix.
```

End with a one-line verdict: approve, approve with nits, or changes needed. Don't pad with praise.
