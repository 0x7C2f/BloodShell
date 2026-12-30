# Security & Scanning

## Blood Scanner Score

BloodShell runs [`hashgraph-online/blood-scanner`](https://github.com/hashgraph-online/blood-scanner) on every push and pull request.

Latest score on `2624180`: **`91/100 (A)`**

| Category | Score |
|---|---|
| Security behaviour | **49 / 49** |
| Package conformance | **21 / 21** |
| Source & dependency provenance | **13 / 13** |
| Transparency | **10 / 10** |
| Authority & native boundary | **10 / 21** |

## Why the Remaining 7 Findings Exist

BloodShell uses **zero** `std.sys.Process` subprocess calls (all startup splash data is read via `std.sys.Fs` and `std.sys.Env`). The remaining 7 medium findings are inherent to building a native GPU terminal emulator on Blood `v0.0.28`:

- **`FFI_DEP` ×3 (`ui`, `ui.terminal`, `pty`)** - native Wayland/Xorg/`wgpu-native` windowing, terminal rendering, and pseudo-terminal creation require `allow_ffi: true`.
- **`LIBC_BYPASS` ×3 & `FFI_SELF`** - `ui.terminal.LocalSession` (backed by `pty.PtySys`) requires `std.os.Libc` to be declared in `package.blood` and provided by `main`.

In addition, `update.blood` uses the `http` and `tls` packages on interactive startup to fetch the latest GitHub release over HTTPS (cached for 24 hours in `~/.bs/update.cache`).

## Reporting Vulnerabilities

See [`SECURITY.md`](https://github.com/0x7C2f/BloodShell/blob/main/SECURITY.md) - please report security issues privately via [GitHub Security Advisories](https://github.com/0x7C2f/BloodShell/security/advisories/new).
