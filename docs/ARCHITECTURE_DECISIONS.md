# HATE — architecture decisions

Date: 2026-12-07. These decisions define constraints for prototypes; they do not authorize device flashing.

## ADR-001 — Independent product and application

**Decision:** HATE remains a separate product and independent application. No external firmware application source is imported.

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

Provisional mapping: HOME → CLIPS, SEQ → PART MUTE, GLO → MIXER. Physical scan-code validation remains open.

## ADR-010 — Minimal instrument UI with bounded pixel feedback

**Decision:** Restrained high-contrast information design with selective playful pixel animations. Every animated state has a static equivalent; animations are event-driven and outside audio context.

## ADR-011 — Physical panel is the interaction budget

**Decision:** Design around the FM-1's 240 × 240 display, physical buttons, 27 keys, seven encoders and master control. Exact physical scan-code mapping remains a hardware gate.

## ADR-012 — DRUM is strictly sample-free

**Decision:** DRUM has no sample playback path. The current twelve-voice host model is provisional and must be profiled before voice count is frozen.

## ADR-013 — BASS is one track with three synthesized modes

**Decision:** BASS is one track with ACID 303, SUB 808 and REESE modes. Current host reference implements monophonic ACID, sub-octave SUB and two-oscillator REESE. Stereo width and target performance are not yet implemented or claimed.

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

**Limit:** The portable LIVE scheduler remains host-tested. The FM-1 target control task now advances its internal clock, dispatches DRUM/BASS/DX/SAMPLER events into bounded engine queues and applies BASS/DX gate-off deadlines. External MIDI clock/input, physical timing verification and worst-case interrupt deadline measurements remain open.

## ADR-017 — One bounded stereo Q23 host audio graph

**Decision:** DRUM and BASS are dispatched from the shared event scheduler into fixed voice state, rendered in bounded blocks, mixed to stereo and converted to signed Q23 at one output boundary. Track level, equal-power pan, mute, solo, master level and peak meters are part of the shared graph.

**Reason:** The FM-1 target runtime uses stereo Q23 blocks. Keeping the host graph's output contract aligned with the target makes later integration measurable and reduces conversion ambiguity.

**Limit:** The host-reference graph still models only DRUM and BASS. The separate FM-1 target path now has fixed-point DRUM/BASS/DX/SAMPLER renderers, a wider four-track accumulator and one final Q23 soft limiter. Worst-case target CPU/stack, physical playback, shared master FX and send/filter routing remain open.

## ADR-018 — Audio callback owns voice state

**Decision:** Scheduler/control work publishes note events through a 256-entry SPSC queue. UI/control mixer changes use a separate 32-command SPSC queue. Only the audio callback consumes these queues and mutates synthesis voices/mixer state.

**Reason:** Directly mutating voice or mixer state from the UI/scheduler task would race with the audio renderer. Fixed queues establish explicit ownership and bounded block-boundary updates.

**Limit:** Each queue has exactly one producer and one consumer. Additional event sources must be serialized upstream. Overflow is counted and returned to the caller. Target interrupt timing and atomic/compiler-barrier behaviour still require PI32v2 profiling and hardware validation.

## ADR-019 — Compact polyphonic DRUM steps

**Decision:** DRUM pattern steps store a 12-bit voice trigger mask, a 12-bit per-voice accent mask, and shared velocity/probability. Up to four voices may trigger on one step. The scheduler capacity is 512 events so a 64-step DRUM cycle (256 triggers) can coexist with three 64-event pitched/sample tracks.

**Reason:** A single note per DRUM step cannot express a usable kick/snare/hat groove. Twelve independent full note lanes would waste memory. The mask representation preserves simultaneous hits with a compact, bounded pattern store.

**Limit:** Velocity and probability are currently shared per step; accent is per voice. Four hits per step is a deliberate initial bound, not a final sound-design limitation. Host tests validate a full 448-event four-track cycle; target RAM and scheduling deadlines still require measurement.


## ADR-020 — instrument workflow and validation principles

**Decision:** HATE uses a centralized navigation model, one-tap access to LIVE essentials, clear clip-launch feedback, consistent encoder grammar and a host twin that exercises the same portable UI/runtime logic.

**Design rules:**

- **One navigation source of truth:** keep page families and button-to-page routing centralized. Avoid scattered per-screen navigation exceptions and redundant paths.
- **No hidden essential actions:** make performance destinations reachable from anywhere in one short press. CLIPS, PART MUTE and MIXER remain direct destinations.
- **A useful HOME:** HOME opens the four-track mixer immediately; the clip launcher remains one tap away. No dead-end landing page.
- **Global launch and safe persistence:** clip launch and queued-state feedback remain available from the dedicated LIVE path. SAVE is reserved for safe project/clip persistence when that workflow is implemented.
- **Predictable sound selection:** PRESETS is the consistent sound-selection entry point for each instrument family.
- **Contextual pages, consistent encoder grammar:** page groups may differ by instrument, but K1–K4 retain persistent labels, values and predictable focus.
- **DRUM workflow:** separate kit, source, hit, amp and mix responsibilities; keep per-voice mixing distinct from the main four-track mixer.
- **Robustness is part of the feature:** exercise the portable firmware/UI logic with simulated keys, encoders, display, timing, storage and fault injection. Add interruption/power-loss save tests, damaged-project fuzzing, MIDI/editor round-trips and bounded-render stress tests as the relevant HATE subsystems arrive.

**Do not assume without measurement:**

- A more ambitious audio architecture or larger voice budget is not automatically suitable for HATE. Keep single-core correctness first until target profiling justifies parallel work.
- Sequencer length, project format, sound engines and exact key gestures are HATE product decisions, not requirements inherited from other applications.
- Pixel animation remains event-driven, bounded and outside the audio callback; the static state must always communicate the same information.

**Acceptance:** before freezing HATE navigation and LIVE UX, test common tasks on the physical FM-1: select a sound, reach the mixer, launch a clip/scene, save and restore a project, edit a step, mute a part and recover from an interrupted save. Record any extra press, ambiguous state or hidden action as a defect to remove or justify.
