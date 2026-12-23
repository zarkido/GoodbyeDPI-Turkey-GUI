# Architecture guide for growing projects

A reference for structuring code and designing systems that stay manageable as
they grow. Read the section you need; agents should not load the whole file.

**Contents:** 1 Principles · 2 Layering · 3 Modules and boundaries ·
4 Folder structure · 5 Dependency rules · 6 Choosing an architecture ·
7 Monorepo vs multi-repo · 8 Data · 9 Scaling · 10 Reliability and
observability · 11 Decisions (ADRs) · 12 Review checklist

---

## 1. Principles

- **Start simple, keep options open.** Build a well-structured modular monolith first. Split only when a real constraint (team size, scaling, deploy cadence) demands it.
- **High cohesion, low coupling.** Code that changes together lives together. Modules talk through small, explicit interfaces.
- **Separate policy from detail.** Business rules must not depend on frameworks, databases or transport.
- **Make the right thing easy.** Structure, templates and CI should guide people (and agents) toward the intended design.
- **Write decisions down.** Every significant choice gets an ADR so its reasons survive.

## 2. Layering

Use clean/hexagonal layering. Dependencies point **inward only**:

```
 entrypoints (HTTP, CLI, workers)
        │
 application (use cases, transactions, orchestration)
        │
 domain (entities, value objects, business rules)  ◄── adapters implement
        ▲                                               domain/app interfaces
 adapters (DB repositories, API clients, queues, email)
```

| Layer | Contains | Must not contain |
| --- | --- | --- |
| Domain | Entities, rules, domain errors, interfaces (ports) | Framework, ORM, HTTP, I/O |
| Application | Use cases, input/output DTOs, transaction boundaries | SQL, HTTP details, UI |
| Adapters | Repository implementations, API clients, message brokers | Business rules |
| Entrypoints | Routing, request parsing, auth, serialization | Business rules |

## 3. Modules and boundaries

- Split by **business capability** (billing, catalog, accounts), not by technical type (models, views, utils) at the top level.
- Each module exposes a **public interface** (`__init__.py` exports, an `api.py`, or a service class). Other modules import only that.
- No module reaches into another's database tables. Share data through the interface or events.
- A `shared/` or `common/` module holds only truly generic code (logging, config, types). Keep it small; it is where coupling hides.
- Enforce boundaries with tooling where possible (e.g. `import-linter` for Python, `dependency-cruiser` for JS, ArchUnit for Java).

## 4. Folder structure

Modular monolith (Python example; the same shape works in any language):

```
src/<app>/
  modules/
    billing/
      domain/          # entities, rules, ports
      application/     # use cases
      adapters/        # db, external clients
      api.py           # the module's public interface
    accounts/
      ...
  shared/              # config, logging, generic utilities
  entrypoints/
    http/              # web routes
    cli/               # command line
    workers/           # background jobs
tests/
  unit/                # fast, no I/O, mirror src layout
  integration/         # real DB or services in containers
  e2e/                 # full system, few and focused
docs/
infra/                 # IaC, deployment manifests
scripts/               # dev and ops scripts
```

Small projects can start flat (`src/<app>/{domain,services,adapters}`) and move to `modules/` once there are 3+ capabilities.

## 5. Dependency rules

1. Inner layers never import outer layers.
2. Modules depend on each other's public interfaces only; no cycles.
3. Depend on abstractions at boundaries (ports), inject implementations at the entrypoint ("composition root").
4. Third-party libraries are wrapped at the adapter layer when they are likely to change or hard to test.
5. Configuration is read once at startup and passed in; no global `os.environ` reads deep in the code.

## 6. Choosing an architecture

| Style | Use when | Watch out for |
| --- | --- | --- |
| Layered monolith | Small team, early product | Layers turning into big-ball-of-mud |
| Modular monolith | Default for most products, 1-5 teams | Needs enforced boundaries |
| Microservices | Many teams, independent deploys and scaling needed | Network failures, data consistency, ops cost |
| Event-driven | Async workflows, many consumers of the same facts | Debuggability, ordering, idempotency |
| Serverless | Spiky load, small functions, low ops | Cold starts, vendor lock-in, local testing |

Rule of thumb: extract a service only when a module has a clear boundary, its own data, and a concrete reason (scaling profile, team ownership, release cadence).

## 7. Monorepo vs multi-repo

| | Monorepo | Multi-repo |
| --- | --- | --- |
| Best for | Shared code, atomic cross-cutting changes, one team or platform | Independent teams and release cycles |
| Needs | Build tooling with caching (Nx, Turborepo, Bazel, Pants, uv workspaces), CODEOWNERS | Versioned shared libraries, contract tests |
| Risk | Slow CI without affected-only builds | Dependency drift, duplicated tooling |

For AI-assisted work, monorepos help agents see cross-cutting changes; give each package its own short `AGENTS.md` or `CLAUDE.md` so context stays local.

## 8. Data

- One owner per table or collection. Other modules go through the owner.
- Schema changes via versioned migrations; backward-compatible first (expand, migrate, contract).
- Validate at the boundary, keep the domain model free of persistence concerns.
- Choose storage by access pattern: relational by default, document or key-value for specific needs, search engines for full-text.

## 9. Scaling

In order of cost and complexity:

1. Measure first (see the `performance` skill).
2. Fix queries and indexes; remove N+1 patterns.
3. Cache read-heavy data with explicit invalidation.
4. Make services stateless; scale horizontally behind a load balancer.
5. Move slow work to background queues.
6. Read replicas, then partitioning or sharding.
7. Split services only for clear, measured reasons.

Design for idempotency (retries happen), timeouts on every network call, and back-pressure.

## 10. Reliability and observability

- Structured logs with request IDs; no secrets or personal data in logs.
- Metrics for the four golden signals: latency, traffic, errors, saturation.
- Traces across service boundaries (OpenTelemetry).
- Health and readiness endpoints; graceful shutdown.
- Feature flags for risky releases; reversible deployments.

## 11. Decisions (ADRs)

Record any decision that is costly to reverse: frameworks, databases, module boundaries, auth approach, deployment model. Use `docs/decisions/0000-template.md` or `/adr`. ADRs are immutable once accepted; supersede them with a new ADR.

## 12. Review checklist

- [ ] Each module has one clear responsibility and a small public interface.
- [ ] No circular dependencies; inner layers don't import outer layers.
- [ ] Business rules are testable without a database or network.
- [ ] External services are behind adapters with timeouts and retries.
- [ ] Configuration and secrets come from the environment.
- [ ] Structure matches `docs/ARCHITECTURE.md`; deviations have an ADR.
- [ ] Observability (logs, metrics, health checks) is in place for new services.
