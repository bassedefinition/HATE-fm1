# HATE — DRUM synthesis engine specification

**Status:** host-reference prototype implemented in `src/hate_drum.c`; not yet integrated into the four-track audio engine or validated on the FM-1. This document defines the sample-free direction and the test gates; target CPU cost is unknown.

## Product invariant

DRUM is a synthesized percussion instrument. It must not play drum samples or silently fall back to sample playback. The SAMPLER track is the only dedicated sample-playback track. The rhythm generator is a separate scheduling/variation system: it decides **when** and **how strongly** a voice is triggered; DRUM decides **what the hit sounds like**.

## Multi-voice pattern representation

The DRUM pattern lane uses a 12-bit voice mask per step, a separate 12-bit accent mask, and shared per-step velocity/probability. This permits simultaneous synthesized hits without turning DRUM into twelve separate main tracks. The current compact scheduler contract allows up to four voices on one step; a 64-step DRUM cycle can therefore emit at most 256 trigger events. The other three tracks can contribute up to 64 events each, so the fixed scheduler capacity is 512 events per cycle set. Probability and velocity are per step; accents remain per voice. The 12-bit voice mask and 12-bit accent mask are packed into the existing three-byte step cell, with compact per-step velocity/probability side arrays and a 64-bit masked-step bitmap. This keeps the complete 4-track × 4-slot × 64-step pattern store at 3,744 bytes, below the 4,064-byte FM-1 project scratch limit. Legacy one-voice DRUM steps remain readable.

This is a bounded first pattern representation, not the final generative-rhythm workflow. More per-voice probability/velocity detail can be added only after memory and scheduling measurements.

## Voice model

The first host-reference prototype implements twelve individually addressable drum-voice slots. The final voice count is not frozen until CPU, screen and performance tests are complete.

Proposed voice families:

| Voice | Synthesis ingredients | Character controls |
|---|---|---|
| KICK | sine/low harmonic oscillator, fast pitch drop, amplitude envelope, optional noise click | tune, pitch drop, decay, punch, drive |
| SNARE | tonal body plus deterministic noise through a resonant band/low-pass path | tune, snap, noise/body, decay, tone |
| CLOSED HAT | inharmonic metallic partials plus high-passed noise | metal/noise, brightness, decay |
| OPEN HAT | same synthesis family as closed hat with longer envelope | decay, brightness, metal/noise |
| CLAP | several short noise bursts plus a longer noise tail | burst spacing, snap, tail, tone |
| LOW TOM | sine/partial body with pitch envelope | tune, pitch drop, decay |
| HIGH TOM | same family with higher tuning and shorter envelope | tune, pitch drop, decay |
| RIM | short resonant transient and a small inharmonic/noise component | tune, ring, click, decay |
| PERC 1 | phase-modulated or inharmonic oscillator with optional noise | ratio, index, decay |
| PERC 2 | second independent tonal/noise percussion voice | ratio, tone, decay |
| CYMBAL | inharmonic oscillator bank and high-passed noise, no recorded sample | metal, brightness, decay |
| AUX | assignable synthesized percussion voice; no sample source | model, pitch, tone, decay |

These are useful initial identities, not a promise that every voice must have a unique DSP implementation. Shared synthesis primitives are preferred where they reduce code and CPU cost without making the voices sound interchangeable.

## Shared DSP primitives

Candidate primitives for the first host reference renderer:

- Phase accumulator / band-limited oscillator where required.
- Sine or small waveform lookup for tonal bodies.
- Deterministic noise generator with per-voice seed/state.
- One-pole and low-order resonant filters.
- Exponential or piecewise-linear amplitude and pitch envelopes.
- Soft clipping / bounded drive stage.
- Velocity and accent scaling with predictable ranges.

Avoid per-sample calls to expensive transcendental functions. Compute envelope/filter coefficients when a voice is triggered or its relevant parameters change. Keep the per-sample render path bounded.

## Per-voice controls

The common macro layer should remain consistent across the twelve slots:

1. TUNE
2. DECAY
3. TONE
4. TRANSIENT
5. DRIVE
6. LEVEL
7. PAN
8. SEND

Engine-specific controls can replace irrelevant macros, but the live mixer must always expose LEVEL and the PART MUTE matrix must always address each voice separately. Parameter locks and modulation must use the same normalized parameter model as the other HATE tracks.

## Trigger and choke behaviour

- Trigger events carry velocity and accent information from the sequencer/generator.
- A retrigger policy must be explicit per voice: restart the envelope, layer a bounded tail, or choke the previous instance.
- CLOSED HAT and OPEN HAT should share a choke group by default; a new closed hat can cut an open-hat tail without muting the whole DRUM track.
- Choke groups are voice-level operations, distinct from PART MUTE.
- Muting a drum voice prevents new triggers and silences or fades its current tail according to a documented, click-free rule. The exact rule must be tested before it is frozen.

## Bounded polyphony and voice stealing

No dynamic allocation is permitted in the audio callback. Use fixed voice slots and deterministic voice-stealing rules. The maximum number of simultaneous drum tails is deliberately **not yet fixed**: it must be selected from worst-case measurements on the FM-1, with all four tracks active and master effects enabled.

The host reference renderer must measure:
- Average and worst render time per audio block.
- Maximum active drum voices and tail count.
- Stack and static memory use.
- Cost of each synthesis family individually and all voices together.
- Cost with parameter locks, modulation and master effects active.

Prefer graceful, deterministic voice stealing over unbounded CPU work. Never let a dense drum fill cause the audio callback to miss its deadline.

## Audio-thread contract

- Fixed-capacity state only; no malloc/free.
- No filesystem, sample loading, flash/XIP operations, blocking waits or UI drawing.
- No locks that can wait on the UI thread.
- Control changes arrive through bounded commands and become active at a defined block/tick boundary.
- UI animation is driven from event notifications outside the audio callback.
- The DRUM renderer is initially correct on one core; parallel rendering is an optional later optimization after profiling.

## Validation plan

1. Unit-test envelope curves, pitch sweeps, filter stability, noise determinism and parameter bounds.
2. Render fixed note/velocity/parameter fixtures to deterministic WAV or float buffers.
3. Check no NaN/Inf, no DC runaway, no denormal-related stalls and no unbounded tails.
4. Test retrigger/choke/mute behaviour for clicks and correct voice isolation.
5. Benchmark one voice, typical patterns, maximum proposed voice count and worst-case fill.
6. Profile with BASS, DX, SAMPLER and master effects active.
7. Only then select the FM-1 voice budget and block size; do not infer target headroom from desktop timings.

## Open decisions

- Final voice count and names.
- Whether the two percussion voices and AUX are fixed models or user-selectable synthesis families.
- Exact retrigger and tail policy.
- Maximum active drum voices and voice-stealing priority.
- Per-voice effects vs shared DRUM bus effects.
- Whether DRUM voice parameters are all editable on-device or some are edited in a companion editor.

No drum sample playback path is permitted by the product scope, regardless of these open decisions.
