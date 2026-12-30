#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
python3 -B adapters/atari800/bootstrap.py
studio/bundles.sh
work=$(mktemp -d "$PWD/build/dmg.XXXXXX")
stage="$work/content"
mount="$work/volume"
cleanup() {
    if [[ -d "$mount" ]]; then
        hdiutil detach "$mount" >/dev/null 2>&1 || return
    fi
    rm -rf "$work"
}
trap cleanup EXIT
app="$stage/A800 Remake Studio.app"
bin="$app/Contents/MacOS"
lib="$app/Contents/Frameworks"
res="$app/Contents/Resources"
mkdir -p "$bin" "$lib" "$res"
swiftc -module-cache-path build/swift ports/macos/tools/icon.swift -o "$work/icon"
"$work/icon" docs/assets/a800.svg "$work/Studio.iconset"
iconutil -c icns -o "$res/Studio.icns" "$work/Studio.iconset"
cp "$res/Studio.icns" "$stage/.VolumeIcon.icns"
swiftc -O -module-cache-path build/swift -target "$(uname -m)-apple-macosx14.0" -parse-as-library ports/macos/*.swift -o "$bin/Studio"
cp build/atari800 "$bin/"
cp docs/assets/on-dark.png dist/packages/hero.a8rs LICENSE THIRD_PARTY.md vendor/atari800/{COPYING,CREDITS} "$res/"
prefix=$(brew --prefix)
for pkg in sdl2-compat sdl3 libpng lame; do
    for name in LICENSE LICENSE.txt COPYING; do
        if [[ -f "$prefix/opt/$pkg/$name" ]]; then
            cp "$prefix/opt/$pkg/$name" "$res/$pkg-$name"
        fi
    done
done
build_number=$(python3 -B studio/notices.py macos "$res")
# SDL2-compat opens SDL3 dynamically.
cp -L "$prefix/opt/sdl3/lib/libSDL3.dylib" "$lib/libSDL3.dylib"
while read -r dep; do
    name=$(basename "$dep")
    cp -L "$dep" "$lib/$name"
    install_name_tool -change "$dep" "@executable_path/../Frameworks/$name" "$bin/atari800"
done < <(otool -L "$bin/atari800" | awk 'NR>1 && $1 ~ /^\// && $1 !~ /^\/(System|usr\/lib)\// {print $1}')
for file in "$lib"/*.dylib; do
    chmod u+w "$file"
    install_name_tool -id "@rpath/$(basename "$file")" "$file"
    codesign --force -s - "$file"
done
if otool -L "$lib"/*.dylib "$bin"/* | grep -E '^[[:space:]]+/(opt|usr/local|Users)/'; then
    echo "External dependency found" >&2
    exit 1
fi
codesign --force -s - "$bin/atari800"
cat > "$app/Contents/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict>
<key>CFBundleIconFile</key><string>Studio.icns</string>
<key>CFBundleExecutable</key><string>Studio</string>
<key>CFBundleIdentifier</key><string>io.github.pkroliszewski.a800rs</string>
<key>CFBundleName</key><string>A800 Remake Studio</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleVersion</key><string>$build_number</string>
<key>CFBundleShortVersionString</key><string>$(cat VERSION)</string>
<key>LSMinimumSystemVersion</key><string>14.0</string>
</dict></plist>
PLIST
codesign --force -s - "$app"
codesign --verify --strict --deep "$app"
if [[ -n ${VERIFY_ROMS:-} ]]; then
    "$bin/Studio" --verify "$VERIFY_ROMS"
fi
ln -s /Applications "$stage/Applications"
out="dist/A800RS-$(uname -m).dmg"
hdiutil create -fs HFS+ -format UDRW -volname "A800 Remake Studio" -srcfolder "$stage" "$work/base.dmg"
hdiutil attach -nobrowse -mountpoint "$mount" "$work/base.dmg"
SetFile -a C "$mount"
hdiutil detach "$mount"
hdiutil convert "$work/base.dmg" -format UDZO -o "$work/Studio.dmg"
hdiutil verify "$work/Studio.dmg"
"$work/icon" "$res/Studio.icns" "$work/Studio.dmg"
mv -f "$work/Studio.dmg" "$out"
