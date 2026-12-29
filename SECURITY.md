# Security Policy

## Reporting a Vulnerability

If you find a security issue in BloodShell (`bs`), please report it privately using
[GitHub Security Advisories](https://github.com/0x7C2f/bloodshell/security/advisories/new)
or by opening a minimal issue if the bug is non-sensitive.

Please include:
- A short description and reproduction steps
- Your OS, compositor (e.g. Hyprland/Wayland), and `blood --version` / `bs --version`

## Scope & Pre-Alpha Note

BloodShell is built on the pre-alpha [Blood](https://blood-lang.org) language (`v0.0.26`) and uses FFI for native Wayland/`wgpu-native` windowing (`ui`, `ui.terminal`) and pseudo-terminal creation (`pty`, `std.os.Libc`). It is intended as a desktop terminal emulator and has not undergone a formal security audit.
