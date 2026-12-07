# HATE — BASS engine specification

**Status:** host-reference DSP implemented; target fixed-point BASS engine now compiles into the FM-1 package and receives scheduled note events. Target parameter API, whole-part mute, seeded BASS clip, track level/filter, global master gain and a three-bank EDIT → SOUND page are implemented. Sound validation and real-time profiling remain open.

## Product role

BASS is one of HATE's four fixed tracks. It covers three complementary synthesized bass characters:

1. **ACID 303** — monophonic saw/square/triangle voice with accent, slide/legato, resonant low-pass filtering, envelope modulation and drive.
2. **SUB 808** — triangle-based low-frequency voice with a controllable sub-octave blend, bounded transient and low-pass tone shaping.
3. **REESE** — two detuned saw oscillators with beating and a shared low-pass filter.

These are modes of the BASS track, not three additional tracks.

## Host reference

- Fixed-capacity voice state; no dynamic allocation.
- 32-bit phase accumulators and polyBLEP correction for saw/square edges.
- 128-entry MIDI pitch-increment table built during initialization; tune and REESE detune ratios are recalculated on parameter updates, not on note events.
- Monophonic note-on/note-off and a bounded 45 ms integer portamento trajectory for slide.
- Velocity, accent, tune, cutoff, resonance, envelope amount, decay and drive controls.
- SUB's second oscillator is one octave below the fundamental.
- REESE uses a fixed two-oscillator pair with bounded detune.
- State-variable low-pass with coefficients calculated on control updates, not per sample.
- Block renderer bounded to HATE_BASS_MAX_BLOCK frames.
- Deterministic output and range/parameter/release tests.

## FM-1 target fixed-point port

The target implementation is a separate integer-only renderer; it does not call the host floating-point DSP.

- One monophonic BASS voice, dispatched from scheduled HATE_NOTE_ON / HATE_NOTE_OFF events.
- 128-entry Q0.32 MIDI pitch-increment table for 44.1 kHz, capped at 0.22 × sample rate.
- ACID: selectable saw, square or triangle waveform.
- SUB: two triangle oscillators, with the second one octave below and a controllable blend.
- REESE: two detuned saw oscillators.
- Bounded 45 ms glide, note-off release, velocity/accent scaling.
- Fixed-point state-variable low-pass and drive stage.
- Bounded SPSC queues: 32 note events and 8 parameter updates; audio callback is the sole consumer.
- Parameter queue supports mode, waveform, tune, cutoff, resonance, envelope amount, decay, accent, drive, detune, level and sub mix.
- Whole-BASS mute flushes queued notes and hard-gates the active voice.
- EDIT opens the BASS SOUND page; SELECT cycles OSCILLATOR / FILTER / ENVELOPE banks and K1–K4 edit the 12 exposed parameters.
- Target slot 01 is seeded with a 16-step phrase; pattern gate ticks drive note release, while same-boundary retriggers can preserve slide/legato.
- BASS track level and filter are bound to the target MIXER; the physical master knob scales BASS and DRUM output.
- Renderer adds mono output to both channels of the shared stereo signed-Q23 target buffer.
- The per-sample loop is 32-bit integer arithmetic; pitch/detune setup uses bounded 32-bit operations.

The current target renderer is 1,432 bytes in .volatile_ram_code; its 512-byte pitch table is in .volatile_ram.fm1. The linker-map audit also records 44 bytes of voice state, a 128-byte note queue and a 96-byte parameter queue. These are static placement/size facts, not cycle-count or deadline measurements.

## Known target limitations

- A seeded BASS clip now launches alongside DRUM on PLAY; the phrase is a diagnostic musical starting point, not a final preset.
- BASS track level and filter are bound to MIXER; mode, waveform, tune, detune, resonance, envelope amount, drive, decay, accent, sub mix and voice level are bound to the SOUND page.
- Target BASS is mono/centered; REESE stereo width, independent pan and send are not implemented.
- Target saw/square oscillators are not yet band-limited; aliasing needs review.
- Filter resonance, envelope curves, slide legato, DC behaviour and gain staging need listening tests and golden-render comparisons.
- No physical FM-1 audio test or PI32v2 cycle measurement has been performed.

## Remaining sound-design work

- Improve acid articulation: slide legato, accent envelope interaction, note priority and predictable repeated-note retrigger.
- Add a dedicated sub pitch transient and DC/ultrasonic measurements.
- Compare filter character and stability with golden renders and high-resonance stress tests.
- Define parameter-lock smoothing and block-boundary updates.
- Add stereo rendering so REESE width becomes a real spatial parameter.
- Profile cost and stack use on the actual PI32v2 target with DRUM active.

## Runtime constraints

- Fixed-size oscillator/filter/envelope state.
- No dynamic allocation, file access, flash access or blocking work in the audio callback.
- No transcendental calls in target render/dispatch; pitch is table-based.
- Bounded oscillator count: one ACID oscillator, two SUB oscillators or two REESE oscillators.
- Parameter updates arrive through a bounded command path and are applied at a known block/tick boundary.
- The host implementation uses float and libm; do not assume target timing or target floating-point performance until measured.

## Validation plan

1. Pitch accuracy across the playable range and octave boundaries.
2. ACID slide trajectory continuity over the full 45 ms ramp, note retrigger and accent behaviour.
3. Filter stability at high resonance and low cutoff.
4. SUB low-frequency stability, transient control and DC/ultrasonic checks.
5. REESE beating rate and detune range; add mono compatibility once stereo rendering exists.
6. Deterministic output for fixed note/parameter sequences.
7. CPU cost per block with DRUM active and the full four-track workload simulated.
8. No audio deadline miss during clip launch, parameter locks, fills or mixer changes.

Do not freeze polyphony, filter topology or oversampling until measured on the FM-1. The target's exact audio block size and CPU headroom remain hardware-validation gates.
