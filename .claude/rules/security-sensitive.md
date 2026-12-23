---
paths:
  - "**/auth/**"
  - "**/security/**"
  - "**/*auth*.py"
  - "**/migrations/**"
  - "**/*.sql"
  - ".github/workflows/**"
---

# Security-sensitive code

Changes here need the `security-check` skill's manual review before they are done:
validate input, check authorization server-side, use parameterized queries, keep
secrets out of code and logs, and pin third-party actions in workflows to a commit SHA
or a trusted version tag.
