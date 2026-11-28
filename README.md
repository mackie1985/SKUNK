# SKUNK

SKUNK is a guitar amp simulator. It runs as a VST3, AU, or AAX plugin, or as a standalone app.
You can swap amp models in and out. The first one is **Silver 25/55**, modelled after the 1987 Silver Jubilee (2555) head.

- Three modes: Clean, Rhythm Clip and Lead, with the diode clipping that defines the Jubilee sound
- Marshall-style tone stack built from the real component values (220k / 1M / 22k, 470p / 22n / 22n)
- EL34 power amp with supply sag, presence control, and a 100W / 50W switch
- 4x12 cabinet simulation, noise gate, output limiter
- Runs 4x oversampled to reduce aliasing
- Amp switching with a 30 ms crossfade. The panel, host automation and presets are generated from each amp's parameter list.

> SKUNK is an independent project. It is not affiliated with or endorsed by Marshall Amplification. Amp names are used only to describe the sound being modelled.

## Building

Requirements: CMake 3.22 or later and a C++17 compiler. JUCE 9.0.6 is downloaded automatically the first time you configure. To use a local copy instead, pass `-DJUCE_PATH=...`.

### macOS (Xcode)
```sh
cmake -B build -G Xcode
cmake --build build --config Release --target Skunk_All
```

### Windows (Visual Studio 2022)
```bat
cmake -B build -G "Visual Studio 17 2022"
cmake --build build --config Release --target Skunk_All
```

### Linux
```sh
sudo apt install libasound2-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev \
                 libxext-dev libxi-dev libfreetype-dev libfontconfig1-dev
cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --target Skunk_All
```

Build output goes to `build/Skunk_artefacts/Release/`.

| Format | Install location |
|---|---|
| VST3 | macOS `~/Library/Audio/Plug-Ins/VST3/`, Windows `C:\Program Files\Common Files\VST3\` |
| AU (macOS only) | `~/Library/Audio/Plug-Ins/Components/` |
| Standalone | Runs from anywhere |

**No build tools?** Every push triggers GitHub Actions (`.github/workflows/build.yml`), which builds SKUNK for macOS, Windows and Linux. Download the results from the run's **Artifacts** section.

### macOS: first launch of an unsigned build
macOS blocks builds that aren't signed. To clear the quarantine flag and add an ad-hoc signature, run:
```sh
for f in ~/Library/Audio/Plug-Ins/VST3/SKUNK.vst3 ~/Library/Audio/Plug-Ins/Components/SKUNK.component /Applications/SKUNK.app; do
  xattr -cr "$f"; codesign --force --deep -s - "$f"
done
```

## Using the standalone app

1. Open **Options → Audio/MIDI Settings** and choose your audio interface and the input your guitar is plugged into.
2. To prevent feedback, the input may start muted. Unmute it from the banner at the top of the window.
3. For low latency, set the buffer size to 64–128 samples.

## AAX (Pro Tools)

Building AAX requires the Avid AAX SDK, which you get through an Avid developer account:
```sh
cmake -B build -DAAX_SDK_PATH=/path/to/aax-sdk
```
Unsigned AAX plugins only load in **Pro Tools Developer**. To load in the regular Pro Tools, the plugin must be signed with PACE's `wraptool`, which requires a separate agreement with Avid and PACE.

## Project layout

```
Source/
  amps/              Amp models (plain C++, no JUCE)
    AmpModel.h         Interface every amp implements
    AmpRegistry.cpp    List of available amps
    JubileeModel.*     Silver 25/55
  dsp/               Shared building blocks: filters (matched to the Web Audio API), dynamics, cabinet
  PluginProcessor.*  Signal chain, parameters, amp switching
  PluginEditor.*     UI; the panel is built from the selected amp's parameters
Resources/
  icon.png             App/plugin icon (1024x1024). Replace it to change the icon.
  icon_sources.html    SVG sources of the icon designs
tests/
  render_test.cpp       Offline DSP render (no JUCE needed)
  plugin_host_test.cpp  Runs the real plugin headless and saves an editor screenshot
```

Signal chain:
`input (summed to mono) → input gain → noise gate → 4x upsample → amp model → downsample → cabinet → output gain → limiter → L/R`

## Adding an amp

1. Create a class in `Source/amps/` that derives from `AmpModel`:

```cpp
class PlexiModel : public amp::AmpModel
{
public:
    std::string id() const override          { return "plexi"; }  // parameter ID prefix: never change after release
    std::string name() const override        { return "Plexi 50"; }
    std::string description() const override { return "Non-master-volume 50W"; }
    std::vector<amp::ParamSpec> params() const override
    {
        return { amp::ParamSpec::knob ("volume", "VOLUME I", 6.0f),
                 amp::ParamSpec::knob ("treble", "TREBLE", 5.0f),
                 amp::ParamSpec::choice ("ch", "CHANNEL", { "NORMAL", "BRIGHT", "JUMPED" }, 2) };
    }
    void prepare (double fs, int) override { /* fs is the oversampled rate */ }
    void reset() override {}
    void setParam (int index, float value) override { p[index] = value; }
    void process (float* s, int n) noexcept override { /* mono, in place */ }
private:
    float p[3] {};
};
```

2. Add it to the **end** of the list in `AmpRegistry.cpp`. Saved sessions store the amp by its position in this list, so don't insert new amps in the middle.
3. Add the `.cpp` file to `AMP_SOURCES` in `CMakeLists.txt`.

The amp selector, control panel, host automation and presets (if you implement `presets()`) are created automatically. Cabinet voicings live in `dsp/Cabinet.h`.

Once SKUNK is released, only add parameters. Don't rename or remove existing parameter IDs, or saved DAW sessions will break.

## Tests

```sh
# DSP only (no JUCE)
cmake -B build-test -DSKUNK_TESTS_ONLY=ON && cmake --build build-test
./build-test/amp_render_test in.f32 out.f32 0 mode=2 gain=8 cab=0

# Full plugin: renders every preset and saves an editor screenshot
cmake -B build -DSKUNK_HOST_TEST=ON && cmake --build build --target skunk_host_test
./build/skunk_host_test in.f32 out_ editor.png
```

`in.f32` and `out.f32` are raw mono 32-bit float audio at 48 kHz.

## Licensing notes

- JUCE is available under AGPLv3 or a commercial licence. If you distribute SKUNK as closed source, check JUCE's current licence terms.
- The VST3 and AAX SDKs have their own licence terms.
