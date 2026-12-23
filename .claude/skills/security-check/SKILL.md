---
name: security-check
description: Security review and scans - secrets, dependency vulnerabilities, static analysis (SAST), OWASP issues, auth and input handling, threat modeling. Use for security-sensitive changes, before releases, or when asked.
---

# Security check

## Automated scans (run what is installed; report what was skipped)

| Check | Command |
| --- | --- |
| Python SAST | `bandit -q -r src -c pyproject.toml` |
| Multi-language SAST | `semgrep scan --config auto --error --quiet` |
| Dependency CVEs (Python) | `pip-audit` |
| Dependency CVEs (Node) | `npm audit --omit=dev` |
| Secrets in repo/history | `gitleaks detect --no-banner --redact` |
| All pre-commit checks | `pre-commit run --all-files` |

Never install scanners without asking. Summarize findings by severity; don't paste full reports.

## Manual review (OWASP-based)

- **Injection:** parameterized queries; no shell, eval or template building from user input.
- **AuthN/AuthZ:** every endpoint checks identity and permission server-side; deny by default.
- **Data exposure:** no secrets, tokens or personal data in logs, errors or responses; TLS for transport.
- **Input validation:** validate type, size and format at the boundary; limit uploads.
- **Dependencies:** pinned, maintained, minimal.
- **Config:** secure defaults, debug off in production, secrets from env or a vault.
- **SSRF / path traversal / deserialization:** allow-list URLs and paths; avoid pickle and unsafe YAML on untrusted data.
- **Crypto:** standard libraries only; no home-made crypto; strong password hashing (argon2, bcrypt).

## Threat model

For new services or major features, fill `docs/security/THREAT-MODEL.md` (assets, entry points, trust boundaries, STRIDE threats, mitigations).

## Output

Findings as `[critical|high|medium|low] location - issue - fix`, then the list of scans run and skipped. For deep audits, delegate to the `security-auditor` subagent.
