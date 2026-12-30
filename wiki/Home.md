# BloodShell

[![Listed on blood.so](https://blood.so/badges/0x7c2f--bloodshell.svg)](https://blood.so/project/0x7c2f--bloodshell/?utm_source=github&utm_medium=badge) [![BloodPkg](https://bloodpkg.org/badge/0x7c2f/bloodshell.svg)](https://bloodpkg.org/pkg/0x7c2f/bloodshell/)

**BloodShell** is a minimal native terminal emulator for Wayland and Xorg (Linux) written in [Blood](https://blood-lang.org) (`v0.0.28`), built on the official `ui`, `ui.tokens`, `ui.terminal`, `pty`, and `vt` packages with toggleable CPU (`wl_shm`) and GPU (`wgpu-native` v29) backends.

- **Website:** https://0x7c2f.github.io/bloodshell/
- **Repository:** https://github.com/0x7C2f/bloodshell
- **AUR:** https://aur.archlinux.org/packages/bloodshell-git
- **License:** MIT

## Documentation

- [[Installation]] - AUR, `./install.sh`, manual build, and `wgpu-native` v29 requirements
- [[Configuration]] - `~/.config/bloodshell/config` / `~/.bsrc` / `~/.bs/config`, themes (`blood`, `dark`, `light`), and Nerd Font setup
- [[Scripting-and-CLI]] - `-e`, `-c`, `--cwd`, `--title`, `--config`, `--font`, `--theme`, `--size`, and Hyprland examples
- [[Startup-Splash]] - native ASCII logo, live `/proc` + sysfs/`pci.ids` vitals, and `FASTFETCH_RAN=1`
- [[Security-and-Scanning]] - `blood-scanner` 91/100 (A) breakdown, FFI boundaries, and vulnerability reporting

## Quick Start

```sh
yay -S bloodshell-git   # Arch Linux / CachyOS (AUR)
bs                      # launch interactive terminal
bs --help               # print CLI usage
```
