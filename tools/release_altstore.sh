#!/bin/sh
# tools/release_altstore.sh: builds the AltStore IPA and its source.json into dist/ (docs/LICENSING.md §5,
# README "Releasing"). Refuses a dirty tree; the printed command tags the built commit. Publishes nothing: it prints the `gh release create` command for the owner.
# ponytail: rewrites source.json with the one latest version; no version history.
set -eu
ROOT=$(CDPATH= cd -P -- "$(dirname "$0")/.." && pwd)
cd "$ROOT"
[ -z "$(git status --porcelain)" ] || { echo "working tree not clean: commit first (the tag must match the binary)" >&2; exit 1; }
SHA_HEAD=$(git rev-parse HEAD)
REPO=narilll/MidiSurface
B=build/ios-altstore
mkdir -p $B
cmake -S . -B $B -G Xcode -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphoneos \
    -DCMAKE_XCODE_ATTRIBUTE_CODE_SIGNING_ALLOWED=NO -DMS_BUNDLE_ID= -DBUILD_TESTING=OFF > $B/configure.log 2>&1 || { tail -30 $B/configure.log; exit 1; }
cmake --build $B --config Release --target MidiSurface -j8 > $B/build.log 2>&1 || { tail -30 $B/build.log; exit 1; }

rm -rf "$ROOT/dist" && mkdir -p dist/Payload
APP=dist/Payload/MidiSurface.app
cp -R $B/app/MidiSurface_artefacts/Release/MidiSurface.app dist/Payload/
[ -d $APP/PlugIns/MidiSurface.appex ] || { echo "appex missing from PlugIns/" >&2; exit 1; }
rm -f $APP/embedded.mobileprovision $APP/PlugIns/MidiSurface.appex/embedded.mobileprovision
# AltStore reads the App Groups from the code signature: ad-hoc sign, appex first, then the app.
codesign -f -s - --entitlements "$(find $B -name MidiSurfacePlugin_AUv3.entitlements | head -1)" $APP/PlugIns/MidiSurface.appex
codesign -f -s - --entitlements "$(find $B -name MidiSurface.entitlements | head -1)" $APP

plist() { /usr/libexec/PlistBuddy -c "Print $1" $APP/Info.plist; }
V=$(plist CFBundleShortVersionString); BUILD=$(plist CFBundleVersion)
BUNDLE=$(plist CFBundleIdentifier); MINOS=$(plist MinimumOSVersion)
IPA=dist/MidiSurface-$V.ipa
(cd dist && zip -qry MidiSurface-$V.ipa Payload) && rm -rf dist/Payload
cp app/resources/AppIcon-ios.png dist/AppIcon.png

V=$V BUILD=$BUILD BUNDLE=$BUNDLE MINOS=$MINOS REPO=$REPO SIZE=$(stat -f%z $IPA) \
SHA=$(shasum -a 256 $IPA | cut -d' ' -f1) DATE=$(date -u +%Y-%m-%dT%H:%M:%SZ) python3 - <<'PY'
import json, os
e = os.environ
rel = f"https://github.com/{e['REPO']}/releases/download/v{e['V']}"
bt = "MidiSurface uses Bluetooth to connect to Bluetooth MIDI devices."
json.dump({
    "name": "MidiSurface", "website": f"https://github.com/{e['REPO']}",
    "apps": [{
        "name": "MidiSurface", "bundleIdentifier": e["BUNDLE"],
        "developerName": "the MidiSurface authors",
        "localizedDescription": "Universal MIDI controller surface for iPad and iPhone, with an AUv3 MIDI plug-in.",
        "iconURL": f"{rel}/AppIcon.png", "category": "utilities",
        "appPermissions": {
            "entitlements": ["com.apple.security.application-groups"],
            "privacy": {
                "NSBluetoothAlwaysUsageDescription": bt, "NSBluetoothPeripheralUsageDescription": bt,
                "NSLocalNetworkUsageDescription": "MidiSurface uses the local network for network MIDI sessions."}},
        "versions": [{
            "version": e["V"], "buildVersion": e["BUILD"], "date": e["DATE"],
            "downloadURL": f"{rel}/MidiSurface-{e['V']}.ipa", "size": int(e["SIZE"]),
            "sha256": e["SHA"], "minOSVersion": e["MINOS"],
            "localizedDescription": "First public release."}]}]},
    open("dist/source.json", "w"), indent=2)
PY
echo "IPA: $IPA ($(stat -f%z $IPA) bytes)"
echo "Publish (owner only):"
echo "  gh release create v$V --target $SHA_HEAD $IPA dist/source.json dist/AppIcon.png --repo $REPO --title 'MidiSurface $V' --notes 'Install through AltStore, see the README. The binary includes JUCE, used under the JUCE 9 EULA; Apache-2.0 covers MidiSurface source only and grants no rights to JUCE.'"
