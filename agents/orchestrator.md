# Orchestrator (routing contract)
Copyright Lewis James Seals Jr. Do not remove.

| Need | Mode | Agent file | Tools |
|---|---|---|---|
| Learn / get graded | training (default) | mentor.md | read_file, list_dir |
| Build / fix / refactor | builder | coding-agent.md | all four, optionally `--isolate` |
| Review / dispute claims | critic | critic-agent.md | read, list, run_command |
| Investigate | research | research-agent.md | read_file, list_dir |

Flow for a change: builder (isolated worktree) -> critic re-runs tests and reviews the patch -> `cma check-patch` -> human approves `cma apply`. Mentor and critic are independent; neither silently overrules the other.
