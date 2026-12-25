# Struay

A sampled grand piano that can dissolve into granular soundscapes. VST3 instrument and standalone app, built with JUCE on the Salamander Grand Piano V3 samples (Yamaha C5).

![Struay interface](docs/interface.png)

## What it does

**Piano.** Up to 16 velocity layers per note, continuous half-pedalling and re-pedalling, release resonances, key and pedal noises, and a modelled sympathetic wash when the dampers are up. `Felt` moves towards a soft, close felt-piano tone.

**Grains.** Every held key owns a cloud of grains taken from that note's own recording. The read position can travel through the note, freeze, or run backwards; grains can scatter in time, pitch, octave and stereo position. The quiet tail of each note is lifted so a decaying piano note becomes a sustained texture.

**Space.** Tape wow and warmth, a cross-fed delay, and a large modulated reverb with an octave-up shimmer path. A limiter sits on the output.

42 presets in six groups (Piano, Tape, Clouds, Frozen, Deep and Strange) run from a plain concert grand (`Struay`, `Concert Hall`, `Felt`) to pure texture (`Black Ice`, `Aurora`, `Swarm`). The arrows step through them and the name opens the list.

## Building (Windows)

Requirements: Visual Studio 2022 with the "Desktop development with C++" workload, CMake 3.22 or later, Git.

```powershell
git clone --recurse-submodules <this repository>
cd struay
./scripts/fetch-samples.ps1
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target Struay_VST3 Struay_Standalone
```

Outputs:

- `build/Struay_artefacts/Release/VST3/Struay.vst3`
- `build/Struay_artefacts/Release/Standalone/Struay.exe`

To use the plugin in a DAW, copy the `Struay.vst3` folder into `C:\Program Files\Common Files\VST3`.

## Samples

The samples are not stored in this repository. `scripts/fetch-samples.ps1` downloads them (about 720 MB) into `samples/`. A development build looks there first. Otherwise click the status text at the top right of the plugin and choose "Locate the sample folder...". The same menu sets how many velocity layers are loaded: 4 (about 310 MB of memory), 8 (about 630 MB) or 16.

## Checks

```powershell
cmake --build build --config Release --target StruayRenderTest StruayHostTest
./build/StruayRenderTest_artefacts/Release/StruayRenderTest.exe renders
./build/StruayHostTest_artefacts/Release/StruayHostTest.exe build/Struay_artefacts/Release/VST3/Struay.vst3
```

`StruayRenderTest` plays a phrase through every preset, writes WAV files and an interface snapshot to `renders/`, and fails on silence, clipping or bad samples. `StruayHostTest` loads the built VST3 through JUCE's VST3 host and checks that it produces sound and opens its editor.

## Layout

| Path | Contents |
|---|---|
| `src/SampleLibrary.*` | Background loading of the FLAC samples into memory |
| `src/PianoEngine.h` | Piano voices, pedalling, resonances, noises |
| `src/GranularEngine.h` | Per-key grain clouds |
| `src/Effects.h` | Tape, delay, shimmer reverb |
| `src/PluginProcessor.*` | Parameters, MIDI, signal chain, presets, state |
| `src/PluginEditor.*` | The interface |

## Credits and licences

- **Salamander Grand Piano V3** by Alexander Holm, retuned by Markus Fiedler, SFZ reconstruction by kinwie. Licensed CC BY 3.0. Anything distributed with these samples must credit Alexander Holm.
- **JUCE** is used under its AGPLv3 option. Distributing binaries built this way means offering the source under AGPLv3, unless a commercial JUCE licence is bought.
