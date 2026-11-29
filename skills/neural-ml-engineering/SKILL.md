---
name: neural-ml-engineering
description: ML engineering discipline for training code: data split isolation, teacher/student contracts, checkpoint integrity, deterministic training, measured evaluation, honest claims about model quality.
license: LicenseRef-Proprietary
metadata:
  author: Lewis James Seals Jr.
  origin: original (references DemoLab concepts; no upstream text copied)
  version: "1.0.0"
---

# Neural / ML Engineering
Reference: ljrseals-dev/Neural-Compressor-Script (README, AUDIT.md).
- Contract preservation: assert input/output shapes, dtypes and API contracts in tests.
- Determinism: fixed seeds; run twice and compare outputs, state and metrics.
- Data isolation: train/val/test are disjoint; the test set is never used for selection.
- Checkpoints: versioned schema, restricted loading (no arbitrary unpickling of untrusted files), integrity check on load.
- Measured evaluation only. A synthetic run proves the pipeline, not real-audio quality. Do not claim convergence, quality or generalization without evidence; state limitations explicitly.
- Numerical hygiene: NaN/Inf guards, float32 overflow, denormals, accumulation order.
