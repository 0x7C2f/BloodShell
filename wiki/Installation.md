# Installation

## Requirements (Linux)

- [Blood](https://blood-lang.org) compiler (`0.0.30`+)
- `clang` and a Vulkan driver
- `wgpu-native` v29 (`webgpu/webgpu.h`, `webgpu/wgpu.h`, `libwgpu_native.so`)
- Development packages for Wayland, XCB, `xkbcommon`, FreeType, HarfBuzz, and Fontconfig
- Optional: a Nerd Font Mono family (e.g. `FiraCode Nerd Font Mono`, `Hack Nerd Font Mono`) for prompt/file icons

## Arch Linux / CachyOS (AUR)

**Prebuilt binary:**

```sh
yay -S bloodshell-bin
```

Package page: https://aur.archlinux.org/packages/bloodshell-bin

**Build from git:**

```sh
yay -S bloodshell-git
```

Package page: https://aur.archlinux.org/packages/bloodshell-git

> Building `bloodshell-git` requires the `blood` compiler (`0.0.30`+) on `PATH`. Blood does **not** have an official Arch or AUR package, though there is a community-maintained AUR package: [`blood-lang`](https://aur.archlinux.org/packages/blood-lang) (`0.0.30`). Note that `blood-bin` on the AUR is an unrelated project.

## Install Script

```sh
git clone https://github.com/0x7C2f/BloodShell.git
cd BloodShell
./install.sh
```

What `install.sh` does:
1. Checks for `blood` and `clang` on `PATH`.
2. Detects architecture (`x86_64` or `aarch64`) and installs `wgpu-native` `v29.0.1.1` into `/usr/local/include/webgpu/` and `/usr/local/lib/` with `sudo` + `ldconfig` (skipped if headers are already in `/usr/local` or `/usr`).
3. Runs `blood pkg lock`, `blood check`, `blood test`, and `blood lint`.
4. Builds `~/.local/bin/bs` and creates a `~/.local/bin/bloodshell` symlink.
5. Creates `~/.bs/` and a starter `~/.config/bloodshell/config` if no config file exists yet (`~/.config/bloodshell/config`, `~/.bsrc`, or `~/.bs/config`).
6. Registers `~/.local/share/applications/bloodshell.desktop` and refreshes the desktop database when available.
7. Warns if `~/.local/bin` is not on your `PATH`.

## Manual Build

```sh
blood pkg lock
blood check
blood test
blood lint
blood build -o ~/.local/bin/bs
```

## Troubleshooting

- **`built without the wgpu-native v29 renderer`** - ensure `webgpu/webgpu.h` and `webgpu/wgpu.h` are installed in `/usr/local/include/webgpu/` or `/usr/include/webgpu/` and `libwgpu_native.so` is in `/usr/local/lib/` (then run `sudo ldconfig`). Blood `0.0.30` refuses external-package C headers outside system include paths.
- **Icons render as boxes (`▯`)** - install a Nerd Font Mono family (e.g. `ttf-firacode-nerd` or `ttf-hack-nerd`) and confirm it with `fc-list :mono family`.
