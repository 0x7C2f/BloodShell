# Scripting & CLI

## Usage

```sh
bs [options]
bs -e <program> [args...]
bs -c <shell-command>
```

## Options

| Flag | Description |
|---|---|
| `-e`, `--command <prog> [args...]` | Run `<prog>` with remaining arguments instead of `$SHELL` |
| `-c <command>` | Run `<command>` via `<shell> -c <command>` |
| `--cwd <dir>` | Initial working directory (supports `~` and `~/...`) |
| `--title <title>` | Initial window title |
| `--config <path>` | Alternate config file or directory ending in `/` (supports `~` and `~/...`; default: `~/.config/bloodshell/config`, `~/.bsrc`, or `~/.bs/config`) |
| `--font <name>` | Override primary monospace font family |
| `--font-size <pt>` | Override font size in points (`6`–`48`, default `13`) |
| `--shell` | Run the built-in Blood shell (`bsh`) in this terminal |
| `--no-splash` | Disable native startup splash |
| `--gpu` | Use GPU (`wgpu-native`/Vulkan) renderer |
| `--no-gpu`, `--cpu` | Use CPU (`wl_shm` on Wayland, X11 fallback) renderer (default) |
| `--no-font-cache` | Disable `~/.bs/font.cache` lookup |
| `--no-metrics-cache` | Disable `~/.bs/metrics.cache` lookup |
| `--no-gpu-cache` | Disable `~/.bs/gpu.cache` lookup |
| `--no-early-pty` | Open window before spawning shell PTY |
| `--theme <blood\|dark\|light>` | Override color theme (`blood`, `dark`, or `light`) |
| `--size <WxH>` | Override initial window size in logical points (e.g. `1280x720`) |
| `-V`, `--version` | Print `bs 0.1.0` and exit `0` |
| `-h`, `--help` | Print usage help and exit `0` |

## Examples

```sh
# Open htop directly
bs -e htop

# Run a quick shell command
bs -c "echo hello && sleep 2"

# Open a dev window in a specific directory with a custom title and size
bs --cwd ~/projects --title Dev --theme blood --size 1280x720

# Use a separate config file
bs --config ~/.bs/alt.conf
```

The native startup splash is automatically skipped whenever `-e` or `-c` is used so scripted output stays clean.

## Hyprland Keybindings

In `~/.config/hypr/hyprland.lua`:

```lua
hl.bind("SUPER + Return",  hl.dsp.exec_cmd("/home/<user>/.local/bin/bs"))
hl.bind("SUPER + ALT + E", hl.dsp.exec_cmd("/home/<user>/.local/bin/bs -e yazi"))
```
