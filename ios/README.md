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
