![BloodShell banner](docs/banner.jpeg)

# BloodShell

<<<<<<< Updated upstream
[![HOL Blood scan](https://img.shields.io/endpoint?url=https%3A%2F%2Fhol.org%2Fapi%2Fregistry%2Fbadges%2Fblood%2Fawesome-bloodshell)](https://hol.org/registry/blood-lang/awesome-bloodshell/trust?utm_source=hol_marketplace&utm_medium=blood_badge&utm_campaign=blood&utm_content=awesome-bloodshell&utm_term=awesome_blood)

[![Listed on blood.so](https://blood.so/badges/0x7c2f--bloodshell.svg)](https://blood.so/project/0x7c2f--bloodshell/?utm_source=github&utm_medium=badge) [![BloodPkg](https://bloodpkg.org/badge/0x7c2f/bloodshell.svg)](https://bloodpkg.org/pkg/0x7c2f/bloodshell/)
=======
[![Listed on blood.so](https://blood.so/badges/0x7c2f--bloodshell.svg)](https://blood.so/project/0x7c2f--bloodshell/?utm_source=github&utm_medium=badge) [![BloodPkg](https://bloodpkg.org/badge/0x7c2f/bloodshell.svg)](https://bloodpkg.org/pkg/0x7c2f/bloodshell/) [![Written in Blood](https://awesome-blood.com/badges/written-in-blood.svg)](https://awesome-blood.com/)
>>>>>>> Stashed changes

A minimal native terminal emulator written in [Blood](https://blood-lang.org), built on the official `ui`, `ui.tokens`, `ui.terminal`, `pty`, and `vt` packages.

**Website:** https://0x7c2f.github.io/BloodShell/ · **Docs:** https://github.com/0x7C2f/BloodShell/wiki

## Features

- Native Wayland (`wl_shm` default) with automatic X11 fallback and toggleable `wgpu-native` v29 GPU rendering (`gpu=true` / `--gpu`)
- Non-blocking PTY spawning, truecolor VT emulation, keyboard/mouse/IME input, clipboard, resize, and title updates
- HarfBuzz text shaping with code ligatures and Nerd Font Mono fallback (`FiraCode` → `Hack` → `DejaVu Sans Mono`)
- Scriptable CLI (`-e`, `-c`, `--cwd`, `--title`, `--config`, `--font`, `--theme`, `--size`)
- Daily cached update banner on interactive startup (`~/.bs/update.cache`)

## Install

Requires Linux (`x86_64` / `aarch64`), Blood `0.0.28`+, Clang, `wgpu-native` v29, and Wayland/XCB/`xkbcommon`/FreeType/HarfBuzz/Fontconfig dev packages - see [Installation](wiki/Installation.md) for manual builds and troubleshooting.

```sh
# Arch Linux / CachyOS (AUR)
yay -S bloodshell-git

# One-step install script (downloads wgpu-native v29, builds ~/.local/bin/bs)
git clone https://github.com/0x7C2f/BloodShell.git
cd BloodShell
./install.sh
```

## Usage

```sh
bs                                  # interactive terminal
bs -e htop                          # run a program instead of $SHELL
bs -c "echo hello && sleep 2"       # run a command via shell -c
bs --theme blood --size 1280x720    # override theme & initial size
bs --config ~/.bs/alt.conf          # alternate config file
```

Full flag list and Hyprland keybindings → [Scripting & CLI](wiki/Scripting-and-CLI.md).

## Configuration

BloodShell reads the first existing config in order: `--config <path>`, `$XDG_CONFIG_HOME/bloodshell/config` (`~/.config/bloodshell/config`), `bloodshell.conf`, `~/.bsrc`, then `~/.bs/config`. Changes live-reload every ~250 ms in both backends (`Ctrl+Shift+R` manually reloads in GPU mode).

```ini
# shell=/bin/bash
font=FiraCode Nerd Font Mono
font_size=13
theme=blood
width=960
height=600
```

All keys, color overrides, and live-reload details → [Configuration](wiki/Configuration.md).

## Documentation

- [Installation](wiki/Installation.md) - AUR, `./install.sh`, manual build, and `wgpu-native` v29 requirements
- [Configuration](wiki/Configuration.md) - config lookup order, live reloading, themes, and Nerd Font setup
- [Scripting & CLI](wiki/Scripting-and-CLI.md) - CLI flags, examples, and Hyprland keybindings
- [Startup Splash](wiki/Startup-Splash.md) - ASCII logo, live `/proc` + sysfs/`pci.ids` vitals, and `FASTFETCH_RAN=1`
- [Security & Scanning](wiki/Security-and-Scanning.md) - `blood-scanner` score, FFI boundaries, update check, and reporting

## License

[MIT](LICENSE)
