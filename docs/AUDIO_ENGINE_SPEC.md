# HATE — shared audio engine

**Status:** host-reference audio graph implemented for DRUM and BASS. DX and SAMPLER remain unimplemented. No FM-1 audio integration or target profiling has been performed.

## Signal path

1. The LIVE/control scheduler advances quantized clip state and creates pattern events.
2. hate_audio_live_advance forwards due events into a fixed SPSC event queue.
3. At the audio block boundary, hate_audio_render_q23_at drains mixer commands and due note/trigger events, expires BASS note gates, then renders the active voices.
4. DRUM and BASS render into fixed scratch buffers.
5. The track mixer applies level, equal-power pan, mute and solo; the master applies level and a bounded rational soft clip.
6. Interleaved stereo signed Q23 samples are written at the output boundary.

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
- DX and SAMPLER events are counted as unhandled until their engines are implemented.

## Real-time properties

- Fixed-capacity voice state, scratch buffers and queues; no dynamic allocation.
- No display, filesystem, flash, network, blocking wait or lock in the audio render path.
- BASS MIDI pitch increments are precomputed at initialization. Per-note dispatch uses table lookup and multiplication; filter coefficients and detune ratios are calculated when parameters change.
- Mixer pan gains are calculated by the control producer and applied from the bounded command queue at block boundaries.
- The audio callback has bounded event-drain limits (256 note/trigger events and 32 mixer commands) and a maximum render block of 256 frames.
- The host graph uses floating-point synthesis and still needs target-specific profiling. Bounded does not yet mean deadline-verified.

## Target format

The reviewed FM-1 Core platform uses 44.1 kHz, 128-frame stereo signed-Q23 blocks. HATE's host graph can render 128-frame Q23 blocks, but the current FM-1 diagnostic application deliberately outputs silence. The host graph is not yet connected to the FM-1 interrupt or platform mixer.

## Validation

- Event-to-DRUM trigger and event-to-BASS note dispatch.
- BASS gate release at the expected tick and slide/accent forwarding.
- End-to-end LIVE clip → pattern → scheduler → event queue → BASS voice.
- Mixer mute, solo, pan, master level and peak meters.
- Q23 output range, block bounds and queue overflow behaviour.
- Remaining: full four-track workload, concurrent stress, audio deadline profiling, DX/SAMPLER engines, master FX and hardware listening tests.
