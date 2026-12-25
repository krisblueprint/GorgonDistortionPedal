# Gorgon

A Swedish chainsaw-style distortion plugin (VST3) with a rich set of controls: a tight low cut, a dual-voicing gain stage, a four-band active EQ, a noise gate and a blend/loop section.

This is a VST3 plugin that was generated entirely by AI. Any resemblance to other existing plugins or pedals is purely coincidental.

## Building in Visual Studio

1. Unzip the project to a short folder, for example `C:\projects\Gorgon`.
2. Double-click `open-in-visual-studio.bat`. This generates the solution and opens it.
   The first time, JUCE 8 is downloaded.
3. Switch `Debug` to `Release` at the top and choose Build > Build Solution (Ctrl+Shift+B).
4. Copy `build\Gorgon_artefacts\Release\VST3\Gorgon.vst3` to `C:\Program Files\Common Files\VST3`
   and let your DAW rescan.

F5 starts the standalone version (`Gorgon.exe`). Choose your audio interface under Options; the input is muted at first.

Without opening Visual Studio: `build.bat` builds and copies the plugin in one go (run as administrator).

## Controls

| Control | What it does |
|---|---|
| Gain | Amount of distortion |
| Level | Output volume |
| Cut | Removes low end before the distortion (20 Hz to 1.5 kHz), for tight palm mutes |
| Classic / Modern | Chainsaw voicing, or louder with more mids |
| Low | +/-16 dB at 90 Hz |
| Grind | +/-16 dB, dual peak at 1.0 and 1.3 kHz |
| Mid and Mid Freq | +/-16 dB, adjustable from 200 to 700 Hz |
| Presence | +/-16 dB high shelf |
| Gate | Listens to the input, works after the loop. Fully left = off |
| Blend | Mixes in the clean signal or the loop |
| Loop | Clean = your dry signal, Return = the plugin's sidechain input |
| Polarity | Inverts the phase of the clean/loop signal |

Double-click a knob to reset it to its default value.

## Usage

Place the plugin in front of an amp and cab, for example a NAM plugin. Without a cab it sounds harsh.

## Tuning the sound

Everything is in `Source/Dsp.h`, in `ToneCoeffs::update`: `drive1` and `drive2` (amount of gain),
`dead` (graininess), `fizz` (high cut) and `push` (mids before the distortion).

## License

Released under the MIT License, see [LICENSE](LICENSE). Third-party components and their licenses are listed in [NOTICE](NOTICE).
