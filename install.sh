#!/usr/bin/env bash
set -euo pipefail

WGPU_VER="v29.0.1.1"
WGPU_PREFIX="$HOME/.local/opt/wgpu-29"
REPO_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BIN_OUT="$HOME/.local/bin/bs"
BIN_ALIAS="$HOME/.local/bin/bloodshell"
DESKTOP_DIR="$HOME/.local/share/applications"
DESKTOP_FILE="$DESKTOP_DIR/bloodshell.desktop"

ensure_wgpu_native() {
  if [[ -f /usr/local/include/webgpu/webgpu.h && -f /usr/local/include/webgpu/wgpu.h ]] \
     || [[ -f /usr/include/webgpu/webgpu.h && -f /usr/include/webgpu/wgpu.h ]]; then
    echo "wgpu-native headers already installed in system include path."
    return 0
  fi

  if [[ ! -f "$WGPU_PREFIX/include/webgpu/webgpu.h" || ! -f "$WGPU_PREFIX/lib/libwgpu_native.so" ]]; then
    echo "Downloading wgpu-native $WGPU_VER..."
    mkdir -p "$WGPU_PREFIX"
    local tmp
    tmp="$(mktemp -d)"
    trap 'rm -rf "$tmp"' RETURN
    curl -fsSL -o "$tmp/wgpu.zip" \
      "https://github.com/gfx-rs/wgpu-native/releases/download/${WGPU_VER}/wgpu-linux-x86_64-release.zip"
    unzip -q -o "$tmp/wgpu.zip" -d "$WGPU_PREFIX"
  fi

  echo "Installing wgpu-native $WGPU_VER into /usr/local (requires sudo)..."
  sudo cp -r "$WGPU_PREFIX/include/webgpu" /usr/local/include/
  sudo cp "$WGPU_PREFIX/lib/libwgpu_native."* /usr/local/lib/
  sudo ldconfig
}

build_bloodshell() {
  cd "$REPO_DIR"
  echo "Locking dependencies..."
  blood pkg lock
  echo "Checking, testing, and linting..."
  blood check
  blood test
  blood lint
  echo "Building $BIN_OUT..."
  mkdir -p "$(dirname "$BIN_OUT")"
  blood build -o "$BIN_OUT"
  ln -sf "$BIN_OUT" "$BIN_ALIAS"
}

install_desktop_entry() {
  mkdir -p "$DESKTOP_DIR"
  cat > "$DESKTOP_FILE" <<EOF
[Desktop Entry]
Type=Application
Name=BloodShell
GenericName=Terminal Emulator
Comment=Native GPU terminal emulator written in Blood
Exec=$BIN_OUT
Icon=utilities-terminal
Terminal=false
Categories=System;TerminalEmulator;
NoDisplay=false
EOF
  if command -v desktop-file-validate >/dev/null 2>&1; then
    desktop-file-validate "$DESKTOP_FILE" || true
  fi
  if command -v update-desktop-database >/dev/null 2>&1; then
    update-desktop-database "$DESKTOP_DIR"
  fi
}

install_default_config() {
  mkdir -p "$HOME/.bs"
  if [[ ! -f "$HOME/.bsrc" ]]; then
    cat > "$HOME/.bsrc" <<'EOF'
# BloodShell configuration (~/.bsrc, or ~/.bs/config)
# shell=/bin/bash
font=FiraCode Nerd Font Mono
theme=blood
width=960
height=600
EOF
  fi
}

ensure_wgpu_native
build_bloodshell
install_default_config
install_desktop_entry

echo "BloodShell installed to $BIN_OUT and registered in $DESKTOP_FILE"
