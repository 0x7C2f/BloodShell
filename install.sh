#!/usr/bin/env bash
set -euo pipefail

WGPU_VER="v29.0.1.1"
WGPU_PREFIX="$HOME/.local/opt/wgpu-29"
REPO_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BIN_OUT="$HOME/.local/bin/bs"
BIN_ALIAS="$HOME/.local/bin/bloodshell"
DESKTOP_DIR="$HOME/.local/share/applications"
DESKTOP_FILE="$DESKTOP_DIR/bloodshell.desktop"

check_prereqs() {
	local missing=0
	for cmd in blood clang; do
		if ! command -v "$cmd" >/dev/null 2>&1; then
			echo "error: required command '$cmd' not found on PATH" >&2
			missing=1
		fi
	done
	if [[ "$missing" -ne 0 ]]; then
		echo "Install the Blood compiler (https://blood-lang.org) and Clang, then re-run ./install.sh." >&2
		exit 1
	fi
}

wgpu_archive_name() {
	case "$(uname -m)" in
	x86_64) echo "wgpu-linux-x86_64-release.zip" ;;
	aarch64) echo "wgpu-linux-aarch64-release.zip" ;;
	*)
		echo "error: unsupported architecture '$(uname -m)' for prebuilt wgpu-native" >&2
		exit 1
		;;
	esac
}

ensure_wgpu_native() {
	if [[ -f /usr/local/include/webgpu/webgpu.h && -f /usr/local/include/webgpu/wgpu.h ]] ||
		[[ -f /usr/include/webgpu/webgpu.h && -f /usr/include/webgpu/wgpu.h ]]; then
		echo "wgpu-native headers already installed in system include path."
		return 0
	fi

	if [[ ! -f "$WGPU_PREFIX/include/webgpu/webgpu.h" || ! -f "$WGPU_PREFIX/lib/libwgpu_native.so" ]]; then
		for cmd in curl unzip; do
			if ! command -v "$cmd" >/dev/null 2>&1; then
				echo "error: '$cmd' is required to download wgpu-native" >&2
				exit 1
			fi
		done
		local archive
		archive="$(wgpu_archive_name)"
		echo "Downloading wgpu-native $WGPU_VER ($archive)..."
		mkdir -p "$WGPU_PREFIX"
		local tmp
		tmp="$(mktemp -d)"
		if ! curl -fsSL -o "$tmp/wgpu.zip" \
			"https://github.com/gfx-rs/wgpu-native/releases/download/${WGPU_VER}/${archive}"; then
			rm -rf "$tmp"
			echo "error: failed to download wgpu-native $WGPU_VER" >&2
			exit 1
		fi
		unzip -q -o "$tmp/wgpu.zip" -d "$WGPU_PREFIX"
		rm -rf "$tmp"
	fi

	if ! command -v sudo >/dev/null 2>&1; then
		echo "error: 'sudo' is required to install wgpu-native into /usr/local" >&2
		exit 1
	fi
	echo "Installing wgpu-native $WGPU_VER into /usr/local (requires sudo)..."
	sudo mkdir -p /usr/local/include /usr/local/lib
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
	local icon_val="utilities-terminal"
	if [[ -f "$REPO_DIR/docs/logo.jpeg" ]]; then
		local icon_dir="$HOME/.local/share/icons/hicolor/256x256/apps"
		mkdir -p "$icon_dir"
		cp "$REPO_DIR/docs/logo.jpeg" "$icon_dir/bloodshell.jpg"
		icon_val="$icon_dir/bloodshell.jpg"
	fi
	mkdir -p "$DESKTOP_DIR"
	cat >"$DESKTOP_FILE" <<EOF
[Desktop Entry]
Type=Application
Name=BloodShell
GenericName=Terminal Emulator
Comment=Native GPU terminal emulator written in Blood
Exec=$BIN_OUT
Icon=$icon_val
Terminal=false
Categories=System;TerminalEmulator;
StartupWMClass=BloodShell
NoDisplay=false
EOF
	if command -v desktop-file-validate >/dev/null 2>&1; then
		desktop-file-validate "$DESKTOP_FILE" || true
	fi
	if command -v update-desktop-database >/dev/null 2>&1; then
		update-desktop-database "$DESKTOP_DIR"
	fi
}

write_starter_config() {
	cat <<'EOF'
# BloodShell configuration (preferred: ~/.config/bloodshell/config; legacy: ~/.bsrc)
# shell=/bin/bash
# font=FiraCode Nerd Font Mono
# font_size=13
# pad_x=10
# pad_y=8
# cwd=~
# splash=true
# cursor_shape=block
# cursor_blink=true
# fg=#f4f4f5
# bg=#111113
# cursor=#dc2626
theme=blood
width=960
height=600
EOF
}

install_default_config() {
	local xdg_base="$HOME/.config"
	if [[ -n "${XDG_CONFIG_HOME:-}" && "${XDG_CONFIG_HOME}" == /* ]]; then
		xdg_base="$XDG_CONFIG_HOME"
	fi
	local cfg_dir="$xdg_base/bloodshell"
	mkdir -p "$HOME/.bs" "$cfg_dir"
	if [[ ! -f "$cfg_dir/config" && ! -f "$cfg_dir/bloodshell.conf" && ! -f "$HOME/.bsrc" && ! -f "$HOME/.bs/config" ]]; then
		write_starter_config >"$cfg_dir/config"
	fi
}

check_prereqs
ensure_wgpu_native
build_bloodshell
install_default_config
install_desktop_entry

echo "BloodShell installed to $BIN_OUT and registered in $DESKTOP_FILE"
case ":$PATH:" in
*":$HOME/.local/bin:"*) ;;
*) echo "Note: add \$HOME/.local/bin to your PATH to run 'bs' directly." ;;
esac
