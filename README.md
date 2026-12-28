# Amaranth

Design a synth patch in Cycle, arrange it in Strata, or tune a piano with Oscillo. These instruments, effects and apps share a C++ audio engine built with JUCE.

[Cycle 2](#cycle-2) · [Cycle](#cycle) · [Strata](#strata) · [Effects](#effects) · [Oscillo](#oscillo)

## Cycle 2

Follow a sound through a graph of connected nodes. Open a waveform or spectrum to edit it, then probe the signal at different points to hear what each stage adds.

![Cycle 2 showing Buddha with the Nodes sidebar and four spectral layers](docs/media/tour/cycle-2.png)

### Listen to Cycle 2

[Buddha](cycle-v2/content/presets/buddha.cyclegraph) holds two notes an octave apart for ten seconds. [Ping 2](cycle-v2/content/presets/ping-2.cyclegraph) plays the much busier *Arrival* sequence. [Icycle 3](cycle-v2/content/presets/icycle-3.cyclegraph) plays an eight-note pad pattern. Each clip uses the preset’s own MIDI pattern.

Select a waveform to hear that preset in the [Cycle 2 player](https://davenh.github.io/Amaranth/). If playback doesn’t start automatically, press Play.

| [Buddha · 0:15](https://davenh.github.io/Amaranth/#buddha) | [Ping 2 · 0:20](https://davenh.github.io/Amaranth/#ping-2) | [Icycle 3 · 0:12](https://davenh.github.io/Amaranth/#icycle-3) |
| --- | --- | --- |
| [![Listen to Buddha](docs/media/tour/buddha.svg)](https://davenh.github.io/Amaranth/#buddha) | [![Listen to Ping 2](docs/media/tour/ping-2.svg)](https://davenh.github.io/Amaranth/#ping-2) | [![Listen to Icycle 3](docs/media/tour/icycle-3.svg)](https://davenh.github.io/Amaranth/#icycle-3) |

<details>
<summary>9 more presets · leads, voices and plucked sounds</summary>

| [Bright Lead 7 · 0:15](https://davenh.github.io/Amaranth/#bright-lead-7) | [Vibra 2 · 0:16](https://davenh.github.io/Amaranth/#vibra-2) | [PWM Lead · 0:29](https://davenh.github.io/Amaranth/#pwm-lead) |
| --- | --- | --- |
| [![Listen to Bright Lead 7](docs/media/tour/bright-lead-7.svg)](https://davenh.github.io/Amaranth/#bright-lead-7) | [![Listen to Vibra 2](docs/media/tour/vibra-2.svg)](https://davenh.github.io/Amaranth/#vibra-2) | [![Listen to PWM Lead](docs/media/tour/pwm-lead.svg)](https://davenh.github.io/Amaranth/#pwm-lead) |

| [Synsax 2 · 0:10](https://davenh.github.io/Amaranth/#synsax-2) | [Talker · 0:06](https://davenh.github.io/Amaranth/#talker) | [Bella · 0:19](https://davenh.github.io/Amaranth/#bella) |
| --- | --- | --- |
| [![Listen to Synsax 2](docs/media/tour/synsax-2.svg)](https://davenh.github.io/Amaranth/#synsax-2) | [![Listen to Talker](docs/media/tour/talker.svg)](https://davenh.github.io/Amaranth/#talker) | [![Listen to Bella](docs/media/tour/bella.svg)](https://davenh.github.io/Amaranth/#bella) |

| [Stengah 2 · 0:14](https://davenh.github.io/Amaranth/#stengah-2) | [Honerism 2 · 0:18](https://davenh.github.io/Amaranth/#honerism-2) | [Tjantie · 0:15](https://davenh.github.io/Amaranth/#tjantie) |
| --- | --- | --- |
| [![Listen to Stengah 2](docs/media/tour/stengah-2.svg)](https://davenh.github.io/Amaranth/#stengah-2) | [![Listen to Honerism 2](docs/media/tour/honerism-2.svg)](https://davenh.github.io/Amaranth/#honerism-2) | [![Listen to Tjantie](docs/media/tour/tjantie.svg)](https://davenh.github.io/Amaranth/#tjantie) |

</details>

[Cycle 2 guide](cycle-v2/README.md) · [Factory patches](cycle-v2/content/presets) · [MIDI library](cycle-v2/content/midi)

## Cycle

Draw a waveform, then change its shape across time, pitch and velocity. Cycle interpolates between the shapes so a note can brighten as you play harder or soften as it fades. Run it standalone or as a plug-in.

![Astral 3 in Cycle’s waveform, spectrum and envelope editors](docs/media/tour/cycle.png)

[How Cycle synthesis works](cycle/README.md) · [Factory presets](cycle/content/presets)

## Strata

Arrange MIDI and audio clips, edit notes in the piano roll and record automation for hosted instruments. The same session is shown in [Fold](docs/media/tour/fold.png) with the piano roll open and in [Mesa](docs/media/tour/mesa.png) with the modulation curve expanded.

![Strata in Fold on the left and Mesa on the right](docs/media/tour/strata.png)

[Strata guide](daw/README.md) · [Script a session with Happy Arp](scripts/daw_happy_arp.py)

## Effects

Four stereo VST3 plug-ins bring Cycle’s signal processing to a mixer.

| Equalizer | Maximizer |
| --- | --- |
| ![Five-band equalizer response](docs/media/tour/equalizer.png) | ![Three compressor transfer curves](docs/media/tour/maximizer.png) |
| Drag the dots to adjust frequency and gain across five bands. | Shape compression in three bands before the final peak limiter. |

| Reverb | Delay |
| --- | --- |
| ![Reverb spectrogram and filter curve](effects/images/reverb-mesh.png) | ![Delay taps and stereo levels](docs/media/tour/delay.png) |
| Draw how the tone of the reverb tail changes as it decays. | Sync echoes to the beat and alternate their stereo emphasis with Spin. |

[Effects guide and build instructions](effects/README.md)

## Oscillo

Play a piano note and watch the pitch settle after the hammer strike. Oscillo tracks the fundamental and individual harmonics against a keyboard reference using microphone input.

![Oscillo tracking pitch and harmonics alongside a spectrogram and keyboard](oscillo/media/screenshot.jpg)

[Oscillo guide](oscillo/README.md)

## Build from source

Start at the repository root with Git, CMake 3.29 or newer and a C++17 compiler. On macOS install Xcode Command Line Tools. Linux builds need desktop and audio development packages and Intel IPP.

```sh
git clone https://github.com/DavenH/Amaranth.git
cd Amaranth
./scripts/install_deps.sh
./scripts/make_env.sh
cmake --preset standalone-debug
cmake --build --preset standalone-debug --parallel 10
```

The scripts set up JUCE, the VST3 SDK, Catch2 and Linux IPP under `$INSTALL_ROOT` (default `~/SDKs`) and write SDK paths to `.env`. macOS uses Accelerate.

<details>
<summary>Build Strata, Cycle VST3 and the effects on macOS</summary>

```sh
cmake --preset standalone-debug -DBUILD_DAW=ON
cmake --build --preset standalone-debug --target AmaranthDaw --parallel 10
cmake --preset plugin-debug -DBUILD_EFFECTS=ON
cmake --build --preset plugin-debug --target Cycle AmaranthEffects --parallel 10
```

</details>

<details>
<summary>Run the tests</summary>

```sh
cmake --preset tests
cmake --build --preset tests --parallel 10
ctest --preset tests
```

</details>

<details>
<summary>Package Cycle and Oscillo</summary>

The [installer](installer/README.md) reads each product’s manifest to find the files to package and their install locations. Build both release configurations before packaging Cycle.

```sh
cmake --preset standalone-release
cmake --build --preset standalone-release --parallel 10
cmake --preset plugin-release
cmake --build --preset plugin-release --parallel 10
cmake --build --preset standalone-release --target Cycle_installer_zip Oscillo_installer_zip --parallel 10
```

![Installer with an example Oscillo package and application destination](docs/media/tour/installer.png)

</details>

### Find your way around

[AmaranthLib](lib/) contains the shared DSP, mesh geometry, editing tools, pitch tracking and UI components. The [code map](docs/code-map.md) points to the implementation behind each feature.
