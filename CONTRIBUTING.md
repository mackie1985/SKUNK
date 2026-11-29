# Contributing to SKUNK

Thanks for your interest in SKUNK! Feedback from players is the most valuable contribution, so you don't need to write code to help.

日本語での投稿も歓迎です。Issues / Discussions は日本語でも英語でも大丈夫です。

## Ways to help

- **Report a bug:** open an [issue](https://github.com/mackie1985/SKUNK/issues/new/choose) with the *Bug report* form. Include your OS, plugin format / standalone, DAW and SKUNK version (shown in the About box).
- **Suggest a feature:** use the *Feature request* form (a new amp, pedal, or cabinet; a workflow improvement).
- **Ask a question or share sounds and presets:** use [Discussions](https://github.com/mackie1985/SKUNK/discussions).
- **Security problems:** please don't open a public issue; see [SECURITY.md](SECURITY.md).

## Sound feedback

The amps are tuned by ear. If something sounds wrong, it helps a lot to know:

- the amp, the knob settings (or attach a saved `.skunkpreset`) and the cabinet / mic settings,
- what you expected, compared with the real amp or another plugin,
- your guitar and pickups, and the input level (does the IN meter's clip LED light?).

A short audio clip (dry DI and SKUNK's output) is the best way to show it.

## Code contributions

1. Open an issue first for anything bigger than a small fix, so we can agree on the approach.
2. Fork the repository and create a branch.
3. Build with CMake (see [README](README.md#building)). The GitHub Actions build must pass on macOS, Windows and Linux.
4. Keep the sound of existing presets unchanged unless the change is the point of the PR. Parameter IDs must never be renamed; if you add an amp or cabinet, append it and add a state migration if menu indexes change (see `kStateLayout` in `PluginProcessor.h`).
5. Open a pull request describing what changed and how you tested it (by ear too).

New amp models: see *Adding an amp* in the README. Use original names, not manufacturers' trademarks (see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)).

## Licence of contributions

SKUNK is licensed under the GNU AGPLv3. By submitting a contribution you agree that it is licensed under the same licence, and that you have the right to submit it.

## Code of conduct

Please be kind and respectful. This project follows the [Code of Conduct](CODE_OF_CONDUCT.md).
