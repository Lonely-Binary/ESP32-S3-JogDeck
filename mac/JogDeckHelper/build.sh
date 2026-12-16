#!/bin/bash
# Builds JogDeck Helper: a universal (Apple silicon + Intel) app, signed with
# the Developer ID and hardened runtime, inside a signed .dmg in dist/.
#
#   ./build.sh               build, sign, make the dmg
#   ./build.sh --notarize    also send it to Apple's notary service and staple
#                            the ticket (needs a notarytool keychain profile
#                            named jogdeck-notary, see README.md)
set -euo pipefail
cd "$(dirname "$0")"

IDENTITY="${IDENTITY:-Developer ID Application: YU WANG (9H7K4VLG56)}"
PROFILE="${NOTARY_PROFILE:-jogdeck-notary}"
NAME="JogDeck Helper"
DIST=dist
APP="$DIST/$NAME.app"
DMG="$DIST/JogDeckHelper.dmg"

echo "== build (arm64 + x86_64)"
swift build -c release --arch arm64 --arch x86_64
BIN="$(swift build -c release --arch arm64 --arch x86_64 --show-bin-path)/JogDeckHelper"
lipo -info "$BIN"

echo "== app bundle"
rm -rf "$DIST"
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources/Fonts"
cp "$BIN" "$APP/Contents/MacOS/JogDeckHelper"
cp Resources/Info.plist "$APP/Contents/Info.plist"
cp Resources/ShareTechMono-Regular.ttf "$APP/Contents/Resources/Fonts/"
cp Resources/ShareTechMono-OFL.txt "$APP/Contents/Resources/"
python3 tools/make_icon.py "$APP/Contents/Resources/AppIcon.icns"
plutil -lint "$APP/Contents/Info.plist"

echo "== sign"
codesign --force --options runtime --timestamp \
  --entitlements Resources/JogDeckHelper.entitlements \
  --sign "$IDENTITY" "$APP"
codesign --verify --deep --strict --verbose=2 "$APP"

echo "== dmg"
STAGE="$(mktemp -d)"
cp -R "$APP" "$STAGE/"
ln -s /Applications "$STAGE/Applications"
hdiutil create -volname "$NAME" -srcfolder "$STAGE" -fs HFS+ -format UDZO -ov "$DMG" >/dev/null
rm -rf "$STAGE"
codesign --force --timestamp --sign "$IDENTITY" "$DMG"
codesign --verify --verbose=2 "$DMG"

if [[ "${1:-}" == "--notarize" ]]; then
  echo "== notarize (profile $PROFILE)"
  xcrun notarytool submit "$DMG" --keychain-profile "$PROFILE" --wait
  xcrun stapler staple "$DMG"
  xcrun stapler validate "$DMG"
  spctl -a -t open --context context:primary-signature -vv "$DMG"
  # The app inside also carries the ticket once the dmg is stapled and checked by Gatekeeper.
fi
echo "== done: $DMG"
