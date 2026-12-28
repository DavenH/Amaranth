# Amaranth experiments

Small, non-shipping projects for evaluating frameworks, renderers and other
ideas before introducing them into Cycle or the shared library. Each experiment
owns its documentation and optional SDK requirements.

## Independent build

```sh
cmake -S experiments -B build/experiments -DCMAKE_BUILD_TYPE=Debug
cmake --build build/experiments --parallel "$(nproc)"
```

On macOS, replace `nproc` with `sysctl -n hw.logicalcpu`. Supply
`CMAKE_PREFIX_PATH` for SDKs that are not installed in standard locations.
See the individual experiment's instructions before configuring.

This entry point does **not** read `.env` or require JUCE, IPP, VST3 or Catch2.
Tests use each experiment's framework rather than adding production SDKs.
Disable every experiment to configure an empty project without optional SDKs:

```sh
cmake -S experiments -B build/experiments-disabled -DEXPERIMENT_QT_QUICK=OFF
```

Production builds do not include this directory by default. Explicit root-build
integration is available with `-DAMARANTH_BUILD_EXPERIMENTS=ON`, but independent
configuration is recommended to avoid inheriting production toolchain flags.
No experiment is installed or packaged with the shipping apps.

## Experiments

| Directory | Switch | Purpose |
| --- | --- | --- |
| [`qt-quick`](qt-quick/README.md) | `EXPERIMENT_QT_QUICK` (ON here) | Custom OpenGL surface under Qt Quick controls, overlays and text |
| [`qt-hosting`](qt-hosting/README.md) | `EXPERIMENT_QT_HOSTING` (OFF) | Real JUCE VST3 with a minimal native shell around the shared Qt Quick scene; SDK AudioPluginHost and lifecycle probes. Partial: intermittent teardown assertion/crash remains open. |

## Boundaries

- Reuse mature domain code when evaluating real product behavior; do not copy
  it into an experiment or approximate it and call the result parity.
- Clearly distinguish synthetic framework samples from production behavior.
- Keep dependencies optional and artifacts under ignored `build/` directories.
- A successful demo is evidence for a decision, not permission to migrate a
  production subsystem without design and semantic/interaction tests.
