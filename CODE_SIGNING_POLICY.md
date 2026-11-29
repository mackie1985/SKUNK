# Code signing policy

**Status: SKUNK releases are currently not code-signed.** Windows and macOS may warn that the publisher is unknown; see [Install](README.md#install) for how to open the installers. Every release is built by GitHub Actions from the public source in this repository, so you can check exactly what went into it.

We plan to sign Windows releases through the [SignPath Foundation](https://signpath.org) (free code signing for open source, via [SignPath.io](https://about.signpath.io)) and will apply again as the project grows. This page describes how signing will work once it is in place.

## What will be signed

| Platform | Signed files | Signer |
|---|---|---|
| Windows | `SKUNK.exe` (standalone app), the `SKUNK.vst3` plug-in module, and `SKUNK-Windows-Setup.exe` (installer) | Not signed yet (planned: SignPath Foundation via SignPath.io) |
| macOS | Not signed by Apple yet (ad-hoc signature only) | — |
| Linux | Not signed | — |

Only files built from this repository are signed. Third-party binaries are never signed with the project's certificate.

## How releases are built (and will be signed)

1. All release files are built by GitHub Actions from the public source in this repository, using the workflow in [`.github/workflows/release.yml`](.github/workflows/release.yml). Nothing is built or signed on a personal computer.
2. Once signing is in place, the Windows binaries are submitted from that workflow to SignPath.io for signing.
3. Every signing request will be **approved manually** by an approver (see below) before anything is signed.
4. Files carry the product name **SKUNK** and the release version in their file metadata.

## Team roles

SKUNK is maintained by one person, who holds all roles.

| Role | Members |
|---|---|
| Authors (committers) | [mackie1985](https://github.com/mackie1985) |
| Reviewers | [mackie1985](https://github.com/mackie1985) |
| Approvers (approve each signing request) | [mackie1985](https://github.com/mackie1985) |

All members use multi-factor authentication for GitHub (and will for SignPath).

## Privacy policy

This program will not transfer any information to other networked systems unless specifically requested by the user or the person installing or operating it.

- SKUNK does not collect usage data, crash reports or any other telemetry, and does not check for updates online.
- The only network-related action is the **Source code** button in the About box, which opens the project page in your web browser when you click it.
- Presets and settings are stored only on your computer.

## Licences

SKUNK is free software under the GNU Affero General Public License v3 ([LICENSE.md](LICENSE.md)). It is built with JUCE, used under the AGPLv3. Third-party components and their licences are listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## Reporting a problem

If you believe a SKUNK file is malicious or was not built from this repository, please open an [issue](https://github.com/mackie1985/SKUNK/issues).
