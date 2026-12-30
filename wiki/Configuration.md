# Configuration

BloodShell reads the first existing config file in this order:

1. Explicit `--config <path>` (supports `~` and `~/...`; if `<path>` ends with `/`, reads `<path>config`)
2. **`$XDG_CONFIG_HOME/bloodshell/config`** (default **`~/.config/bloodshell/config`**)
3. **`$XDG_CONFIG_HOME/bloodshell/bloodshell.conf`** (default **`~/.config/bloodshell/bloodshell.conf`**)
4. **`~/.bsrc`**
5. **`~/.bs/config`**

Format is plain `key=value` lines. Blank lines and `#` comments are ignored. Boolean values accept `true`/`false`, `1`/`0`, `yes`/`no`, and `on`/`off`.

## Example `~/.config/bloodshell/config`

```ini
# BloodShell configuration (~/.config/bloodshell/config, ~/.bsrc, or ~/.bs/config)
# shell=/bin/bash
# font=FiraCode Nerd Font Mono
# font_size=13
# pad_x=10
# pad_y=8
# cwd=~
# splash=true
# gpu=false
# cursor_shape=block
# cursor_blink=true
# fg=#f4f4f5
# bg=#111113
# cursor=#dc2626
theme=blood
width=960
height=600
```

## Keys

| Key | Description | Default |
|---|---|---|
| `shell` | Shell executable to spawn when `-e` / `-c` are not passed (`builtin` or `bsh` runs the built-in shell) | `$SHELL` (fallback `/bin/sh`) |
| `font` | Primary monospace font family | `FiraCode Nerd Font Mono` |
| `font_size` | Font size in points (`6`–`48`) | `13` |
| `pad_x` | Horizontal padding in logical points (`0`–`64`) | `10` |
| `pad_y` | Vertical padding in logical points (`0`–`64`) | `8` |
| `cwd` | Initial working directory (supports `~` and `~/...`) | `$HOME` (fallback `/`) |
| `theme` | Color theme: `blood`, `dark`, or `light` | `blood` |
| `fg` | Foreground hex color override (6-digit hex, optional `#`) | theme default |
| `bg` | Background hex color override (6-digit hex, optional `#`) | theme default |
| `cursor` | Cursor hex color override (6-digit hex, optional `#`) | theme default |
| `cursor_shape` | Cursor shape: `block`, `bar`, or `underline` | `block` |
| `cursor_blink` | Enable blinking cursor (`true` / `false`) | `true` |
| `splash` | Show native startup splash on interactive launch (`true` / `false`) | `true` |
| `gpu` | Use GPU (`wgpu-native`) renderer instead of CPU `wl_shm` (`true` / `false`) | `false` |
| `font_cache` | Enable `~/.bs/font.cache` lookup (`true` / `false`) | `true` |
| `metrics_cache` | Enable `~/.bs/metrics.cache` lookup (`true` / `false`) | `true` |
| `gpu_cache` | Enable `~/.bs/gpu.cache` lookup (`true` / `false`) | `true` |
| `early_pty` | Spawn shell PTY before opening the window (`true` / `false`) | `true` |
| `width` | Initial window width in logical points (min `200`) | `960` |
| `height` | Initial window height in logical points (min `120`) | `600` |

CLI flags (`--font`, `--font-size`, `--cwd`, `--theme`, `--size`, `--gpu`, `--no-splash`, etc.) override config file values for that launch.

## Live Reloading

BloodShell automatically watches the active config file (following symlinks and detecting newly created or removed higher-priority config files) and live-reloads changes in both the CPU (`wl_shm`) and GPU backends within ~250 ms:

- **Live-reloaded:** `theme`, `fg`, `bg`, `cursor`, `cursor_shape`, `cursor_blink`, `font`, `font_size`, `pad_x`, `pad_y` (with automatic PTY grid resize)
- **Startup-only:** `shell`, `cwd`, `gpu`, `splash`, `width`, `height`, `early_pty`

In the GPU backend, `Ctrl+Shift+R` also triggers an immediate manual reload.

## Themes

- **`blood` (default):** custom high-contrast dark palette applied via `pane.set_custom_theme(...)`
  - Ground `#111113`, foreground `#f4f4f5`
  - Crimson cursor `#dc2626`, selection `#7f1d1d`, active match `#ef4444`, links `#f87171`
- **`dark`:** built-in `ui.terminal.Theme.dark()`
- **`light`:** built-in `ui.terminal.Theme.light()`

## Fonts & Cell Metrics

On Linux, `ui_text_register_face()` only accepts user font slots starting at `ui.FACE_USER` (`16`). BloodShell registers:
- Regular font → `ui.FACE_USER` (`weight: 0`) for `pane.mono_face` and `pane.italic_face`
- Bold font → `ui.FACE_USER + 1` (`weight: 3`) for `pane.bold_face` and `pane.bold_italic_face`

Fallback order: configured `font` → `FiraCode Nerd Font Mono` → `Hack Nerd Font Mono` → `DejaVu Sans Mono`.

After loading the font, BloodShell measures the actual advance width of 16 `M` characters via `win.host_text().line(...)` and line metrics via `win.font_metrics(...)`, then calls `pane.set_metrics(...)` so the cursor aligns with the rendered text without drift.
