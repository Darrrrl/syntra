# SYNTRA: instructions for Claude sessions

Read `docs/PLAN.md` first. It is the source of truth. Two sessions work in parallel:
- **Session A ("Engine & Core")** owns `src/model, engine, hosting, fx, io, cli, mcp`, CMake, CI, packaging scripts.
- **Session B ("UI, Instruments & Content")** owns `src/ui, instruments, notation, content, app`, `resources/`, `content/manifest.json`, content scripts.

## Protocol (short version of PLAN §4)
- Start of every task: `git fetch && git rebase origin/main`, `gh issue list --label for-<A|B>`, read `docs/status/A.md` and `docs/status/B.md`.
- Work on branches `a/<topic>` / `b/<topic>`. Open a PR, then `gh pr merge --squash --auto`. Never push to `main` directly.
- Contract files (`src/model/**`, `src/engine/EngineFacade.h`, `src/engine/ProcessorRegistry.h`, `src/mcp/ToolRegistry.h`, `docs/CONTRACT.md`) change only in small PRs labelled `contract`.
- Need something from the other session? Open an issue labelled `for-A` or `for-B` (add `blocked` if waiting).
- After each merged PR, update your own `docs/status/<A|B>.md`.
- Only touch the other session's folders for trivial compile fixes, and say so in the PR body.

## Real-time rules (audio thread)
No allocation, no locks, no file/network I/O, no logging inside `processBlock` or anything it calls. Mark such functions `[[clang::nonblocking]]` where possible; the RTSan CI job enforces it.

## Conventions
- C++20, namespace `syntra`, PPQ = 960 ticks, parameters normalized 0..1 in the model.
- Parameter IDs of built-in processors are permanent: never rename, only add.
- Project files: `.snt`. Never commit samples or plugin binaries (they go to `content/cache/`, gitignored).
- clang-format before committing. Tests with Catch2; every PR adds or updates tests.

## Build (filled in by Session A in M0)
See the "Build" section below once it exists.
