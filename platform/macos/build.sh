#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/../.."
if [[ "$(uname -s)" != Darwin ]]; then
    echo "SKey for macOS requires the macOS SDK and Swift." >&2
    exit 1
fi
export MACOSX_DEPLOYMENT_TARGET=13.0
src=platform/macos
out=build/macos
app="$out/SKey.app"
bin="$app/Contents/MacOS"
res="$app/Contents/Resources"
icons="$out/SKey.iconset"
case "$*" in
    ""|--universal) ;;
    *) echo "usage: bash platform/macos/build.sh [--universal]" >&2; exit 2 ;;
esac
rm -rf "$app" "$out/SKey Settings.app" "$out/objects" "$icons"
mkdir -p "$bin" "$res" "$icons"
cp "$src/Info.plist" "$app/Contents/Info.plist"
plutil -lint "$app/Contents/Info.plist"

for n in 16 32 128 256 512; do
    sips -z "$n" "$n" platform/shared/logo.png --out "$icons/icon_${n}x${n}.png" >/dev/null
    sips -z "$((n*2))" "$((n*2))" platform/shared/logo.png --out "$icons/icon_${n}x${n}@2x.png" >/dev/null
done
iconutil -c icns "$icons" -o "$res/SKey.icns"

for arch in arm64 x86_64; do
    dir="$out/objects/$arch"
    mkdir -p "$dir"
    objects=()
    for source in src/*.c; do
        object="$dir/$(basename "$source").o"
        xcrun --sdk macosx clang -arch "$arch" -std=c11 -O2 -Iinclude -Isrc -c "$source" -o "$object"
        objects+=("$object")
    done
    swiftc=(xcrun --sdk macosx swiftc -target "$arch-apple-macosx$MACOSX_DEPLOYMENT_TARGET"
            -swift-version 5 -O -import-objc-header include/skey.h)
    common=("$src"/{Preferences,MacroFile,AppQuirks,HookEngine,ReleaseTag,Updater}.swift
            "${objects[@]}" -framework AppKit -framework CryptoKit)
    "${swiftc[@]}" -parse-as-library "${common[@]}" "$src/Smoke.swift" -o "$dir/smoke"
    "${swiftc[@]}" -parse-as-library "${common[@]}" "$src"/{main,PopoverView,Window,Settings,Panels,AccessibilityGuide}.swift \
        -framework ApplicationServices -framework CoreGraphics -framework SwiftUI \
        -framework ServiceManagement -o "$dir/SKey"
done

xcrun lipo -create "$out"/objects/{arm64,x86_64}/smoke -output "$out/smoke"
"$out/smoke"
xcrun lipo -create "$out"/objects/{arm64,x86_64}/SKey -output "$bin/SKey"
codesign --force --sign - --timestamp=none "$app"
codesign --verify --strict "$app"
echo "Built $app (arm64 x86_64)"
