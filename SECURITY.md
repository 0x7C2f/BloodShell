# Security Policy

## Reporting a Vulnerability

If you find a security issue in BloodShell, please report it privately using
[GitHub Security Advisories](https://github.com/0x7C2f/BloodShell/security/advisories/new)
or by opening a minimal issue if the bug is non-sensitive.

Please include:
- A short description and reproduction steps
- Your OS, compositor (e.g. Hyprland/Wayland), and `blood --version` / `bs --version`

## Scope & Pre-Alpha Note

BloodShell is built on the pre-alpha [Blood](https://blood-lang.org) language (`v0.0.30`) and uses FFI for native Wayland/`wgpu-native` windowing (`ui`, `ui.terminal`) and pseudo-terminal creation (`pty`, `std.os.Libc`). On interactive startup it fetches the latest GitHub release over HTTPS, cached for 24 hours in `~/.bs/update.cache`, to show a version update banner. The `bs update` command runs system tools (`sha256sum`, `curl`, `tar`, `readlink`, `pacman`, `cp`, `chmod`, `mv`) with argument lists and no shell, and verifies the release tarball SHA-256 before installing. It is intended as a desktop terminal emulator and has not undergone a formal security audit.
