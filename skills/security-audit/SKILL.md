---
name: security-audit
description: Security review integrated into every build: input validation, injection, secrets, memory safety, permissions, cryptographic correctness, constant-time behavior, supply-chain risks, path traversal.
license: LicenseRef-Proprietary
metadata:
  author: Lewis James Seals Jr.
  origin: original (references DemoLab concepts; no upstream text copied)
  version: "1.0.0"
---

# Security Audit
Map trust boundaries first: what bytes come from outside, what runs with what privilege.
- Input: validate length, range, encoding; bounded parsers with depth/size limits; reject, don't repair.
- Injection: never build shell/SQL/paths by concatenation; quote or avoid the shell; resolve paths and confine them (symlinks, `..`).
- Secrets: none in code, logs, argv or error messages; zero sensitive buffers; no secrets in test fixtures.
- Memory safety: bounds, lifetimes, integer overflow in size math, signed/unsigned, use-after-move. Run ASan/UBSan (`make asan`).
- Crypto: use vetted primitives; constant-time comparison (`ct::memeq`) for secrets; no secret-dependent branches or table lookups; verify with assembly/timing, not assumption.
- Permissions: least privilege, atomic file writes, safe temp files (mkstemp), TOCTOU awareness.
- Supply chain: pin dependencies, verify hashes, review install scripts.
Report with severity, evidence, exploit sketch (no weaponized payloads), minimal fix, regression test.
