![BloodShell banner](docs/banner.jpeg)

# BloodShell

[![Listed on blood.so](https://blood.so/badges/0x7c2f--bloodshell.svg)](https://blood.so/project/0x7c2f--bloodshell/?utm_source=github&utm_medium=badge)
[![BloodPkg](https://bloodpkg.org/badge/0x7c2f/bloodshell.svg)](https://bloodpkg.org/pkg/0x7c2f/bloodshell/)

A minimal native GPU terminal emulator written in [Blood](https://blood-lang.org), built on the official `ui`, `ui.tokens`, `ui.terminal`, `pty`, and `vt` packages.

**Website:** https://0x7c2f.github.io/bloodshell/ · **Docs:** https://github.com/0x7C2f/bloodshell/wiki

## Features

- Native Wayland / Xorg (Linux) support: fast CPU `wl_shm` renderer on Wayland (default) with automatic X11 fallback and toggleable `wgpu-native` v29 GPU rendering (`gpu=true` / `--gpu`)
- Non-blocking PTY spawning (`$SHELL` in `$HOME`, fallback `/bin/sh` in `/`)
- Truecolor VT emulation, keyboard/mouse/IME input, clipboard copy/paste, window resize, and title updates
- Nerd Font Mono fallback chain (`FiraCode Nerd Font Mono` → `Hack Nerd Font Mono` → `DejaVu Sans Mono`)
- Simple dotfile config (`~/.bsrc` or `~/.bs/config`)
- Scriptable CLI (`-e`, `-c`, `--cwd`, `--title`, `--config`, `--font`, `--theme`, `--size`)

## Requirements (Linux x86_64)

- [Blood](https://blood-lang.org) compiler (`0.0.26`+)
- Clang and a Vulkan driver
- `wgpu-native` v29 (`webgpu/webgpu.h`, `webgpu/wgpu.h`, `libwgpu_native.so`)
- Development packages for Wayland, XCB, `xkbcommon`, FreeType, HarfBuzz, and Fontconfig

## Install

### Arch Linux / CachyOS (AUR)

```sh
yay -S bloodshell-git
```

Package page: https://aur.archlinux.org/packages/bloodshell-git

> Requires the `blood` compiler on `PATH` during build (`blood` is not currently packaged on the AUR).

### Install Script

```sh
git clone https://github.com/0x7C2f/bloodshell.git
cd bloodshell
./install.sh
```

`install.sh` will:
1. Download and install `wgpu-native` v29.0.1.1 into `/usr/local` (with `sudo` + `ldconfig`, skipped if already present).
2. Lock dependencies, run `blood check`, `blood test`, `blood lint`, and build `~/.local/bin/bs` (with a `bloodshell` symlink).
3. Create `~/.bs/` and a starter `~/.bsrc` if one does not exist.
4. Register `~/.local/share/applications/bloodshell.desktop`.

### Manual Build

```sh
blood pkg lock
blood check
blood test
blood lint
blood build -o ~/.local/bin/bs
```

## Usage & Scripting

Launch interactively with:

```sh
bs
```

Or pass flags for scripts, keybindings, and launchers:

```sh
bs -e htop                        # run a program instead of $SHELL
bs -c "echo hello && sleep 2"     # run a command via shell -c
bs --cwd ~/projects --title Dev   # custom working dir & window title
bs --theme blood --size 1280x720  # override theme & initial size
bs --font "Hack Nerd Font Mono"   # override primary monospace font
bs --config ~/.bs/alt.conf        # alternate config file
bs --version                      # print version and exit
bs --help                         # print usage and exit
```

## Configuration

BloodShell reads `~/.bsrc` first, falling back to `~/.bs/config` (override with `--config <path>`):

```ini
# BloodShell configuration (~/.bsrc, or ~/.bs/config)
# shell=/bin/bash
font=FiraCode Nerd Font Mono
theme=blood
width=960
height=600
```

| Key | Description | Default |
|---|---|---|
| `shell` | Shell executable to spawn | `$SHELL` (fallback `/bin/sh`) |
| `font` | Primary monospace font family | `FiraCode Nerd Font Mono` |
| `theme` | Color theme (`blood`, `dark`, or `light`) | `blood` |
| `width` | Initial window width (logical pt, min `200`) | `960` |
| `height` | Initial window height (logical pt, min `120`) | `600` |

## Repository Layout

```text
.
├── main.blood                          # Window loop, PTY I/O, font metrics & hot reload
├── config.blood                        # BsConfig, .bsrc parser, CLI flags & hex parsing
├── theme.blood                         # Blood palette, theme resolver & cursor sequences
├── splash.blood                        # ASCII logo & native /proc + sysfs/pci.ids splash
├── package.blood / package.lock        # Blood manifest and locked dependencies
├── install.sh                          # One-step Linux installer (binary, icon, desktop entry)
├── scripts/
│   ├── gen-changelog.py                # Product-only changelog generator
│   └── gen-wiki.py                     # Rebuilds docs/wiki.html from wiki/*.md
├── docs/
│   ├── banner.jpeg                     # Project banner
│   ├── index.html                      # GitHub Pages site
│   ├── wiki.html                       # On-site Wiki viewer (sidebar layout)
│   ├── changelog.html                  # On-site Changelog viewer
│   ├── logo.ascii                      # Startup ASCII logo
│   └── logo.jpeg                       # Project logo
└── packaging/aur/bloodshell-git/
    ├── PKGBUILD                        # Arch Linux AUR build script
    └── .SRCINFO                        # Generated AUR metadata
```

## License

[MIT](LICENSE)
