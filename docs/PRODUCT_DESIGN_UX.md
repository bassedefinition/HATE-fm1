# HATE — product design and ergonomics brief

**Status:** working brief for prototypes. Selected working direction: restrained Elektron-like instrument UI with selective Teenage Engineering-like pixel accents. The final implementation remains subject to real-device readability and performance tests.

## Product premise

HATE is a four-part performance groovebox, not four unrelated instruments sharing a screen. Its interface must make it possible to:
- Build and edit a track in the studio.
- Change a running arrangement confidently with one hand during a live set.
- Design a sound deeply without losing orientation or entering a maze of nested menus.

The four tracks are fixed product identities:
1. **DRUM** — synthesized percussion.
2. **BASS** — acid / sub / Reese.
3. **DX** — six-operator FM.
4. **SAMPLER** — sample playback.

The same transport, pattern logic, mixer, modulation/automation and project model should connect them.

## Three working contexts

### 1. LIVE / PERFORMANCE

Goal: make musical changes immediately, without navigating a settings tree.

### The LIVE essentials page — mandatory, one-tap access

The user has explicitly requested that the essential performance functions be reachable with a **single button press, with no long-press / hold gesture**. This overrides the earlier proposal that a common live action may require one page change plus another action.

HATE must have a dedicated **LIVE / PERFORMANCE** area reachable from anywhere with one short tap. Within it, three core functions must each be directly selectable with one short tap (dedicated physical buttons if the control surface permits; otherwise a fixed, always-visible one-tap selector):

1. **CLIPS — clip launcher**
   - Rework the reference firmware clip launcher rather than copy it blindly.
   - Preserve its useful core idea: a grid of clips arranged by track and scene, quantized launching, visible playing/queued states, scene launch, and the ability to capture or copy a playing state into a clip.
   - Show four HATE tracks and their clip slots. A clip launch is quantized to the configured musical boundary and its pending state is unmistakable.
   - Provide clear stop/restart behaviour and a safe way to replace or capture a clip.
   - The reference firmware reference describes a 4-track × 4-slot keyboard layout (four white keys per track), four scene-launch keys, queued launch at the bar, and copy/capture gestures. HATE should revise the mapping and screen feedback for its own controls; do not assume the reference firmware gesture map is automatically suitable.

2. **PART MUTE — all parts in one place**
   - One tap opens a dedicated mute matrix.
   - It must include the four main HATE tracks (**DRUM, BASS, DX, SAMPLER**) and the individual synthesized drum voices/parts inside DRUM (e.g. kick, snare, hats, percussion voices as supported by the final drum engine).
   - Each part has an unambiguous on/off state and immediate feedback. Muting the DRUM track is distinct from muting an individual drum voice.
   - The number and names of individual drum parts remain tied to the final DRUM voice architecture; do not hard-code an arbitrary voice count into the UI before that architecture is selected.
   - No modifier key or held button may be required to mute/unmute.

3. **MIXER — full mix at a glance**
   - One tap opens the main mixer for all four tracks, with level, pan, mute/solo state and meters.
   - From the same mixer area, provide a direct one-tap way to reach the individual DRUM-voice mixer, with level and pan per voice and clear mute state.
   - Master level and master processing must be visible or reachable without digging through instrument-edit menus.
   - Four encoders should control the currently focused mixer parameters with persistent labels and values.

These are not optional shortcuts or secondary menu features. They are first-class performance functions and must be designed and tested before the rest of the UI is frozen. The screen may use three direct subviews (CLIPS / PART MUTE / MIXER) rather than cramming every control onto one 240×240 view, but switching between them must take one short press, never a hold, menu search or multi-step navigation.

The LIVE landing view should show transport, tempo, bar, active scene/pattern and the current queued launch. It should make the three destinations visible at all times. A frequent performance action must be executable in one short press or one short press plus a single encoder/key action. Destructive clip replacement must be protected; normal launch, mute, unmute and level changes must never ask for confirmation.

### 2. STUDIO / SEQUENCING

Goal: compose, refine and arrange without sacrificing speed.

Core screens:
- Pattern/track overview.
- Step grid.
- Piano-roll or note editor for pitched tracks.
- Dedicated drum lane editor for DRUM.
- Generative rhythm page with visible source pattern and editable result.
- Pattern chain / song / arrangement.
- Parameter-lock and automation editor.
- Copy, clear, duplicate, variation and undo/redo.

Generative rhythm should be assistive and inspectable, not an opaque random button:
- Show the generated triggers on the same grid used for manual editing.
- Let the user lock steps or protect kick/snare anchors.
- Offer density, rotation, probability, velocity, swing and variation controls.
- Preserve deterministic seeds so a saved project reproduces its groove.
- Provide a “commit to pattern” or equivalent action; the user should be able to keep editing manually after generation.
- Never silently replace a manually authored pattern.

### 3. SOUND DESIGN

Goal: deep editing with a stable mental model.

Each engine page should expose a small set of high-value macro controls first, with deeper pages grouped by sound function:
- Source / oscillator / algorithm.
- Pitch and voice.
- Filter / tone.
- Envelope.
- Modulation.
- Effects / sends.
- Performance macros.

Track-specific proposals:
- DRUM: one selected voice at a time; the target editor exposes KIT / SOURCE / HIT / AMP / MIX, with real pitch/noise/tone, decay/punch/choke, level/pan/drive and kit-bus controls. The 12-voice synth remains distinct from sample playback.
- BASS: a clear engine selector (303 / SUB / REESE) or a unified mode switch; keep cutoff, resonance, envelope, accent/slide and drive close at hand for acid.
- DX: algorithm/operator overview first; operator envelope and ratio/frequency detail one level deeper; provide a small number of assignable macros for live play. HATE's target SOUND page now has ALGORITHM / ENVELOPE / OPERATOR banks, direct white-key operator focus and K4 cycling.
- SAMPLER: four-slot PCM one-shot player with cached waveform preview, start/end trim, one-shot/loop/reverse/reverse-loop modes, ±24-semitone pitch, per-slot level/pan and four factory parameter banks. Slicing, sample import and persistence remain future work.

## Interaction grammar — proposed baseline

The FM-1 has a small display and a fixed physical control surface. HATE should establish one grammar and use it everywhere.

Proposed rules to prototype:
1. **Four encoders are always meaningful.** Their labels, values and units stay visible on every parameter page. Avoid pages where the knobs silently change meaning.
2. **Immediate feedback.** Turning an encoder briefly enlarges/highlights its value and shows the unit; button actions produce a short explicit status message.
3. **Persistent orientation.** Header shows track, page, pattern, tempo and transport. A visible unsaved marker is required.
4. **Consistent navigation.** One control enters/selects, one control returns; avoid different navigation logic on each engine.
5. **Shallow live path.** Performance controls should be reachable in one gesture. Deep engine editing can take more steps in the studio context.
6. **Safe destructive actions.** Clear, overwrite, reset and destructive sample operations require explicit confirmation; offer undo wherever feasible.
7. **Musical units.** Show dB, ms, Hz, semitones, note names, %, rhythmic divisions and meaningful engine-specific units rather than raw 0–127 values except where those values are musically appropriate.
8. **Track colour is semantic.** Each track has a stable accent used in its label, meter and activity indicator. Colour must not be the only way to distinguish a track.
9. **One action, one result.** A control should not unexpectedly alter a second parameter. Encoder acceleration must be predictable and tested.
10. **Playability before feature count.** If an operation is awkward to perform while the sequencer is running, it belongs in a deeper editor or needs a dedicated shortcut.

The other firmware UI design note's “four knobs always live”, immediate feedback, persistent header, clear confirmation and consistent part colours are useful reference principles. HATE should test these on its own hardware grammar rather than copy the exact screen map.

## Screen composition proposal

The FM-1 uses a 240 × 240 pixel TFT (1.54-inch module). This resolution is confirmed by the public other firmware 3 graphics interface; verify orientation and driver details against the exact board revision. The screen leaves little room for decoration and should prioritize hierarchy over ornament.

Prototype layout:
- **Header (about 20 px):** active track, page, pattern/queued pattern, tempo and transport.
- **Main area (about 140 px):** the current editor, grid, waveform or track overview.
- **Encoder strip (about 80 px):** four fixed-width cells, each with label, value, unit and a small arc/bar when useful.

This is a test layout, not a hardware-verified pixel specification. Check actual display dimensions, font rasterization, safe margins and encoder alignment before implementation.

## Visual identity — hybrid minimalism with playful pixel accents

**Direction selected by the user:** a minimal, restrained instrument language inspired by Elektron, with selective playful details inspired by Teenage Engineering. Pixel-art animation is welcome on selected features, with Patch's [Pixel effects](https://patch.gg/patch/pixel-effects) as a reference for the visual language. This is a product direction, not permission to sacrifice readability or hardware performance.

### Visual principles

- **Instrument first:** near-black / dark neutral base, strong typographic hierarchy, compact labels, aligned values and stable screen regions.
- **Colour with a job:** one persistent accent per HATE track; additional colours reserved for meaningful event/status feedback. Never use colour as the sole state indicator.
- **Playful in bursts:** pixel-art moments can make sound engines feel alive, but the default state remains calm and information-dense.
- **Elektron-like discipline:** grids, parameter pages, meters and navigation remain consistent and predictable.
- **Teenage Engineering-like character:** small touches of wit, chunky pixel motifs, expressive transitions and occasional animated feedback—not a permanently animated toy interface.

### Where animation belongs

Animations should reinforce a musical event or explain a state change. Candidate moments:
- **CLIPS:** a short pixel burst or wipe when a queued clip actually launches; a distinct, restrained marker while it is waiting.
- **PART MUTE:** a brief collapse / pop / strike animation on the affected part, with a persistent mute icon and label afterwards.
- **DRUM:** tiny per-voice hit flashes or pixel impacts, synchronized to the event indicator—not a large full-screen effect on every kick.
- **BASS:** a brief acid-style pulse or rising pixel trace when an accent/slide or macro change is triggered.
- **DX:** a short waveform / spark / FM modulation motif when an algorithm or macro changes.
- **SAMPLER:** a compact slice marker sweep or pickup-style cue on slice launch.
- **MIXER:** meters and value feedback are continuous/functional; animation is limited to brief focus and clipping/peak warnings.
- **Transitions:** short wipes or pixel dissolves between major LIVE views only if they do not delay interaction.

### Technical constraints for the FM-1

Patch's Pixel effects page describes 232 code-drawn effects, CPU-side pixel rendering, a frame update/draw/composite loop, palette changes and sprite-sheet export for other engines. Its technique is a useful reference; its browser-oriented JavaScript implementation is **not** a drop-in implementation for HATE's embedded target.

HATE should use a deliberately smaller embedded-friendly subset:
- Prefer **pre-rendered, low-resolution sprite strips/sheets** for recurring effects; store only the few frames actually used by the UI.
- Where procedural drawing is justified, use tiny bounded routines that write to a small indexed/RGB565 or otherwise hardware-appropriate UI buffer. No floating-point particle simulation in the UI hot path.
- Use nearest-neighbour integer scaling so pixels remain crisp; avoid alpha-heavy full-screen compositing.
- Limit palette size and effect dimensions; reuse shared palettes and tiles.
- Trigger animations from existing sequencer/UI events. Do not poll the audio engine or add work to the audio callback.
- The display update must be asynchronous / budgeted and must never block transport, input scanning or audio processing.
- Set hard limits for concurrent effects, frame count, update rate and total asset bytes. A small effect should be dropped or simplified gracefully when the UI budget is exceeded.
- Provide a global animation reduction / disable option if measured performance requires it.
- Static state indicators must always communicate the same information if an animation is skipped, interrupted or disabled.
- Benchmark worst-case screen updates alongside maximum audio polyphony, dense sequencer activity, MIDI and storage operations before accepting an effect.

No exact frame rate, colour depth, memory budget or display dimensions should be assumed until the FM-1 board revision, display driver and available RAM/flash are confirmed and measured. The first prototype should measure rendering time and memory use on the host twin, then on hardware only after the hardware safety gates are satisfied.

### Motion and visual timing

- Short transient feedback by default; avoid idle loops unless they communicate a live state.
- No animation may delay a button response, queued launch, mute or encoder feedback.
- Never hide a pending/active state inside a moving graphic; retain a stable icon, text or highlight.
- Avoid full-screen flashes, rapid flicker and high-frequency flashing.
- Use deterministic, bounded animation timing; avoid unbounded particle counts or random allocation.
- In dense performance views, reduce animation automatically to the smallest useful cue.

### Visual identity prototypes

Create three mockups using the same information density and actual FM-1 screen geometry:
- **A. Pure instrument:** almost entirely static, dark, restrained, with minimal activity markers.
- **B. Hybrid performance:** the selected direction—quiet baseline, playful pixel accents on meaningful musical events.
- **C. Expressive mode:** stronger pixel identity and more visible animation, still constrained by the same layout and interaction rules.

The goal is not to choose the most animated screen. Compare readability at arm's length, visual noise during dense playback, immediate recognition of clip/mute/peak states, and measured rendering cost. B is the working default unless real-device tests show otherwise.

Typography requirements:
- Large numerals for the currently edited value.
- Clear distinction between page title, parameter label and value.
- Numerals and units legible at arm's length.
- No reliance on thin strokes, low-contrast grey or colour-only state.
- Consistent number alignment to make parameter changes easy to compare.

## Hardware mapping and ergonomic study

The first control-map proposal is documented in [HARDWARE_CONTROL_MAP.md](HARDWARE_CONTROL_MAP.md), with the three LIVE screen behaviours in [LIVE_UI_SPEC.md](LIVE_UI_SPEC.md). The proposal uses HOME → MIXER, SAVE → CLIPS/LAUNCH and SEQ → PART MUTE as three independent short-tap destinations. GLO opens GLOBAL; EDIT opens the selected track's SOUND page. ALGORITHM selects the active track and PRESETS is the single sound-selection entry point; four DRUM kits, four BASS presets, four DX presets and four SAMPLER parameter banks are connected. The 16 white keys operate the clip/mute matrices. Treat this as a testable prototype mapping, not a hardware-verified final assignment.

The FM-1 panel reference exposes 14 matrix buttons, 27 note keys, seven rotary encoders and a separate MASTER potentiometer. Before freezing the control map, verify the exact unit and test:
- SELECT / ALGORITHM / PRESETS navigation.
- Four parameter encoders and their acceleration.
- All buttons, including short tap, long hold, double tap and combinations.
- Sixteen white keys and eleven black keys.
- LED/key illumination capabilities and latency.
- What can be performed without looking at the screen.

Reference behaviours to compare:
- other firmware 3 / reference firmware: tap-to-page and hold-to-layer gestures, 16-key step/performance layers, piano roll and drum grid.
- other firmware: fixed navigation grammar, persistent four-knob strip, immediate value feedback and destructive-action confirmation.
- other firmware: sound design depth, engine-specific parameters, modulation and editor workflows.

Do not adopt a gesture until it has a clear purpose and can be discovered. Hidden long-press functions need an on-screen hint or manual reference.

## Ergonomic acceptance tests

A prototype is not “done” because the screen looks attractive. Test actual timed tasks with the physical controls.

| Task | Target |
|---|---|
| Open CLIPS from anywhere | 1 short button press; no hold |
| Launch a clip or scene | 1 short key/button action; quantized and visibly queued |
| Open PART MUTE from anywhere | 1 short button press; no hold |
| Mute/unmute any of the four tracks | 1 short key/button action |
| Mute/unmute an individual drum voice | 1 short key/button action, without muting the whole DRUM track |
| Open MIXER from anywhere | 1 short button press; no hold |
| Change a track or drum-voice level | direct mixer focus + encoder; no menu search |
| Change to the next pattern at bar boundary | 1–2 actions, visible queued state |
| Add a kick/snare or pitched note | direct grid interaction |
| Make a fill without destroying the base pattern | dedicated live action, reversible |
| Change acid cutoff/resonance/accent | visible, direct encoder access |
| Change a DX macro while notes play | no page hunting |
| Trigger a sampler slice | direct pad/key action |
| Find and change a deep engine parameter | consistent navigation and clear back path |
| Undo a mistaken edit | immediate and predictable |
| Save/overwrite a project | explicit status and safe confirmation |

For each task, record number of gestures, elapsed time, missed actions, screen glances, accidental changes and whether audio timing was affected.

## Design deliverables before full UI implementation

1. Physical control map for the FM-1 — reference firmware-aligned route prototype documented; physical ergonomics still to verify.
2. 240 × 240 LIVE screen studies for CLIPS, PART MUTE and MIXER; hybrid minimal/pixel direction selected for the next prototype.
3. A page map covering LIVE, STUDIO and SOUND DESIGN, with CLIPS, PART MUTE and MIXER as one-tap LIVE destinations.
4. Interaction flow diagrams for pattern changes, fills, mute/solo, sound edit, save/undo and generative rhythm.
5. A parameter map for all four engines, showing which values are live macros and which are deep-edit values.
6. A clickable/host-simulated UI prototype with scripted input and screen captures.
7. An ergonomic test report; only then freeze the page hierarchy and begin the full UI implementation.

## Open product decisions

These are deliberately not silently decided:
- Final visual tuning of the selected hybrid direction after real-device testing.
- Whether DRUM exposes a classic drum-kit model, a modular synth-voice model, or both.
- BASS architecture: three selectable engines or one engine with three modes.
- Generative rhythm: manual-first hybrid, autonomous generator, Euclidean-first, or per-track choice.
- Pattern length, pattern count, song/arranger model and quantized switching rules.
- Final DRUM voice/part list and its representation in the PART MUTE matrix.
- How much sample editing belongs on the FM-1 versus a web/desktop editor.

## Reference links

- other firmware 3 UI and controls: https://github.com/isod89/sloop3-fm1
- reference firmware manual and control map: https://github.com/project-maintainer/reference firmware-fm1-sloop-fork
- other firmware UI rules and design: https://github.com/charlesvestal/fm1-x0x/tree/main/docs/plans
- other firmware engine and modulation overview: https://github.com/isod89/clipper-fm1
