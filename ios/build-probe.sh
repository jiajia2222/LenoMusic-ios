#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
RUNTIME="${1:?Pass checked-out LenoLang source directory}"
RUNTIME="$(cd "$RUNTIME" && pwd)"
OUT="$ROOT/ios-build"
APP="$OUT/Payload/LenoRuntimeProbe.app"
mkdir -p "$APP" "$OUT/objects"
xcodebuild -version | tee "$OUT/xcode-version.txt"
grep -Eq '^Xcode 27(\.|$)' "$OUT/xcode-version.txt"
SDK="$(xcrun --sdk iphoneos --show-sdk-path)"
SDK_VERSION="$(xcrun --sdk iphoneos --show-sdk-version)"
[[ "$SDK_VERSION" == 27* ]]
# The host compiler and embedded VM must use exactly the same source revision.
(cd "$RUNTIME" && bash build.sh)
cp "$ROOT/ios/Probe.leno" "$OUT/Probe.leno"
(cd "$OUT" && "$RUNTIME/build/leno" -c Probe.leno)
test -s "$OUT/Probe.lenb"
cp "$OUT/Probe.lenb" "$APP/Probe.lenb"
"$RUNTIME/build/leno" "$OUT/Probe.leno" | tee "$OUT/host-probe.log"
grep -q 'LENO_IOS_PROBE=42' "$OUT/host-probe.log"
# Patch the temporary checkout only. iOS is not desktop macOS; never request RWX pages.
python3 - "$RUNTIME" <<'PY'
from pathlib import Path
import sys
root = Path(sys.argv[1])
p = root / "src/module/sys/sys.c"
s = p.read_text()
assert "#if TARGET_OS_MAC" in s
p.write_text(s.replace("#if TARGET_OS_MAC", "#if TARGET_OS_OSX"))
p = root / "src/module/ffi/ffi.c"
s = p.read_text()
old = """    void* ptr = mmap(NULL, size, PROT_EXEC | PROT_READ | PROT_WRITE,
                     MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    return (ptr == MAP_FAILED) ? NULL : ptr;"""
assert old in s
p.write_text(s.replace(old, """#if defined(__APPLE__)
    #include <TargetConditionals.h>
    #if TARGET_OS_IOS
    (void)size;
    return NULL; /* callbacks require a future static trampoline implementation */
    #endif
#endif
""" + old))
PY
FLAGS=(-target arm64-apple-ios26.0 -isysroot "$SDK" -O2 -DLENO_VM_ONLY -I"$RUNTIME/src" -I"$RUNTIME/src/include")
OBJECTS=()
cd "$RUNTIME"
while IFS= read -r src; do
  [[ -n "$src" ]] || continue
  obj="$OUT/objects/${src//\//_}.o"
  EXTRA=()
  if [[ "$src" == src/vm_main.c ]]; then EXTRA+=(-Dmain=leno_cli_main); fi
  if [[ "$src" == src/module/sys/sys.c ]]; then EXTRA+=(-include "$ROOT/ios/ios_compat.h"); fi
  echo "Compiling $src"
  xcrun --sdk iphoneos clang "${FLAGS[@]}" "${EXTRA[@]}" -std=c99 -c "$src" -o "$obj"
  OBJECTS+=("$obj")
done < <(cat sources_core.txt sources_vm.txt | tr -d '\r' | tr '\\' '/'; printf '\n%s\n' src/module/ffi/leno_ffi_arm64.c)
xcrun --sdk iphoneos clang "${FLAGS[@]}" -fobjc-arc "$ROOT/ios/ProbeHost.m" "${OBJECTS[@]}" -framework UIKit -framework Foundation -liconv -lm -o "$APP/LenoRuntimeProbe"
cp "$ROOT/ios/Info.plist" "$APP/Info.plist"
cp "$RUNTIME/LICENSE" "$APP/LICENSE-LenoLang"
plutil -lint "$APP/Info.plist"
xcrun vtool -show-build "$APP/LenoRuntimeProbe" | tee "$OUT/macho.txt"
grep -Eq 'platform[[:space:]]+IOS' "$OUT/macho.txt"
xcrun lipo -verify_arch arm64 "$APP/LenoRuntimeProbe"
(cd "$OUT" && /usr/bin/zip -qr LenoRuntimeProbe-unsigned.ipa Payload)
unzip -t "$OUT/LenoRuntimeProbe-unsigned.ipa"
