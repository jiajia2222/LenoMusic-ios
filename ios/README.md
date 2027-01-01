# LenoMusic iOS port — experimental

This is an independent port of [LenoMusic](https://github.com/cheng8214/LenoMusic), not an official upstream release. Original Apache-2.0 notices remain in place.

- Target: iOS 26+, arm64, iPhone/iPad, Xcode 27 / iPhoneOS 27 SDK.
- CI: [iOS workflow](../.github/workflows/ios.yml), runner `xcode-27`.
- Pinned LenoLang commit: `3511e1ebf06720da6c5ef14d1ec2bf13d7d4ecb8`.
- The first artifact, if CI passes, is **LenoRuntimeProbe-unsigned.ipa**. It runs real bundled Leno bytecode and checks its output; it is not the music app. It needs signing for physical device installation. The bytecode job separately compiles the original GUI script, not a substitute implementation.
- No device test or successful full application IPA is claimed.

## Remaining porting requirements
1. Resolve iPhoneOS C compiler and ABI diagnostics; run the runtime probe on a device.
2. Static non-JIT callbacks implemented in the experimental port; host register/return test and device qsort probe are required. Stack-passed callback arguments are rejected explicitly. Darwin stack argument packing and targeted curl_easy_setopt/getinfo variadic bridges are implemented; host ABI tests are required. Other arbitrary variadic signatures remain unsupported. Do not request JIT entitlements or bypass signing.
3. Port SDL3 UI and required native sdl3_native, font/image, miniaudio, crypto_native and curl libraries (upstream currently ships desktop/Android binaries, not iPhoneOS). Locate licensed source for proprietary-to-module native wrappers before implementing. Embed signed frameworks or statically link them; never load downloaded executable code.
4. Replace desktop tray/file picker/process calls and ensure Documents/Library paths are writable, app bundle resources are read-only. Adapt touch, safe areas, keyboard, audio lifecycle.
5. Package the original musicdl_gui bytecode with all native dependencies; test search, playback, downloads, permissions and background playback on device before naming an artifact LenoMusic.ipa.

Local build on an Xcode 27 Mac: check out the pinned upstream commit in a separate directory, then `bash ios/build-probe.sh /path/to/LenoLang`. No certificates or secrets are required to produce the unsigned probe archive.

## Native audio port
The independent miniaudio adapter implements the engine, streamed Sound, decoder and FFT spectrum interfaces used by the original player. CI compiles an iOS arm64 static archive using miniaudio 0.11.22 (commit 350784a9467a79d0fa65802132668e5afbcf3777) and runs an offline macOS test using a generated WAV file. Generator/filter APIs, Vorbis, app integration, playback session lifecycle and device verification remain unfinished. The archive is not an IPA.

2026-12-26: CI run 51955577000 confirmed Xcode 27.1 but failed compiling miniaudio's iOS AVFoundation imports as C. Compile the iPhoneOS adapter as Objective-C; host test remains C. Rebuild required; no IPA or device verification yet.

## SDL native dependencies
A new CI target builds pinned SDL 3.2.28 and SDL_ttf 3.2.2 with their vendored font/shaping dependencies, and links an unsigned iPhoneOS smoke-test application. It checks ARM64 and minimum iOS 26 in the final Mach-O, then exports the static libraries and symbol inventory. It is not the original Leno UI. The LenoSDL3 CPU helper (sdl3_native), static FFI registration, app lifecycle and touch layout still need integration. The ARM64 FFI assembly epilogue now restores x19–x24 in reverse push order from the correct stack address; CI must verify it.

2026-12-27: run 51963779165, job 160904942005, compiled the host compiler and Probe.lenb but failed in the unpatched host interpreter at Probe.leno:23 (executable memory allocation denied). The host arithmetic check is now separate; the full device probe retains qsort and the static callback/ABI tests remain mandatory. Other jobs were cancelled. No successful device probe, complete IPA, signing or device validation is claimed.

2026-12-31: run 52493579134 passed native audio; runtime job 163708221655 reached device compilation after host arithmetic and ABI checks, then stopped at build-probe.sh:43 because macOS Bash treats an empty array as unset under nounset. Use conditional array expansion to preserve strict mode and argument boundaries. SDL job 163708221853 failed during Xcode compilation; available log does not establish the specific cause. No complete IPA or device verification.

2026-12-31: run 52888319280, runtime job 163733898381, passed host compilation, arithmetic and ABI checks, then failed at src/error.c:1431 because system() is unavailable on iOS. Apply the existing ENOTSUP compatibility header to error.c as well as sys.c. Audio passed; SDL and bytecode jobs were cancelled. Device installation and signing remain unverified.

2026-12-31: run 52895796241, runtime job 163806227602, progressed through error.c and sockets.c but failed compiling ffi.c because ios_curl_varargs.h could not resolve leno_ffi.h. The pinned upstream header is in src/module/ffi; add that directory to the device compiler include paths, matching the existing host ABI test. Original GUI bytecode passed; SDL/audio jobs were cancelled. Full app, signing and device validation remain outstanding.

2026-12-31: run 52917775222 SDL job reported BUILD SUCCEEDED, then exited 1 during post-build checks before printing Mach-O metadata. Resolve actual Xcode device output paths and print missing-target diagnostics; rerun required. Runtime job was cancelled. Audio and bytecode jobs passed. No signed full IPA or device verification.

2026-12-31: run 52925443229 passed runtime-probe (job 163855331977) and SDL native (job 163855331788), producing the unsigned VM probe and native SDL archives. Audio and bytecode jobs were cancelled in this run; earlier successful artifacts exist. These are build/link results, not device execution results. The pinned LenoLang recursive tree does not contain sdl3_native.c or crypto_native.c; obtain licensed source or implement and validate independent compatible adapters before integrating the original GUI. No full application IPA, signing or device validation yet.

2027-01-02: Located the actual upstream native helper sources in the separate public repository [cheng8214/LenoMoudleSrc](https://github.com/cheng8214/LenoMoudleSrc), commit `36e7caa8ec1a1ec0c1257feee626d0e782460763`: `LenoSDL3/src/sdl3_native/sdl3_native.c` and `LenoCrypto/src/crypto_native.c`. The repository API reports no repository license and the inspected helper headers do not specify a license. Public visibility alone does not authorize redistribution; do not vendor or distribute these helpers until permission is established. Independent compatible implementations remain an alternative. Latest run 52933409321 had all four jobs cancelled; runtime job log retrieval returned 404. Earlier successful native artifacts remain available. No full IPA or device validation.
