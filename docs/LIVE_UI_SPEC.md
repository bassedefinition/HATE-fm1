# HATE — LIVE UI specification

**Status:** host-tested LIVE interaction model plus a target diagnostic UI/audio path. Geometry is 240 × 240 pixels. The target now connects seeded DRUM, BASS, DX and SAMPLER clips through an editable 40–240 BPM internal clock, global swing control and 16th-note launch scheduler to four fixed-point engines; the complete shared mixer, sample import and persistence remain incomplete.

## Shared screen grammar

Every LIVE screen keeps the same regions:

- **Top status (0–25 px):** HATE mark, current view, tempo, transport and a compact queued/playing indicator.
- **Main area (26–202 px):** one task-focused grid or mixer.
- **Bottom encoder strip (203–239 px):** K1–K4 labels and values, or a clear key legend when encoders are not the current focus.

The layout is deliberately static and information-dense. The screen does not continuously animate. Pixel effects are short overlays triggered by actual events; all persistent states are visible without animation.

## LIVE destinations

The physical entry points follow HATE's one-tap navigation grammar: HOME opens MIXER, SAVE opens CLIPS/LAUNCH from anywhere, SEQ opens PART MUTE, GLO opens GLOBAL and EDIT opens the selected track's SOUND page. ALGORITHM selects the active HATE track. PRESETS is the single sound-selection entry point. Its four DRUM kits, four BASS presets, four DX presets and four factory SAMPLER banks are connected. These top-level routes are owned by one central HATE UI route table.

The clip launcher supports a 4 × 4 availability grid, queued per-track launches, 16th-note quantized activation, last-request-wins replacement before the boundary, synchronized scene launches across populated tracks, and quantized track/all-track stop. Empty cells in a scene leave their tracks unchanged. On the FM-1 target, DRUM, BASS, DX and SAMPLER slot 01 are seeded with 16-step phrases. PLAY queues all four clips together; their events pass through the LIVE scheduler and bounded SPSC queues to the fixed-point engines.

### CLIPS — SAVE short tap (global LAUNCH entry)

- Four rows: DRUM, BASS, DX, SAMPLER.
- Four columns: clip slots 1–4 (16 total).
- White keys map to the 4 × 4 grid.
- A playing clip has a solid track-colour state and a play marker.
- A queued clip has a stable yellow outline and a queue marker; the marker changes to playing only on the quantized launch.
- A logical scene-key action (scene 1–4) is implemented in the portable UI model. The FM-1 HAL must map four verified black keys to those scene indices after the physical key map is checked.
- Clip capture/copy/replace are not overloaded onto normal launch. Destructive replace requires a separate explicit confirmation; ordinary launch never does.
- Target demo: DRUM, BASS, DX and SAMPLER slot 01 are READY. PLAY queues all four at the same 16th-note boundary. BASS phrase contains accent/slide steps; SAMPLER notes 60–63 select its KICK/SNARE/HAT/CLAP slots.

### PART MUTE — SEQ short tap

One 4 × 4 matrix:

- First row: DRUM, BASS, DX, SAMPLER.
- Remaining twelve cells: individual DRUM voices (D01–D12 placeholders until the drum architecture defines names/count).
- White keys toggle the corresponding part immediately.
- DRUM track mute is independent from its individual voice mutes.
- A muted cell stays visibly muted after the short feedback animation has ended.
- Target audio applies whole-track mute to DRUM/BASS/DX/SAMPLER plus individual DRUM-voice mutes.
- If the DRUM voice count exceeds twelve, use a clearly labelled next/previous voice bank; do not reduce the one-key toggle.

### GLOBAL — GLO short tap

The GLOBAL page exposes K1 tempo (40–240 BPM), K2 global swing amount (0–100), the fixed 44.1 kHz hardware rate and live audio-health diagnostics; the physical MASTER-pot value remains visible in the persistent header. AUDIO PEAK remains WAIT until the platform has reported at least one audio block and a non-zero device-clock budget. It then shows peak audio-ISR execution time divided by the 128-frame block budget; below 80% is neutral, 80–99% amber and 100% or higher red. OVR and SHORT are cumulative overrun and short-interval counters, refreshed every 250 ms; overruns are red and short intervals amber. This is not a measurement of total system CPU load. The internal clock runs at 96 ticks per quarter note; tempo conversion stays in the control task. External clock, MIDI configuration and project persistence are not yet implemented.

### MIXER — HOME short tap

Main mixer shows four channel strips in a single view:

- DRUM / BASS / DX / SAMPLER.
- Numeric level, pan, independent peak meter and explicit mute state; solo is not implemented.
- K1–K4 map to the four track levels by default.
- SELECT toggles the two banks that are currently routed across all four target tracks: LEVEL / PAN. SEND and per-track FILTER stay out of the main mixer until the shared FX/filter routing is implemented; they are not exposed as placebo controls.
- The mixer shows independent per-track peak meters (post-track gain/pan) and explicit mute markers. Meter decay is handled in the audio renderers; the UI only samples and draws the compact meter strips.
- MASTER output level is shown in the header and remains available on the physical MASTER pot.
- A direct drum-voice mixer subview is selected from the same page family; select a voice with a white key, then adjust LEVEL / PAN / TONE / DRIVE with K1–K4. The controls now map to live DSP parameters; no placeholder SEND control is shown.
- Target whole-track mute, level and pan are applied across DRUM, BASS, DX and SAMPLER. The physical MASTER pot is folded into all four track gains, then the shared four-engine sum passes through one Q23 soft limiter. DRUM also has per-voice level/pan/tone/drive; BASS has track level/pan and its own filter controls; DX has track level/pan; SAMPLER has per-slot level/pan/pitch and attack/release. Shared SEND/FX/filter routing is not implemented and is not exposed as a placebo control.

## Pixel animation policy

- **Clip launch:** a 3–5 frame pixel burst or wipe, then settle to the static playing marker.
- **Queued clip:** no looping animation; stable outline and queue glyph.
- **Mute toggle:** a brief 2–4 frame collapse/pop on the selected cell; the muted icon remains.
- **Drum hits:** tiny local hit flashes only, capped to avoid full-screen redraw.
- Target implementation: a three-frame 8 × 8 pixel burst in a 16 × 16 status aperture, triggered by UI actions and kick beat events; animation frames update only that aperture.
- **Mixer:** no decorative animation; meters are functional and peak warnings are explicit.
- **View changes:** optional short 2–3 frame pixel wipe, skipped if the UI is busy.

Initial frame counts are design targets, not measured performance guarantees. They must be benchmarked on the host twin and later on the physical FM-1. The audio callback never renders, updates or waits for UI animation.

## Rendering and memory rules

- Draw only the region/tile that changed; do not require a full-screen framebuffer.
- Use integer pixel coordinates, nearest-neighbour scaling and a small shared palette.
- Prefer pre-rendered sprite strips or tiny bounded drawing routines.
- No heap allocation, floating-point particle simulation, unbounded effects or alpha-heavy full-screen compositing.
- Cap concurrent effects and drop decorative animation before delaying input or audio.
- Update the display incrementally and asynchronously; never block transport, panel scanning or audio.
- Every state has a static representation, so animation can be disabled or skipped without losing information.
- Measure worst-case render time and asset memory with the busiest screen and dense playback.

## Mockups

These are static SVG screen studies at 240 × 240, not a hardware build. CI also exports host-rendered framebuffer snapshots, including the target pixel-burst status effect:

- [CLIPS — 4 × 4 launcher](mockups/live-clips.svg)
- [PART MUTE — tracks + drum voices](mockups/live-mute.svg)
- [MIXER — four main channels](mockups/live-mixer.svg)

## Acceptance tests

1. Open each LIVE destination from any page with one short tap.
2. Launch any of the 16 clips with one key press; queued state appears before launch and playing state after quantization.
3. Mute/unmute each main track and each drum voice with one key press.
4. Change each main track level/pan with its corresponding encoder without changing focus.
5. Change LEVEL/PAN bank using SELECT and see labels before turning K1–K4.
6. Trigger all visual effects while dense playback runs; no audio deadline miss and no delayed input.
7. Disable animations; every state remains equally understandable.
8. Replace a clip only after explicit destructive confirmation; normal launch never prompts.



### SOUND — EDIT short tap

A dedicated sound-design page is separate from the three always-available LIVE essentials. EDIT opens it with one short tap; no hold or modifier is required. ALGORITHM selects which track is in focus.

- The current target page edits the BASS engine.
- SELECT cycles three visible banks: OSCILLATOR, FILTER and ENVELOPE.
- K1–K4 edit the four parameters displayed in the active bank:
  - OSCILLATOR: mode (ACID / SUB / REESE), waveform (SAW / SQUARE / TRIANGLE), tune and detune.
  - FILTER: cutoff, resonance, envelope modulation and drive.
  - ENVELOPE: decay, accent, sub mix and voice level.
- Mode and waveform are discrete 0–2 values; the other parameters are bounded 0–127 values.
- BASS sound parameters are transferred through the bounded target parameter queue and applied at audio-block boundaries. Its OSCILLATOR / FILTER / ENVELOPE banks and four factory presets are connected.
- The 240 × 240 page uses four compact parameter cards with numeric readouts and bars. Pixel feedback is event-driven; there is no continuous animation. The host UI twin captures OSCILLATOR, FILTER and SUB-mode screens as regression artifacts.
- DRUM SOUND has a KIT overview plus SOURCE (PITCH / NOISE / TONE), HIT (DECAY / PUNCH / CHOKE), AMP (LEVEL / PAN / DRIVE) and MIX (kit-bus LEVEL / PAN / FILTER) banks. All twelve voices are directly selectable; K4 cycles voice focus. Four factory kits set real per-voice parameters; manual edits show CUSTOM.
- DX SOUND has ALGORITHM (algorithm, feedback, output, operator focus), ENVELOPE (attack, decay, sustain, release) and OPERATOR (ratio, operator level, modulation index, operator focus) banks. The first six white keys select operators 1–6; K4 also cycles operator focus. Four factory DX sounds are connected.
- SAMPLER SOUND has four sample slots with a cached PCM waveform preview, a SOUND bank (LEVEL / PAN / PITCH), a REGION bank (START / END trim and SHOT / LOOP / REVERSE / REVERSE-LOOP), and an ENVELOPE bank (ATTACK / RELEASE). The region page overlays trim points on the waveform; the envelope page gives K1/K2 wider cards and leaves K3 inactive. White keys select KICK / SNARE / HAT / CLAP slots; K4 cycles slots. PRESETS recalls four factory sample banks, including distinct envelope settings. Sample import is not yet exposed in the UI.
- PRESETS cycles the selected track's factory sound/kit/bank from any page. Manual sound edits mark the current choice CUSTOM; turning PRESETS recalls a factory selection.
