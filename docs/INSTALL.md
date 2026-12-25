# Installing

Close your DAW first. Afterwards, rescan plugins if PLL Glitch does not appear.

## macOS (10.13 or later, Intel or Apple Silicon)

1. Download `PLL-Glitch-x.y.z-macOS-universal.pkg` from Releases and open it.
2. The package is not signed with an Apple certificate, so macOS blocks it the first time. Go to System Settings >
   Privacy & Security, scroll down and choose **Open Anyway**. On older systems, right-click the file and choose **Open**.

It installs to `/Library/Audio/Plug-Ins/VST3/PLL Glitch.vst3`. To remove the plugin, delete that file.

## Windows 10 / 11, 64-bit

1. Download and run `PLL-Glitch-x.y.z-Windows-x64.exe`.
2. The installer is not signed, so SmartScreen may warn. Choose **More info**, then **Run anyway**.

It installs to `C:\Program Files\Common Files\VST3\PLL Glitch.vst3`. Remove it from Settings > Apps.

## Updating

Run the new installer over the old version. Your presets and shapes are kept, and sessions from 0.9 open with the sound they
were saved with. A session saved in 0.10 loses its chop, plate and curves if you open it in 0.9.

Uninstalling leaves your presets and shapes in place. The [manual](USER_MANUAL.md#presets) says where they are.

`SHA256SUMS.txt` in each release lists checksums if you want to verify a download.
