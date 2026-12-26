#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
MINIAUDIO="$(cd "$1" && pwd)"
OUT="$ROOT/ios-build/audio"
mkdir -p "$OUT"
test -f "$MINIAUDIO/miniaudio.h"
xcodebuild -version | tee "$OUT/xcode-version.txt"
grep -Eq '^Xcode 27(\.|$)' "$OUT/xcode-version.txt"
SDK="$(xcrun --sdk iphoneos --show-sdk-path)"
xcrun --sdk iphoneos clang -target arm64-apple-ios26.0 -isysroot "$SDK" \
  -x objective-c -std=c11 -O2 -fvisibility=hidden -I"$MINIAUDIO" \
  -c "$ROOT/ios/audio/miniaudio-adapter.c" -o "$OUT/miniaudio-adapter.o"
xcrun --sdk iphoneos libtool -static -o "$OUT/libLenoAudio.a" "$OUT/miniaudio-adapter.o"
xcrun lipo -verify_arch arm64 "$OUT/libLenoAudio.a"
# Verify engine, decoder and FFT with generated audio on the ARM64 CI host.
xcrun --sdk macosx clang -arch arm64 -std=c11 -O2 -DLENO_AUDIO_OFFLINE_TEST \
  -I"$MINIAUDIO" "$ROOT/ios/audio/miniaudio-adapter.c" "$ROOT/ios/audio/test-audio.c" \
  -framework CoreAudio -framework AudioToolbox -framework CoreFoundation -framework Foundation -lm \
  -o "$OUT/test-audio"
python3 - "$OUT/tone.wav" <<'PY'
import math, struct, sys, wave
with wave.open(sys.argv[1], 'wb') as f:
    f.setparams((1, 2, 48000, 48000, 'NONE', 'not compressed'))
    f.writeframes(b''.join(struct.pack('<h', int(16000*math.sin(2*math.pi*440*i/48000))) for i in range(48000)))
PY
"$OUT/test-audio" "$OUT/tone.wav"
cp "$MINIAUDIO/LICENSE" "$OUT/LICENSE-miniaudio"
