# AGENTS.md

Blood package (`package.blood` + `.blood` files). Blood is pre-alpha and unlike Rust in places, so look syntax up instead of guessing.

## Before writing code

- `blood guide`: syntax and core rules. `blood guide std`: stdlib signatures. `blood guide list`: all topics; open only what the task needs.
- Before writing a reusable helper, check that it doesn't exist: `blood map --sig 'std.*<keyword>*'` and `blood pkg search <keyword>`.

## While editing

- Run `blood test` after each change. It only covers code that tests reach.
- Before deleting or moving a symbol, run `bandage trace <symbol>` (who uses it) or `bandage trace --cut <symbol>` (what breaks, what else becomes unused).
- A dead-code finding can be wrong for code called from outside the repo (`@export`, `@c_fn`, public library API). Check before deleting.

## Before finishing

Run all of these and fix what your change introduced:

1. `blood check`
2. `blood test`
3. `blood lint`
4. `bandage`
5. `bandage audit --base origin/main` (use `--base main` if there is no `origin/main`)

- `bandage` does not replace `blood check`: types, ownership, effects and contracts are the compiler's job.
- Read the output, not only the exit code: `bandage` and `bandage audit` can exit 0 with warnings. Exit 2 means the command did not run.
- `bandage explain <rule>` gives the fix. Suppress only with a reason: `// bandage-ignore-next-line <rule> -- <reason>`.
- Preview automatic fixes with `bandage lint --fix --dry-run` before applying them.

## Changelog

After changing the project, add an entry to `CHANGELOG.md` under `Unreleased`, in the matching category (Added, Changed, Fixed, Removed).

## Engineering Priorities

- Correctness & security first: Triage injection, data-corruption, and memory-safety bugs as P0 ahead of any structural refactoring.
- Delete before abstracting: Before building an adapter or shared layer over multiple code paths, verify whether one path is dead, disabled by default, or incomplete. Delete dead paths instead of abstracting them.
