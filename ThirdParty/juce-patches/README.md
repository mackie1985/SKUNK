# JUCE patches

`juce_CoreAudio_mac.cpp` is JUCE's own file from its `develop` branch (commit d7a7e09, 2026-12-19;
the file's last change is 374dd352d, 2026-12-11), unchanged. At configure time CMake copies it over
the file of the same name in the downloaded JUCE 9.0.6 (macOS builds only).

It brings in JUCE's CoreAudio fixes made after 9.0.6 and not in 9.0.7, among them:

- the device configuration stage starts initialised (it could escalate to trying other buffer sizes),
- callbacks are silenced while a setup change is handled, and suspended for 500 ms after a start,
  so a short mismatch right after a sample-rate change no longer triggers another restart,
- playback is stopped before a device is opened again,
- an error is reported when the device can't be reconfigured, instead of stopping silently,
- no division by zero when a buffer has no channels (as while a device is being reconfigured).

Remove this folder and the `configure_file` line in `CMakeLists.txt` once SKUNK moves to a JUCE
release that contains these commits (check with
`git merge-base --is-ancestor 374dd352d <tag>` in a JUCE checkout).
