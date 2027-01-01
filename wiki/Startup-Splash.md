# Startup Splash

When launched interactively (without `-e` or `-c`), BloodShell renders a native side-by-side splash directly into the terminal pane in pure Blood - no `fastfetch` or subprocesses required.

- **Left column:** crimson truecolor gradient (`#ef4444` → `#dc2626` → `#b91c1c`) ASCII blood-drop logo (plain version stored in `docs/logo.ascii`).
- **Right column:** live system info read directly from Linux files:
  - `<user> @ <host>` (`$USER`, `/etc/hostname`)
  - **VITALS:** `CPU` (`/proc/cpuinfo`), `GPU` (`/sys/class/drm/card*/device/uevent` + `/usr/share/hwdata/pci.ids` or `/usr/share/misc/pci.ids`), `MEMORY` (`/proc/meminfo`)
  - **SYSTEM:** `OS` (`/etc/os-release`), `KERNEL` (`/proc/version`), `WM` (`Hyprland` / `$XDG_CURRENT_DESKTOP`), `SHELL`
  - **SESSION:** `UPTIME` (`/proc/uptime`), `TERM` (`bs 0.2.1`)
  - 8-color Blood palette dot row (`● ● ● ● ● ● ● ●`)

## Avoiding Duplicate `fastfetch`

On interactive launches, BloodShell sets `FASTFETCH_RAN=1` in the spawned shell environment (via `LocalSession.spawn_with_env`) so shell startup scripts that check `FASTFETCH_RAN` do not print a second splash underneath BloodShell's own.
