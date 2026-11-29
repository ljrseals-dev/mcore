---
name: deep-research-adapter
description: Research mode adapter for the DemoLab deep-research skill: scope, non-overlapping tracks, primary sources, evidence-first synthesis with citations, explicit unresolved questions.
license: LicenseRef-Proprietary
metadata:
  author: Lewis James Seals Jr.
  origin: original (references DemoLab concepts; no upstream text copied)
  version: "1.0.0"
---

# Deep Research Adapter
Upstream concept: google-gemini/demolab `deep-research` (see upstream/demolab/UPSTREAM.md). This is an original adaptation for engineering investigations.
1. Scope: restate the question, success criteria, what is out of scope.
2. Split into non-overlapping tracks (e.g. spec, implementation, prior bugs, benchmarks).
3. Gather evidence per track; prefer primary sources (specs, source, official docs, papers). Record URL/path and what each source actually says.
4. Evidence, not opinion: each claim is tied to a source; conflicts between sources are reported, not smoothed over.
5. Follow up on gaps with targeted searches/reads. Do the work yourself in this run.
6. Synthesize with citations; list unresolved questions and confidence per conclusion.
Research mode is read-only.
