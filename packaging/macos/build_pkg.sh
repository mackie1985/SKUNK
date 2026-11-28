#!/bin/bash
# Usage: build_pkg.sh <artefacts dir (…/Release)> <version e.g. 1.0.0> <output .pkg> <repo root>
set -euo pipefail
ART="$1"; VER="$2"; OUT="$3"; ROOT="$4"
HERE="$(cd "$(dirname "$0")" && pwd)"
WORK="$(mktemp -d)"
chmod 755 "$HERE/scripts/postinstall"   # the executable bit is lost when files are uploaded through the browser
mkdir -p "$WORK/comps" "$WORK/res"

component() { # id bundle install-location pkgname [scripts]
    local id="$1" bundle="$2" loc="$3" name="$4" scripts="${5:-}"
    local root="$WORK/root_$name"
    mkdir -p "$root"
    ditto "$bundle" "$root/$(basename "$bundle")"
    # Never let Installer "relocate" the update to an old copy found elsewhere on the disk.
    pkgbuild --analyze --root "$root" "$WORK/$name.plist"
    python3 - "$WORK/$name.plist" <<'PY'
import plistlib, sys
p = sys.argv[1]
d = plistlib.load(open(p, 'rb'))
for e in d:
    e['BundleIsRelocatable'] = False
    e['BundleOverwriteAction'] = 'upgrade'
plistlib.dump(d, open(p, 'wb'))
PY
    local extra=()
    [ -n "$scripts" ] && extra=(--scripts "$scripts")
    pkgbuild --root "$root" --component-plist "$WORK/$name.plist" --identifier "$id" --version "$VER" \
             --install-location "$loc" ${extra[@]+"${extra[@]}"} "$WORK/comps/$name.pkg"
}

component com.skunkaudio.skunk.app  "$ART/Standalone/SKUNK.app"  /Applications                       app
component com.skunkaudio.skunk.vst3 "$ART/VST3/SKUNK.vst3"       /Library/Audio/Plug-Ins/VST3       vst3
component com.skunkaudio.skunk.au   "$ART/AU/SKUNK.component"    /Library/Audio/Plug-Ins/Components au "$HERE/scripts"

cp "$ROOT/LICENSE.md" "$WORK/res/LICENSE.txt"
cp "$HERE/welcome.txt" "$WORK/res/welcome.txt"
sed "s/__VERSION__/$VER/g" "$HERE/distribution.xml" > "$WORK/distribution.xml"
productbuild --distribution "$WORK/distribution.xml" --resources "$WORK/res" --package-path "$WORK/comps" "$OUT"
rm -rf "$WORK"
echo "built $OUT"
