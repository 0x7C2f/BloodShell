![BloodShell banner](docs/banner.jpeg)

# BloodShell

[![Listed on blood.so](https://blood.so/badges/0x7c2f--bloodshell.svg)](https://blood.so/project/0x7c2f--bloodshell/?utm_source=github&utm_medium=badge) [![BloodPkg](https://bloodpkg.org/badge/0x7c2f/bloodshell.svg)](https://bloodpkg.org/pkg/0x7c2f/bloodshell/)

A minimal native GPU terminal emulator written in [Blood](https://blood-lang.org), built on the official `ui`, `ui.tokens`, `ui.terminal`, `pty`, and `vt` packages.

**Website:** https://0x7c2f.github.io/BloodShell/ · **Docs:** https://github.com/0x7C2f/BloodShell/wiki

## Features

- Native Wayland / Xorg (Linux) support: fast CPU `wl_shm` renderer on Wayland (default) with automatic X11 fallback and toggleable `wgpu-native` v29 GPU rendering (`gpu=true` / `--gpu`)
- Non-blocking PTY spawning (`$SHELL` in `$HOME`, fallback `/bin/sh` in `/`)
- Truecolor VT emulation, HarfBuzz text shaping with FiraCode code ligatures, keyboard/mouse/IME input, clipboard copy/paste, window resize, and title updates
- Nerd Font Mono fallback chain (`FiraCode Nerd Font Mono` → `Hack Nerd Font Mono` → `DejaVu Sans Mono`)
- Config via `~/.config/bloodshell/config` (or `$XDG_CONFIG_HOME/bloodshell/config`) or legacy `~/.bsrc` / `~/.bs/config`
- Scriptable CLI (`-e`, `-c`, `--cwd`, `--title`, `--config`, `--font`, `--theme`, `--size`)
- Startup update banner when a newer GitHub release exists (checked once per day; cached in `~/.bs/update.cache`)

## Requirements (Linux x86_64)

- [Blood](https://blood-lang.org) compiler (`0.0.28`+)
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
git clone https://github.com/0x7C2f/BloodShell.git
cd BloodShell
./install.sh
```

`install.sh` will:
1. Download and install `wgpu-native` v29.0.1.1 into `/usr/local` (with `sudo` + `ldconfig`, skipped if already present).
2. Lock dependencies, run `blood check`, `blood test`, `blood lint`, and build `~/.local/bin/bs` (with a `bloodshell` symlink).
3. Create `~/.bs/` and a starter `~/.config/bloodshell/config` if no config file exists yet (`~/.config/bloodshell/config`, `~/.bsrc`, or `~/.bs/config`).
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

BloodShell reads the first existing config file in this order:

1. Explicit `--config <path>` (appends `config` if `<path>` ends with `/`)
2. `$XDG_CONFIG_HOME/bloodshell/config` (default `~/.config/bloodshell/config`)
3. `$XDG_CONFIG_HOME/bloodshell/bloodshell.conf` (default `~/.config/bloodshell/bloodshell.conf`)
4. `~/.bsrc`
5. `~/.bs/config`

BloodShell automatically live-reloads config changes on disk (~250 ms polling, including symlink targets and newly created higher-priority config files) in both the CPU (`wl_shm`) and GPU backends, updating theme, colors, cursor, font, font size, and padding without restarting. You can also trigger a manual reload in the GPU backend with `Ctrl+Shift+R`.

```ini
# BloodShell configuration (~/.config/bloodshell/config, ~/.bsrc, or ~/.bs/config)
# shell=/bin/bash
font=FiraCode Nerd Font Mono
font_size=13
theme=blood
width=960
height=600
```

| Key | Description | Default |
|---|---|---|
| `shell` | Shell executable to spawn (`builtin` / `bsh` for built-in shell) | `$SHELL` (fallback `/bin/sh`) |
| `font` | Primary monospace font family | `FiraCode Nerd Font Mono` |
| `font_size` | Font size in points (`6`–`48`) | `13` |
| `pad_x`, `pad_y` | Horizontal / vertical padding in logical points (`0`–`64`) | `10`, `8` |
| `cwd` | Initial working directory (supports `~` and `~/...`) | `$HOME` (fallback `/`) |
| `theme` | Color theme (`blood`, `dark`, or `light`) | `blood` |
| `fg`, `bg`, `cursor` | Hex color overrides (e.g. `#f4f4f5`, `#111113`, `#dc2626`) | theme default |
| `cursor_shape` | Cursor shape (`block`, `bar`, or `underline`) | `block` |
| `cursor_blink` | Enable blinking cursor (`true` / `false`) | `true` |
| `splash` | Show native startup splash (`true` / `false`) | `true` |
| `gpu` | Use GPU (`wgpu-native`) renderer instead of CPU `wl_shm` | `false` |
| `font_cache`, `metrics_cache`, `gpu_cache` | Enable `~/.bs/*.cache` lookups (`true` / `false`) | `true` |
| `early_pty` | Spawn shell PTY before opening the window (`true` / `false`) | `true` |
| `width` | Initial window width (logical pt, min `200`) | `960` |
| `height` | Initial window height (logical pt, min `120`) | `600` |

## Documentation

- [Installation](wiki/Installation.md) - AUR, `./install.sh`, manual build, and `wgpu-native` v29 requirements
- [Configuration](wiki/Configuration.md) - `~/.config/bloodshell/config` / `~/.bsrc` / `~/.bs/config`, live reloading, themes, and Nerd Font setup
- [Scripting & CLI](wiki/Scripting-and-CLI.md) - `-e`, `-c`, `--cwd`, `--title`, `--config`, `--font`, `--theme`, `--size`, and Hyprland examples
- [Startup Splash](wiki/Startup-Splash.md) - native ASCII logo, live `/proc` + sysfs/`pci.ids` vitals, and `FASTFETCH_RAN=1`
- [Security & Scanning](wiki/Security-and-Scanning.md) - `blood-scanner` 91/100 (A) breakdown, FFI boundaries, and vulnerability reporting

## Repository Layout

```text
.
├── main.blood                          # Window loop, PTY I/O, font metrics & hot reload
├── shm_backend.blood                   # Wayland wl_shm renderer & X11 fallback
├── shell.blood                         # Built-in shell, pipelines, jobs & history
├── config.blood                        # BsConfig, XDG/.bsrc parser, CLI flags & hex parsing
├── theme.blood                         # Blood palette, theme resolver & cursor sequences
├── splash.blood                        # ASCII logo & native /proc + sysfs/pci.ids splash
├── update.blood                        # Version constant & cached GitHub release update banner
├── package.blood / package.lock        # Blood manifest and locked dependencies
├── install.sh                          # One-step Linux installer (binary, icon, desktop entry)
├── native/                             # Wayland/X11 and shell helper C sources
├── .github/workflows/                  # Changelog, wiki, release, tagging & scan automation
├── docs/
│   ├── banner.jpeg                     # Project banner
│   ├── index.html                      # GitHub Pages site
│   ├── wiki.html                       # On-site Wiki viewer (sidebar layout)
│   ├── changelog.html                  # On-site Changelog viewer
│   ├── logo.ascii                      # Startup ASCII logo
│   └── logo.jpeg                       # Project logo
├── wiki/                               # Wiki Markdown sources (synced to docs/wiki.html & GitHub Wiki; README.md is Home)
└── packaging/aur/
    ├── bloodshell-bin/                 # Prebuilt binary AUR package
    └── bloodshell-git/                 # Arch Linux AUR build script
```

## License

[MIT](LICENSE)
