# DC Offset Meter (VST3)

Analysis plugin for mastering. It measures the DC component of each channel in % full scale and dBFS.
The audio passes through unmodified (no latency).

- **Integrated**: mean of all samples since reset (optional auto-reset at transport start).
- **Short-term**: 4th-order low-pass (4 cascaded one-pole stages, tau = 0.5 s each), settles in about 5 s.
- Thresholds: green < 0.01 % (-80 dBFS), amber < 0.1 % (-60 dBFS), red >= 0.1 %.

Build on macOS: `./packaging/build_mac.sh` produces `dist/DC-Offset-Meter-1.0.0-macOS.pkg`
(Universal Binary, installs to `/Library/Audio/Plug-Ins/VST3`). CI: `.github/workflows/build-macos.yml`.
