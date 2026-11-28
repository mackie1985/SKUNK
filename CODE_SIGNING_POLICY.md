# Code signing policy

**Windows:** Free code signing provided by [SignPath.io](https://about.signpath.io), certificate by [SignPath Foundation](https://signpath.org).
*(Status: application submitted, pending approval. Until it is approved, Windows releases are unsigned.)*

## What is signed

| Platform | Signed files | Signer |
|---|---|---|
| Windows | `SKUNK.exe` (standalone app), the `SKUNK.vst3` plug-in module, and `SKUNK-Windows-Setup.exe` (installer) | SignPath Foundation (via SignPath.io) |
| macOS | Not signed by Apple yet (ad-hoc signature only) | — |
| Linux | Not signed | — |

Only files built from this repository are signed. Third-party binaries are never signed with the project's certificate.

## How releases are built and signed

1. All release files are built by GitHub Actions from the public source in this repository, using the workflow in [`.github/workflows/release.yml`](.github/workflows/release.yml). Nothing is built or signed on a personal computer.
2. The Windows binaries are submitted from that workflow to SignPath.io for signing.
3. Every signing request is **approved manually** by an approver (see below) before anything is signed.
4. Signed files carry the product name **SKUNK** and the release version in their file metadata.

## Team roles

SKUNK is maintained by one person, who holds all roles.

| Role | Members |
|---|---|
| Authors (committers) | [mackie1985](https://github.com/mackie1985) |
| Reviewers | [mackie1985](https://github.com/mackie1985) |
| Approvers (approve each signing request) | [mackie1985](https://github.com/mackie1985) |

All members use multi-factor authentication for GitHub and SignPath.

## Privacy policy

This program will not transfer any information to other networked systems unless specifically requested by the user or the person installing or operating it.

- SKUNK does not collect usage data, crash reports or any other telemetry, and does not check for updates online.
- The only network-related action is the **Source code** button in the About box, which opens the project page in your web browser when you click it.
- Presets and settings are stored only on your computer.

## Licences

SKUNK is free software under the GNU Affero General Public License v3 ([LICENSE.md](LICENSE.md)). It is built with JUCE, used under the AGPLv3. Third-party components and their licences are listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## Reporting a problem

If you believe a signed SKUNK file is malicious or was not built from this repository, please open an [issue](https://github.com/mackie1985/SKUNK/issues).
