# HATE — target fixed-point DRUM + BASS + DX + SAMPLER audio proof

## Purpose

This target proof connects the FM-1 LIVE clock and pattern scheduler to four real-time fixed-point instruments: a twelve-part sample-free DRUM engine, a monophonic BASS engine with ACID/SUB/REESE modes, a two-voice six-operator DX engine, and a four-voice PCM sampler. The host floating-point graph is not called from the FM-1 audio interrupt.

## Signal and transport path

1. The target control task reads the FM-1 millisecond clock.
2. A rational tick accumulator advances the LIVE scheduler at 120 BPM (96 ticks per quarter note).
3. DRUM slot 01 contains a 16-step pattern with kick, snare, closed-hat and open-hat events; BASS slot 01 contains a 16-step monophonic acid phrase with accents, slides and two rests.
4. Clip launch is quantized to 24 ticks (one 16th note).
5. Due DRUM events are posted to a 32-slot SPSC trigger queue (31 usable entries); the control task is the sole producer and the audio callback the sole consumer.
6. Scheduled BASS HATE_NOTE_ON / HATE_NOTE_OFF events are routed to a separate 32-slot SPSC queue. Slide and accent flags are preserved.
7. BASS parameter changes use a separate 8-slot SPSC queue and are applied at audio-block boundaries.
8. Scheduled DX HATE_NOTE_ON / HATE_NOTE_OFF events are routed to a bounded DX voice/event queue; DX parameter changes use a separate fixed-capacity queue.
9. The audio callback renders DRUM into stereo signed Q23, then adds BASS, DX and SAMPLER into the same bounded output block.
10. PLAY queues the seeded DRUM, BASS, DX and SAMPLER clips at the same quantized boundary. STOP flushes queued triggers and releases active envelopes. Whole-DRUM mute also clears the DRUM master filter memory in the audio owner, preventing residual panned output after a hard mute. Individual-voice mutes gate DRUM; whole-BASS mute immediately silences BASS.

The twelve DRUM parts are kick, snare, closed hat, open hat, clap, low tom, high tom, rim, perc 1, perc 2, cymbal and aux. There is one active synthesis state per DRUM part; retriggering a part restarts that part, while different parts can sound simultaneously.

BASS is monophonic; its seeded slot 01 phrase uses full-step gates, accent flags, slide flags on alternating steps and rests at steps 8 and 16. The control task tracks the pending gate-off tick; a new note at the same boundary replaces the pending release, allowing the target voice to glide without adding per-sample scheduler work.

DX slot 01 contains a sparse two-voice FM phrase with 80% gates and a deterministic seed. SAMPLER slot 01 contains a 16-step one-shot phrase; notes 60–63 select the four sample slots. The target DX engine has two fixed voices, six operators per voice, bounded note/parameter queues, a sine table and algorithm modulation masks. Whole-DX mute gates its target renderer. The DX SOUND editor has ALGORITHM / ENVELOPE / OPERATOR banks and direct operator focus.

The SAMPLER engine has four fixed mono signed-16 PCM slots (2048 frames each, engine-native rate; no resampling), four polyphonic playback voices, Q16.16 playback-rate interpolation, per-slot LEVEL / PAN / PITCH and bounded trigger/parameter queues. Four original one-shots (KICK / SNARE / HAT / CLAP) are generated into 16,384 bytes of RAM outside the audio callback. A control-task sample-replacement API accepts bounded PCM data only while the track is muted; a loading/render ownership handshake makes the ISR exit before reading PCM RAM during replacement, while active voices and queued triggers are rejected. The handshake uses byte-sized flags, a second ownership check before the render path touches sampler state, and C11 signal fences around ownership changes. Cached min/max preview buckets keep waveform drawing out of the audio callback and avoid rescanning PCM on every UI frame. There is not yet a USB/file import path or persistent sample storage.

## DRUM synthesis

- Twelve sample-free fixed-point voice models.
- Q15 sine wavetable with Q0.32 phase accumulators.
- Deterministic per-voice xorshift noise and a high-pass noise component for snare, hats, clap, cymbal and hybrid percussion voices.
- Per-voice pitch start/end/delta and amplitude start/decay tables.
- Accent and event velocity scale the envelope; closed hat chokes open hat.
- No sample playback, floating-point, dynamic allocation, file access, locks, blocking calls or libm dependency in the render path.
- Render routine and lookup tables are marked for RAM execution/data placement.
- One active synth state per part; fixed state and bounded 128-frame callback.

## BASS synthesis

- Monophonic target voice with ACID, SUB and REESE modes.
- 128-entry Q0.32 MIDI pitch-increment table for the 44.1 kHz target rate; pitch is clamped below 0.22 × sample rate.
- ACID uses selectable saw, square or triangle oscillator; SUB blends two triangle oscillators one octave apart; REESE averages two detuned saw oscillators.
- Bounded 45 ms portamento for slide events; note-off uses a fixed release envelope.
- Velocity and accent scaling, cutoff, resonance, envelope amount, decay, drive, detune, level and sub mix parameters.
- Fixed-point state-variable low-pass; coefficients and pitch table are prepared outside the sample loop.
- The sample loop uses 32-bit integer arithmetic; note/parameter dispatch is bounded by the fixed-capacity queues.
- The BASS renderer adds its mono signal to both Q23 channels and saturates at the signed 24-bit limits.

The target BASS timbres are an early port, not yet a finished 303/808/REESE sound library. The saw oscillator is not yet band-limited; aliasing, resonance, DC, gain staging, slide articulation and hardware listening tests remain open.

## DX synthesis

- Two fixed polyphonic voices, each using a six-operator FM structure.
- Six-operator ratio, level and modulation-index parameters; algorithm and feedback controls.
- Fixed-point sine-table oscillator and bounded envelopes.
- Separate bounded note and parameter queues; audio callback owns voice state.
- Whole-track DX mute is applied to the target renderer.
- The seeded DX clip is routed by the same LIVE scheduler as DRUM and BASS.

## SAMPLER playback

- Four fixed slots × 2048 signed-16 PCM frames (16,384 bytes of sample RAM) and four fixed polyphonic voices.
- Four original factory one-shots (KICK / SNARE / HAT / CLAP) are generated outside the render path; the control-task load API can replace a slot with validated PCM up to the fixed frame limit.
- Slot replacement is rejected while a voice or queued trigger references that slot; the audio callback never copies, allocates or reads files.
- Q16.16 sample interpolation with a 49-entry semitone-ratio table spanning ±24 semitones, LEVEL / PAN / PITCH per slot, normalized START / END trim and four playback modes (SHOT / LOOP / REV / RLOOP); the physical master level scales the sampler bus; bounded 16-entry SPSC trigger and parameter queues.
- Whole-track mute and STOP discard queued triggers and terminate active one-shots.
- Seeded LIVE clip routes notes 60–63 to the four sample slots; EDIT opens the slot page with a cached 55-bucket PCM waveform preview and trim overlays; PRESETS cycles four parameter banks.
- No sample import UI, metadata/persistence, slicing or streaming from external flash yet.

## Target mixer and mute path

DRUM has per-voice level/pan/tone, pitch/noise/decay/punch/drive/choke controls, DRUM bus level/pan/filter, whole-DRUM mute and individual voice mute wired to the target DSP. Four factory kits recall real voice parameters. Separate bounded parameter queues are applied at audio-block boundaries.

BASS has a separate parameter queue and whole-part mute. Its API receives mode, wave, tune, cutoff, resonance, envelope amount, decay, accent, drive, detune, level, sub mix and track pan. The target MIXER binds BASS track level, equal-power stereo pan and filter; the pan law is derived at parameter-block boundaries and applied in the render loop. EDIT opens the BASS SOUND page, where SELECT and K1–K4 expose its parameters across OSCILLATOR / FILTER / ENVELOPE banks. DX has target level/mute/equal-power-pan routing and a three-bank SOUND editor. SAMPLER has four per-slot LEVEL / PAN / PITCH parameter sets and whole-track mute; its track/slot gain is combined with the physical MASTER-pot value before the shared four-engine output limiter. BASS send is not implemented; no send/FX bus is represented as working functionality.

## Event-driven pixel feedback

The 240 × 240 target UI has CLIPS, PART MUTE, MIXER, GLOBAL and SOUND pages. HOME opens MIXER, SAVE opens CLIPS/LAUNCH, SEQ opens PART MUTE, GLO opens GLOBAL and EDIT opens the selected track's SOUND page. ALGORITHM selects the active track; PRESETS cycles four DRUM kits, four BASS sounds, four DX sounds and four SAMPLER parameter banks; manual sound edits mark the selection CUSTOM. DX has a three-bank SOUND editor (ALGORITHM / ENVELOPE / OPERATOR), direct six-operator focus via white keys and K4 cycling. Pixel feedback is sparse and event-driven, confined to a 16 × 16 status aperture. It is rendered from the control task and never from the audio interrupt.

## Tests

The latest green host regression [run 47776334291]([build run link removed]), commit `39466b6d`, covers the existing suite plus:

- All twelve target DRUM voices, deterministic output, queue bounds, accents, mutes and parameter queues.
- Target BASS ACID/SUB/REESE output, Q23 bounds, slide/release, event queue capacity, transport stop, whole-part mute and parameter validation.
- Target DX six-operator output, two-voice allocation, algorithm/parameter validation, bounded note/parameter queues and whole-track mute.
- Target SAMPLER factory slots, PCM replacement safety, playback bounds, mute/STOP, queue capacity, stereo pan and seeded-clip audio routing.
- LIVE scheduler routing, target UI framebuffer simulation, and end-to-end DRUM/BASS/DX/SAMPLER render scenarios.

## Linker-map and package audit

The latest verified historical FM-1 build [run 47776334356]([build run link removed]), commit `39466b6d`, completed PI32v2 compile, link, package and DRUM+BASS+DX+SAMPLER map audit. Later branch changes listed in PROGRESS remain unverified because current Actions attempts fail before logs/steps are produced. Artifacts: HATE-FM1-diagnostic-fwsc (ID 16039084872) and HATE-FM1-link-audit (ID 16040396308).

The inspected linker map records:

- fm1_app_render: 0x01c01226, 50 bytes, .volatile_ram_code.
- hate_target_bass_render: 0x01c01258, 1,432 bytes, .volatile_ram_code.
- hate_target_dsp_render: 0x01c017f0, 1,132 bytes, .volatile_ram_code.
- Shared MIDI pitch table: 512 bytes in .volatile_ram.fm1.
- DX render code and sine/modulation tables are verified in .volatile_ram_code and .volatile_ram.fm1 by the expanded map audit.
- SAMPLER render code and sine table are verified in .volatile_ram_code and .volatile_ram.fm1; four PCM slots occupy 16,384 bytes of RAM BSS, with four voices and fixed trigger/parameter queues also verified in RAM0.
- DRUM lookup tables: 320 bytes; DRUM sine table: 128 bytes.
- BASS state: 44 bytes; BASS mute state: 1 byte.
- BASS gate/control/UI state: 40 bytes; UI text tile buffer: 6,720 bytes.
- BASS event/parameter queues: 128/96 bytes.
- DRUM voice states: 288 bytes; DRUM voice mixer state: 96 bytes; DRUM master/mute state: 19 bytes.
- LIVE runtime state: 12,088 bytes at 0x01c1a96c.
- All audited objects lie within RAM0 VMA 0x1c00000..0x1c7fe00.

The diagnostic artifact contains `fm1.fwsc`; its SHA-256 is `1f60f05187e1e84067ac5fbafc75eecf7a992e70a97277fe2dc9a06859021aae` (app.bin 311,296 bytes).

This verifies successful package generation and selected static RAM placement. It does not establish stack headroom, worst-case ISR execution time, audio deadline margin, updater compatibility or physical hardware behaviour.

## Remaining validation

1. Establish target-side cycle/timing and stack-watermark measurements for simultaneous DRUM+BASS+DX+SAMPLER worst-case activity.
2. Stress all twelve DRUM voices while BASS glides/filters, DX six-operator polyphony and four SAMPLER voices overlap; include repeated retriggers, queue-full conditions, mute changes and control-task jitter.
3. Listen on hardware and tune both engines; add anti-aliasing and improve BASS articulation.
4. Complete BASS pan/send mapping; the seeded clip, EDIT sound page and basic level/filter/master controls are already wired.
5. Add external sample import, metadata, persistence and safe replacement workflow to the fixed-capacity sampler slots.
6. Verify board revision, flash identity, full backup, package identity and recovery path before any installation.

No physical FM-1 has been flashed or tested. This diagnostic package is not yet a safe-to-install release candidate.
