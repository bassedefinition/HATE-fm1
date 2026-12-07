# HATE architecture

HATE is an independent firmware product for the M-VAVE FM-1. The musical application and DSP are developed independently; the hardware dependency is the reviewed MIT FM-1 Core platform. No reference firmware, other firmware, other firmware, other firmware or other firmware application source is imported.

## Target

The FM-1 uses the JieLi AC791N / WL82 family and PI32v2 (r3) toolchain. It is not an RP2040. The deliverable is an FM-1 .fwsc update package produced by the target linker and package builder; it is not a raw ELF or app binary.

See [FWSC_BUILD_PATH.md](FWSC_BUILD_PATH.md) for the target dependency, toolchain and release gates.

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

- HOME → CLIPS, SEQ → PART MUTE, GLO → MIXER, each by one short tap.
- 4 × 4 clip matrix, four main parts plus twelve provisional DRUM voice mutes, direct scene action.
- Four encoder mixer bank routing.
- These logical controls still require mapping to the target platform's actual physical scan codes and validation on the user's hardware revision.

## Visual system

- 240 × 240 RGB565 display.
- Restrained, high-contrast instrument UI with selective pixel feedback.
- Static legibility is the baseline; event-driven sprites are bounded and rendered outside audio interrupt context.
- Dirty rectangles and small partial blits are preferred over continuous full-screen redraw.

## Not implemented

DX and SAMPLER engines, full four-track target graph, master FX, screen renderer integration, MIDI, persistence, target audio integration, .fwsc build and device validation remain open.
