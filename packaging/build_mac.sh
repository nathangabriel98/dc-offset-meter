#!/usr/bin/env bash
# Builds the VST3 (Universal Binary arm64 + x86_64) and the macOS installer package.
# Requirements: macOS, Xcode Command Line Tools, CMake >= 3.22.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
VERSION="1.0.0"
PKG_ID="com.ngtools.dcoffsetmeter.vst3"
BUILD="$ROOT/build-mac"
STAGE="$BUILD/stage"
DIST="$ROOT/dist"
PKG_NAME="DC-Offset-Meter-${VERSION}-macOS.pkg"

cmake -S "$ROOT" -B "$BUILD" -G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
cmake --build "$BUILD" --config Release --target DCOffsetMeter_VST3 dcmeter_test -- -quiet

echo "== DSP test =="
"$BUILD/Release/dcmeter_test"

BUNDLE="$BUILD/DCOffsetMeter_artefacts/Release/VST3/DC Offset Meter.vst3"
echo "== Architectures =="
lipo -info "$BUNDLE/Contents/MacOS/DC Offset Meter"

echo "== Ad-hoc code signature =="
codesign --force --deep --sign - "$BUNDLE"
codesign --verify --deep --strict --verbose=2 "$BUNDLE"

echo "== Package =="
rm -rf "$STAGE" && mkdir -p "$STAGE/Library/Audio/Plug-Ins/VST3"
ditto "$BUNDLE" "$STAGE/Library/Audio/Plug-Ins/VST3/DC Offset Meter.vst3"

# Install exactly to /Library/Audio/Plug-Ins/VST3 (no bundle relocation).
pkgbuild --analyze --root "$STAGE" "$BUILD/component.plist"
n=$(/usr/libexec/PlistBuddy -c "Print" "$BUILD/component.plist" | grep -c "BundleIsRelocatable" || true)
for ((i = 0; i < n; i++)); do
    /usr/libexec/PlistBuddy -c "Set :$i:BundleIsRelocatable false" "$BUILD/component.plist"
done

pkgbuild --root "$STAGE" \
         --component-plist "$BUILD/component.plist" \
         --identifier "$PKG_ID" \
         --version "$VERSION" \
         --install-location / \
         "$BUILD/component.pkg"

mkdir -p "$DIST"
productbuild --distribution "$ROOT/packaging/distribution.xml" \
             --resources "$ROOT/packaging/resources" \
             --package-path "$BUILD" \
             "$DIST/$PKG_NAME"

echo "== Package content =="
pkgutil --payload-files "$DIST/$PKG_NAME" | head -20
ls -lh "$DIST/$PKG_NAME"
