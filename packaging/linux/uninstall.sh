#!/bin/sh
# Removes SKUNK (use sudo if you installed it with sudo). Your presets in ~/.config/SKUNK are kept.
if [ "$(id -u)" = 0 ]; then
    VST3=/usr/local/lib/vst3; BIN=/usr/local/bin; SHARE=/usr/local/share
else
    VST3="$HOME/.vst3"; BIN="$HOME/.local/bin"; SHARE="$HOME/.local/share"
fi
rm -rf "$VST3/SKUNK.vst3"
rm -f "$BIN/SKUNK" "$SHARE/applications/skunk.desktop" "$SHARE/icons/hicolor/512x512/apps/skunk.png"
echo "SKUNK removed. Presets are kept in ~/.config/SKUNK"
