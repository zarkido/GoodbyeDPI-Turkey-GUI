---
name: architecture
description: Design or review system architecture and code structure - layering, module boundaries, folder layout, dependency rules, scaling, monorepo decisions. Use when adding a module or service, restructuring, or making a design decision.
---

# Architecture

The full guide is `docs/ARCHITECTURE-GUIDE.md`; read only the sections you need. This project's actual design is in `docs/ARCHITECTURE.md`.

## When designing

1. State the problem, constraints (scale, team size, latency, cost) and quality goals.
2. Start with the simplest structure that fits: a modular monolith before microservices.
3. Define modules by business capability, each with a small public interface.
4. Apply the dependency rule: domain code depends on nothing outward; adapters (DB, HTTP, queues) depend on the domain, never the reverse.
5. Give 2-3 options with trade-offs and a recommendation.
6. Record the decision as an ADR (`/adr`) and update `docs/ARCHITECTURE.md`.

## When reviewing

Check for: circular imports, domain logic in controllers or ORM models, modules reaching into each other's internals, shared mutable state, missing boundaries for external services, and structure that doesn't match `docs/ARCHITECTURE.md`. For a full review, delegate to the `architect` subagent.
