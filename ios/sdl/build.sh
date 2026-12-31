#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
SDL="$(cd "$1" && pwd)"
TTF="$(cd "$2" && pwd)"
OUT="$ROOT/ios-build/sdl"
mkdir -p "$OUT"
xcodebuild -version | tee "$OUT/xcode-version.txt"
grep -Eq '^Xcode 27(\.|$)' "$OUT/xcode-version.txt"
[[ "$(xcrun --sdk iphoneos --show-sdk-version)" == 27* ]]
cmake -S "$ROOT/ios/sdl" -B "$OUT/build" -G Xcode \
  -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphoneos \
  -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=26.0 \
  -DCMAKE_XCODE_ATTRIBUTE_CODE_SIGNING_ALLOWED=NO \
  -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
  -DSDL_SOURCE="$SDL" -DTTF_SOURCE="$TTF"
cmake --build "$OUT/build" --config Release --target LenoSDLLinkProbe --parallel 4
SDL_LIB="$(find "$OUT/build" -type f -name libSDL3.a -print -quit)"
TTF_LIB="$(find "$OUT/build" -type f \( -name libSDL3_ttf.a -o -name libSDL3_ttf-static.a \) -print -quit)"
PROBE="$(find "$OUT/build" -type f -path '*/LenoSDLLinkProbe.app/LenoSDLLinkProbe' -print -quit)"
for f in "$SDL_LIB" "$TTF_LIB" "$PROBE"; do
    echo "Checking $f"
    if [[ ! -s "$f" ]]; then
        echo "Missing or empty generated target: $f" >&2
        find "$OUT/build" -type f \( -name "*.a" -o -name LenoSDLLinkProbe \) -print >&2
        exit 1
    fi
    xcrun lipo -verify_arch arm64 "$f"
done
xcrun vtool -show-build "$PROBE" | tee "$OUT/macho.txt"
grep -Eq 'platform[[:space:]]+IOS' "$OUT/macho.txt"
grep -Eq 'minos[[:space:]]+26\.0' "$OUT/macho.txt"
cp "$SDL_LIB" "$OUT/libSDL3.a"
cp "$TTF_LIB" "$OUT/libSDL3_ttf.a"
xcrun nm -gU "$SDL_LIB" | awk '{print $NF}' | sort -u > "$OUT/sdl-symbols.txt"
xcrun nm -gU "$TTF_LIB" | awk '{print $NF}' | sort -u > "$OUT/ttf-symbols.txt"
grep -qx '_SDL_CreateWindow' "$OUT/sdl-symbols.txt"
grep -qx '_SDL_PollEvent' "$OUT/sdl-symbols.txt"
grep -qx '_TTF_OpenFont' "$OUT/ttf-symbols.txt"
grep -qx '_TTF_RenderText_Blended' "$OUT/ttf-symbols.txt"
# Preserve source license notices for the independent native dependencies.
mkdir -p "$OUT/licenses"
for pair in "SDL:$SDL" "SDL_ttf:$TTF" "freetype:$TTF/external/freetype" "harfbuzz:$TTF/external/harfbuzz" "plutosvg:$TTF/external/plutosvg" "plutovg:$TTF/external/plutovg"; do
    name="${pair%%:*}"
    dir="${pair#*:}"
    mkdir -p "$OUT/licenses/$name"
    find "$dir" -maxdepth 1 -type f \( -iname 'license*' -o -iname 'copying*' -o -iname 'notice*' \) -exec cp {} "$OUT/licenses/$name/" \;
done
