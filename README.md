# m7mdvoice V2 — Natural Voice Enhancer

JUCE 8 / C++17 / Windows x64 VST3 effect.

## V2 features
- Live FFT spectrum display (512 bins).
- Natural warmth, body, clarity and smooth presence/resonance controls.
- Gentle compressor and peak limiter.
- Adjustable downward expander for reducing low-level room noise between speech phrases.
- Wet/dry mix, input/output trim, bypass, saved plugin state.
- Custom dark GUI.

**Noise-control note:** this is a lightweight downward expander, not AI denoising or spectral noise removal. It reduces quieter background sound between phrases; it cannot clean constant loud fan noise as effectively as a dedicated denoiser. Start at 10–20% to avoid clipping quiet syllables.

## Build without installing Visual Studio on your PC (recommended)
This repository includes a GitHub Actions workflow that builds the VST3 on a hosted Windows runner.

1. Sign in to GitHub and create a new empty repository, e.g. `m7mdvoice`.
2. Upload all files and folders from this project, including the hidden `.github` folder.
3. Open the repository's **Actions** tab.
4. Select **Build m7mdvoice VST3** and press **Run workflow** (or push to `main`).
5. Wait for the workflow to finish successfully.
6. Open the completed run and download the artifact named `m7mdvoice-v2-windows-vst3`.
7. Extract it. Copy `m7mdvoice.vst3` to:
   `C:\Program Files\Common Files\VST3\`
8. Rescan plugins in your VST3 host.

GitHub builds this on its Windows runner; no Visual Studio installation is needed locally. The first run downloads JUCE from GitHub, so the runner needs internet access.

## Local build (optional)
If you later want local builds, install Visual Studio 2022 Build Tools with the C++ workload, Windows SDK and CMake tools. The full Visual Studio IDE is not required.

```bat
cmake -S . -B build -A x64
cmake --build build --config Release --target m7mdvoice_VST3
```

## Suggested natural starting settings
Warmth 28%, Body 22%, Clarity 30%, Resonance 18%, Compression 25%, Noise Control 12%, Mix 100%, Input 0 dB, Output 0 dB.

Use a VST3 host to run the plugin. Discord does not load VST3 plugins directly; route the mic through a VST host and virtual audio cable/device, then choose that virtual device in Discord. Check levels carefully and avoid feedback.
