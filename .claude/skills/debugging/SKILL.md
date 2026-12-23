---
name: debugging
description: Find and fix the root cause of a bug, failing test, crash, error message or unexpected behavior.
---

# Debugging

1. **Reproduce:** get an exact, minimal reproduction (command, input, expected vs actual). If you cannot reproduce, say so and gather more data before changing code.
2. **Read the error fully:** stack trace, first failing line, recent changes (`git log -p -5 -- <file>`, `git diff`).
3. **Hypothesize:** list the 1-3 most likely causes. Test the cheapest one first.
4. **Isolate:** narrow with targeted logging, a debugger, `git bisect`, or by shrinking the input. Remove temporary logging afterwards.
5. **Write a regression test** that fails for the right reason.
6. **Fix the root cause,** not the symptom. No broad try/except, no sleeps to hide races, no skipped tests.
7. **Verify:** the new test passes and the full suite still passes.
8. **Report:** root cause in one or two sentences, the fix, and how it was verified.

Tips: keep log output small (`| tail -n 50`, `grep -n ERROR`); run one test with `python -m pytest path::test -x -q`; use `-x --lf` to rerun only last failures.
