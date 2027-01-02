# ![Amaranth Audio](docs/media/tour/amaranth.png)

Amaranth Audio’s synthesizers, effects, DAW and piano tuner share a C++ engine built with JUCE.

[Cycle 2](#cycle-2) · [Cycle](#cycle) · [Strata](#strata) · [Effects](#effects) · [Oscillo](#oscillo)

## Cycle 2

Cycle 2 is a node-based synthesizer with editable waveforms, spectral layers and signal probes.

![Cycle 2 showing Buddha with the Nodes sidebar and four spectral layers](docs/media/tour/cycle-2.png)

### [Listen to Cycle 2](https://davenh.github.io/Amaranth/)

| [Buddha · 0:15](https://davenh.github.io/Amaranth/#buddha) | [Ping 2 · 0:20](https://davenh.github.io/Amaranth/#ping-2) | [Icycle 3 · 0:12](https://davenh.github.io/Amaranth/#icycle-3) |
| --- | --- | --- |
| [![Listen to Buddha](docs/media/tour/buddha.svg)](https://davenh.github.io/Amaranth/#buddha) | [![Listen to Ping 2](docs/media/tour/ping-2.svg)](https://davenh.github.io/Amaranth/#ping-2) | [![Listen to Icycle 3](docs/media/tour/icycle-3.svg)](https://davenh.github.io/Amaranth/#icycle-3) |

[Cycle 2 guide](cycle-v2/README.md) · [MIDI library](cycle-v2/content/midi)

## Cycle

Cycle morphs between waveforms and spectra across time, pitch and velocity. It runs standalone or as a plug-in.

![Astral 3 in Cycle’s waveform, spectrum and envelope editors](docs/media/tour/cycle.png)

[How Cycle synthesis works](cycle/README.md)

## Strata

Strata is a DAW for arranging audio and MIDI, hosting plug-ins and recording automation.

![Strata’s piano roll in Fold on the left and modulation editor in Mesa on the right](docs/media/tour/strata.png)

[Strata guide](daw/README.md) · [Fold](docs/media/tour/fold.png) · [Mesa](docs/media/tour/mesa.png) · [Script a session with Happy Arp](scripts/daw_happy_arp.py)

## Effects

Nine stereo VST3 plug-ins include Balance, Ring Modulator and Bitcrusher.

| Equalizer | Maximizer |
| --- | --- |
| ![Five-band equalizer response](docs/media/tour/equalizer.png) | ![Three compressor transfer curves](docs/media/tour/maximizer.png) |
| Two shelves and three parametric bands. | Three-band compression with a peak limiter. |

| Reverb | Delay |
| --- | --- |
| ![Reverb spectrogram and filter curve](effects/images/reverb-mesh.png) | ![Delay taps and stereo levels](docs/media/tour/delay.png) |
| Convolution reverb with editable decay curves. | Tempo-synced echoes with adjustable stereo panning. |

[Effects guide and build instructions](effects/README.md)

## Oscillo

Oscillo is a piano tuner that tracks pitch drift and individual harmonics from microphone input.

![Oscillo tracking pitch and harmonics alongside a spectrogram and keyboard](oscillo/media/screenshot.jpg)

[Oscillo guide](oscillo/README.md)

## Build from source

Builds require Git, CMake 3.29 or newer and a C++17 compiler. On macOS install Xcode Command Line Tools. Linux builds need desktop and audio development packages and Intel IPP.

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
cmake --build --preset plugin-debug --target Cycle CycleV2 AmaranthEffects --parallel 10
```

Publish signed Release plugins for the current macOS account with
`./scripts/deploy_plugins.py all`. Substitute `cycle`, `cycle-v2` or
`effects` to update a subset. Use the same command with `--rollback`
to swap each selected plugin with its previous installation. Use
`--rollback 2` or `--rollback 3` to choose an older copy. The three
most recent predecessors per plugin and the shared build counter live in
`~/Library/Application Support/Amaranth/Plugin Builds`. A failed build
can leave a gap in numbering. Restart open hosts to load replacements.

Each VST3 includes `Contents/Resources/AmaranthBuild.json`. The SHA-256
fingerprint covers the linked executable before final bundle signing,
so publishing the same binary preserves its identity. Set releases in
the Cycle project versions or the individual effect version settings
in `effects/CMakeLists.txt`.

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

### Shared engine

[AmaranthLib](lib/) contains the shared DSP, mesh geometry, editing tools, pitch tracking and UI components. See the [code map](docs/code-map.md) for source locations.
