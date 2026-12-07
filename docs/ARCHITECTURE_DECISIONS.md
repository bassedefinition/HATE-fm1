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

**Limit:** The runtime is a host-tested scheduling model only. Note gate/off handling, dispatch to instrument voices, and exact target block/tick conversion remain open.

## ADR-017 — One bounded stereo Q23 host audio graph

**Decision:** DRUM and BASS are dispatched from the shared event scheduler into fixed voice state, rendered in bounded blocks, mixed to stereo and converted to signed Q23 at one output boundary. Track level, equal-power pan, mute, solo, master level and peak meters are part of the shared graph.

**Reason:** The FM-1 target runtime uses stereo Q23 blocks. Keeping the host graph's output contract aligned with the target makes later integration measurable and reduces conversion ambiguity.

**Limit:** The current graph is host-reference only. DX and SAMPLER are not implemented; target floating-point cost, audio interrupt timing, master FX and full target integration remain open.

## ADR-018 — Audio callback owns voice state

**Decision:** Scheduler/control work publishes note events through a 256-entry SPSC queue. UI/control mixer changes use a separate 32-command SPSC queue. Only the audio callback consumes these queues and mutates synthesis voices/mixer state.

**Reason:** Directly mutating voice or mixer state from the UI/scheduler task would race with the audio renderer. Fixed queues establish explicit ownership and bounded block-boundary updates.

**Limit:** Each queue has exactly one producer and one consumer. Additional event sources must be serialized upstream. Overflow is counted and returned to the caller. Target interrupt timing and atomic/compiler-barrier behaviour still require PI32v2 profiling and hardware validation.

## ADR-019 — Compact polyphonic DRUM steps

**Decision:** DRUM pattern steps store a 12-bit voice trigger mask, a 12-bit per-voice accent mask, and shared velocity/probability. Up to four voices may trigger on one step. The scheduler capacity is 512 events so a 64-step DRUM cycle (256 triggers) can coexist with three 64-event pitched/sample tracks.

**Reason:** A single note per DRUM step cannot express a usable kick/snare/hat groove. Twelve independent full note lanes would waste memory. The mask representation preserves simultaneous hits with a compact, bounded pattern store.

**Limit:** Velocity and probability are currently shared per step; accent is per voice. Four hits per step is a deliberate initial bound, not a final sound-design limitation. Host tests validate a full 448-event four-track cycle; target RAM and scheduling deadlines still require measurement.


## ADR-020 — reference firmware is the primary interaction and validation reference

**Decision:** Use the user's reference firmware firmware (B5.27) as the primary reference for lessons already solved on the FM-1, especially where reference firmware corrected other firmware's navigation and workflow friction. HATE remains its own product: reuse proven principles and verified behaviour, not reference firmware's application source or its entire button map.

**Transfer into HATE:**

- **One navigation source of truth:** keep page families and button-to-page routing centralized (the role served by reference firmware's `GRPS` table). Avoid scattered per-screen navigation exceptions and redundant paths.
- **No hidden essential actions:** make performance destinations reachable from anywhere in one short press. Preserve HATE's explicit LIVE requirement (CLIPS / PART MUTE / MIXER); do not copy reference firmware's physical button assignments when they conflict with that requirement.
- **A useful HOME, not a dead-end landing page:** HOME should give an immediate overview of the active musical state and the controls that matter now. HATE's one-tap CLIPS destination remains intact; its Studio overview/mixer must still be a first-class, obvious destination.
- **Global save/launch workflow:** preserve the useful reference firmware principle that launch is never buried behind a local editor. HATE must expose clip launch and queued-state feedback from its dedicated LIVE path, while SAVE remains a distinct, safe project/clip persistence action.
- **Sound selection stays predictable:** use one consistent PRESETS-style sound-selection entry point per instrument family; do not make users hunt through oscillator, edit and utility pages to change a sound.
- **Contextual pages, consistent encoder grammar:** page groups may differ by instrument, but the four encoders must keep persistent labels/values and predictable focus. Reuse reference firmware's track-aware page organization without copying its engine-specific page lists.
- **PULSE/DRUM workflow:** reference firmware's separation of kit, sound, source, filter, hit, amp and mix is a useful organizational precedent. HATE's synthesized DRUM voice pages should expose the most-used controls first and keep per-voice mixing distinct from the main four-track mixer.
- **Robustness is part of the feature:** adapt reference firmware's PC-twin philosophy: exercise the actual portable firmware/UI logic with simulated keys, encoders, display, timing, storage and fault injection. Add interruption/power-loss save tests, damaged-project fuzzing, MIDI/editor round-trips and bounded-render stress tests as the relevant HATE subsystems arrive.

**Do not transplant without measurement:**

- reference firmware's dual-core / 32-voice / 64-sample audio architecture is evidence that the FM-1 can support a more ambitious design, not proof that HATE's current target graph should use the same scheduling or voice budget. HATE keeps its single-core-correctness-first decision until target profiling justifies parallel work.
- reference firmware's 128-step sequencer, engine-specific pages, project format, sound engines and exact key gestures are not automatically HATE requirements. HATE's current compact 64-step model and four fixed instrument roles remain the product baseline unless separately revised.
- Pixel animation remains event-driven, bounded and outside the audio callback; the static state must always communicate the same information.

**Acceptance:** before freezing the HATE navigation and LIVE UX, compare each common task against the reference firmware workflow: select a sound, reach the mixer, launch a clip/scene, save and restore a project, edit a step, mute a part, and recover from an interrupted save. Record any extra press, ambiguous state or hidden action as a defect to remove or justify.
