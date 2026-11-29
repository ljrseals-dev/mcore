---
name: systems-design
description: Professional architecture reasoning: interfaces, failure domains, resource budgets, tradeoffs, scalability, observability, with written decisions.
license: LicenseRef-Proprietary
metadata:
  author: Lewis James Seals Jr.
  origin: original (references DemoLab concepts; no upstream text copied)
  version: "1.0.0"
---

# Systems Design
- Requirements first: functional, latency/throughput, consistency, durability, threat model, budget.
- Define interfaces and invariants before components. Name the failure domains and what happens when each fails (timeouts, retries with backoff, idempotency, backpressure).
- Resource budgets: memory, CPU, I/O, tokens/cost; put numbers on them.
- Tradeoffs: write at least two options with costs; pick one and say what would change the decision.
- Observability: structured logs, metrics, traces, health checks; how will you know it is broken at 3am?
- Security and operability are part of the design, not follow-ups. Record decisions in a short ADR.
