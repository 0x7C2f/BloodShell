# Security & Scanning

## Blood Scanner Score

BloodShell runs [`hashgraph-online/blood-scanner`](https://github.com/hashgraph-online/blood-scanner) on every push and pull request.

Latest score: **`88/100 (B)`** (gate: Clear)

| Category | Score |
|---|---|
| Security behaviour | 44 / 51 |
| Package conformance | 21 / 21 |
| Source & dependency provenance | 13 / 13 |
| Transparency | 10 / 10 |
| Authority and native boundary | 10 / 21 |

## Why the Remaining 20 Findings Exist

All 20 medium findings are accepted in `accepted.toml` and explained here:

- **`FFI_DEP` ×4 (`ui`, `ui.terminal`, `pty`, `tls.awslc`)** - native Wayland/Xorg/`wgpu-native` windowing, terminal rendering, pseudo-terminal creation, and TLS need `allow_ffi: true`.
- **`FFI_SELF`** - `native/bs_wl.c` and `native/bs_sh.c` provide Wayland windowing, font rendering, and the built-in shell.
- **`LIBC_BYPASS` ×4** - `ui.terminal.LocalSession` and `pty.PtySys` require `std.os.Libc` to be declared in `package.blood` and provided by `main` and `shm_backend.blood`.
- **`UNAUDITED_CRYPTO_DEP` (`tls`)** - `update.blood` uses the official Blood `http` and `tls` packages for the HTTPS release check and banner (cached for 24 hours in `~/.bs/update.cache`). It protects no user data.
- **`PROCESS_EXEC` ×10 (`update.blood`)** - `bs update` runs system tools (`sha256sum`, `curl`, `tar`, `readlink`, `pacman`, `cp`, `chmod`, `mv`) with argument lists and no shell. Release tags from the GitHub API are checked to contain only safe characters before use in paths or URLs.

## Run the Scanner Locally

Download the release file for your system from the [releases page](https://github.com/hashgraph-online/blood-scanner/releases) and install it:

```sh
gh release download v0.19.0 --repo hashgraph-online/blood-scanner --pattern blood-scanner-linux-x86_64
install -m 755 blood-scanner-linux-x86_64 ~/.local/bin/blood-scanner
```

The project has a `.blood-scanner.toml` with limits: minimum score `80`, and fail on a `high` or `critical` finding. Run the scanner with that file:

```sh
blood-scanner scan . --config .blood-scanner.toml
```

Use `--trust-project-config` instead of `--config` to read `.blood-scanner.toml` from the project folder. Flags on the command line override the file. Use `--format json` or `--format markdown` for other report types.

## Reporting Vulnerabilities

See [`SECURITY.md`](https://github.com/0x7C2f/bloodshell/blob/main/SECURITY.md) - please report security issues privately via [GitHub Security Advisories](https://github.com/0x7C2f/bloodshell/security/advisories/new).
