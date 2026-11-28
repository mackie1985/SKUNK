#!/bin/sh
# Installs SKUNK. Run as your user (installs to ~/.vst3 and ~/.local) or with sudo (system-wide).
set -e
cd "$(dirname "$0")"
if [ "$(id -u)" = 0 ]; then
    VST3=/usr/local/lib/vst3; BIN=/usr/local/bin; SHARE=/usr/local/share
else
    VST3="$HOME/.vst3"; BIN="$HOME/.local/bin"; SHARE="$HOME/.local/share"
fi
mkdir -p "$VST3" "$BIN" "$SHARE/applications" "$SHARE/icons/hicolor/512x512/apps"
rm -rf "$VST3/SKUNK.vst3"
cp -R SKUNK.vst3 "$VST3/"
install -m 755 SKUNK "$BIN/SKUNK"
install -m 644 skunk.png "$SHARE/icons/hicolor/512x512/apps/skunk.png"
cat > "$SHARE/applications/skunk.desktop" <<DESKTOP
[Desktop Entry]
Type=Application
Name=SKUNK
Comment=Guitar amp simulator
Exec=$BIN/SKUNK
Icon=skunk
Categories=AudioVideo;Audio;Music;
Terminal=false
DESKTOP
command -v update-desktop-database >/dev/null 2>&1 && update-desktop-database "$SHARE/applications" >/dev/null 2>&1 || true
echo "SKUNK installed:"
echo "  app   $BIN/SKUNK"
echo "  VST3  $VST3/SKUNK.vst3"
case ":$PATH:" in *":$BIN:"*) ;; *) echo "  note: $BIN is not on your PATH; start SKUNK from the app menu or run $BIN/SKUNK" ;; esac
