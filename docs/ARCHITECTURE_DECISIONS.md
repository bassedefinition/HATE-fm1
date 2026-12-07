# HATE — architecture decisions

Date: 2026-12-07. These decisions define constraints for prototypes; they do not authorize device flashing.

## ADR-001 — Independent product and application

**Decision:** HATE remains a separate product and independent application. No reference firmware/other firmware/other firmware/other firmware/other firmware application source is imported.

**Reason:** HATE has its own track model, synthesis requirements and UI. Public behaviour and documentation can inform design without copying GPL application code.

## ADR-002 — Four fixed musical roles

**Decision:** Exactly four tracks: DRUM, BASS, DX and SAMPLER. DRUM is synthesized and sample-free; SAMPLER owns sample playback.

## ADR-003 — Host-first validation, target-specific packaging

**Decision:** Develop portable DSP and interaction models on the host, but use the real FM-1 target platform and package path as an early parallel integration target.

**Reason:** Host tests are fast and safe, but a host-only repository cannot deliver the requested .fwsc. The target silicon, linker, runtime, update loader and package identity must be exercised before the product is considered firmware.

**Gate:** No device install until board revision, JEDEC flash ID, complete backup and tested recovery path are verified.

## ADR-004 — Real-time audio isolation

**Decision:** Audio rendering uses bounded work and fixed-capacity memory. No heap allocation, filesystem access, flash erase/program, blocking waits or UI drawing in the audio callback.

## ADR-005 — Generative rhythm is editable

**Decision:** Rhythm generation remains separate from DRUM synthesis. Generated events must become visible/editable pattern data; deterministic seeds support reproducible projects.

## ADR-006 — UI is an instrument subsystem

**Decision:** The UI uses a stable navigation grammar, visible parameter labels/values and safe destructive actions. It must be tested at 240 × 240, not designed as a scaled desktop UI.

## ADR-007 — Single-core correctness before parallel optimization

**Decision:** Make scheduling and audio correct and measurable on one core first. Consider parallel rendering only if profiling proves it is needed.

## ADR-008 — Recoverable persistence

**Decision:** Project/preset formats are versioned and validated. Saves must survive interruption without destroying the only valid copy.

## ADR-009 — One-tap LIVE essentials

**Decision:** CLIPS, PART MUTE and MIXER are each reachable from anywhere with one short tap. No long-press or menu traversal is required.

- CLIPS: 4 × 4 track/slot grid, quantized launch, queued/playing feedback, scene launch and safe capture/copy.
- PART MUTE: four main tracks and individual DRUM voices, with DRUM master mute distinct from voice mutes.
- MIXER: main track and drum-voice level/pan/mute/solo/meter controls with master close at hand.

Provisional mapping: HOME → MIXER, SAVE → CLIPS/LAUNCH, SEQ → PART MUTE; GLO → GLOBAL; EDIT → SOUND. ALGORITHM selects the active track; PRESETS is reserved for preset selection. Physical scan-code validation remains open.

## ADR-010 — Minimal instrument UI with bounded pixel feedback

**Decision:** Restrained high-contrast information design with selective playful pixel animations. Every animated state has a static equivalent; animations are event-driven and outside audio context.

## ADR-011 — Physical panel is the interaction budget

**Decision:** Design around the FM-1's 240 × 240 display, physical buttons, 27 keys, seven encoders and master control. Exact physical scan-code mapping remains a hardware gate.

## ADR-012 — DRUM is strictly sample-free

**Decision:** DRUM has no sample playback path. The current twelve-voice host model is provisional and must be profiled before voice count is frozen.

## ADR-013 — BASS is one track with three synthesized modes

**Decision:** BASS is one track with ACID 303, SUB 808 and REESE modes. The host reference and a separate fixed-point target renderer implement monophonic ACID, sub-octave SUB and two-oscillator REESE. Target stereo width, hardware-facing parameter mapping and real-time performance are not yet validated.

## ADR-014 — FM-1 target platform and .fwsc packaging

**Decision:** The target is JieLi AC791N / WL82 using PI32v2 (r3), not RP2040. Use the reviewed MIT-licensed FM-1 Core platform at rgrvmusic/fm1-core commit d024ad3837568f5e784272aa34e1bf49aaa053b8, after retaining its MIT notice and the separate SDK/vendor notices.

**Reason:** This provides a documented 240 × 240 display, panel input, 44.1 kHz/128-frame Q23 audio hook and target-specific linker/package path without importing GPL application code.

**Gate:** Build and structurally validate a minimal diagnostic .fwsc before integrating the full audio graph. No installation until flash identity, full backup and recovery are independently verified.

## ADR-015 — Compact editable pattern store

**Decision:** Use a fixed 4-track × 4-clip × 64-step content store. Each step is three bytes: note, velocity/accent and probability/slide. Each clip carries length, swing, seed and instrument mode. A cycle is rendered deterministically and inserted into the event scheduler atomically.

**Reason:** The 3,200-byte store fits below the FM-1 runtime's documented 4,064-byte project scratch area, leaving room for project metadata. The 256-event scheduler can accept one full 64-step cycle per track without requiring dynamic allocation.

**Limit:** This is the first compact step representation, not the final project serializer. It currently stores one note/trigger per step and a per-clip gate percentage; chord/event stacks, per-step gate, parameter locks and audio-voice dispatch remain future work.

## ADR-016 — LIVE clip changes are scheduler transactions

**Decision:** The LIVE runtime applies quantized clip state changes, cancels stale future events for replaced tracks, drains due events, then atomically schedules the next active pattern cycle. The scheduler has a fixed 256-event capacity, sufficient for one full 64-step cycle on each of four tracks.

**Reason:** Clip launching must not leave ghost notes from the previous clip or overflow the bounded event queue at a cycle boundary.

**Limit:** The runtime is a host-tested scheduling model only. Note gate/off handling, dispatch to instrument voices, and exact target block/tick conversion remain open.

## ADR-017 — One bounded stereo Q23 host audio graph

**Decision:** DRUM and BASS are dispatched from the shared event scheduler into fixed voice state, rendered in bounded blocks, mixed to stereo and converted to signed Q23 at one output boundary. Track level, equal-power pan, mute, solo, master level and peak meters are part of the shared graph.

**Reason:** The FM-1 target runtime uses stereo Q23 blocks. Keeping the host graph's output contract aligned with the target makes later integration measurable and reduces conversion ambiguity.

**Limit:** The host graph is the complete DRUM/BASS reference, while the target now integrates fixed-point DRUM, BASS and DX engines. SAMPLER, target audio interrupt timing, combined worst-case profiling, master FX and full four-track integration remain open.

## ADR-018 — Audio callback owns voice state

**Decision:** Scheduler/control work publishes note events through a 256-entry SPSC queue. UI/control mixer changes use a separate 32-command SPSC queue. Only the audio callback consumes these queues and mutates synthesis voices/mixer state.

**Reason:** Directly mutating voice or mixer state from the UI/scheduler task would race with the audio renderer. Fixed queues establish explicit ownership and bounded block-boundary updates.

**Limit:** Each queue has exactly one producer and one consumer. Additional event sources must be serialized upstream. Overflow is counted and returned to the caller. Target interrupt timing and atomic/compiler-barrier behaviour still require PI32v2 profiling and hardware validation.

## ADR-019 — Compact polyphonic DRUM steps

**Decision:** DRUM pattern steps store a 12-bit voice trigger mask, a 12-bit per-voice accent mask, and shared velocity/probability. Up to four voices may trigger on one step. The scheduler capacity is 512 events so a 64-step DRUM cycle (256 triggers) can coexist with three 64-event pitched/sample tracks.

**Reason:** A single note per DRUM step cannot express a usable kick/snare/hat groove. Twelve independent full note lanes would waste memory. The mask representation preserves simultaneous hits with a compact, bounded pattern store.

**Limit:** Velocity and probability are currently shared per step; accent is per voice. Four hits per step is a deliberate initial bound, not a final sound-design limitation. Host tests validate a full 448-event four-track cycle; target RAM and scheduling deadlines still require measurement.


## ADR-020 — Fixed-point target BASS is isolated from the host renderer

**Decision:** The FM-1 target uses a separate integer-only BASS renderer with its own bounded note-event and parameter SPSC queues. The host floating-point BASS implementation is not linked into the target audio callback.

**Reason:** The PI32v2 target requires bounded work and predictable memory. A dedicated target implementation keeps transcendental math and host libm out of the audio interrupt, while preserving the same three musical modes.

**Current scope:** One monophonic voice, ACID/SUB/REESE, Q0.32 pitch table, bounded glide/release, fixed-point filter and whole-part mute. BASS events are routed from the LIVE scheduler; a seeded 16-step BASS clip launches with DRUM. Track level/filter and global master gain are bound; EDIT opens a three-bank SOUND page for the twelve target parameters.

**Gate:** The linker map verifies target code/table/state placement in RAM. This does not prove execution time. Measure worst-case DRUM+BASS+DX block cost and stack headroom on a validated PI32v2 timing method before adding SAMPLER or declaring the audio deadline safe.


## ADR-021 — BASS sound design uses an explicit EDIT page and three parameter banks

**Decision:** EDIT opens a dedicated BASS SOUND page. SELECT cycles OSCILLATOR, FILTER and ENVELOPE banks; K1–K4 edit the four parameters displayed in the active bank.

**Reason:** The three one-tap LIVE essentials (CLIPS, PART MUTE and MIXER) must remain directly reachable without modifier gestures. Sound design is a separate workflow and should not overload the mixer or the performance matrix.

**Current scope:** ACID/SUB/REESE mode, waveform, tune, detune, cutoff, resonance, envelope modulation, drive, decay, accent, sub mix and voice level are exposed on the EDIT → SOUND page. Changes pass through the bounded target parameter queue and are applied at audio-block boundaries.

**Gate:** This is currently BASS-only. DX and SAMPLER sound pages must follow their engine models; no unsupported parameter controls should be shown as functional.

## ADR-022 — reference firmware is the read-only interaction reference

**Decision:** Use the user's reference firmware firmware as the primary reference for interaction decisions already refined beyond other firmware. reference firmware is strictly read-only in this workflow: inspect its observable behaviour, documentation and source to understand it, but never create branches, commits, edits, releases or other writes in the reference firmware repository.

**Verified interaction lessons to transfer into HATE:**

- **HOME is the mixer.** reference firmware's HOME/TRACKS page is the four-track mixer with LEVEL, PAN, MUTE and SOLO. HATE's HOME short tap opens its main MIXER.
- **SAVE is a global LAUNCH entry.** reference firmware's SAVE button opens the clip-launch page from anywhere; its SAVE page family then leads into SONG/PROJECT and related project operations. HATE's SAVE short tap opens CLIPS from anywhere. Project persistence remains a separate unfinished HATE feature; do not claim a save is complete.
- **ALGORITHM selects the track.** Keep one global active-track selector for DRUM, BASS, DX and SAMPLER. It also selects which engine's SOUND page is in focus.
- **PRESETS is the only sound-selection door.** Do not scatter preset selection across engine pages. The physical PRESETS encoder now cycles four original BASS and four original DX factory presets. DX SOUND has ALGORITHM / ENVELOPE / OPERATOR banks and direct six-operator focus; DRUM/SAMPLER catalogs and persistent preset recall remain future work.
- **One centralized GRPS-style page map.** reference firmware uses one authoritative group table to map a button and track family to its ordered pages, and resolves a page back to its owning button. HATE now begins with one central route table for its top-level destinations; extend that same source of truth as engine page groups arrive. Avoid duplicate routes to the same page without a deliberate reason.
- **Distinct domains.** Keep HOME/MIXER, GLO/GLOBAL, SAVE/LAUNCH and EDIT/SOUND separate. SELECT changes the current page/parameter bank; K1–K4 keep visible context labels.
- **PULSE page hierarchy.** Reuse KIT → SOUND → SOURCE → FILTER → HIT → AMP → MIX as an organizational reference for HATE's synthesized DRUM voices, adapting it to HATE's engine.

**Validation lessons to transfer:**

- reference firmware's PC twin runs the firmware against a simulated FM-1 HAL, drives physical buttons/keys and the web-editor protocol, simulates restarts/power cuts, and checks audio/UI behaviour under measured simulated time.
- reference firmware's store tests inject power loss at every erase/program operation (39 cut points in the current test) and require either the complete previous project or the complete new one to survive.
- reference firmware fuzzes project files, legacy project/record formats, user sound slots and slices, FM6/SYN images, sound-bank data and editor frames. MIDI has dedicated parser tests and end-to-end twin scenarios.
- HATE should build the same progression when corresponding subsystems exist: parser fuzzing, MIDI/editor round-trips, project save/load round-trips and systematic power-cut testing.
- Profile audio and UI together under worst-case load; UI animation and storage must never block the audio deadline.

**Do not copy without measurement:** reference firmware's float audio engine, dual-core scheduling, voice count, sequencer length, exact gesture timing, engine code or project format are not HATE requirements. HATE keeps its independent four-track model and bounded target path until target profiling supports a change.

**Boundary:** No reference firmware source file is copied into HATE. This ADR records design and validation lessons only; HATE remains a clean-room, independent implementation.
