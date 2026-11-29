---
name: frontend-design-adapter
description: Portfolio and UI quality gates adapted from DemoLab gemini-frontend-design: specific visual direction, purposeful typography, accessibility, reduced motion, verified at desktop and mobile sizes.
license: LicenseRef-Proprietary
metadata:
  author: Lewis James Seals Jr.
  origin: original (references DemoLab concepts; no upstream text copied)
  version: "1.0.0"
---

# Frontend Design Adapter
Upstream concept: google-gemini/demolab `gemini-frontend-design` (see upstream/demolab/UPSTREAM.md). Original quality gates for the portfolio capstone:
1. Pick a specific visual direction before writing code; avoid template-default looks.
2. Structure follows purpose: lead with real repos, measured results, and stated limitations.
3. Typography, spacing and color are tokens, not one-offs. Contrast >= WCAG AA.
4. Honor `prefers-reduced-motion` and `prefers-color-scheme`; keyboard-navigable; semantic HTML.
5. Done means rendered and inspected at desktop and mobile widths, not merely compiled.
6. Claims on the page link to evidence (CI runs, tests, benchmarks).
