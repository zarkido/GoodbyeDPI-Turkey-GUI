---
name: testing
description: Write, fix or run tests with pytest. Use when adding tests, when tests fail, when measuring coverage, or before declaring work done.
allowed-tools: Bash(python -m pytest *), Bash(pytest *)
---

# Testing (pytest)

## Run

- All: `python -m pytest`
- One file or test: `python -m pytest tests/test_x.py::test_name -q`
- Stop at first failure, rerun failures: `python -m pytest -x --lf`
- Skip slow tests: `python -m pytest -m "not slow"`
- Coverage (if `pytest-cov` installed): `python -m pytest --cov --cov-report=term-missing:skip-covered`

The default options in `pyproject.toml` already keep output short (`-q --tb=short`). For long runs, delegate to the `test-runner` subagent so only the summary returns.

## Write

- Layout: `tests/test_<module>.py`, functions named `test_<behavior>`.
- Arrange, act, assert. One behavior per test; the name says what it proves.
- Use fixtures from `tests/conftest.py`; add shared ones there.
- Parametrize instead of copy-pasting cases (`@pytest.mark.parametrize`).
- Use `tmp_path` for files and `monkeypatch` for env vars; never touch real user data, the network or production services.
- Mark slow or integration tests with `@pytest.mark.slow` / `@pytest.mark.integration`.
- Test behavior through public interfaces, not private details.

## Fix failures

1. Read the assertion diff and the first traceback frame in your code.
2. Decide whether the code or the test is wrong. Don't weaken an assertion to make it pass.
3. Never skip, xfail or delete a failing test to get green without the human's agreement.
