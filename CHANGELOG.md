# Changelog

Notable changes to BloodShell.

## Unreleased

### Fixed

- **`drain_actions_inner` cognitive complexity over limit.** Extracted the six pane-action arms (`SendBytes`, `ResizePty`, `CopyText`, `OpenLink`, `RequestPaste`, `TitleChanged`) into the new `actions.blood` module as named helpers (`handle_send_bytes`, `handle_resize_pty`, `handle_copy_text`, `handle_title_changed`, `handle_request_paste`), bringing `drain_actions_inner` back under the complexity limit.
- **Dead `pub` functions removed.** Deleted `config_dir` in `config.blood` and `startup_banner` in `splash.blood` (only `resolve_config_dir` and `startup_banner_with` are used).
- **Source version now tracks the latest release tag.** `package.blood` (`version`) and `update.blood` (`VERSION`) are synced to `0.2.1`, and user-facing docs now show `v0.2.1` instead of `v0.1.0`.
- **Release publishing failed with `fatal: not a git repository`.** The `publish` job in `release.yml` now checks out the repository before running `gh release create --verify-tag`.
- **Escape delimiters in shell pipeline spec before passing to C.** `sh_exec_simple` and `sh_exec_pipe_tokens` in `shell.blood` now escape `\x02`, `\x01`, `\x1e`, `\x1f` in args and redirect targets before building the `\x1f`/`\x1e`-delimited spec string passed to `bs_sh_exec_pipeline`. `bs_sh_exec_pipeline` in `native/bs_sh.c` now parses character-by-character and unescapes `\x02` sequences, so arguments containing delimiter bytes no longer corrupt the pipeline spec or inject commands.

### Changed

- **Bump Blood toolchain to `0.0.30`.** Updated `package.blood`, `package.lock`, `.github/actions/setup-blood/action.yml` (with SHA-256), `packaging/aur/bloodshell-git/PKGBUILD`, `README.md`, `SECURITY.md`, `wiki/Installation.md`, and `docs/index.html`.
- **Keep release docs and changelog paths in sync.** Updated `docs/index.html`, `wiki/Startup-Splash.md`, `wiki/Scripting-and-CLI.md`, and `docs/wiki.html` to `0.2.2`, added `native/bs_sh.c` to `release.yml` trigger and `git-cliff` paths, and extended the `tag` job to sync version strings in those docs without altering the Blood toolchain version.
- **Extract shared `config_reload_check` into `config.blood`.** The config poll + stamp check + load + parse sequence was duplicated between `main.blood` and `shm_backend.blood`; it now lives in a single `config_reload_check` function used by both backends.
- **Auto Tag workflow keeps version constants in sync.** Before tagging, it updates `package.blood` and `update.blood` to the new tag's version, commits the change, and tags that commit so future releases cannot drift from the source version.

## v0.2.1 (2027-01-01)

- fix: bs update hang; sync to v0.2.0 ([`a0e8e32`](https://github.com/0x7C2f/BloodShell/commit/a0e8e32))

## v0.2.0 (2027-01-01)

- feat:  new functions for scrolling and alternate screen support in shm_backend ([`68a93d5`](https://github.com/0x7C2f/BloodShell/commit/68a93d5))

## v0.1.6 (2026-12-30)

- chore: switch update check TLS backend to tls.awslc (Blood 0.0.28) ([`9cfab47`](https://github.com/0x7C2f/BloodShell/commit/9cfab47))

## v0.1.5 (2026-12-30)

- chore: declare explicit package capabilities in package.blood ([`e6b11c6`](https://github.com/0x7C2f/BloodShell/commit/e6b11c6))

## v0.1.4 (2026-12-30)

- fix: download Blood archive by expected name in release.yml; bump 0.1.4 ([`75b41c1`](https://github.com/0x7C2f/BloodShell/commit/75b41c1))

## v0.1.3 (2026-12-30)

### Added

- **XDG config directory support.** BloodShell now reads the first existing config file in order: explicit `--config <path>` (appending `config` when `<path>` ends with `/`), `$XDG_CONFIG_HOME/bloodshell/config` (default `~/.config/bloodshell/config`), `$XDG_CONFIG_HOME/bloodshell/bloodshell.conf`, `~/.bsrc`, and `~/.bs/config` ([`aa256a3`](https://github.com/0x7C2f/bloodshell/commit/aa256a3)).
- **Automatic live config reloading in both backends.** Both the CPU `wl_shm` backend (`shm_backend.blood`) and the GPU backend (`main.blood`) now poll `config_stamp` every 250 ms, following symlinks (`std.sys.Fs.resolve`) and checking `modified`, `changed`, size, and inode/device. Changes to `theme`, `fg`, `bg`, `cursor`, `cursor_shape`, `cursor_blink`, `font`, `font_size`, `pad_x`, and `pad_y` apply without restarting and resize the VT/PTY grid when cell metrics change. The `wl_shm` backend adds `bs_wl_reload_font` in `native/bs_wl.c` (preserving existing faces if loading fails) ([`aa256a3`](https://github.com/0x7C2f/bloodshell/commit/aa256a3)).
- **HarfBuzz text shaping and ligatures in the `wl_shm` backend.** `native/bs_wl.c` now shapes row runs with HarfBuzz (`hb.h` / `hb-ft.h`) using a 1024-cell row buffer (`CellDraw`) and links `harfbuzz` in `package.blood` ([`aa256a3`](https://github.com/0x7C2f/bloodshell/commit/aa256a3)).
- **Cached GitHub release update banner.** New `update.blood` fetches the latest release from GitHub over HTTPS via the `http` and `tls` packages once every 24 hours (cached in `~/.bs/update.cache`) and prints an update notice on interactive startup ([`aa256a3`](https://github.com/0x7C2f/bloodshell/commit/aa256a3)).
- **Unit tests for config resolution and live-reload detection.** Added `std.sys.MemFs`-backed tests in `config.blood` covering `resolve_config_dir`, `load_config_with` precedence (including `~/.bsrc`, `~/.config/bloodshell/config`, `XDG_CONFIG_HOME`, `~/.bs/config`, and `--config`), and `config_stamp_with` edit, creation, and removal detection ([`aa256a3`](https://github.com/0x7C2f/bloodshell/commit/aa256a3)).

### Changed

- **Single starter config in `install.sh`.** `install_default_config()` now respects `$XDG_CONFIG_HOME` and writes a starter `config` only when none of `$cfg_dir/config`, `$cfg_dir/bloodshell.conf`, `~/.bsrc`, or `~/.bs/config` already exist, preventing existing `~/.bsrc` or `~/.bs/config` setups from being shadowed ([`aa256a3`](https://github.com/0x7C2f/bloodshell/commit/aa256a3)).
- **Blood toolchain bumped from `0.0.26` to `0.0.28`.** Updated `package.blood`, `package.lock`, `.github/workflows/release.yml`, `packaging/aur/bloodshell-git/PKGBUILD`, `README.md`, `SECURITY.md`, and wiki/site docs ([`aa256a3`](https://github.com/0x7C2f/bloodshell/commit/aa256a3)).
- **Centralized version string.** `config.blood` (`help_text`), `main.blood` (`--version`), and `splash.blood` (`TERM`) now read `VERSION` from `update.blood` instead of hardcoding `0.1.0` ([`aa256a3`](https://github.com/0x7C2f/bloodshell/commit/aa256a3)).
- **Updated documentation and wiki.** Synced `README.md`, `wiki/Configuration.md`, `wiki/Scripting-and-CLI.md`, `wiki/Installation.md`, `docs/index.html`, and `docs/wiki.html` with the full config lookup order, all 20 config keys, CLI flags, installer behavior, and live reloading ([`aa256a3`](https://github.com/0x7C2f/bloodshell/commit/aa256a3)).

### Fixed

- **`--config ~` expansion corrupted when `--cwd` preceded it.** `parse_args` in `config.blood` previously expanded `--config` against `cfg.cwd` after `--cwd` could mutate it. It now captures the initial `home_dir` before parsing arguments ([`aa256a3`](https://github.com/0x7C2f/bloodshell/commit/aa256a3)).
- **Twelve `blood lint` warnings blocked clean release checks.** Replaced empty `catch` swallows and catch-all arms in `shm_backend.blood` and `shell.blood` with explicit error handling and error names (`Malformed`, `std.Overflow`) so `blood lint` passes with 0 findings. Also avoided unnecessary `toks.pop()` in `sh_eval_line` by slicing out trailing `&` ([`aa256a3`](https://github.com/0x7C2f/bloodshell/commit/aa256a3)).

### Known issues

- **`VERSION` constant and `package.blood` version lag behind git tags.** Resolved in v0.2.0: `update.blood` (`VERSION`) and `package.blood` (`version`) now read `0.2.0`, matching the `v0.2.0` tag.
- **Startup-only config keys require restart.** `shell`, `cwd`, `gpu`, `splash`, `width`, `height`, and `early_pty` are not live-reloaded.

## v0.1.1 (2026-12-29)

- Add wl_shm backend, X11 fallback, clickable links, built-in shell, and workflows ([`9d0509c`](https://github.com/0x7C2f/BloodShell/commit/9d0509c))
- Split BloodShell into modules and add gen-wiki.py and release workflow ([`fa3b54e`](https://github.com/0x7C2f/BloodShell/commit/fa3b54e))
- Add font size, padding, cursor, color, splash, hot reload, and icon support ([`394bfc2`](https://github.com/0x7C2f/BloodShell/commit/394bfc2))
- Initial release: BloodShell (bs) v0.1.0 ([`e7425b4`](https://github.com/0x7C2f/BloodShell/commit/e7425b4))

## v0.1.0 (2026-12-29)

- Read GPU from sysfs/pci.ids instead of spawning subprocesses ([`2624180`](https://github.com/0x7C2f/BloodShell/commit/2624180))
- Harden install.sh with prereq, arch, sudo, and PATH checks ([`b5cfe1b`](https://github.com/0x7C2f/BloodShell/commit/b5cfe1b))
- Assign Nerd Font to bold, italic, and bold_italic pane faces ([`c89bad3`](https://github.com/0x7C2f/BloodShell/commit/c89bad3))
- Register custom mono font in ui.FACE_USER for Nerd Font icons ([`deff56a`](https://github.com/0x7C2f/BloodShell/commit/deff56a))
- Measure actual mono font cell metrics to eliminate cursor gap ([`572b5ff`](https://github.com/0x7C2f/BloodShell/commit/572b5ff))
- Add GPU/DISK splash info, palette dots, tilde expansion, and immediate PTY resize ([`e4df47a`](https://github.com/0x7C2f/BloodShell/commit/e4df47a))
- Add MIT LICENSE, SECURITY.md, and pin Blood toolchain 0.0.26 ([`f5877d9`](https://github.com/0x7C2f/BloodShell/commit/f5877d9))
- Suppress duplicate shell fastfetch via FASTFETCH_RAN=1 on interactive start ([`6fcf27f`](https://github.com/0x7C2f/BloodShell/commit/6fcf27f))
- Add native side-by-side system info splash on startup ([`965048b`](https://github.com/0x7C2f/BloodShell/commit/965048b))
- Set custom Blood palette as the default terminal theme ([`4b94d6d`](https://github.com/0x7C2f/BloodShell/commit/4b94d6d))
- Show crimson ASCII logo on interactive startup ([`5264445`](https://github.com/0x7C2f/BloodShell/commit/5264445))
- Initial release: BloodShell (bs) v0.1.0 ([`07c9b50`](https://github.com/0x7C2f/BloodShell/commit/07c9b50))
