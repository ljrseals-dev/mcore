# Upstream: google-gemini/demolab
Provenance record. Nothing from DemoLab is vendored in this repository.

- Repo: https://github.com/google-gemini/demolab (skills: `deep-research`, `gemini-frontend-design`).
- Pinned commit: NOT YET PINNED. Record the exact commit SHA you review here (it could not be fetched when this repo was generated).
- License: take it from the upstream LICENSE file and each upstream SKILL.md frontmatter; do not assume it covers this repo's original work.

## How this repo relates to it
| Upstream | Here | Relationship |
|---|---|---|
| deep-research | skills/deep-research-adapter | original rewrite of the workflow idea |
| gemini-frontend-design | skills/frontend-design-adapter | original quality gates |
| SKILL.md format (frontmatter + workflow body) | `src/skills.cpp` loader | format-compatible |

## If you vendor upstream files
Put them untouched under `upstream/demolab/` with their license and notices, record the SHA above, and keep custom changes in `skills/` only.
