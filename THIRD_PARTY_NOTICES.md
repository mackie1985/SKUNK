# Third-party notices

SKUNK itself is licensed under the GNU Affero General Public License v3 (see `LICENSE.md`).
SKUNK binaries include the following third-party software. Their licence texts are in the `licenses/` folder.

| Component | Version | Licence | Text |
|---|---|---|---|
| JUCE framework modules | 9.0.6 | AGPLv3 (or commercial JUCE licence) | `LICENSE.md` |
| JUCE `juce_CoreAudio_mac.cpp` (macOS, from JUCE's develop branch, `ThirdParty/juce-patches/`) | develop d7a7e09 | AGPLv3 (or commercial JUCE licence) | `LICENSE.md` |
| Steinberg VST3 SDK | 3.8.0 | MIT | `licenses/vst3sdk-MIT.txt` |
| Steinberg ASIO SDK (Windows standalone) | 2.3 | GPLv3 (or Steinberg ASIO licence) | `licenses/asiosdk.txt` |
| Apple AudioUnitSDK (macOS AU build) | 1.1.0 | Apache-2.0 | `licenses/audiounitsdk-Apache-2.0.txt` |
| zlib | 1.3.2 | Zlib | `licenses/zlib.txt` |
| HarfBuzz | 15.0.0 | MIT (modern variant) | `licenses/harfbuzz.txt` |
| SheenBidi | 2.9.0 | Apache-2.0 | `licenses/sheenbidi-Apache-2.0.txt` |
| LunaSVG / PlutoVG | 3.5.0 / 1.3.2 | MIT | `licenses/lunasvg.txt`, `licenses/plutovg.txt` |
| libpng | 1.6.58 | libpng-2.0 | `licenses/libpng.txt` |
| IJG libjpeg | 10.0 | IJG | `licenses/jpeglib-README.txt` |
| libwebp | 1.6.0 | BSD-3-Clause | `licenses/libwebp.txt` |
| FLAC | 1.5.0 | BSD-3-Clause | `licenses/flac.txt` |
| libogg / libvorbis | 1.3.6 / 1.3.7 | BSD-3-Clause | `licenses/libogg.txt`, `licenses/libvorbis.txt` |
| Opus / opusfile / libopusenc | 1.6.1 / 0.12 / 0.3 | BSD-3-Clause | `licenses/opus.txt`, `licenses/opusfile.txt`, `licenses/libopusenc.txt` |
| NeuralAmpModelerCore (NAM Capture amp; with changes for speed and Dual Mono, marked "SKUNK" in the source) | 0.6.0 | MIT | `licenses/NeuralAmpModelerCore-MIT.txt` |
| Eigen (used by NeuralAmpModelerCore) | 3.4.0 | MPL-2.0 (built with `EIGEN_MPL2_ONLY`) | `licenses/eigen-MPL2.txt` |
| nlohmann/json | 3.12.0 | MIT | `licenses/nlohmann-json-MIT.txt` |

This software is based in part on the work of the Independent JPEG Group.

The complete list of software vendored in JUCE is in JUCE's own SPDX file (`JUCE.spdx.json` in the JUCE repository).

## Trademarks

VST is a registered trademark of Steinberg Media Technologies GmbH. ASIO is a trademark and software of Steinberg Media Technologies GmbH. Audio Units is a trademark of Apple Inc. AAX and Pro Tools are trademarks of Avid Technology, Inc. Neural Amp Modeler (NAM) is a project by Steven Atkinson; SKUNK is not affiliated with it. Eigen's source code is available at https://gitlab.com/libeigen/eigen (version 3.4.0).

Marshall, Celestion, Vintage 30, Shure, SM57, Neumann, U 87, Royer, R-121, JCM800, Silver Jubilee, Fender, Deluxe Reverb, Vox, AC30, Top Boost, Soldano, SLO-100, Super Lead Overdrive, Roland, Jazz Chorus, JC-120, MXR, Dyna Comp, Dallas Arbiter, Fuzz Face, Ibanez, Tube Screamer, TS-808, Xotic, EP Booster, BOSS, DS-1, Mesa/Boogie, Dual Rectifier, Ampeg, SVT, Gallien-Krueger, 800RB, Super Bass, Tech 21, SansAmp, RBI, Universal Audio, UREI, 1176, Klon, Centaur, Electro-Harmonix, Big Muff, DM-2, GE-7, OC-2, Dunlop, Cry Baby, SD-1, Super OverDrive, BD-2, Blues Driver, HM-2, Heavy Metal, ProCo, RAT, Bass Driver DI, Darkglass, Microtubes, B7K, CE-2, BF-2, NS-2, Phase 90, Uni-Vibe, Mu-Tron, Mark IIC+, A/DA, MP-1, Orange, Rockerverb, G12T-75, Greenback, Electro-Voice, DOD, Overdrive Preamp 250, Rangemaster, M117, Carbon Copy, Friedman, BE-100 and TR-2 are trademarks of their respective owners. SKUNK is not affiliated with, sponsored or endorsed by any of them. These names are used only to describe the sound each SKUNK model is designed to resemble.
