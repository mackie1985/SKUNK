<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/logo-dark.png">
  <img src="docs/logo-light.png" alt="SKUNK" width="320">
</picture>

SKUNK is a guitar amp simulator. It runs as a VST3, AU, or AAX plugin, or as a standalone app.

![SKUNK with the Lead 22/03 amp](docs/lead2203.png)

You can swap amp models in and out. It currently has seven, listed by era (which also runs from clean to high gain):

| Amp | Modelled after | Controls |
|---|---|---|
| **Black 65** | 1965 blackface Deluxe Reverb (AB763), 22W | Volume, Treble, Bass, Reverb, Speed, Intensity |
| **Chime 30** | AC30 with Top Boost, class A EL84 | Volume, Treble, Bass, Cut; Normal / Top Boost |
| **Super 59** | 1959 Super Lead "plexi" 100W, no master volume | Presence, Bass, Middle, Treble, Volume I, Volume II; Normal / High Treble / Jumped |
| **Crystal 120** | 2x60W solid-state stereo chorus combo (JC-120 style) | Volume, Treble, Middle, Bass, Distortion, Reverb, Speed, Depth; Bright; Effect Off / Chorus / Vibrato |
| **Lead 22/03** | 2203 (JCM800 era) 100W master volume | Presence, Bass, Middle, Treble, Master, Pre-Amp; High / Low input |
| **Silver 25/55** | 1987 Silver Jubilee (2555) 100W | Presence, Bass, Middle, Treble, Output Master, Lead Master, Input Gain; Clean / Rhythm Clip / Lead; 100W / 50W |
| **Hot 100** | SLO-100 Super Lead Overdrive | Presence, Bass, Middle, Treble, Master, Preamp; Clean / Crunch / Overdrive |

- **Black 65:** tone stack ahead of the volume control, 6V6 power amp with tube-rectifier sag, three-spring reverb tank and bias-style tremolo
- **Chime 30:** Top Boost gain stage and treble/bass stack, four EL84s in class A with no negative feedback, CUT high-cut
- **Super 59:** separate Normal and High Treble channel triodes, the 5000pF bright cap on Volume II, and channel jumping. Most of the drive comes from the power amp.
- **Crystal 120:** solid-state clean with bass/middle/treble EQ and bright switch, a distortion circuit, spring reverb and a true **stereo** chorus: dry on the left, a BBD-style modulated delay on the right. Vibrato modulates both sides. All other amps output mono to both channels.
- **Lead 22/03:** cold-clipper preamp stage and the 820R / 0.68uF cathode that gives the tight low end
- **Silver 25/55:** diode clipping in Rhythm Clip and Lead, the core of the Jubilee sound
- **Hot 100:** cascaded gain stages with a cold clipper; the channel switch changes how many stages are in the path
- **Tube amps:** passive TMB tone stack calculated from each amp's real component values, EL34 power amp with supply sag
- **Cabinet:** built-in 1x12 open back, 2x12 alnico, 2x12 clean (for Crystal 120) and 4x12 closed back voicings (each amp selects its natural cab when you pick it), a line-out setting, or **your own impulse response** (WAV / AIFF / FLAC). IRs are level-matched to the built-in cab, and the file location is saved with your session.
- **Tuner page:** switch between AMP and TUNER at the top right. Chromatic, accurate to about 1 cent (drop tunings included), A4 = 420–460 Hz, optional output mute while tuning
- **Bypass:** sends your untouched input to the output (latency-aligned, click-free). DAWs use it as the plugin's own bypass switch
- **Your own presets:** save, load and delete your settings by name
- **Opens your last preset:** a new SKUNK window or plugin instance loads the preset you last loaded or saved (a DAW project still restores its own saved settings)
- Noise gate with an LED (green = open, red = muting) and output limiter; IN/OUT level meters with clip LEDs (light red when the input or output hits full scale, hold for 2 seconds; click the meters to clear)
- Runs 4x oversampled to reduce aliasing
- Amp switching with a 30 ms crossfade. The panel, its colours and host automation are generated from each amp's model class.

<table>
  <tr>
    <td><img src="docs/black65.png" alt="Black 65"></td>
    <td><img src="docs/chime30.png" alt="Chime 30"></td>
    <td><img src="docs/super59.png" alt="Super 59"></td>
    <td><img src="docs/crystal120.png" alt="Crystal 120"></td>
  </tr>
  <tr><td align="center">Black 65</td><td align="center">Chime 30</td><td align="center">Super 59</td><td align="center">Crystal 120</td></tr>
  <tr>
    <td><img src="docs/lead2203.png" alt="Lead 22/03"></td>
    <td><img src="docs/silver2555.png" alt="Silver 25/55"></td>
    <td><img src="docs/hot100.png" alt="Hot 100"></td>
    <td><img src="docs/tuner.png" alt="Tuner"></td>
  </tr>
  <tr><td align="center">Lead 22/03</td><td align="center">Silver 25/55</td><td align="center">Hot 100</td><td align="center">Tuner</td></tr>
</table>

> SKUNK is an independent project. It is not affiliated with or endorsed by Marshall, Fender, Vox, Roland, Soldano or any other amplifier maker. Original amp names and model numbers are used only to describe the sound being modelled.

## How SKUNK was made

**The developer did not write a single line of code.** The whole project was built by placing orders and testing, over and over: "make this amp", "the 50W mode is too loud", "the meters stop on the tuner page", "the knobs don't look good". Every line of code, every DSP model, the UI, the icon and the logo were written by **Claude**, Anthropic's AI. What made SKUNK real is the god of this project: Claude.

The developer's part was the ears and the judgment: choosing the amps, voicing them by playing, deciding what felt right, and catching what was wrong.

## How it was verified

Code written by an AI still has to be proven, so every change was checked by measurement, not just by looking at it:

- **Sound matches the prototype.** SKUNK started as a browser prototype voiced by ear. The C++ engine was rendered against it on the same input: spectra within 1 dB in every octave band, waveform correlation 0.97 or higher.
- **Gain and level calibration.** For every amp, distortion and loudness were measured at each knob position, so each amp starts to break up where the original does and comparable settings are within about 4 dB of each other. Changes to shared code were checked to leave existing amps bit-for-bit identical.
- **Automated plugin test** (`tests/plugin_host_test.cpp`) runs the real plugin without a screen and checks:
  - amp switching while playing is click-free
  - bypass returns the input exactly, aligned for latency
  - loaded IRs are level-matched to the built-in cab
  - the noise gate LED reports open, closed and off correctly
  - presets save, load and delete correctly
  - a new instance opens the last preset
- **Tuner accuracy test** (`tests/pitch_test.cpp`): 40 notes from drop D to high E, detuned up to ±23 cents and with realistic string inharmonicity, all read within 1 cent.
- **Builds** for macOS, Windows and Linux run automatically on every push (GitHub Actions).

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

## Presets and saved settings

Use **Save** next to the preset menu to store the current settings (amp, every knob, cabinet and IR) under a name, pick a name from the menu to load it, and **Delete** to remove the selected one. Presets are files you can back up or share:

| OS | Folder |
|---|---|
| macOS | `~/Library/Application Support/SKUNK/Presets/` |
| Windows | `%APPDATA%\SKUNK\Presets\` |
| Linux | `~/.config/SKUNK/Presets/` |

SKUNK remembers the preset you loaded or saved last (`LastPreset.txt` in the same `SKUNK` folder) and opens it on the next launch. Changes you did not save are not carried over; with no saved presets, SKUNK starts from its default settings.

## Using a custom IR

Click **Load IR...** next to the Cabinet menu and choose a WAV, AIFF or FLAC file. SKUNK switches to **Custom IR**. Stereo files use the left channel, and the IR is resampled to the session rate. You can switch back to the built-in cab at any time; the loaded IR is remembered.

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
    Lead2203Model.*    Lead 22/03
    Super59Model.*     Super 59
    Black65Model.*     Black 65
    Chime30Model.*     Chime 30
    Hot100Model.*      Hot 100
    Crystal120Model.*  Crystal 120 (stereo)
  dsp/               Shared building blocks: filters (matched to the Web Audio API), dynamics,
                     tube transfer curves, tone stack, cabinets, spring reverb, tremolo, chorus delay
  PluginProcessor.*  Signal chain, parameters, amp switching
  PluginEditor.*     UI; the panel is built from the selected amp's parameters
docs/                Screenshots used in this README
Resources/
  icon.png             App/plugin icon (1024x1024). Replace it to change the icon.
  logo.png             Logo shown at the top left of the window
  logo_sources.html    SVG sources of the logo (white / black versions)
  icon_sources.html    SVG sources of the icon designs
tests/
  render_test.cpp       Offline DSP render (no JUCE needed)
  plugin_host_test.cpp  Runs the real plugin headless and saves an editor screenshot
```

Signal chain:
`input (summed to mono) → input gain → noise gate → 4x upsample → amp model → downsample → cabinet or IR (per side) → output gain → stereo-linked limiter → L/R`
(mono amps feed the same signal to both sides; Crystal 120 produces a real stereo pair)
(the tuner listens to the raw input)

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

2. Add it to the list in `AmpRegistry.cpp`. The list order is the menu order, and saved presets store the amp by its position, so the safe choice is to append. To insert it elsewhere, bump `kStateLayout` and add a migration in `SkunkProcessor::applyStateXml` (as was done once for the pre-release re-sort).
3. Add the `.cpp` file to `AMP_SOURCES` in `CMakeLists.txt`.

The amp selector, control panel, host automation and panel colours (`theme()`) are created automatically. Shared tube curves are in `dsp/TubeMath.h`, and the tone stack (with component values per amp) is in `dsp/ToneStack.h`. Cabinet voicings live in `dsp/Cabinet.h`.

Once SKUNK is released, only add parameters. Don't rename or remove existing parameter IDs, or saved DAW sessions will break.

## Tests

```sh
# DSP only (no JUCE)
cmake -B build-test -DSKUNK_TESTS_ONLY=ON && cmake --build build-test
./build-test/amp_render_test in.f32 out.f32 4 mode=2 gain=8   # 4 = Silver 25/55 (menu order)

# Tuner accuracy (no JUCE)
g++ -O2 -std=c++17 tests/pitch_test.cpp -o pitch_test && ./pitch_test

# Full plugin: renders every amp and checks amp switching, bypass, IR loading, the tuner,
# user presets and last-session restore; saves screenshots
cmake -B build -DSKUNK_HOST_TEST=ON && cmake --build build --target skunk_host_test
./build/skunk_host_test in.f32 out_ editor.png
```

`in.f32` and `out.f32` are raw mono 32-bit float audio at 48 kHz.

## Licensing notes

- JUCE is available under AGPLv3 or a commercial licence. If you distribute SKUNK as closed source, check JUCE's current licence terms.
- The VST3 and AAX SDKs have their own licence terms.
