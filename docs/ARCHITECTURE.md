# HATE architecture

HATE is an independent firmware product for the M-VAVE FM-1. The musical application and DSP are developed independently; the hardware dependency is the reviewed MIT FM-1 Core platform. No source from any reference or third-party firmware application is imported.

## Target

The FM-1 uses the JieLi AC791N / WL82 family and PI32v2 (r3) toolchain. It is not an RP2040. The deliverable is an FM-1 .fwsc update package produced by the target linker and package builder; it is not a raw ELF or app binary.

See [FWSC_BUILD_PATH.md](FWSC_BUILD_PATH.md) for the target dependency, toolchain and release gates. See [RESOURCE_BUDGET.md](RESOURCE_BUDGET.md) for the latest static RAM/flash snapshot and the runtime measurements still required.

## Product tracks

- DRUM: synthesized percussion and separately scheduled generative rhythm.
- BASS: 303-style acid, 808-style sub, Reese.
- DX: six-operator FM.
- SAMPLER: sample playback.

## Runtime principles

- Fixed-capacity event, pattern and voice pools.
- Bounded work per audio block; no heap allocation, I/O, blocking work, UI drawing or flash writes in the audio callback.
- Explicit transport clock and deterministic event ordering.
- Versioned, validated project/preset formats with recoverable saves.
- Hardware APIs isolated behind the FM-1 platform adapter.
- Host float DSP is not assumed to be target-ready: measure PI32v2 cost and stack use, then choose a fixed-point or floating-point implementation per engine.

## Implemented host foundations

- Fixed-capacity event scheduler and deterministic Euclidean/probability renderer.
- Minimal NOR/XIP simulator.
- Portable LIVE interaction model, quantized clip launcher and a runtime that connects active clip slots to pattern-cycle scheduling.
- Compact 4 × 4 × 64 editable pattern store with deterministic probability, swing, atomic scheduler insertion and stale-event cancellation on clip replacement.
- Sample-free DRUM synthesis reference with twelve provisional voice models.
- BASS host-reference synthesis modes (ACID, SUB, REESE) with bounded rendering.
- Shared host audio graph with SPSC event/control queues, DRUM/BASS dispatch, BASS gate timing and stereo signed-Q23 mixing with pan, mute, solo, master level and peak meters.

These are host-side foundations, not yet integrated into a complete audio graph or target application.

## Target audio contract

The reviewed FM-1 Core platform exposes 44.1 kHz, 128-frame stereo signed-Q23 blocks and a render hook called from the audio interrupt. HATE's internal render graph must own the complete bounded block and perform its final Q23 conversion at one boundary. Parameter updates arrive through a bounded command queue and are applied at block/tick boundaries.

## LIVE interaction foundations

The current hardware-control contract is:

- HOME → MIXER, SAVE → CLIPS / LAUNCH, SEQ → PART MUTE, each by one short tap from anywhere.
- GLO → GLOBAL, EDIT → selected-track SOUND page.
- ALGORITHM selects the active HATE track; PRESETS is the single sound-selection entry point.
- 4 × 4 clip matrix, four main parts plus twelve provisional DRUM voice mutes, direct scene action.
- Four encoder mixer routing with persistent labels and values, live per-track peak meters and explicit mute markers. The main mixer currently exposes only the LEVEL and PAN banks, which are routed across all four tracks.

The logical routes and scan-code translation are host-tested. Exact tactile discoverability, LED visibility and black-key scene assignments still require confirmation on the user's physical board revision.

## Visual system

- 240 × 240 RGB565 display.
- Restrained, high-contrast instrument UI with selective pixel feedback.
- Static legibility is the baseline; event-driven sprites are bounded and rendered outside audio interrupt context.
- Dirty rectangles and small partial blits are preferred over continuous full-screen redraw.

## Implementation status and open integration

DRUM, BASS, DX and SAMPLER each have target-side engine modules, bounded control/event queues and target render functions in the diagnostic build. SAMPLER exposes per-slot attack/release envelopes in its SOUND page. Their presence in the link map does not prove that the complete product graph is integrated or that all performance targets are met.

The target now sums all four fixed-point engines into one wider stereo accumulator and applies a shared Q23 soft limiter at the app render boundary; per-track level/pan/mute and peak meters are connected. Still open: shared send/FX/filter routing, finished screen/UI integration, sample import and project persistence, MIDI workflows, measured audio deadline/CPU/stack headroom, and physical FM-1 validation. The target .fwsc packaging path is operational; safe device installation is not yet validated.
