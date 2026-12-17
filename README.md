# FM12 Drums (working title) — v0.2

An FM drum machine for Alien Enterprise. Twelve sine operators are shared across the kit. A **kit algorithm** decides which drum each operator belongs to and how the operators modulate each other. Every drum also has its own filtered noise source, and the clap uses noise only.

This version has the full sound engine and its front panel: a rack unit in brushed aluminium with some wear, laid out like a TX802.

![The FM12 Drums panel, editing the snare](docs/panel.jpg)

## Build

Requires CMake 3.22+ and a C++17 compiler (Visual Studio 2022 on Windows). If you don't have JUCE, the build downloads JUCE 8.0.9. To use a JUCE copy you already have, put it in `./JUCE` or pass `-DFM12_JUCE_DIR=path/to/JUCE`.

```
cmake -S . -B build
cmake --build build --config Release --target FM12Drums_VST3
```

The VST3 is written to `build/FM12Drums_artefacts/Release/VST3/FM12 Drums.vst3`. Copy it to `C:\Program Files\Common Files\VST3` and rescan in Renoise.

**Ready-made builds:** GitHub Actions builds a Windows installer, where you choose your VST3 folder, plus macOS VST3/AU/Standalone zips. It runs on every push to `main` and on every pull request, and checks the Windows VST3 with pluginval. Download the builds from the run's *Artifacts* section on the Actions tab. Push a `v*` tag (for example `v0.2.0`) to attach them to a GitHub release.

- To also build the standalone app, add `--target FM12Drums_Standalone`. Formats are set with `-DFM12_FORMATS="VST3;AU;Standalone"`.
- Set `PLUGIN_MANUFACTURER_CODE` in `CMakeLists.txt` to the code your other Alien Enterprise plugins use.
- Tests: configure with `-DFM12_BUILD_TESTS=ON`. `fm12_tests` checks the processor without a display. `fm12_snapshot <folder>` renders the panel in several states to PNG files, then clicks and drags its controls and checks that they reach the plugin. It needs a display; on a Linux server, run it under `xvfb-run`.
- Offline renderer (no JUCE needed): build `fm12_render`, then run `fm12_render <folder>`. It writes WAV files of every sound and a beat for each factory kit.

## The panel

The top half works like the front of a TX802. The tray below edits whatever is selected.

- **Drum keys** select a drum and play it, so you hear what you're editing. **MASTER** opens the kit page: algorithm, cross-mod, drive and master level. The keys also light up when a drum plays from MIDI.
- **Operator strip:** the 12 operators, coloured by the drum that owns them in the current algorithm. Each one lights up with its envelope as it plays. Clicking an operator selects its drum without playing it.
- **Mode buttons:** *Kit Select* steps through the factory kits, *Sound Select* steps through the drums, and *Kit Edit* and *Sound Edit* put a parameter cursor on the display.
- **Data entry:** the knob and −1 / +1 change the selected item; ◀ ▶ move the cursor.
- **Values** everywhere can be dragged up or down (hold Shift for fine steps) or changed with the mouse wheel. Double-click a value to reset it to its default.
- **Display:** right-click it to choose a green, amber or blue backlight.
- **Window:** drag the bottom-right corner to resize it from half size to double size. The size and the backlight are saved with the project.

The panel fonts are embedded from `resources/fonts` (SIL Open Font License, see the README there).

## MIDI notes (General MIDI drum map)

| Drum | MIDI notes |
|---|---|
| Kick | 35, 36 |
| Snare | 38, 40 |
| Clap | 39 |
| Closed hat / pedal hat | 42, 44 |
| Open hat | 46 (choked by the closed hat, since they share operators) |
| Toms low / mid / high | 41, 43 / 45, 47 / 48, 50 (one tom sounds at a time) |
| Perc (cowbell / rim) | 37, 56 |
| Cymbal | 49, 51, 52, 55, 57, 59 |

## Kit algorithms

| Algorithm | Kick | Snare | Hats | Toms | Perc | Cymbal |
|---|---|---|---|---|---|---|
| A: Weighted 2-3-3-2-2 | 1-2 | 3-5 | 6-8 | 9-10 | 11-12 | uses the hat operators (long decay, chokes the hats) |
| B: Even 6 x 2 | 1-2 | 3-4 | 5-6 | 7-8 | 9-10 | 11-12 |

Routing within each drum: in A, 2→1, 5→3+4 (two snare carriers at 1 and 1.59), 8→7→6, 10→9 and 12→11. In B, each pair is a modulator feeding a carrier. Modulators always have a higher number than their targets. To add an algorithm, add an entry to `Source/dsp/KitAlgorithms.h`; `validateAlgorithms()` checks the routing rules.

As with a DX7, changing the algorithm changes the routing but keeps the operator settings. The factory kits set both.

## Parameters

**Global:** kit algorithm, master level, drive (tanh saturation), and two cross-mod slots. A cross-mod slot lets any operator modulate any other, even across drums. It only has an effect while both drums are sounding.

**Per drum:** tune (the base frequency for ratio-mode operators), pitch envelope amount and decay, level, pan, velocity sensitivity, noise level, noise filter mode/frequency/Q/decay, and a tone filter on the FM part. The noise level is compensated for filter bandwidth, so band-pass noise isn't buried. Some drums have extra settings:
- Hats: open decay multiplier.
- Toms: spread in semitones between low, mid and high.
- Clap: number of bursts and the spacing between them.

**Per operator:** ratio or fixed Hz, ratio, fixed frequency, detune, level, attack, hold, decay, velocity sensitivity and feedback.
- Level sets loudness on a carrier and modulation depth on a modulator.
- Feedback goes from bright saw-like tones to noise over roughly the top 20 % of its range.
- Decay times are the time to fall 60 dB.
- On metallic sounds, keep the modulators' decay longer than the carrier's, so the tail stays noisy instead of turning into a sine tone.

## Factory kits

Both kits are exposed as plugin programs: *Kit A - Weighted* and *Kit B - Even + Cymbal*. Choosing the program that's already selected does nothing, so a host that re-selects program 0 on load won't wipe your edits.

## Engine notes

- The engine runs at 4x the host rate and decimates through two 63-tap half-band filters. It reports about 23 samples of latency to the host.
- Phases reset on every hit, so attacks are consistent. When a drum that's still ringing is retriggered, a short fade removes the click.
- The DSP in `Source/dsp` has no JUCE dependency, so it can be reused on the hardware side.

## Next

- More algorithms, multi-outs per drum, user kit save/load.
