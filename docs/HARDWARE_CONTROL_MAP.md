# HATE — FM-1 hardware control map

**Status:** raw button, encoder and chromatic note-key IDs are cross-checked against the public FM-1 panel definitions. Physical feel, LED visibility, board revision and four black-key scene assignments still require hands-on verification.

## Verified panel facts

The M-VAVE FM-1 panel exposes:

- **Display:** 240 × 240 pixels in the other firmware 3 graphics interface; the physical module is described as a 1.54-inch TFT.
- **14 matrix buttons:** OCT−, OCT+, FX, SEL, ENV, LFO, EDIT, GLO, HOME, SAVE, ARP, SEQ, PLAY and REC.
- **27 note keys:** F3 through G5. The panel matrix includes 16 white keys and 11 black keys.
- **Seven rotary encoders:** SELECT, ALGORITHM, K1, K2, K3, K4 and PRESETS.
- **One MASTER potentiometer:** separate from the seven encoders.
- **LED feedback:** buttons and note keys are individually addressable; the panel driver supports multiple brightness levels on the key/button LEDs.

The display is not assumed to be a 240 × 240 full-framebuffer device. other firmware 3's public graphics interface describes tile-by-tile rendering into a small buffer and only sending changed tiles. HATE should independently adopt a bounded partial-redraw strategy after the display driver is verified.

## Raw scanner IDs and key translation

The raw panel IDs have now been cross-checked against the FM-1 panel scan order and the public other firmware 3 hardware definitions. HATE translates these IDs into its own logical input layer; it does not import other firmware code.

| Raw button bit | Physical control |
|---:|---|
| 0 | OCT− |
| 1 | OCT+ |
| 2 | FX |
| 3 | SEL |
| 4 | ENV |
| 5 | LFO |
| 6 | EDIT |
| 7 | GLO |
| 8 | HOME |
| 9 | SAVE |
| 10 | ARP |
| 11 | SEQ |
| 12 | PLAY |
| 13 | REC |

Raw encoder detent indices are: 0 SELECT, 1 ALGORITHM, 2 K1, 3 K2, 4 K3, 5 K4, 6 PRESETS. The MASTER potentiometer is an ADC input, not an encoder.

The 27 note-key bits are chromatic from F3 (bit 0) to G5 (bit 26). HATE's 16-white-key index maps to raw bits:
`0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26`.
The remaining eleven bits are the black keys. This supports the 16-key LIVE matrix without treating the first sixteen raw bits as white keys.

Four black-key scene assignments remain deliberately unbound until the actual unit is checked. The raw IDs should still be confirmed on the target board revision before the first firmware is used for performance.

## Proposed one-tap LIVE mapping

The LIVE destinations adopt the physical grammar already refined in reference firmware, adapted to HATE's four-track model:

| Physical control | HATE short-tap / turn function | Rationale |
|---|---|---|
| HOME | MIXER | The four-track mixer is the instrument's immediate home |
| SAVE | CLIPS / LAUNCH | One short tap opens the clip launcher from anywhere |
| SEQ | PART MUTE | One tap opens the four-track + twelve-voice mute matrix |
| GLO | GLOBAL | Global tempo/clock and system status; not a duplicate mixer |
| EDIT | SOUND | Opens the selected track's sound editor; BASS, DRUM, DX and SAMPLER target pages are connected |
| ALGORITHM encoder | Select DRUM / BASS / DX / SAMPLER | One global active-track selector |
| PRESETS encoder | The sole sound-selection entry point for the active track | Four DRUM kits, four BASS/DX presets and four SAMPLER parameter banks are connected |
| SELECT encoder | Mixer bank in MIXER; parameter bank in SOUND | Keep one predictable context-aware selector |

On the DX SOUND page, white keys 1–6 select the six FM operators; K4 also cycles operator focus. On other pages, the 16 white keys retain their clip/mute/mixer roles.

The first three rows preserve HATE's mandatory LIVE invariant: HOME=MIXER, SAVE=CLIPS and SEQ=PART MUTE are each reachable from anywhere with one short tap. No hold, double-tap or modifier is required. GLO and EDIT retain distinct destinations rather than providing duplicate routes to the same page.

This is a prototype mapping, not a claim that the silkscreen labels are ideal. It must pass an actual hands-on discoverability test on the user's exact board revision.

Other core controls remain:

- PLAY: transport start/stop.
- REC: recording/overdub workflow.
- SAVE: global one-tap entry to CLIPS / LAUNCH. Project persistence remains a separate unfinished workflow; do not make clip launch require menu navigation.
- MASTER: physical output level.
- ALGORITHM: active track selection.
- PRESETS: the single sound-selection entry point for the active track; four DRUM kits, four BASS presets, four DX presets and four SAMPLER parameter banks are connected.
- SELECT: mixer bank in MIXER; KIT/SOURCE/HIT/AMP/MIX banks in DRUM SOUND; SOUND/REGION banks in SAMPLER; OSCILLATOR/FILTER/ENVELOPE in BASS SOUND.
- K1–K4: four simultaneous, persistently labelled parameters.
- OCT− / OCT+: octave shift in note-playing contexts; no hidden role in LIVE essentials.

## 16-key performance grammar

The 16 white keys are the primary performance matrix. Their function is contextual but always printed on-screen:

- **CLIPS:** 4 tracks × 4 clip slots. A white key launches one clip, quantized to the configured boundary. The UI model has a direct logical scene-key action; the HAL maps four verified black keys to scenes only after the physical key map is checked.
- **PART MUTE:** four main tracks plus up to twelve individual DRUM voices in one 4 × 4 matrix. The DRUM track mute is distinct from every individual drum-voice mute. If the selected DRUM architecture exposes more than twelve voices, the matrix pages through additional voices without changing the one-key mute action.
- **MIXER:** the white keys select a channel or drum voice; K1–K4 control the four currently visible/focused mix parameters. On the main mixer, K1–K4 map directly to DRUM/BASS/DX/SAMPLER levels.

The black-key assignments outside scene launch are intentionally left unused in the first prototype. Do not overload every physical key merely because it exists.

## Mixer encoder contract

Main mixer default bank:

- K1: DRUM level
- K2: BASS level
- K3: DX level
- K4: SAMPLER level

SELECT currently toggles only the two banks routed on all four target tracks: LEVEL and PAN. SEND and per-track FILTER remain hidden until the shared FX/filter graph can apply them consistently. The current bank is shown in the header; the bottom strip always shows each encoder's label and value. No encoder may silently change role.

For individual drum-voice editing, select a voice with the white-key matrix or K4. SOURCE exposes PITCH / NOISE / TONE, HIT exposes DECAY / PUNCH / CHOKE, AMP exposes LEVEL / PAN / DRIVE, and MIX exposes the shared DRUM bus LEVEL / PAN / FILTER. Controls without a DSP implementation are not presented as functional.

## Input and LED behaviour

- Short press is the default action everywhere.
- Button press/release events are debounced and edge-triggered; repeat actions must never be generated by holding a key unless a specific musical operation explicitly requires a held note.
- Key LEDs show persistent states (playing, queued, muted, selected) using both colour and a non-colour cue on-screen.
- A queued clip must remain visibly queued until the quantized launch actually occurs.
- Muting is immediate and reversible; no confirmation dialog.
- Clip replacement, clearing and destructive capture are protected separately from normal clip launch.
- Input scanning and LED refresh must remain independent of UI drawing and audio rendering.

## Hardware verification checklist

Before the control map is frozen on a physical FM-1:

1. Confirm the display is 240 × 240 and verify its actual driver orientation/colour format.
2. Confirm all 14 buttons, all 27 note keys, seven encoders and MASTER pot on the exact board revision.
3. Verify whether each key/button LED supports the expected brightness levels and measure visible update latency.
4. Test short-press recognition and accidental long-press behaviour while the sequencer is running.
5. Verify the 16 white-key order and identify four reliable black keys for scene launch.
6. Measure encoder detents, acceleration, direction and SELECT response.
7. Test HOME=MIXER, SAVE=CLIPS, SEQ=PART MUTE, GLO=GLOBAL, EDIT=SOUND and ALGORITHM track selection for discoverability with no screen explanation after initial learning.

## Reference sources

- other firmware 3 FM-1 panel map and button/encoder IDs: https://github.com/isod89/sloop3-fm1/blob/main/hal/fm1/fm1.h
- other firmware 3 panel scanning and LED interface: https://github.com/isod89/sloop3-fm1/blob/main/hal/fm1/panel.h
- other firmware 3 display geometry and drawing API: https://github.com/isod89/sloop3-fm1/blob/main/app/gfx.h
- FM-1 hardware overview: https://j0kerpack.github.io/InfeKt-FM1/downloads/InfeKt-FM1_Quickstart_EN.pdf

HATE remains a clean-room implementation. These references document hardware facts and observable interaction patterns; no other firmware source code is imported by this document.
