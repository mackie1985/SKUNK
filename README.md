<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/logo-dark.png">
  <img src="docs/logo-light.png" alt="SKUNK" width="320">
</picture>

SKUNK is a free, open-source guitar amp simulator. It runs as a VST3, AU or AAX (Pro Tools) plugin, or as a standalone app, on macOS, Windows and Linux.

**Website:** [mackie1985.github.io/SKUNK](https://mackie1985.github.io/SKUNK/) · [日本語](https://mackie1985.github.io/SKUNK/ja/)

**Download:** [⬇ macOS (.pkg)](https://github.com/mackie1985/SKUNK/releases/latest/download/SKUNK-macOS.pkg) · [⬇ Windows (Setup.exe)](https://github.com/mackie1985/SKUNK/releases/latest/download/SKUNK-Windows-Setup.exe) · [⬇ Linux (.tar.gz)](https://github.com/mackie1985/SKUNK/releases/latest/download/SKUNK-Linux.tar.gz) · [⬇ AAX for Pro Tools: macOS](https://github.com/mackie1985/SKUNK/releases/latest/download/SKUNK-AAX-macOS.zip) / [Windows](https://github.com/mackie1985/SKUNK/releases/latest/download/SKUNK-AAX-Windows.zip) · [All releases](https://github.com/mackie1985/SKUNK/releases) · [Code signing policy](CODE_SIGNING_POLICY.md)

[Install](#install) · [☕ Support SKUNK](https://buymeacoffee.com/studiodoreddo) · [Discussions](https://github.com/mackie1985/SKUNK/discussions) · [Report a bug](https://github.com/mackie1985/SKUNK/issues/new/choose) · [Contributing](CONTRIBUTING.md) · [𝕏 @StudioDoreddo](https://x.com/StudioDoreddo)

![SKUNK with the Lead 22/03 amp](docs/lead2203.png)

You can swap amp models in and out. It currently has nineteen built-in models: fourteen guitar amps, listed by era (which also runs from clean to high gain), four bass amps (including the two Super 92 heads) and a bass preamp / DI. **NAM Capture** plays any Neural Amp Modeler capture you load (see [below](#nam-captures)). The amp menu groups them under **GUITAR AMPS**, **BASS AMPS** and **CAPTURES** headings.

| Amp | Modelled after | Controls |
|---|---|---|
| **Tweed 57** | 1957 narrow-panel tweed Deluxe (5E3), about 15W, cathode-biased 6V6s, no negative feedback | Mic Vol, Inst Vol, Tone (1–12, as on the amp) |
| **Black 65** | 1965 blackface Deluxe Reverb (AB763), 22W | Volume, Treble, Bass, Reverb, Speed, Intensity |
| **Chime 30** | AC30 with Top Boost, class A EL84 | Volume, Treble, Bass, Cut; Normal / Boost |
| **Super 59** | 1959 Super Lead "plexi" 100W, no master volume | Presence, Bass, Middle, Treble, Volume I, Volume II; Normal / High Treble / Jumped |
| **Super 92 70's** | 70s (JMP) 1992 Super Bass 100W, the plexi's bass sibling | Presence, Bass, Middle, Treble, Volume I, Volume II; I / II / Jumped |
| **Crystal 120** | 2x60W solid-state stereo chorus combo (JC-120 style) | Volume, Treble, Middle, Bass, Distortion, Reverb, Speed, Depth; Bright; Effect Off / Chorus / Vibrato |
| **Lead 22/03** | 2203 (JCM800 era) 100W master volume | Presence, Bass, Middle, Treble, Master, Pre-Amp; High / Low input |
| **Super 92 80's** | JCM800-era (1981) 1992 Super Bass 100W | Slope, Bass, Middle, Mid Sweep, Treble, Volume; High / Low input |
| **Cali C+** | Mid-80s Mesa/Boogie Mark IIC+, 60W, 6L6 | Volume 1, Treble, Bass, Middle, Master 1, Lead Drive, Lead Master; five-band graphic EQ (80 / 240 / 750 / 2200 / 6600 Hz) with Out / In / Auto; Presence, Reverb; Rhythm / Lead |
| **Silver 25/55** | 1987 Silver Jubilee (2555) 100W | Presence, Bass, Middle, Treble, Output Master, Lead Master, Input Gain; Clean / Rhythm Clip / Lead; 100W / 50W |
| **Hot 100** | SLO-100 Super Lead Overdrive | Presence, Bass, Middle, Treble, Master, Preamp; Clean / Crunch / Overdrive |
| **Rack MP** | Late-80s A/DA MP-1 MIDI tube preamp (two 12AX7s) into a tube rack power amp | Over Drive 1, Over Drive 2, Master Gain, Bass, Mid, Treble, Presence; Clean Tube / Dist Tube / Solid State |
| **Dual 100** | Early-90s Dual Rectifier, 100W | Gain, Treble, Mid, Bass, Presence, Master; Vintage / Modern; Diode / Tube rectifier |
| **Block 120** | Original (1992) 5150 style 120W high gain | Rhythm Pre Gain, Bright, Crunch; Lead Pre Gain; Low, Mid, High; Rhythm / Lead Post Gain; Resonance, Presence; Rhythm / Lead |
| **Citrus 50** | 2000s Orange Rockerverb 50 (MKIII), two channels, EL34 | Reverb; Dirty: Volume, Treble, Middle, Bass, Gain; Clean: Treble, Bass, Volume; Clean / Dirty |
| **Brown 100** | 2010s Friedman BE-100 style 100W, a hot-rodded plexi with an extra gain stage, EL34 | Gain, Sat, Tight; Bass, Middle, Treble, Master, Presence, Density; Classic / Hot |
| **Bass 300** | Ampeg SVT style 300W bass head | Gain, Bass, Midrange, Treble, Master; Ultra Hi / Ultra Lo rocker switches; Frequency selector 220 / 450 / 800 / 1.6k / 3k |
| **Bass 800** | Gallien-Krueger 800RB style solid-state bass head | Volume; Lo Cut / Mid Contour / Hi Boost buttons; Treble, Hi-Mid, Lo-Mid, Bass; Boost Level; Master |
| **Rack DI** | SansAmp RBI style rackmount bass preamp / DI | Drive, Presence, Blend, Bass, Mid, Treble, Level |
| **NAM Capture** | Any `.nam` capture (Neural Amp Modeler) | Input, Bass, Mid, Treble, Output; Load Model |

- **Tweed 57:** the two channels' volumes mixed, a single treble-bleed Tone, a 12AY7 input stage (half a 12AX7's gain) into a 12AX7 with no tone stack loss, a cathodyne phase inverter that runs out of swing, and the softest, deepest 5Y3 rectifier sag. Clean only near the bottom of the volumes, crunchy by 7, saturated at 12; turning up Mic Vol as well (as if the channels were jumped) fattens and darkens it. Picks the **1x12 Open Back (Tweed)**
- **Black 65:** tone stack ahead of the volume control, 6V6 power amp with tube-rectifier sag, a three-spring reverb tank and the optical "vibrato" (really a tremolo): a neon bulb lighting a photocell, so the throb drops quickly, swells back slowly and barely starts at low Intensity, as on the amp
- **Chime 30:** Boost channel modelled on the Top Boost gain stage and treble/bass stack, four EL84s in class A with no negative feedback, CUT high-cut
- **Super 59:** separate Normal and High Treble channel triodes, the 5000pF bright cap on Volume II, and channel jumping. Most of the drive comes from the power amp.
- **Crystal 120:** solid-state clean with bass/middle/treble EQ and bright switch, a distortion circuit, spring reverb and a true **stereo** chorus: two BBD-style chorus voices sweeping in opposite directions, mixed with the dry signal on both sides for a wide but centred image. Vibrato modulates both sides. All other amps output mono to both channels.
- **Lead 22/03:** cold-clipper preamp stage and the 820R / 0.68uF cathode that gives the tight low end
- **Cali C+:** the treble / bass / middle stack straight after the first stage (so Bass low gives the tight, focused lead), a lead circuit of Lead Drive into a cold-clipper stage and one more gain stage, separate masters for rhythm and lead, and the graphic EQ (sliders, the classic "V" by default) ahead of the 6L6s; Auto brings the EQ in with the lead channel only. Reverb (on the back panel of the original, next to Presence) is the spring tank, mixed in after the masters; at 0 it is off, as on earlier versions. Picks the **1x12 Combo (Californian)**
- **Silver 25/55:** diode clipping in Rhythm Clip and Lead, the core of the Jubilee sound
- **Hot 100:** cascaded gain stages with a cold clipper; the channel switch changes how many stages are in the path
- **Rack MP:** the three voicings of the original: Dist Tube drives the first 12AX7 (Over Drive 1) into the second (Over Drive 2) for the tight, dry late-80s rack lead and thrash rhythm; Clean Tube runs them at low gain; Solid State is op-amp gain into silicon diodes. A wide-range tone section (the Mid boosts or scoops) and a red LED readout over a key for each setting, as on the unit. Picks the **4x12 Closed Back (Standard)**
- **Dual 100:** four cascaded gain stages into a post-gain tone stack and four 6L6s. Modern adds a gain stage, looser lows, scooped mids and more top end; the tube rectifier adds sag and bloom, the diode rectifier is tight and immediate
- **Citrus 50:** Clean: one stage, a two-knob Bass / Treble, big and round. Dirty: four cascaded gain stages into a passive stack with a strong Middle: thick, saturated upper mids without fizz and a heavy low end. Spring reverb on both, two EL34s. Picks the **4x12 Closed Back (Birch)**
- **Brown 100:** the late-70s "brown sound" of a hot-rodded plexi as built today: Gain into the hot 820R stage and a cold clipper, then a tone stack, a master volume and four EL34s. **Hot** adds one more cascaded gain stage, **Sat** pushes the cold clipper harder (more gain and compression, a little more mid), **Tight** trims the lows going into the first stage, and **Density** sets the low-end resonance of the power amp. Between the Lead 22/03 and the modern high-gain heads.
- **Super 92 70's:** the Super Lead circuit with the Super Bass changes: both channels share one fully bypassed V1 cathode (a little less gain, full lows), no bright cap, 0.1 µF coupling caps and a smoother tone stack. Fatter and warmer than the Super 59, with more headroom. Both Super 92s pick the **4x12 Bass (British)** cabinet.
- **Super 92 80's:** the JCM800-era redesign: one channel, no presence or master volume, and a tone section with a swept **Middle** (Mid Sweep, 400 Hz – 1 kHz) and **Slope** (low: round and full; high: tighter lows and more drive) instead of the classic tone stack. Punchier and more modern than the 70's.
- **Bass 800:** a stiff, fast solid-state bass head. Lo Cut rolls off stage rumble, Mid Contour puts a notch around 500 Hz for a round sound, Hi Boost adds edge; the active 4-band EQ works at 60 Hz, 250 Hz, 1 kHz and 4 kHz. **Boost Level** is a gain stage after the EQ that adds the growl as you turn it up. It picks the **4x10 Bass + Horn** cabinet.
- **Bass 300:** clean, round low end that growls when you turn up the Gain; six 6550s, active bass and treble, a midrange control with a 5-way frequency selector, Ultra Lo (deep lows up, mids scooped) and Ultra Hi (top end lift). It picks the **8x10 Bass** cabinet, and the tuner reads down to a 5-string's low B
- **Rack DI:** a tube-amp emulation with its own speaker voicing, so it goes "direct to the desk" and picks **Line Out** (no cabinet). Drive sets the gain and grit, Presence the attack and upper harmonics, Blend mixes in the clean DI (at 0 only the clean signal and the EQ remain), and the active Bass (80 Hz), Mid (1 kHz) and Treble (3.2 kHz) cut or boost ±12 dB, flat at 12 o'clock
- **Tube amps:** passive TMB tone stack calculated from each amp's real component values, push-pull power amp modelled on each amp's own power tubes (EL34, 6L6, 6V6, EL84 or 6550, shaped after Koren's tube models: a soft cutoff, a current that grows with about the 1.35th power of the drive, and a softer or harder top) with supply sag, which also reaches the preamp: when the power tubes draw hard, the preamp tubes lose a little headroom a moment later and get it back as the supply recovers. Preamp tubes follow 12AX7 curves calculated from the tube's own equations (Koren) on each stage's own supply voltage, plate resistor and cathode resistor: almost linear up to grid conduction, then a firm top, so notes that should come through clean aren't squashed early, and the bias of every stage (a hot 820R plexi stage, a colder 2.7k first stage) sets which side clips first. They also model grid conduction, so a hard pick briefly pushes the stage colder and it blooms back (the touch response of a real amp), and the power amp drives the speaker's impedance: amps with little or no negative feedback (Tweed 57 and Chime 30 most of all) get the cone-resonance thump and the treble lift of a real speaker, and because the impedance sits ahead of the power tubes' clipping, they run out of swing first where it is high (the low "flub" and treble bite of a cranked non-master amp). Solid-state ones stay flat. The power amp is a push-pull pair (class A on the Chime 30, class AB elsewhere, with a little mismatch between the tubes) into an output transformer whose core saturates on big low notes, and the speaker itself is a moving cone: pushed hard, its suspension stiffens and the voice coil leaves the magnet gap (tighter, slightly lopsided lows), and the coil heats up, which compresses the sound everywhere except around the resonance. The hot coil and the stiffer cone change the impedance the power amp sees, live. Quiet, clean playing is untouched; the harder the power amp pushes, the more of it you hear (vintage low-wattage speakers first)
- **Cabinet:** built-in 1x12 open back, a tweed 1x12 (a 15 W alnico in a small open pine box: lean, soft, the first to break up), a Californian 1x12 combo (a 200 W hi-fi 12": flat, tight, extended), 2x12 alnico, 2x12 clean (for Crystal 120), a closed-back 2x12 (Vintage: 60 W "Vintage 30" style speakers with a forward upper-mid bite and a tight low end), 4x12 closed backs with three speakers (Vintage: 60 W "Vintage 30" style, tight, aggressive upper mids; Old Green: warm, woody 25 W "green" speakers, the Super 59's natural match; Standard: 75 W ceramic 12"s, scooped low mids and a sharp top), a thick-birch 4x12 with "Vintage 30" style speakers (deep, solid lows, the Citrus 50's) and five bass cabinets (8x10; a British 4x12, the Super 92s' natural match; 4x10 with a horn, the Bass 800's; a vintage 1x15 flip-top style; a British 1x18 for the deepest lows), played as impulse responses SKUNK builds itself, about 85 ms long so the low resonances of big boxes ring out on their own (each speaker type's cone break-up, with the peaks and dips placed after the fine structure of that speaker model's published response graph; for closed cabinets the standing waves of the box, calculated from its inside dimensions; for open backs the wall reflection; and the other speakers, arriving later and duller by their real distance from the miked cone, each a slightly different speaker, as no two cones of the same model measure the same), with **mic placement** on the CAB page, calculated from a model of the speaker cone (two mics, dynamic / ribbon / condenser, position on the speaker, distance and blend) (each amp selects its natural cab when you pick it), a line-out setting, or **your own impulse response** (WAV / AIFF / FLAC). IRs are level-matched to the built-in cab, and a copy of the IR is saved inside your DAW project, so it still opens when the file has moved or is gone.
- **Spring reverb** (Black 65, Crystal 120, Citrus 50, Cali C+): a dispersive spring model (cascaded stretched allpass filters, after Välimäki, Parker and Abel), so every echo arrives as the chirp of a real tank (the "drip" and "boing"); three springs, echoes every round trip, a slow sway of the springs, and a 12AT7 driver that rounds off big hits
- **Tuner page:** switch between AMP and TUNER at the top right. Chromatic, accurate to about 1 cent (drop tunings included), A4 = 420–460 Hz, optional output mute while tuning
- **Resizable window:** drag the bottom-right corner to make the whole UI bigger or smaller (60–200%). SKUNK remembers the size, and starts smaller if the window wouldn't fit the screen
- **Bypass:** sends your untouched input to the output (latency-aligned, click-free). DAWs use it as the plugin's own bypass switch
- **Your own presets:** save, load and delete your settings by name
- **Opens your last preset:** a new SKUNK window or plugin instance loads the preset you last loaded or saved (a DAW project still restores its own saved settings)
- **Auto Gain:** click **AUTO ON** next to Input and play for a few seconds; SKUNK sets the input level for your guitar and interface (see below)
- **Dual Mono:** on a stereo track, left and right each run through their own pedals, amp and cabinet with the same settings, e.g. two double-tracked takes panned left and right (see below)
- Noise gate with an LED (green = open, red = muting) and output limiter; IN/OUT level meters with clip LEDs (light red when the input or output hits full scale, hold for 2 seconds; click the meters to clear)
- Runs 4x oversampled to reduce aliasing
- **CPU meter** above the IN / OUT meters: how much of each audio block's time this SKUNK instance uses (amber from 50 %, red from 80 %)
- Knobs follow each amp's hardware: gold-cap knurled knobs on the British stacks, a black skirt printed 1–10 with a silver disc on Black 65 (the number at the top is the setting), cream pointer knobs on Chime 30, black fluted knobs with grey inserts on Hot 100, silver-top ribbed knobs on Crystal 120, chrome-cap knobs and diamond plate on Dual 100, black knobs, chrome trim and rocker Ultra switches on Bass 300, black pointer knobs and rack ears on Rack DI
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
  <tr>
    <td><img src="docs/dual100.png" alt="Dual 100"></td>
    <td><img src="docs/bass300.png" alt="Bass 300"></td>
    <td><img src="docs/rackdi.png" alt="Rack DI"></td>
    <td><img src="docs/stomppage.png" alt="STOMP page"></td>
  </tr>
  <tr><td align="center">Dual 100</td><td align="center">Bass 300</td><td align="center">Rack DI</td><td align="center">STOMP</td></tr>
  <tr>
    <td><img src="docs/superbass70.png" alt="Super 92 70's"></td>
    <td><img src="docs/superbass80.png" alt="Super 92 80's"></td>
    <td><img src="docs/bass800.png" alt="Bass 800"></td>
    <td><img src="docs/block120.png" alt="Block 120"></td>
  </tr>
  <tr><td align="center">Super 92 70's</td><td align="center">Super 92 80's</td><td align="center">Bass 800</td><td align="center">Block 120</td></tr>
</table>

> SKUNK is an independent project. It is not affiliated with, sponsored or endorsed by Marshall, Fender, Vox, Roland, Soldano, Mesa/Boogie, Friedman, Ampeg, Gallien-Krueger, Tech 21, Universal Audio or any other amplifier or effects maker. All product names are trademarks of their respective owners and are used only to describe the sound each model is designed to resemble (see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)).

## Install

Download the installer for your system from [Releases](https://github.com/mackie1985/SKUNK/releases/latest).

| System | Download | What it installs |
|---|---|---|
| macOS 11+ (Apple Silicon and Intel) | [SKUNK-macOS.pkg](https://github.com/mackie1985/SKUNK/releases/latest/download/SKUNK-macOS.pkg) | SKUNK.app → `/Applications`, VST3 → `/Library/Audio/Plug-Ins/VST3`, AU → `/Library/Audio/Plug-Ins/Components` (choose under **Customize**) |
| Windows 10/11 (64-bit) | [SKUNK-Windows-Setup.exe](https://github.com/mackie1985/SKUNK/releases/latest/download/SKUNK-Windows-Setup.exe) | App → `Program Files\SKUNK` + Start menu, VST3 → `Common Files\VST3`. Uninstall from Settings → Apps |
| Linux (x86-64) | [SKUNK-Linux.tar.gz](https://github.com/mackie1985/SKUNK/releases/latest/download/SKUNK-Linux.tar.gz) | Unpack and run `./install.sh` (to `~/.vst3` and `~/.local`, or system-wide with `sudo`). `./uninstall.sh` removes it |

Manual-install zips: [macOS](https://github.com/mackie1985/SKUNK/releases/latest/download/SKUNK-macOS.zip) · [Windows](https://github.com/mackie1985/SKUNK/releases/latest/download/SKUNK-Windows.zip)

AAX for Pro Tools (PACE-signed, install by hand): [SKUNK-AAX-macOS.zip](https://github.com/mackie1985/SKUNK/releases/latest/download/SKUNK-AAX-macOS.zip) · [SKUNK-AAX-Windows.zip](https://github.com/mackie1985/SKUNK/releases/latest/download/SKUNK-AAX-Windows.zip). Unzip and copy `SKUNK.aaxplugin` into the Pro Tools plug-in folder (see [AAX](#aax-pro-tools)).

Restart your DAW after installing so it finds the plug-ins.

### Code signing policy

Releases are not code-signed yet (Windows signing through the [SignPath Foundation](https://signpath.org) is planned). How releases are built, signed and approved, the team roles and the privacy policy are in [CODE_SIGNING_POLICY.md](CODE_SIGNING_POLICY.md).

**Privacy:** SKUNK sends nothing about you over the network. The only connections it makes are the once-a-day update check (see below, and you can turn it off) and the About box's **Source code** button, which opens this page in your browser.

**macOS.** The installer is not signed by Apple, so double-clicking it may show "can't be opened". **Right-click (or Control-click) the .pkg → Open → Open**, or go to System Settings → Privacy & Security and click **Open Anyway**. Apps installed with the installer start normally. (If you copied files from the zip instead and macOS says they are damaged, run `xattr -dr com.apple.quarantine` on them.)

**Microphone permission (macOS standalone).** The standalone app needs microphone access to hear your guitar: allow it when asked, or turn on SKUNK in System Settings → Privacy & Security → Microphone. If the input meter stays still after an update, reset the permission and allow it again:
```sh
tccutil reset Microphone com.skunkaudio.skunk
```

**Windows.** SmartScreen may warn about an unknown publisher. Click **More info → Run anyway**.

Click the SKUNK logo in the app to see the version, licence and a link to the source code.

## Update check

Once a day SKUNK asks GitHub for the number of its latest release. If a newer version is out, a strip at the bottom of the window offers **Download** (opens the release page), **Later** or **Skip this version**. Nothing about you or your computer is sent; it is a plain request for public release information, and SKUNK works the same offline. To turn it off (or on again), use **Check for updates** in the settings menu (the gear button at the top).

## Auto Gain (input level)

SKUNK's amps and pedals are calibrated for a guitar DI that peaks around -12 dBFS. Real pickups and interfaces can be 10–20 dB hotter or quieter, which makes amps sound too clean or too fuzzy. **Auto Gain** fixes that:

1. Click **AUTO ON** (next to **Input**, bottom left). It shows **MEASURING** and a percentage.
2. Play as you normally would for a few seconds, including your loudest parts (hard strums, palm mutes). It needs about 3 seconds of playing and finishes by itself.
3. The button then shows the correction it found (e.g. **+6.5 dB**). That gain is added to the **Input** knob, which still works as a trim.

Click the button again to **learn again** (new guitar, different interface setting) or **turn Auto Gain off**, which returns to exactly the sound you had before. Click it while it is listening to cancel; if it hears almost nothing for 15 seconds it shows **NO SIGNAL** and changes nothing. The learned gain is saved with your DAW session (so a guitar track and a bass track can each have their own) and becomes the default for new SKUNK windows. It is not stored in presets, so presets sound the same on anyone's setup.

## Dual Mono (double tracking)

Normally SKUNK sums a stereo input to mono before the amp. Turn on **Dual Mono** (next to **Limiter**) and the left and right channels each run through their own noise gate, pedals, amp and cabinet with the same settings, so two double-tracked takes on one stereo track stay separate and wide.

- It needs a stereo input: use SKUNK on a stereo track in your DAW (the plug-in opens with a stereo input; the button is greyed out on a mono input). In the standalone app, tick two inputs in **Options → Audio/MIDI Settings**.
- It uses about twice the CPU. A **NAM Capture** only does so while left and right really differ: a mono guitar on a stereo track runs the capture once for both sides. With Dual Mono off, SKUNK works exactly as before.
- Stereo amps (Crystal 120's chorus) run as mono on each side in Dual Mono.

## Settings (gear button)

- **Quality:** *High* (4x oversampling, the default) or *Eco* (2x oversampling: roughly half the CPU, a little less latency, and very slightly more aliasing on high-gain sounds). The choice applies to every SKUNK window and is remembered.
- **Language:** *Automatic* (Japanese when your system is set to Japanese, English otherwise), *English* or *日本語*. Menus, buttons, dialogs and help text are translated; amp, pedal and knob names stay as on the real gear. A change applies the next time the SKUNK window opens (standalone: after a restart).
- **Check for updates:** on / off.
- **About SKUNK:** version, licence and a link to the source code (clicking the logo opens it too).

## Support SKUNK

SKUNK is free and always will be. If it's useful to you, a coffee helps keep it going:

[![Buy Me a Coffee](https://img.shields.io/badge/Buy%20Me%20a%20Coffee-studiodoreddo-FFDD00?logo=buymeacoffee&logoColor=black)](https://buymeacoffee.com/studiodoreddo)

Bug reports and sound feedback in [Issues](https://github.com/mackie1985/SKUNK/issues) help just as much.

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
- **Room test** (`tests/room_test.cpp`): every room and cabinet type gives a finite impulse response, the tail decays at the room's reverberation time, a corner gives more low end than the middle of the room, and the same settings always give the same result.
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

Use **Save** next to the preset menu to store the current settings (amp, every knob, cabinet, mics and IR) under a name, pick a name from the menu to load it, and **Delete** to remove the selected one. Presets are files you can back up or share:

| OS | Folder |
|---|---|
| macOS | `~/Library/Application Support/SKUNK/Presets/` |
| Windows | `%APPDATA%\SKUNK\Presets\` |
| Linux | `~/.config/SKUNK/Presets/` |

SKUNK remembers the preset you loaded or saved last (`LastPreset.txt` in the same `SKUNK` folder) and opens it on the next launch. Changes you did not save are not carried over; with no saved presets, SKUNK starts from its default settings.

**Reset to default state** (standalone app, Options menu) returns everything — amp, knobs, cabinet and mics — to the factory defaults and forgets the last preset, so the next launch also starts clean. Your saved presets are not touched.

## Stomp boxes (STOMP page)

Open the **STOMP** tab to build a pedal board in front of the amp, wired **left to right** into the amp. Four slots are on screen; **+ 4 SLOTS** (bottom right) adds four more, up to **16**, and you scroll right to reach them (**- 4 SLOTS** takes the last four away again when they are empty).

- **+ ADD PEDAL** in an empty slot opens a short menu of categories: **Dynamics, Drive, Filter / EQ, Modulation, Pitch, Bass** and **Delay**. Point at one and its pedals open to the right; click one to put it in the slot.
- **Drag a pedal** by its body onto another slot to move it there (the two slots swap).
- The **pedal name** at the top left of a slot opens the same menu: pick another pedal to swap it in place. The category of the pedal already in the slot is ticked, and **Remove pedal** is at the bottom. **x** (top right) also removes the pedal.
- The MIDI footswitch actions *Pedal 1–4 on/off* (standalone) switch the first four slots.
- The **footswitch** turns a pedal on and off (click-free); the LED shows when it is on.
- The same pedal can be used more than once (two drives stacked, for example).

| Pedal | Modelled after | Controls |
|---|---|---|
| **Squeeze** | MXR Dyna Comp style compressor | Output, Sensitivity |
| **FET 76** | UREI 1176LN style FET compressor | Input, Output, Attack, Release; Ratio 4 / 8 / 12 / 20 / ALL |
| **White Hush** | BOSS NS-2 style noise suppressor | Threshold, Decay |
| **Copper Treble** | Dallas Rangemaster style germanium treble booster | Boost |
| **Silver Boost** | Xotic EP Booster style JFET boost | Boost; Normal / Bright |
| **Grey 250** | DOD 250 Overdrive / Preamp style (late-70s grey box): 741 op-amp gain into silicon diodes, no tone control | Level, Gain |
| **Green 808** | TS-808 style overdrive | Drive, Tone, Level |
| **Yellow One** | BOSS SD-1 style overdrive | Level, Tone, Drive |
| **Blue Drive** | BOSS BD-2 style overdrive | Level, Tone, Gain |
| **Gold Horse** | Klon Centaur style overdrive | Gain, Treble, Output |
| **Orange One** | BOSS DS-1 style distortion | Level, Tone, Dist |
| **Rodent** | ProCo RAT style distortion | Distortion, Filter, Volume |
| **Heavy Two** | BOSS HM-2 style distortion | Level, Low, High, Dist |
| **Big Pi** | Big Muff Pi style fuzz | Volume, Tone, Sustain |
| **Round Fuzz** | Fuzz Face style germanium fuzz | Volume, Fuzz |
| **Black Wah** | Dunlop Cry Baby style wah | Pedal (drag the treadle), Auto |
| **Chrome Filter** | Mu-Tron III style envelope filter | Mode (LP / BP / HP), Peak, Gain; Range Low / High and Drive Down / Up switches |
| **White Seven** | BOSS GE-7 style graphic EQ | 100 / 200 / 400 / 800 / 1.6k / 3.2k / 6.4k Hz (±15 dB), Level |
| **Aqua Chorus** | BOSS CE-2 style chorus | Rate, Depth |
| **Purple Flange** | BOSS BF-2 style flanger | Manual, Depth, Rate, Res |
| **Night Flange** | MXR M117 style flanger | Manual, Width, Speed, Regen |
| **Orange Phase** | MXR Phase 90 style phaser | Speed |
| **Swirl Vibe** | Uni-Vibe style | Volume, Intensity; Chorus / Vibrato switch; Speed on the foot control (drag it) |
| **Mint Trem** | BOSS TR-2 style tremolo | Rate, Wave, Depth |
| **Steel Bass** | SansAmp Bass Driver DI style | Level, Blend, Treble, Bass, Drive, Presence |
| **Dark 7** | Darkglass B7K style bass overdrive | Level, Blend, Drive, Bass, Lo Mids, Hi Mids, Treble, Grunt |
| **Blue Octave** | BOSS OC-2 style octaver | Oct 2, Direct Level, Oct 1 |
| **Ivory Harmony** | Intelligent (diatonic) harmonizer for solos | Key, Scale, Voice 1, Voice 2, Mix |
| **Pink Echo** | BOSS DM-2 style analog delay | Repeat Rate, Echo, Intensity |
| **Moss Echo** | MXR Carbon Copy style analog delay | Regen, Mix, Delay; Mod button |

Level / Volume / Output at 12 o'clock is about as loud as the pedal switched off (the Silver Boost is unity at 0 and up to about +20 dB).

**Gold Horse:** as Gain goes up, the clean signal is turned down and the clipped one up, so it stays open at low settings and thickens as you turn it. **Big Pi:** Tone crossfades from dark to bright through the classic mid scoop at 12 o'clock. **Pink Echo:** 20–300 ms of warm, darkening repeats; turning Repeat Rate while it echoes bends the pitch, and Intensity near the top runs into self-oscillation. The dry signal passes unchanged.

**Rodent:** Filter works backwards from a tone knob: turning it up makes it darker. **Heavy Two:** Low and High are the Color Mix; both full up is the classic Swedish death-metal setting. **Steel Bass / Dark 7:** Blend mixes the clean signal back in under the drive; on Dark 7, Grunt sets how much low end goes into the distortion.

**White Hush:** put it right after the drives (or last) to clean up hiss and hum between phrases; Threshold sets where it starts to close, Decay how gently. **Chrome Filter:** an auto-wah that follows your picking; turn Gain up until it opens on your hardest notes; Drive Down sweeps the other way. **Swirl Vibe:** the lamp-and-photocell throb of the original, lopsided rather than a smooth sine.

**White Seven:** sliders in the middle are flat (double-click one to reset it); a classic use is in front of a high-gain amp to cut lows and push the mids. **Black Wah:** drag the treadle up (toe) and down (heel). In a DAW, automate *Pedal N Knob 1* (or map a MIDI controller to it with the host's MIDI learn); in the standalone app, an expression pedal on CC 11 moves it (see MIDI below). **Auto** (0 = off) makes it an envelope wah that opens as you pick harder, starting from where the treadle is. **Blue Octave:** one and two octaves down, analog style; play single notes (chords and very high notes make it glitch, like the original).

**Copper Treble:** a germanium transistor that only lets the treble in (the lows roll off below about 1 kHz) and clips softly and lopsidedly; in front of a British amp it adds bite and sustain rather than fuzz. Boost 6 is about as loud as the Silver Boost at its default. **Night Flange:** sweeps up from where Manual sets it (Width = how far); Regen near the top gives the metallic jet whine. **Moss Echo:** 20–600 ms of dark repeats that darken further each time round; Mix sets the echo level (the dry signal passes untouched), the small **MOD** button (its LED lights) adds the gentle wobble of the repeats.

**Mint Trem:** the volume rises and falls with **Rate** (about 1 to 12 Hz); **Wave** goes from a smooth, rounded throb (0) to a choppy on / off (10), and **Depth** from no change to almost silent at the bottom of each cycle. The peaks stay at the pedal-off level.

**Ivory Harmony:** adds one or two voices a scale step away from what you play, the "orchestrated" lead of multitracked 70s rock. Set **Key** and **Scale** (major / minor) to the song; each **Voice** is off, a third, fourth, fifth, sixth or octave above or below, and a third comes out major or minor wherever the scale says (the labels under the knobs show the setting). The default is a third and a fifth above. It tracks the pitch of single notes and shifts them by pitch-synchronous overlap-add, so the voices keep the guitar's attack and tone; bends stay parallel. The voices come in about 25 ms behind the guitar, like a second player; on chords or noise they fade out. **Mix** sets their level; the guitar itself passes unchanged.

**FET 76:** as on the original, the threshold is fixed: turn **Input** up for more compression and use **Output** for level. **Attack** (20 µs – 0.8 ms) and **Release** (50 ms – 1.1 s) are fastest at 10. **ALL** is the "all buttons in" trick: harder, grittier compression that pumps on peaks. The release slows down after long, deep compression, like the hardware. The **meter** buttons choose what the VU meter shows: **GR** (gain reduction: the needle rests at 0 and swings left), **+4** or **+8** (output level; +8 reads 4 dB lower for hot signals). The board is empty by default, so presets saved earlier sound exactly as before.

## Mic placement (CAB page)

Open the **CAB** tab to place up to two microphones on the built-in speaker cabinets. On the left you see the whole selected cabinet from the front, all at the same scale and styled after the cabinet it is modelled on, with the miked speaker ringed; next to it, the close-up of that speaker where you place the mics:

- **Select a mic:** click mic A or B on the speaker (or its panel). The selected mic glows.
- **Position:** drag the mic across the speaker, click where you want the selected mic, use the **CAP / CONE / EDGE** buttons, or turn the Position knob. On the dust cap is brightest; towards the cone edge is darker, warmer and a few dB quieter, as on a real cabinet.
- **Distance:** close up gives more low end (proximity effect); further back the mic hears the whole cone, so the lows thin out and the top opens up.
- **Type:** Dynamic (the default, voiced after the classic SM57: punchy mids and a presence peak around 6 kHz), Ribbon (after a Royer R-121: smooth, no presence peak, full lows and a stronger proximity effect) or Condenser (after a Neumann U 87 in cardioid: flat mids, full lows, a gentle open top). Each follows the published frequency response shape of that mic.
- **Blend:** mixes mic B in with mic A. At 0 only mic A is heard.
- **ON / Ø / Pan (each mic):** switch a mic on or off, flip its polarity, and place it left to right. Pan works like a balance, so a centred mic sounds exactly as before. With mic A panned left and mic B panned right, each side keeps its own mic at full level; flipping one mic's polarity makes the pair sound very wide, but it thins out (and loses its lows) in mono. Switching one mic off lets the other play at full level; with both off you hear the cabinet as it is, without any mic placement or mic colour.

Position and distance are calculated, not just EQ'd: SKUNK models the speaker as a vibrating dust cap and a paper cone whose motion travels outward from the centre and fades towards the rim, and adds up what each part of it sends to the mic at its real distance and angle (with the mic's pickup pattern: cardioid, or figure-8 for the ribbon). That gives the real effects of moving a mic: the cap's top-end sparkle, the comb-like dips off-axis, the edge losing highs, and how distance changes the balance. 10", 12", 15" and 18" speakers each have their own cone size.

The default (dynamic mic A near the cap edge, close, blend 0) sounds exactly like SKUNK before this feature, and presets saved earlier open with these defaults. The mics don't apply to Custom IR (the IR already contains its own mic) or Line Out.

<p align="center"><img src="docs/cabpage.png" alt="CAB page" width="760"></p>

## Room (CAB page)

New in 2.2. Close mics give the sound of a cabinet in a dead studio; the **room** adds a stereo pair of room mics, so you also hear the cabinet in a real space. Where the cabinet stands changes what those mics hear.

- **ROOM / SPEAKER** (top left of the CAB page) switch the left-hand view between the room and the speaker close-up where you place the close mics.
- **Room menu:** Small Booth, Bedroom, Live Room (the default), Garage and Hall, each with its size in metres.
- **Drag the cabinet** around the floor and **drag the room mics** (a stereo pair on a stand). Up against the back wall or in a corner the low end builds up, as in a real room; out in the middle it stays tighter.
- **ROOM ON / level** (under BLEND): switches the room mics on and sets how loud they are next to the close mics, from -36 dB to 0 dB. The default, -12 dB, is a natural amount; double-click the knob to go back to it.

The room is **off by default**, so presets saved earlier sound exactly as before. You can place the cabinet while it is off and switch it on later. It works with the built-in cabinets and with Custom IR, but not with Line Out (there is no cabinet).

The room is calculated, not sampled, so it changes smoothly as you drag: every wall, the floor and the ceiling reflect the cabinet (image-source method, up to six bounces), the speakers beam their top end forwards so sound that leaves sideways or backwards is darker, a closed back sends only its lows backwards while an open back sends the rear of the cone out, and after the early reflections a decaying tail is added at the room's reverberation time. The close-mic sound is not changed by the room.

<p align="center"><img src="docs/roompage.png" alt="CAB page with the room view" width="760"></p>

## NAM captures

**NAM Capture** (last in the amp list) plays [Neural Amp Modeler](https://github.com/sdatkinson/neural-amp-modeler) captures: AI models of real amps, pedals and full rigs, shared by thousands of players (for example on [TONE3000](https://www.tone3000.com)). Both the original format and the newer **NAM A2** captures load; when an A2 file holds several model sizes, SKUNK plays the largest (best quality) one.

1. Choose **NAM Capture** in the amp menu and click **LOAD MODEL...**, then pick a `.nam` file.
2. Captures that include a cabinet switch the cabinet to **Line Out** (played as captured); amp-only captures switch to the **4x12**, so you can pick any cabinet, mic position or IR.
3. **Input** drives the capture harder or softer, **Bass / Mid / Treble** shape it (flat at 12 o'clock), **Output** sets the level. Captures are level-normalised from their own loudness data, so switching between them doesn't jump in volume.

The stomp boxes, tuner, presets and MIDI work as with the built-in amps; a preset remembers which `.nam` file it uses. Your DAW project stores **a copy of the model itself**, so the project opens with the same sound even if the `.nam` file was moved or deleted, or on another computer (portable setups, shared projects). Presets keep only the file location. Models at any sample rate work (most are 48 kHz); SKUNK resamples as needed.

Captures use more CPU than the built-in amps. If the computer can't keep up at the current buffer size, SKUNK pauses the capture (so the audio interface's driver isn't starved), says so on the panel and tries again after a moment; a larger buffer size fixes it for good.

## MIDI footswitch (standalone app)

Control the standalone app with a USB MIDI footswitch, for example when playing live. Click **MIDI** at the top of the window to see the assignments; click **Learn** and press a footswitch (or move the expression pedal) to change one.

| Action | Default |
|---|---|
| Next / previous preset | CC 86 / CC 85 |
| Pedal 1–4 on/off (STOMP page) | CC 80–83 |
| Tuner (press again to go back; output muted while tuning) | CC 84 |
| Black Wah treadle (expression pedal, 0–127) | CC 11 |
| Load preset 1, 2, 3… | Program Change 1, 2, 3… |

Presets are in name order, so names like "01 Clean", "02 Crunch" set the order. All MIDI inputs are used, and a controller plugged in later is picked up within a couple of seconds. In a DAW, use the host's own MIDI / automation instead (the plug-ins don't take MIDI).

## Using a custom IR

Click **Load IR...** next to the Cabinet menu and choose a WAV, AIFF or FLAC file. SKUNK switches to **Custom IR**. Stereo files use the left channel, and the IR is resampled to the session rate. You can switch back to the built-in cab at any time; the loaded IR is remembered. Your DAW project stores a copy of the IR, so it still opens with the same sound when the file has moved, been deleted or is on another computer; presets keep only the file location.

## Using the standalone app

1. Open **Options → Audio/MIDI Settings** and choose your audio interface and the input your guitar is plugged into. Under *Active input channels*, the inputs are listed one by one: tick only the one with your guitar (for example *Input 2*) for a mono input, or tick two (for example *Input 1* and *Input 2*) for a stereo input. A stereo input is summed to mono unless **Dual Mono** is on. On Windows, choose **ASIO** as the device type for the lowest latency (your interface's ASIO driver, or ASIO4ALL); Windows Audio (WASAPI) also works.
2. To prevent feedback, the input may start muted. Unmute it from the banner at the top of the window.
3. For low latency, set the buffer size to 64–128 samples.

## AAX (Pro Tools)

The official releases include a **PACE-signed AAX plug-in** for macOS and Windows (from v1.8.0), so it loads in regular Pro Tools, including the free Pro Tools Intro. It is not in the installers yet: download `SKUNK-AAX-macOS.zip` or `SKUNK-AAX-Windows.zip` from the [releases](https://github.com/mackie1985/SKUNK/releases), unzip it and copy `SKUNK.aaxplugin` to the folder below (administrator rights needed), then restart Pro Tools.

For developers: the AAX plug-in is built on macOS and Windows with the AAX SDK bundled with JUCE (under its GPLv3 option). Turn it off with `-DSKUNK_AAX=OFF`, or use another SDK with `-DAAX_SDK_PATH=...`. Builds from every push include an **unsigned** `AAX/SKUNK.aaxplugin` in the Artifacts, which loads only in Pro Tools Developer. The release AAX files are signed with PACE's tools (wraptool) by the maintainer after the build.

Install location: macOS `/Library/Application Support/Avid/Audio/Plug-Ins/`, Windows `C:\Program Files\Common Files\Avid\Audio\Plug-Ins\`.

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
    Brown100Model.*    Brown 100
    Dual100Model.*     Dual 100
    Bass300Model.*     Bass 300
    RackDiModel.*      Rack DI
    NamModel.*         NAM Capture (uses ThirdParty/NeuralAmpModelerCore)
    Crystal120Model.*  Crystal 120 (stereo)
  dsp/               Shared building blocks: filters (matched to the Web Audio API), dynamics,
                     tube transfer curves, tone stack, cabinets, spring reverb, tremolo, chorus delay,
                     the room (RoomModel.h)
  PluginProcessor.*  Signal chain, parameters, amp switching
  PluginEditor.*     UI; the panel is built from the selected amp's parameters
  MidiControl.*      MIDI footswitch control (standalone app)
ThirdParty/          NeuralAmpModelerCore (NAM) and nlohmann/json; Eigen is downloaded by CMake
docs/                Website (GitHub Pages: index.html, ja/, img/) and README screenshots
licenses/            Licence texts of third-party components (see THIRD_PARTY_NOTICES.md)
.github/workflows/   build.yml (every push), release.yml (tags: publishes a GitHub Release)
.github/FUNDING.yml  Sponsor button settings (Buy Me a Coffee)
packaging/           Installers: macOS .pkg (macos/), Windows Inno Setup (windows/), Linux install.sh (linux/)
Resources/
  icon.png             App/plugin icon (1024x1024). Replace it to change the icon.
  logo.png             Logo shown at the top left of the window
  INSTALL.txt          Install notes included in release packages
  logo_sources.html    SVG sources of the logo (white / black versions)
  icon_sources.html    SVG sources of the icon designs
tests/
  render_test.cpp       Offline DSP render (no JUCE needed)
  room_test.cpp         Room model checks (no JUCE needed)
  plugin_host_test.cpp  Runs the real plugin headless and saves an editor screenshot
```

Signal chain:
`input (summed to mono; with Dual Mono, left and right run as two separate chains up to the cabinet) → input gain → noise gate → 4x upsample → amp model → downsample → speaker load → cabinet or IR (per side) → room mics, if on (mixed in) → output gain → stereo-linked limiter → L/R`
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

The amp selector, control panel, host automation and panel colours (`theme()`) are created automatically. Pick the knob family with `theme().knob` (`amp::KnobStyle`). Shared tube curves are in `dsp/TubeMath.h`, and the tone stack (with component values per amp) is in `dsp/ToneStack.h`. Cabinet voicings live in `dsp/Cabinet.h` (the impulse responses built from them in `dsp/CabinetIR.h`); give a new amp its power-amp stiffness with `outputDamping()` (see `dsp/SpeakerLoad.h`), and use `PushPullStage` / `SpeakerDrive` from `dsp/PowerAmp.h` for its power amp and speaker.

Once SKUNK is released, only add parameters. Don't rename or remove existing parameter IDs, or saved DAW sessions will break.

## Tests

```sh
# DSP only (no JUCE)
cmake -B build-test -DSKUNK_TESTS_ONLY=ON && cmake --build build-test
./build-test/amp_render_test in.f32 out.f32 4 mode=2 gain=8   # 4 = Silver 25/55 (menu order)

# NAM Capture player (no JUCE, downloads Eigen): fast kernels against the plain code, Dual Mono
# sharing one capture. "bench" prints how much of a CPU core it uses.
cmake -B build-nam -DCMAKE_BUILD_TYPE=Release -DSKUNK_TESTS_ONLY=ON -DSKUNK_NAM_TEST=ON && cmake --build build-nam --target nam_test
./build-nam/nam_test
./build-nam/nam_test bench out_ my_capture.nam

# Tuner accuracy (no JUCE)
g++ -O2 -std=c++17 tests/pitch_test.cpp -o pitch_test && ./pitch_test

# Full plugin: renders every amp and checks amp switching, bypass, IR loading, the tuner,
# user presets and last-session restore; saves screenshots
cmake -B build -DSKUNK_HOST_TEST=ON && cmake --build build --target skunk_host_test
./build/skunk_host_test in.f32 out_ editor.png
```

`in.f32` and `out.f32` are raw mono 32-bit float audio at 48 kHz.

## Releasing

GitHub Actions builds every platform and publishes a release with the packages attached. From the browser: **Actions → Release → Run workflow**, enter the version (e.g. `v1.0.0`). Or push a tag:
```sh
git tag v1.0.0
git push origin v1.0.0
```
Keep the tag in step with `project(Skunk VERSION ...)` in `CMakeLists.txt`, which is the version shown in the About box and to plugin hosts.

## Licence

Copyright (C) 2026 mackie1985

SKUNK is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License as published by the Free Software Foundation, version 3. It is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See [LICENSE.md](LICENSE.md).

SKUNK is built with [JUCE](https://juce.com), used under the AGPLv3. Third-party components and their licences are listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md); the licence texts are in `licenses/`.

- If you share a modified version of SKUNK, you must share its source code under the same licence.
- AAX builds you make yourself are unsigned and load only in Pro Tools Developer; regular Pro Tools loads only PACE-signed AAX plug-ins (see [AAX](#aax-pro-tools)).
