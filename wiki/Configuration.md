# Configuration

BloodShell reads **`~/.bsrc`** first, falling back to **`~/.bs/config`**. You can also pass an explicit file with `--config <path>`.

Format is plain `key=value` lines. Blank lines and `#` comments are ignored.

## Example `~/.bsrc`

```ini
# BloodShell configuration (~/.bsrc, or ~/.bs/config)
# shell=/bin/bash
# font=FiraCode Nerd Font Mono
# cwd=~
theme=blood
width=960
height=600
```

## Keys

| Key | Description | Default |
|---|---|---|
| `shell` | Shell executable to spawn when `-e` / `-c` are not passed | `$SHELL` (fallback `/bin/sh`) |
| `font` | Primary monospace font family | `FiraCode Nerd Font Mono` |
| `cwd` | Initial working directory (supports `~` and `~/...`) | `$HOME` (fallback `/`) |
| `theme` | Color theme: `blood`, `dark`, or `light` | `blood` |
| `width` | Initial window width in logical points (min `200`) | `960` |
| `height` | Initial window height in logical points (min `120`) | `600` |

CLI flags (`--font`, `--cwd`, `--theme`, `--size`, etc.) override config file values for that launch.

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
