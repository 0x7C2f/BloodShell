# Changelog

Notable changes to BloodShell.

## Unreleased

### Added

- Oh-my-bloodshell (`ombs`) features for the built-in shell (`bs --shell`) in `ombs.blood`:
  - Prompt themes (`blood`, `robbyrussell`, `minimal`, `agnoster`) with git branch, dirty indicator, and last exit status (`theme` / `BSH_THEME`).
  - Smart navigation (`..`, `...`, `....`, `-`, `cd -`, `pushd`, `popd`, `dirs`/`d`, and auto-cd for directory paths).
  - Built-in Blood plugins (`git`, `common`, `blood-bank`) with `plugins=(...)` loader in `~/.bshrc` and `ombs` / `plugin` / `blood-bank` builtins.
  - `arxhr007/blood-bank` CLI alias integration (maps coreutils names to installed Blood Bank tools, adds `~/.local/share/blood-bank/bin` to `PATH`, and sources `~/.local/share/blood-bank/aliases`).
  - History autosuggestions (ghost text, accept with `Right`/`Ctrl+F`), `Ctrl+R` reverse incremental history search, and enhanced tab completion (builtins, aliases, git subcommands, menu cycling).

### Fixed

- Added copy/paste and mouse drag text selection support to the default `wl_shm` backend (`Ctrl+Shift+C`, `Ctrl+Shift+V`, `Shift+Insert`) using `wl-copy`/`wl-paste` with `xclip` fallback.

## v0.2.4 (2027-01-02)

### Other

- Revert "chore: update repository URLs to lowercase bloodshell" ([`5c263fe`](https://github.com/0x7C2f/bloodshell/commit/5c263feaa188a9becd8638aaf16caa23f3f19d28))

- Update repository URLs to lowercase bloodshell ([`41b9f12`](https://github.com/0x7C2f/bloodshell/commit/41b9f124116d4ed93124c84673071c9f7a233b6c))

## v0.2.3 (2027-01-02)

### Bug Fixes

- Bump toolchain to 0.0.30, extract actions, and sync release docs ([`375c565`](https://github.com/0x7C2f/bloodshell/commit/375c5652dcd945fac386fdef01d10c832494d86f))


### Other

- Commit pending workspace changes (audit hygiene) ([`11dfe17`](https://github.com/0x7C2f/bloodshell/commit/11dfe17ea8a1edf3a669fb80aed6f6dbaa2729b0))

## v0.2.2 (2027-01-01)

### Bug Fixes

- Sync version to v0.2.1 and prevent release drift ([`4a36367`](https://github.com/0x7C2f/bloodshell/commit/4a363673c053233b7f019fd2b398ffc4dfbaa85f))

## v0.2.1 (2027-01-01)

### Bug Fixes

- Bs update hang; sync to v0.2.0 ([`a0e8e32`](https://github.com/0x7C2f/bloodshell/commit/a0e8e329de39eca2f7aefb80e2b5bdfb1d0cb6b4))

## v0.2.0 (2027-01-01)

### Features

- New functions for scrolling and alternate screen support in shm_backend ([`68a93d5`](https://github.com/0x7C2f/bloodshell/commit/68a93d55d1e19d16dcacae84e4184149863af3b1))

## v0.1.6 (2026-12-30)

### Other

- Switch update check TLS backend to tls.awslc (Blood 0.0.28) ([`9cfab47`](https://github.com/0x7C2f/bloodshell/commit/9cfab471123f63eff23fa64582568ee43717f35d))

## v0.1.5 (2026-12-30)

### Bug Fixes

- Download Blood archive by expected name in release.yml; bump 0.1.4 ([`75b41c1`](https://github.com/0x7C2f/bloodshell/commit/75b41c151d5c941e4fb7d3990ac48f2cc5540b1d))


### Other

- Declare explicit package capabilities in package.blood ([`e6b11c6`](https://github.com/0x7C2f/bloodshell/commit/e6b11c60d8257c29f7e59722fd8425960689536f))

- Merge branch 'main' into bloodpkg/readme-badge ([`856f7ef`](https://github.com/0x7C2f/bloodshell/commit/856f7ef3ae1ddaae92e25dd48d22743008c21f52))

## v0.1.3 (2026-12-30)

### Other

- Add XDG/.bsrc config, live config reload, HarfBuzz ligatures, and update banner ([`aa256a3`](https://github.com/0x7C2f/bloodshell/commit/aa256a3467fff495f82ccad8bed50e7e824b3a45))

## v0.1.2 (2026-12-30)

### Other

- Add wl_shm backend, X11 fallback, clickable links, built-in shell, and workflows ([`9d0509c`](https://github.com/0x7C2f/bloodshell/commit/9d0509cc8e3c82b435b8fe55201b9505cc582b48))

- Split BloodShell into modules and add gen-wiki.py and release workflow ([`fa3b54e`](https://github.com/0x7C2f/bloodshell/commit/fa3b54e8af0a9190e0632cd86fe5814259e95817))

- Add font size, padding, cursor, color, splash, hot reload, and icon support ([`394bfc2`](https://github.com/0x7C2f/bloodshell/commit/394bfc248ddd4b26514f7831f3ebd5af10c02581))

- Initial release: BloodShell (bs) v0.1.0 ([`e7425b4`](https://github.com/0x7C2f/bloodshell/commit/e7425b4157d78ada4adfcf31090a4befad8b3851))

