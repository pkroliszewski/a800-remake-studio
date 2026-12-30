#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
studio/bundles.sh
sdk=${ANDROID_HOME:-"$HOME/Library/Android/sdk"}
export JAVA_HOME=${JAVA_HOME:-"/Applications/Android Studio.app/Contents/jbr/Contents/Home"}
ndk="$sdk/ndk/28.0.12916984"
export PATH="$JAVA_HOME/bin:$sdk/build-tools/35.0.1:$sdk/cmake/3.22.1/bin:$PATH"
jarfile="$sdk/platforms/android-35/android.jar"
deps="$PWD/build/deps"
mkdir -p "$deps"
fetch() {
    local archive="$deps/$1" src="$deps/$2"
    if [[ ! -f $archive ]]; then
        curl -fLsS "$3" -o "$archive.part"
        echo "$4  $archive.part" | shasum -a 256 -c -
        mv "$archive.part" "$archive"
    fi
    echo "$4  $archive" | shasum -a 256 -c -
    mkdir -p "$src"
    tar -xf "$archive" -C "$src" --strip-components=1
}
fetch sdl.tar.gz sdl https://www.libsdl.org/release/SDL2-2.32.10.tar.gz 5f5993c530f084535c65a6879e9b26ad441169b3e25d789d83287040a9ca5165
fetch png.tar.xz png https://downloads.sourceforge.net/project/libpng/libpng16/1.6.59/libpng-1.6.59.tar.xz d80dd2a38a37f803cb9b6ac7b14bd6e74ddc3b654780a8380bdf93523fdb4389
cmake -S ports/android -B build/android -G Ninja -DDEPS="$deps" \
    -DCMAKE_TOOLCHAIN_FILE="$ndk/build/cmake/android.toolchain.cmake" \
    -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-26 -DCMAKE_BUILD_TYPE=Release
cmake --build build/android --target main -j8
stage=$(mktemp -d "$PWD/build/apk.XXXXXX")
trap 'rm -rf "$stage"' EXIT
lib="$stage/lib/arm64-v8a"
mkdir -p "$lib" "$stage/java" "$stage/assets"
cp build/android/{libmain,sdl/libSDL2}.so "$lib"
"$ndk"/toolchains/llvm/prebuilt/*/bin/llvm-strip --strip-unneeded "$lib"/*.so
cp dist/packages/hero.a8rs LICENSE THIRD_PARTY.md vendor/atari800/{COPYING,CREDITS} "$stage/assets/"
cp "$deps/sdl/LICENSE.txt" "$stage/assets/SDL.txt"
cp "$deps/png/LICENSE" "$stage/assets/PNG.txt"
cp docs/assets/on-dark.png "$stage/assets/logo.png"
build_number=$(python3 -B studio/notices.py android "$stage/assets")
aapt2 compile --dir ports/android/res -o "$stage/resources.zip"
aapt2 link "$stage/resources.zip" -I "$jarfile" --manifest ports/android/AndroidManifest.xml --version-code "$build_number" \
    --version-name "$(cat VERSION)" -A "$stage/assets" -o "$stage/app.apk"
javac --release 8 -encoding UTF-8 -classpath "$jarfile" -d "$stage/java" \
    "$deps"/sdl/android-project/app/src/main/java/org/libsdl/app/*.java ports/android/*.java
jar cf "$stage/app.jar" -C "$stage/java" .
d8 --min-api 26 --lib "$jarfile" --output "$stage" "$stage/app.jar"
(cd "$stage"; zip -q app.apk classes.dex lib/arm64-v8a/*.so)
zipalign -P 16 4 "$stage/app.apk" "$stage/aligned.apk"
key=build/android/debug.keystore
if [[ ! -f $key ]]; then
    keytool -genkeypair -keystore "$key" -storepass android -keypass android -alias androiddebugkey \
        -keyalg RSA -validity 10000 -dname "CN=A800RS Local Debug"
fi
out=dist/A800RS-arm64.apk
apksigner sign --ks "$key" --ks-pass pass:android --out "$out" "$stage/aligned.apk"
apksigner verify "$out"
