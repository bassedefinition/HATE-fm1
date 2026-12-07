# HATE — M-VAVE FM-1

HATE is an independent experimental firmware project for the M-VAVE FM-1 hardware platform.

The instrument is organized around four fixed musical parts:

- **DRUM** — synthesized percussion with polyphonic voice triggering
- **BASS** — ACID, SUB and REESE synthesis modes
- **DX** — six-operator FM synthesis
- **SAMPLER** — sample playback and clip-based workflows

## Project structure

| Path | Purpose |
| --- | --- |
| `src/` | Portable instrument logic, target audio, UI and instrument engines |
| `host/` | FM-1 hardware stubs and host-side simulator |
| `tests/` | Unit, runtime, DSP and UI regression tests |
| `tools/` | Hardware-map audit and firmware build helpers |
| `docs/` | Architecture, audio, hardware, UI and packaging specifications |

## Development

The host build is the first validation layer. It exercises portable logic and simulated hardware without requiring an FM-1 device.

```sh
make test
make twin
```

The target packaging workflow and its prerequisites are documented in [FWSC_BUILD_PATH](docs/FWSC_BUILD_PATH.md). A successful host test is not evidence that a device-ready firmware package has been produced.

## Design and safety

HATE uses bounded audio work, fixed-capacity data structures and explicit separation between UI/control work and the audio callback. See [SAFETY](docs/SAFETY.md), [TESTING](docs/TESTING.md) and the architecture decision record for current constraints and validation gates.

Do not install experimental firmware until the board revision and flash identity are confirmed, a complete backup exists, and a recovery path has been tested.

## Status

This repository is an active development snapshot. Some target integration, performance measurements and hardware validation remain open. The documentation distinguishes host-validated behaviour from work that still requires target verification.
