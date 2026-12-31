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
# The unpatched host VM uses executable-memory callbacks, which are denied
# on this runner. Test arithmetic separately; the full bytecode still includes
# qsort and must pass on the patched device VM.
printf '%s\n' 'print("LENO_IOS_PROBE=" + _str(6 * 7))' > "$OUT/HostArithmetic.leno"
"$RUNTIME/build/leno" "$OUT/HostArithmetic.leno" | tee "$OUT/host-probe.log"
grep -q 'LENO_IOS_PROBE=42' "$OUT/host-probe.log"
# Patch pinned source and generate AOT callbacks.
python3 "$ROOT/ios/prepare-runtime.py" "$RUNTIME" "$OUT"
# Verify register/return ABI on the ARM64 CI host, before linking device code.
xcrun --sdk macosx clang -arch arm64 "$ROOT/ios/test-callbacks.c" "$OUT/leno_ios_callbacks.S" -o "$OUT/test-callbacks"
"$OUT/test-callbacks"
xcrun --sdk macosx clang -arch arm64 -I"$ROOT/ios" -I"$RUNTIME/src/module/ffi" "$ROOT/ios/test-darwin-abi.c" "$RUNTIME/src/module/ffi/leno_ffi_arm64.c" -o "$OUT/test-darwin-abi"
"$OUT/test-darwin-abi"
FLAGS=(-target arm64-apple-ios26.0 -isysroot "$SDK" -O2 -DLENO_VM_ONLY -I"$RUNTIME/src" -I"$RUNTIME/src/include" -I"$RUNTIME/src/module/ffi" -I"$OUT" -I"$ROOT/ios")
OBJECTS=()
cd "$RUNTIME"
while IFS= read -r src; do
  [[ -n "$src" ]] || continue
  obj="$OUT/objects/${src//\//_}.o"
  EXTRA=()
  if [[ "$src" == src/vm_main.c ]]; then EXTRA+=(-Dmain=leno_cli_main); fi
  if [[ "$src" == src/module/sys/sys.c || "$src" == src/error.c ]]; then EXTRA+=(-include "$ROOT/ios/ios_compat.h"); fi
  echo "Compiling $src"
  xcrun --sdk iphoneos clang "${FLAGS[@]}" ${EXTRA[@]+"${EXTRA[@]}"} -std=c99 -c "$src" -o "$obj"
  OBJECTS+=("$obj")
done < <(cat sources_core.txt sources_vm.txt | tr -d '\r' | tr '\\' '/'; printf '\n%s\n' src/module/ffi/leno_ffi_arm64.c)
xcrun --sdk iphoneos clang -target arm64-apple-ios26.0 -isysroot "$SDK" -c "$OUT/leno_ios_callbacks.S" -o "$OUT/objects/leno_ios_callbacks.o"
OBJECTS+=("$OUT/objects/leno_ios_callbacks.o")
xcrun --sdk iphoneos clang "${FLAGS[@]}" -fobjc-arc "$ROOT/ios/ProbeHost.m" "${OBJECTS[@]}" -framework UIKit -framework Foundation -liconv -lm -o "$APP/LenoRuntimeProbe"
cp "$ROOT/ios/Info.plist" "$APP/Info.plist"
cp "$RUNTIME/LICENSE" "$APP/LICENSE-LenoLang"
plutil -lint "$APP/Info.plist"
xcrun vtool -show-build "$APP/LenoRuntimeProbe" | tee "$OUT/macho.txt"
grep -Eq 'platform[[:space:]]+IOS' "$OUT/macho.txt"
xcrun lipo -verify_arch arm64 "$APP/LenoRuntimeProbe"
(cd "$OUT" && /usr/bin/zip -qr LenoRuntimeProbe-unsigned.ipa Payload)
unzip -t "$OUT/LenoRuntimeProbe-unsigned.ipa"
