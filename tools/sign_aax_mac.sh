#!/bin/bash
# Signs a macOS SKUNK.aaxplugin with PACE wraptool so regular Pro Tools loads it.
#
# Usage:  tools/sign_aax_mac.sh path/to/SKUNK.aaxplugin [--password]
#         --password asks for the PACE account password (needed once: wraptool then keeps it
#         in the macOS keychain).
#
# Needs, on the signing Mac:
#  - the iLok certified for signing (iLok License Manager > Synchronize) plugged in
#  - wraptool (PACE Eden SDK Lite) on the PATH, or at its default install location
#  - ~/.skunk_signing (NEVER commit it), with three lines:
#        PACE_ACCOUNT=your iLok / PACE account
#        PACE_WCGUID=the GUID of the SKUNK wrap config (PACE Central > CONFIGURE > Wrap Configuration > Command Line)
#        SIGN_ID="the name of the code-signing certificate in Keychain Access"
#
# Output: SKUNK.aaxplugin signed in place's sibling folder "signed/", verified, and zipped as
#         SKUNK-AAX-macOS.zip, ready to attach to the GitHub release.
set -euo pipefail

in="${1:?usage: tools/sign_aax_mac.sh path/to/SKUNK.aaxplugin}"
in="${in%/}"
[ -d "$in" ] || { echo "Not found: $in" >&2; exit 1; }

cfg="$HOME/.skunk_signing"
[ -f "$cfg" ] || { echo "Missing $cfg (see the comments at the top of this script)." >&2; exit 1; }
# shellcheck disable=SC1090
source "$cfg"
: "${PACE_ACCOUNT:?PACE_ACCOUNT missing in $cfg}" "${PACE_WCGUID:?PACE_WCGUID missing in $cfg}" "${SIGN_ID:?SIGN_ID missing in $cfg}"

wt="$(command -v wraptool || true)"
[ -n "$wt" ] || wt="/Applications/PACEAntiPiracy/Eden/Fusion/bin/wraptool"
[ -x "$wt" ] || { echo "wraptool not found" >&2; exit 1; }

outdir="$(dirname "$in")/signed"
out="$outdir/$(basename "$in")"
rm -rf "$outdir"; mkdir -p "$outdir"

# files downloaded from GitHub carry the quarantine flag; it must not end up in the signature
xattr -cr "$in"

echo "== Signing $in"
pw=()
if [ "${2:-}" = "--password" ]; then
    read -r -s -p "PACE account password: " p; echo
    pw=(--password "$p")
fi
"$wt" sign --verbose \
    --account "$PACE_ACCOUNT" ${pw[@]+"${pw[@]}"} \
    --wcguid "$PACE_WCGUID" \
    --signid "$SIGN_ID" \
    --dsig1-compat off \
    --in "$in" --out "$out"

echo "== Verifying"
"$wt" verify --verbose --in "$out"

zip="$(dirname "$in")/SKUNK-AAX-macOS.zip"
rm -f "$zip"
(cd "$outdir" && ditto -c -k --sequesterRsrc --keepParent "$(basename "$out")" "$zip")
echo "== Done: $zip"
