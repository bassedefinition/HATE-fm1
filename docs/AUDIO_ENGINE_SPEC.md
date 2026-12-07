# HATE — shared audio engine

**Status:** the host-reference audio graph implements DRUM and BASS. The FM-1 diagnostic target path connects fixed-point DRUM, BASS, DX and SAMPLER renderers to the platform's 128-frame audio hook. A shared wide accumulator and final Q23 soft limiter prevent inter-track hard clipping in host simulation. No physical-device listening or worst-case target profiling has been completed.

## Signal path

1. The LIVE/control scheduler advances quantized clip state and creates pattern events.
2. hate_audio_live_advance forwards due events into a fixed SPSC event queue.
3. At the audio block boundary, hate_audio_render_q23_at drains mixer commands and due note/trigger events, expires BASS note gates, then renders the active voices.
4. DRUM and BASS render into fixed scratch buffers.
5. The track mixer applies level, equal-power pan, mute and solo; the master applies level and a bounded rational soft clip.
6. Interleaved stereo signed Q23 samples are written at the output boundary.

## FM-1 target signal path

The target application uses the same LIVE/control scheduler but a separate fixed-point renderer path:

1. The control task advances the internal clock and queues due DRUM, BASS, DX and SAMPLER events into bounded engine queues.
2. The DRUM renderer initializes the stereo signed accumulator for the 128-frame block.
3. BASS, DX and SAMPLER add their per-track output into the wider signed 32-bit accumulator. The intermediate sum may exceed Q23 but remains bounded by the four engine outputs and is not exposed as final audio.
4. The app render hook applies one shared shift-only fixed-point soft limiter to every output sample; its transfer uses adds and shifts rather than a variable divide, then returns bounded signed Q23 stereo to FM-1 Core.
5. The FM-1 audio callback owns the final block; render code and lookup tables are placed in the designated volatile-RAM regions.

Track level, pan and mute are connected for all four target engines. The master potentiometer is incorporated into the per-track gains. A shared send/FX/filter graph, solo, external sample import and project persistence are not yet implemented. The limiter is not a substitute for mastering or a complete FX chain.

## Bounded queues

| Queue | Capacity | Producer | Consumer |
|---|---:|---|---|
| Event queue | 256 × 16-byte events | One scheduler/control task | Audio callback |
| Mixer command queue | 32 commands | One serialized UI/control task | Audio callback |
| Pattern scheduler | 512 events | LIVE scheduler | LIVE scheduler dispatch |

Both audio-facing queues use fixed storage and single-producer/single-consumer indices. Queue overflow is counted and surfaced; events are never silently overwritten. MIDI and other event sources must be serialized through the scheduler rather than writing as additional producers.

## Event and gate semantics

- DRUM HATE_TRIGGER events trigger one of twelve synthesized voices; accent is carried as an event flag.
- BASS HATE_NOTE_ON events carry MIDI note, velocity, accent, slide and a 16-bit gate duration in ticks.
- The BASS gate is released by the audio callback when the block tick reaches the event's gate deadline; this avoids inserting a second scheduler event for every note.
- The compact pattern format stores a per-clip gate percentage (default 50%), not a per-step gate value.
- In the host reference graph, DX and SAMPLER are not yet represented; the separate FM-1 target path has dedicated DX note and SAMPLER trigger queues and renderers.

## Real-time properties

- Fixed-capacity voice state, scratch buffers and queues; no dynamic allocation.
- No display, filesystem, flash, network, blocking wait or lock in the audio render path.
- BASS MIDI pitch increments are precomputed at initialization. Per-note dispatch uses table lookup and multiplication; filter coefficients and detune ratios are calculated when parameters change.
- Mixer pan gains are calculated by the control producer and applied from the bounded command queue at block boundaries.
- The audio callback has bounded event-drain limits (256 note/trigger events and 32 mixer commands) and a maximum render block of 256 frames.
- The host graph uses floating-point synthesis and still needs target-specific profiling. Bounded does not yet mean deadline-verified.

## Target format

The reviewed FM-1 Core platform uses a 44.118 kHz hardware timing rate and 128-frame stereo signed-Q23 blocks. HATE's diagnostic target app hook is connected to the FM-1 audio callback. The target build and linker map verify compilation, package structure and static section placement; they do not prove physical playback, deadline compliance or stack headroom.

## Validation

- Event-to-DRUM trigger and event-to-BASS note dispatch.
- BASS gate release at the expected tick and slide/accent forwarding.
- End-to-end LIVE clip → pattern → scheduler → event queue → BASS voice.
- Host graph: mixer mute, solo, pan, master level and peak meters; Q23 output range, block bounds and queue overflow behaviour.
- Target path: four engine render tests, mute/level/pan UI integration, sampler envelope tests, GLOBAL audio-health UI, combined-engine Q23 output bounds and no-rail-hit assertion in the host twin.
- Linker map: four render paths, queues, lookup tables and audio-health state placed in target RAM regions.
- Remaining: physical FM-1 listening, worst-case audio deadline and stack high-water measurements, sustained stress, shared FX/send/filter routing and external sample/project workflows.
