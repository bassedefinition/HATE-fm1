#include "fm1.h"
#include "fm1_device.h"
#include "fm1_app.h"
#include "fm1_block.h"
#include "hate_live.h"
#include "hate_ui.h"
#include "hate_target_dsp.h"
#include "hate_target_bass.h"
#include "hate_target_dx.h"
#include "hate_target_sampler.h"
#include <string.h>

#define C_BG       0x0841u
#define C_PANEL    0x18C3u
#define C_PANEL_2  0x2124u
#define C_WHITE    0xF7DEu
#define C_MUTED    0x7BEFu
#define C_CYAN     0x07FFu
#define C_ORANGE   0xFD20u
#define C_LIME     0xAFE5u
#define C_PURPLE   0xB01Fu
#define C_RED      0xF800u
#define C_AMBER    0xFEA0u
#define HATE_AUDIO_HARDWARE_RATE 44118u /* FM1 Core audio timing rate */

/* Raw panel IDs: button IDs 0..13; note-key IDs 0..26 are chromatic F3..G5.
   Four black keys are not assigned to scenes until their physical mapping is verified. */
static const uint8_t white_key_bit[16] = {
    0u, 2u, 4u, 6u, 7u, 9u, 11u, 12u,
    14u, 16u, 18u, 19u, 21u, 23u, 24u, 26u
};
enum {
    BTN_GLO_BIT = 7u, BTN_HOME_BIT = 8u, BTN_SAVE_BIT = 9u,
    BTN_EDIT_BIT = 6u, BTN_SEQ_BIT = 11u, BTN_PLAY_BIT = 12u, BTN_REC_BIT = 13u
};

static hate_live g_live;
static hate_ui_state g_ui;
static struct fm1_controls g_controls;
static uint16_t text_pixels[FM1_SCREEN_WIDTH * 14u];
static uint8_t g_initialized, g_dirty, g_flash;
static uint32_t g_previous_buttons, g_previous_keys;
static uint32_t g_clock_last_ms, g_clock_remainder;
static uint64_t g_target_tick;
static uint16_t g_tempo_bpm = 120u;
static uint8_t g_global_swing = 50u;
static uint16_t g_audio_peak_percent;
static uint32_t g_audio_overruns, g_audio_short_intervals, g_audio_stats_last_ms;
static uint8_t g_audio_stats_valid;
static uint8_t g_audio_queue_overflow;
static uint8_t g_bass_gate_active, g_bass_params_valid;
static uint64_t g_bass_gate_off_tick;
static hate_target_bass_params g_bass_params_cache;
static hate_target_bass_params g_bass_params_ui;
static uint8_t g_bass_preset_index;
static uint8_t g_drum_kit_index;
static const char *const g_drum_kit_names[4] = {
    "PULSE RAW", "DARK ROOM", "BROKEN", "METAL"
};
#define HATE_DRUM_KIT_CUSTOM 0xFFu
static const char *const g_bass_preset_names[4] = {
    "ACID RAW", "DEEP SUB", "DARK REESE", "SQUELCH"
};
#define HATE_BASS_PRESET_CUSTOM 0xFFu
#define HATE_DX_PRESET_CUSTOM 0xFFu
static const hate_target_bass_params g_bass_presets[4] = {
    {HATE_TARGET_BASS_ACID, HATE_TARGET_BASS_SAW, 64u, 76u, 38u, 72u,
     62u, 82u, 18u, 42u, 100u, 28u, 64u},
    {HATE_TARGET_BASS_SUB, HATE_TARGET_BASS_TRIANGLE, 52u, 48u, 12u, 32u,
     90u, 12u, 8u, 0u, 100u, 112u, 64u},
    {HATE_TARGET_BASS_REESE, HATE_TARGET_BASS_SAW, 64u, 38u, 22u, 38u,
     72u, 20u, 42u, 58u, 96u, 46u, 64u},
    {HATE_TARGET_BASS_ACID, HATE_TARGET_BASS_SQUARE, 64u, 108u, 94u, 110u,
     36u, 112u, 78u, 0u, 100u, 0u, 64u}
};
static uint8_t g_dx_preset_index;
static const char *const g_dx_preset_names[4] = {
    "FM INIT", "GLASS BELL", "DARK PAD", "BASS FM"
};
static const hate_target_dx_params g_dx_presets[4] = {
    {2u, 24u, 12u, 55u, 72u, 10u, 88u,
     {42u,42u,84u,42u,42u,84u},
     {127u,96u,96u,90u,90u,90u},
     {36u,28u,30u,24u,20u,16u},64u},
    {0u, 8u, 120u, 94u, 0u, 48u, 88u,
     {64u,80u,96u,64u,80u,110u},
     {80u,80u,80u,80u,80u,127u},
     {36u,28u,30u,24u,20u,16u},64u},
    {3u, 32u, 20u, 28u, 90u, 100u, 82u,
     {42u,42u,42u,84u,42u,84u},
     {80u,80u,90u,90u,100u,127u},
     {28u,32u,28u,22u,18u,14u},64u},
    {5u, 48u, 118u, 50u, 70u, 30u, 96u,
     {0u,42u,42u,0u,42u,42u},
     {127u,110u,90u,110u,90u,127u},
     {60u,45u,38u,32u,24u,20u},64u}
};
static uint8_t g_dx_gate_active, g_dx_gate_note, g_dx_params_valid;
static uint64_t g_dx_gate_off_tick;
static hate_target_dx_params g_dx_params_cache, g_dx_params_ui;
static volatile uint8_t g_playing;
static const char *g_message = "READY";
static uint8_t g_track_params[HATE_UI_TRACKS][16];
static uint8_t g_drum_params[HATE_UI_DRUM_VOICES][3];
static uint8_t g_dsp_voice_cache[HATE_UI_DRUM_VOICES][3];
static uint8_t g_dsp_master_cache[3];
static uint8_t g_sampler_params[HATE_TARGET_SAMPLER_SLOTS][8];
static uint8_t g_sampler_param_cache[HATE_TARGET_SAMPLER_SLOTS][8];
static uint8_t g_sampler_preset_index;
static const char *const g_sampler_preset_names[4] = {"RAW BANK", "DUST BANK", "TIGHT BANK", "METAL BANK"};
static uint8_t g_drum_shape[HATE_UI_DRUM_VOICES][6];
static uint8_t g_dsp_shape_cache[HATE_UI_DRUM_VOICES][6];
static uint8_t g_fx_active, g_fx_frame, g_seen_beat_count;
static uint32_t g_fx_started_ms;
static uint16_t g_fx_colour;
static uint8_t g_meter_drawn[HATE_UI_TRACKS];
static uint32_t g_meter_last_ms;

static const uint8_t font5x7[36][5] = {
    {0x7Eu,0x11u,0x11u,0x11u,0x7Eu}, {0x7Fu,0x49u,0x49u,0x49u,0x36u},
    {0x3Eu,0x41u,0x41u,0x41u,0x22u}, {0x7Fu,0x41u,0x41u,0x22u,0x1Cu},
    {0x7Fu,0x49u,0x49u,0x49u,0x41u}, {0x7Fu,0x09u,0x09u,0x09u,0x01u},
    {0x3Eu,0x41u,0x49u,0x49u,0x7Au}, {0x7Fu,0x08u,0x08u,0x08u,0x7Fu},
    {0x41u,0x41u,0x7Fu,0x41u,0x41u}, {0x20u,0x40u,0x41u,0x3Fu,0x01u},
    {0x7Fu,0x08u,0x14u,0x22u,0x41u}, {0x7Fu,0x40u,0x40u,0x40u,0x40u},
    {0x7Fu,0x02u,0x0Cu,0x02u,0x7Fu}, {0x7Fu,0x04u,0x08u,0x10u,0x7Fu},
    {0x3Eu,0x41u,0x41u,0x41u,0x3Eu}, {0x7Fu,0x09u,0x09u,0x09u,0x06u},
    {0x3Eu,0x41u,0x51u,0x21u,0x5Eu}, {0x7Fu,0x09u,0x19u,0x29u,0x46u},
    {0x46u,0x49u,0x49u,0x49u,0x31u}, {0x01u,0x01u,0x7Fu,0x01u,0x01u},
    {0x3Fu,0x40u,0x40u,0x40u,0x3Fu}, {0x1Fu,0x20u,0x40u,0x20u,0x1Fu},
    {0x3Fu,0x40u,0x38u,0x40u,0x3Fu}, {0x63u,0x14u,0x08u,0x14u,0x63u},
    {0x07u,0x08u,0x70u,0x08u,0x07u}, {0x61u,0x51u,0x49u,0x45u,0x43u},
    {0x3Eu,0x45u,0x49u,0x51u,0x3Eu}, {0x00u,0x42u,0x7Fu,0x40u,0x00u},
    {0x62u,0x51u,0x49u,0x49u,0x46u}, {0x22u,0x41u,0x49u,0x49u,0x36u},
    {0x18u,0x14u,0x12u,0x7Fu,0x10u}, {0x2Fu,0x49u,0x49u,0x49u,0x31u},
    {0x3Eu,0x49u,0x49u,0x49u,0x32u}, {0x01u,0x71u,0x09u,0x05u,0x03u},
    {0x36u,0x49u,0x49u,0x49u,0x36u}, {0x26u,0x49u,0x49u,0x49u,0x3Eu}
};

static const uint16_t track_colour[4] = {C_ORANGE, C_CYAN, C_PURPLE, C_LIME};
static const char *const track_name[4] = {"DRUM", "BASS", "DX", "SAMP"};
static const char *const drum_name[12] = {
    "KICK", "SNAR", "CHH", "OHH", "CLAP", "LTOM",
    "HTOM", "RIM", "PERC1", "PERC2", "CYM", "AUX"
};
static const char *const mix_bank_name[HATE_UI_MIX_BANKS] = {"LEVEL", "PAN"};
static const char *const voice_param_name[4] = {"LEVEL", "PAN", "TONE", "DRIVE"};

static const uint8_t *glyph_for(char c)
{
    if (c >= 'A' && c <= 'Z') return font5x7[(unsigned)(c - 'A')];
    if (c >= '0' && c <= '9') return font5x7[26u + (unsigned)(c - '0')];
    return NULL;
}

static void draw_text(unsigned x, unsigned y, const char *text, unsigned scale,
                      uint16_t foreground, uint16_t background)
{
    size_t chars;
    unsigned width, height;
    if (!text || !scale || scale > 2u || x >= FM1_SCREEN_WIDTH) return;
    chars = strlen(text);
    width = (unsigned)(chars * 6u * scale);
    if (width > FM1_SCREEN_WIDTH - x) width = FM1_SCREEN_WIDTH - x;
    height = 7u * scale;
    if (height > 16u || y + height > FM1_SCREEN_HEIGHT || !width) return;

    for (unsigned i = 0; i < width * height; ++i) text_pixels[i] = background;
    for (size_t ch = 0; ch < chars; ++ch) {
        const uint8_t *glyph = glyph_for(text[ch]);
        if (!glyph) continue;
        for (unsigned col = 0; col < 5u; ++col) {
            for (unsigned row = 0; row < 7u; ++row) {
                if (!(glyph[col] & (uint8_t)(1u << row))) continue;
                for (unsigned sy = 0; sy < scale; ++sy) {
                    for (unsigned sx = 0; sx < scale; ++sx) {
                        unsigned px = (unsigned)(ch * 6u * scale) + col * scale + sx;
                        unsigned py = row * scale + sy;
                        if (px < width) text_pixels[py * width + px] = foreground;
                    }
                }
            }
        }
    }
    (void)fm1_screen_blit(x, y, width, height, text_pixels, (size_t)width * height);
}

static void outline(unsigned x, unsigned y, unsigned w, unsigned h, uint16_t colour)
{
    fm1_screen_fill(x, y, w, 1u, colour);
    fm1_screen_fill(x, y + h - 1u, w, 1u, colour);
    fm1_screen_fill(x, y, 1u, h, colour);
    fm1_screen_fill(x + w - 1u, y, 1u, h, colour);
}


/* Sparse, event-driven 8x8 pixel burst. It is rendered only from the control
   task and advances at 22 Hz; it never runs in the audio interrupt. */
static const uint8_t pixel_burst[3][8] = {
    {0x00u, 0x00u, 0x18u, 0x18u, 0x18u, 0x18u, 0x00u, 0x00u},
    {0x18u, 0x3Cu, 0x7Eu, 0xFFu, 0xFFu, 0x7Eu, 0x3Cu, 0x18u},
    {0x81u, 0x42u, 0x24u, 0x00u, 0x00u, 0x24u, 0x42u, 0x81u}
};

static void draw_pixel_fx(void);

static void start_pixel_fx(unsigned x, unsigned y, uint16_t colour)
{
    (void)x;
    (void)y;
    g_fx_colour = colour;
    g_fx_frame = 0u;
    g_fx_started_ms = fm1_millis();
    g_fx_active = 1u;
    draw_pixel_fx();
}

static void draw_pixel_fx(void);

static void update_pixel_fx(void)
{
    uint32_t elapsed;
    uint8_t frame;
    if (!g_fx_active) return;
    elapsed = fm1_millis() - g_fx_started_ms;
    frame = (uint8_t)(elapsed / 45u);
    if (frame >= 3u) {
        g_fx_active = 0u;
        fm1_screen_fill(216u, 40u, 16u, 16u, C_BG);
    } else if (frame != g_fx_frame) {
        g_fx_frame = frame;
        draw_pixel_fx();
    }
}

static void draw_pixel_fx(void)
{
    const unsigned left = 216u, top = 40u;
    if (!g_fx_active || g_fx_frame >= 3u) return;
    /* The 16x16 status aperture is the only region touched by animation
       frames; the 240x240 page is not continuously redrawn. */
    fm1_screen_fill(left, top, 16u, 16u, C_BG);

    for (unsigned row = 0; row < 8u; ++row) {
        uint8_t mask = pixel_burst[g_fx_frame][row];
        for (unsigned col = 0; col < 8u; ++col) {
            if (mask & (uint8_t)(0x80u >> col)) {
                uint16_t colour = (g_fx_frame == 1u && row >= 2u &&
                                   row <= 5u && col >= 2u && col <= 5u) ?
                                  C_WHITE : g_fx_colour;
                fm1_screen_fill(left + col * 2u, top + row * 2u,
                                2u, 2u, colour);
            }
        }
    }
}

static const char *bass_preset_label(void)
{
    return g_bass_preset_index < 4u ? g_bass_preset_names[g_bass_preset_index] : "CUSTOM";
}

static const char *dx_preset_label(void)
{
    return g_dx_preset_index < 4u ? g_dx_preset_names[g_dx_preset_index] : "CUSTOM";
}

static uint8_t clamp_param(int value)
{
    return (uint8_t)(value < 0 ? 0 : (value > 127 ? 127 : value));
}

static const char *drum_kit_label(void)
{
    return g_drum_kit_index < 4u ? g_drum_kit_names[g_drum_kit_index] : "CUSTOM";
}

/* Original HATE kits are parameterized from the real voice engine controls.
   Each profile changes the whole twelve-voice kit, not merely its label. */
static void apply_drum_kit(uint8_t kit)
{
    static const int8_t profile[4][7] = {
        {100, 72, 72, 48, 96, 64, 12}, /* PULSE RAW */
        {96, 42, 56, 92, 48, 48, 0},   /* DARK ROOM */
        {108, 104, 88, 58, 112, 108, 88}, /* BROKEN */
        {102, 94, 104, 38, 118, 92, 54} /* METAL */
    };
    static const uint8_t pan[4] = {64u, 48u, 80u, 56u};
    if (kit >= 4u) return;
    g_drum_kit_index = kit;
    for (uint8_t voice = 0; voice < HATE_UI_DRUM_VOICES; ++voice) {
        int level = profile[kit][0] +
                    (voice == 0u ? 8 : (voice == 1u ? 4 : -2));
        int tone = profile[kit][1] +
                   ((voice == 0u || voice == 5u || voice == 6u) ? 18 : -4);
        int pitch = profile[kit][2] +
                    ((voice == 0u || voice == 5u || voice == 6u) ? 12 : -6);
        int noise = (voice == 1u ? 96 :
                    (voice == 2u || voice == 3u || voice == 10u) ? 112 :
                    voice == 4u ? 120 :
                    (voice == 8u || voice == 9u) ? 32 :
                    voice == 11u ? 64 : 0) + profile[kit][3] - 64;
        int decay = profile[kit][4] +
                    ((voice == 2u || voice == 3u || voice == 10u) ? 24 :
                     voice == 0u ? -12 : 0);
        int punch = profile[kit][5] +
                    ((voice == 0u || voice == 1u) ? 12 : 0);
        g_drum_params[voice][HATE_UI_VOICE_LEVEL] = clamp_param(level);
        g_drum_params[voice][HATE_UI_VOICE_PAN] =
            (uint8_t)((pan[voice & 3u] + (kit == 2u ? 16u : 0u)) & 0x7Fu);
        g_drum_params[voice][HATE_UI_VOICE_TONE] = clamp_param(tone);
        g_drum_shape[voice][0] = clamp_param(pitch);
        g_drum_shape[voice][1] = clamp_param(noise);
        g_drum_shape[voice][2] = clamp_param(decay);
        g_drum_shape[voice][3] = clamp_param(punch);
        g_drum_shape[voice][4] = clamp_param(profile[kit][6]);
        g_drum_shape[voice][5] = (voice == 2u || voice == 3u) ? 1u : 0u;
    }
    g_message = g_drum_kit_names[kit];
    start_pixel_fx(120u, 145u, C_ORANGE);
    g_dirty = 1u;
}

static const char *sampler_preset_label(void)
{
    return g_sampler_preset_index < 4u ? g_sampler_preset_names[g_sampler_preset_index] : "CUSTOM";
}

static void apply_sampler_bank(uint8_t bank)
{
    /* Last value is a mode bitfield: 0 shot, 1 loop, 2 reverse, 3 reverse-loop. */
    static const uint8_t values[4][4][8] = {
        /* RAW: unshaped one-shots. */
        {{100u,64u,64u,0u,127u,0u,0u,0u},
         {96u,48u,56u,0u,127u,0u,0u,0u},
         {92u,80u,70u,0u,127u,0u,0u,0u},
         {88u,56u,62u,0u,127u,0u,0u,0u}},
        /* DUST: softened attacks and longer tails. */
        {{92u,48u,48u,8u,112u,0u,8u,24u},
         {110u,80u,52u,0u,127u,1u,4u,18u},
         {84u,32u,42u,4u,96u,1u,0u,6u},
         {96u,96u,58u,0u,127u,1u,2u,20u}},
        /* TIGHT: near-instant starts and short releases. */
        {{112u,64u,76u,0u,127u,0u,0u,0u},
         {100u,48u,70u,0u,127u,0u,0u,4u},
         {88u,80u,82u,0u,127u,0u,0u,0u},
         {92u,56u,74u,0u,127u,0u,0u,6u}},
        /* METAL: long resonant tails on the metallic slots. */
        {{104u,56u,92u,0u,127u,2u,0u,18u},
         {96u,88u,104u,0u,127u,0u,0u,22u},
         {100u,40u,88u,12u,108u,3u,0u,8u},
         {108u,72u,96u,0u,127u,1u,0u,18u}}
    };
    if (bank >= 4u) return;
    g_sampler_preset_index = bank;
    for (uint8_t slot = 0; slot < HATE_TARGET_SAMPLER_SLOTS; ++slot)
        for (uint8_t parameter = 0; parameter < 8u; ++parameter)
            g_sampler_params[slot][parameter] = values[bank][slot][parameter];
    g_message = g_sampler_preset_names[bank];
    start_pixel_fx(120u, 145u, C_LIME);
    g_dirty = 1u;
}
static void step_preset(uint8_t track, int16_t delta)
{
    if (track == HATE_BASS) {
        int current = g_bass_preset_index < 4u ? (int)g_bass_preset_index :
                      (delta > 0 ? -1 : 0);
        int next = (current + (int)delta) % 4;
        if (next < 0) next += 4;
        g_bass_preset_index = (uint8_t)next;
        g_bass_params_ui = g_bass_presets[g_bass_preset_index];
        g_bass_params_valid = 0u;
        g_track_params[HATE_BASS][HATE_UI_MIX_FILTER] = g_bass_params_ui.cutoff;
        g_message = bass_preset_label();
        start_pixel_fx(120u, 145u, C_CYAN);
    } else if (track == HATE_DX) {
        int current = g_dx_preset_index < 4u ? (int)g_dx_preset_index :
                      (delta > 0 ? -1 : 0);
        int next = (current + (int)delta) % 4;
        if (next < 0) next += 4;
        g_dx_preset_index = (uint8_t)next;
        g_dx_params_ui = g_dx_presets[g_dx_preset_index];
        g_dx_params_valid = 0u;
        g_message = dx_preset_label();
        start_pixel_fx(120u, 145u, C_PURPLE);
    } else if (track == HATE_SAMPLER) {
        int current = g_sampler_preset_index < 4u ? (int)g_sampler_preset_index :
                      (delta > 0 ? -1 : 0);
        int next = (current + (int)delta) % 4;
        if (next < 0) next += 4;
        apply_sampler_bank((uint8_t)next);
    } else if (track == HATE_DRUM) {
        int current = g_drum_kit_index < 4u ? (int)g_drum_kit_index :
                      (delta > 0 ? -1 : 0);
        int next = (current + (int)delta) % 4;
        if (next < 0) next += 4;
        apply_drum_kit((uint8_t)next);
    }
    g_flash = 1u;
    g_dirty = 1u;
}

static void handle_ui_action(hate_ui_action action)
{
    switch (action.type) {
    case HATE_UI_ACT_VIEW_CHANGED:
        g_flash = 1u;
        g_message = action.index == HATE_UI_CLIPS ? "CLIP GRID" :
                    action.index == HATE_UI_PART_MUTE ? "PART MUTE" :
                    action.index == HATE_UI_MIXER ? "MIXER" :
                    action.index == HATE_UI_GLOBAL ? "GLOBAL" : "SOUND EDIT";
        start_pixel_fx(120u, 48u, C_CYAN);
        break;
    case HATE_UI_ACT_TRACK_CHANGED:
        if (action.index < HATE_UI_TRACKS) {
            g_message = track_name[action.index];
            g_dirty = 1u;
        }
        break;
    case HATE_UI_ACT_CLIP_LAUNCH:
        if (hate_live_request_slot(&g_live, action.index, action.subindex,
                                   g_live.now_tick) < 0)
            g_message = "EMPTY CLIP";
        else {
            g_message = "QUEUED";
            if (action.index < HATE_UI_TRACKS && action.subindex < HATE_UI_CLIP_SLOTS)
                start_pixel_fx(69u + (unsigned)action.subindex * 46u,
                               79u + (unsigned)action.index * 32u,
                               track_colour[action.index]);
        }
        g_flash = 1u;
        break;
    case HATE_UI_ACT_SCENE_LAUNCH:
        if (hate_live_request_scene(&g_live, action.index, g_live.now_tick) > 0) {
            g_message = "SCENE QUEUED";
            start_pixel_fx(85u + (unsigned)action.index * 41u, 208u, C_CYAN);
        } else {
            g_message = "EMPTY SCENE";
        }
        g_flash = 1u;
        break;
    case HATE_UI_ACT_PART_MUTE_CHANGED:
        g_message = "MUTE SET";
        if (action.index < HATE_UI_PARTS)
            start_pixel_fx(34u + (unsigned)(action.index % 4u) * 58u,
                           87u + (unsigned)(action.index / 4u) * 37u,
                           action.index < 4u ? track_colour[action.index] : C_ORANGE);
        g_flash = 1u;
        break;
    case HATE_UI_ACT_MIX_BANK_CHANGED:
        g_message = "BANK";
        start_pixel_fx(120u, 100u, C_CYAN);
        break;
    case HATE_UI_ACT_SOUND_BANK_CHANGED:
        g_message = "SOUND BANK";
        start_pixel_fx(120u, 100u, C_ORANGE);
        break;
    case HATE_UI_ACT_PRESET_STEP:
        step_preset(action.index, action.value);
        break;
    case HATE_UI_ACT_DX_OPERATOR_FOCUS:
        g_message = "DX OPERATOR";
        start_pixel_fx(120u, 145u, C_PURPLE);
        g_dirty = 1u;
        break;
    case HATE_UI_ACT_DRUM_SOUND_VOICE_FOCUS:
        g_message = "DRUM VOICE";
        start_pixel_fx(120u, 145u, C_ORANGE);
        g_dirty = 1u;
        break;
    case HATE_UI_ACT_SAMPLER_SLOT_FOCUS:
        g_message = "SAMPLE SLOT";
        start_pixel_fx(120u, 145u, C_LIME);
        g_dirty = 1u;
        break;
    case HATE_UI_ACT_GLOBAL_PARAM_DELTA:
        if (action.index == 0u) {
            int tempo = (int)g_tempo_bpm + action.value;
            if (tempo < 40) tempo = 40;
            if (tempo > 240) tempo = 240;
            g_tempo_bpm = (uint16_t)tempo;
            g_message = "TEMPO";
        } else if (action.index == 1u) {
            int swing = (int)g_global_swing + action.value;
            if (swing < 0) swing = 0;
            if (swing > 100) swing = 100;
            g_global_swing = (uint8_t)swing;
            for (uint8_t track = 0; track < HATE_UI_TRACKS; ++track)
                for (uint8_t slot = 0; slot < 4u; ++slot)
                    (void)hate_pattern_set_swing(&g_live.patterns, track, slot,
                                                 g_global_swing);
            g_message = "SWING";
        }
        start_pixel_fx(120u, 145u, C_CYAN);
        break;

    case HATE_UI_ACT_SOUND_PARAM_DELTA: {
        uint8_t *parameter = NULL;
        uint8_t max_value = 127u;
        if (g_ui.focused_track == HATE_SAMPLER) {
            uint8_t slot = g_ui.focused_sampler_slot;
            uint8_t parameter = 0xFFu;
            if (action.subindex == 0u && action.index < 3u)
                parameter = action.index;
            else if (action.subindex == 1u && action.index < 3u)
                parameter = (uint8_t)(action.index + 3u);
            else if (action.subindex == 2u && action.index < 2u)
                parameter = (uint8_t)(action.index + 6u);
            if (slot < HATE_TARGET_SAMPLER_SLOTS && parameter < 8u) {
                if (action.subindex == 1u && action.index == 2u) {
                    int mode = ((int)g_sampler_params[slot][parameter] +
                                (int)action.value) % 4;
                    if (mode < 0) mode += 4;
                    g_sampler_params[slot][parameter] = (uint8_t)mode;
                } else {
                    g_sampler_params[slot][parameter] =
                        clamp_param((int)g_sampler_params[slot][parameter] + action.value);
                }
                g_sampler_preset_index = 0xFFu;
                g_message = "SAMPLE PARAM";
                start_pixel_fx(120u, 145u, C_LIME);
                g_dirty = 1u;
            }
            break;
        }
        if (g_ui.focused_track == HATE_DRUM) {
            uint8_t voice = g_ui.focused_drum_voice;
            uint8_t *drum_parameter = NULL;
            if (voice < HATE_UI_DRUM_VOICES && action.index < 3u) {
                if (action.subindex == 1u) {
                    if (action.index < 2u)
                        drum_parameter = &g_drum_shape[voice][action.index];
                    else
                        drum_parameter = &g_drum_params[voice][HATE_UI_VOICE_TONE];
                } else if (action.subindex == 2u) {
                    if (action.index == 0u)
                        drum_parameter = &g_drum_shape[voice][2u];
                    else if (action.index == 1u)
                        drum_parameter = &g_drum_shape[voice][3u];
                    else
                        drum_parameter = &g_drum_shape[voice][5u];
                } else if (action.subindex == 3u) {
                    if (action.index == 0u)
                        drum_parameter = &g_drum_params[voice][HATE_UI_VOICE_LEVEL];
                    else if (action.index == 1u)
                        drum_parameter = &g_drum_params[voice][HATE_UI_VOICE_PAN];
                    else
                        drum_parameter = &g_drum_shape[voice][4u];
                }
            }
            if (action.subindex == 4u && action.index < 3u) {
                static const uint8_t mix_map[3] = {
                    HATE_UI_MIX_LEVEL, HATE_UI_MIX_PAN, HATE_UI_MIX_FILTER
                };
                uint8_t parameter = mix_map[action.index];
                g_track_params[HATE_DRUM][parameter] =
                    clamp_param((int)g_track_params[HATE_DRUM][parameter] + action.value);
                g_message = "DRUM MIX";
                start_pixel_fx(120u, 145u, C_ORANGE);
                g_dirty = 1u;
            } else if (drum_parameter) {
                if (action.subindex == 2u && action.index == 2u) {
                    int group = (int)*drum_parameter + action.value;
                    if (group < 0) group = 0;
                    if (group > 3) group = 3;
                    *drum_parameter = (uint8_t)group;
                } else {
                    *drum_parameter = clamp_param((int)*drum_parameter + action.value);
                }
                g_drum_kit_index = HATE_DRUM_KIT_CUSTOM;
                g_message = "DRUM PARAM";
                start_pixel_fx(120u, 145u, C_ORANGE);
                g_dirty = 1u;
            }
            break;
        }
        if (g_ui.focused_track == HATE_DX) {
            uint8_t op = (uint8_t)(g_ui.focused_dx_operator % HATE_UI_DX_OPERATORS);
            if ((action.subindex == 0u || action.subindex == 2u) &&
                action.index == 3u) {
                int next = ((int)op + (int)action.value) % (int)HATE_UI_DX_OPERATORS;
                if (next < 0) next += (int)HATE_UI_DX_OPERATORS;
                g_ui.focused_dx_operator = (uint8_t)next;
                g_message = "DX OPERATOR";
                start_pixel_fx(120u, 145u, C_PURPLE);
                g_dirty = 1u;
                break;
            }
            switch (action.subindex) {
            case 0u:
                if (action.index == 0u) { parameter = &g_dx_params_ui.algorithm; max_value = 7u; }
                else if (action.index == 1u) parameter = &g_dx_params_ui.feedback;
                else if (action.index == 2u) parameter = &g_track_params[HATE_DX][HATE_UI_MIX_LEVEL];
                break;
            case 1u:
                if (action.index == 0u) parameter = &g_dx_params_ui.attack;
                else if (action.index == 1u) parameter = &g_dx_params_ui.decay;
                else if (action.index == 2u) parameter = &g_dx_params_ui.sustain;
                else if (action.index == 3u) parameter = &g_dx_params_ui.release;
                break;
            case 2u:
                if (action.index == 0u) parameter = &g_dx_params_ui.ratio[op];
                else if (action.index == 1u) parameter = &g_dx_params_ui.op_level[op];
                else if (action.index == 2u) parameter = &g_dx_params_ui.mod_index[op];
                break;
            default: break;
            }
            if (parameter) {
                int value = (int)*parameter + action.value;
                if (value < 0) value = 0;
                if (value > max_value) value = max_value;
                *parameter = (uint8_t)value;
                g_dx_preset_index = HATE_DX_PRESET_CUSTOM;
                g_dx_params_valid = 0u;
                g_message = "DX PARAM";
                start_pixel_fx(120u, 145u, C_PURPLE);
                g_dirty = 1u;
            }
            break;
        }
        if (g_ui.focused_track != HATE_BASS) break;
        switch (action.subindex) {
        case 0u:
            if (action.index == 0u) { parameter = &g_bass_params_ui.mode; max_value = 2u; }
            else if (action.index == 1u) { parameter = &g_bass_params_ui.wave; max_value = 2u; }
            else if (action.index == 2u) parameter = &g_bass_params_ui.tune;
            else if (action.index == 3u) parameter = &g_bass_params_ui.detune;
            break;
        case 1u:
            if (action.index == 0u) parameter = &g_bass_params_ui.cutoff;
            else if (action.index == 1u) parameter = &g_bass_params_ui.resonance;
            else if (action.index == 2u) parameter = &g_bass_params_ui.env_amount;
            else if (action.index == 3u) parameter = &g_bass_params_ui.drive;
            break;
        case 2u:
            if (action.index == 0u) parameter = &g_bass_params_ui.decay;
            else if (action.index == 1u) parameter = &g_bass_params_ui.accent;
            else if (action.index == 2u) parameter = &g_bass_params_ui.sub_mix;
            else if (action.index == 3u) parameter = &g_bass_params_ui.level;
            break;
        default: break;
        }
        if (parameter) {
            int value = (int)*parameter + action.value;
            if (value < 0) value = 0;
            if (value > max_value) value = max_value;
            *parameter = (uint8_t)value;
            g_bass_preset_index = HATE_BASS_PRESET_CUSTOM;
            if (action.subindex == 1u && action.index == 0u)
                g_track_params[HATE_BASS][HATE_UI_MIX_FILTER] = *parameter;
            g_message = "BASS PARAM";
            start_pixel_fx(120u, 145u, C_ORANGE);
        }
        break;
    }
    case HATE_UI_ACT_MIX_TRACK_FOCUS:
        g_message = "TRACK FOCUS";
        if (action.index < HATE_UI_TRACKS)
            start_pixel_fx(34u + (unsigned)action.index * 58u, 69u,
                           track_colour[action.index]);
        break;
    case HATE_UI_ACT_MIX_DRUM_FOCUS:
        g_message = "VOICE FOCUS";
        start_pixel_fx(120u, 150u, C_ORANGE);
        break;
    case HATE_UI_ACT_MIX_TRACK_DELTA: {
        uint8_t track = action.index;
        uint8_t parameter = action.subindex;
        if (track < HATE_UI_TRACKS && parameter < 4u) {
            g_track_params[track][parameter] =
                clamp_param((int)g_track_params[track][parameter] + action.value);
            if (track == HATE_BASS && parameter == HATE_UI_MIX_FILTER) {
                g_bass_params_ui.cutoff = g_track_params[track][parameter];
                g_bass_preset_index = HATE_BASS_PRESET_CUSTOM;
            }
        }
        if (track < HATE_UI_TRACKS)
            start_pixel_fx(34u + (unsigned)track * 58u, 176u, track_colour[track]);
        break;
    }
    case HATE_UI_ACT_MIX_DRUM_DELTA:
        if (action.index < HATE_UI_DRUM_VOICES && action.subindex < 4u) {
            if (action.subindex == HATE_UI_VOICE_DRIVE) {
                g_drum_shape[action.index][4] =
                    clamp_param((int)g_drum_shape[action.index][4] + action.value);
            } else {
                g_drum_params[action.index][action.subindex] =
                    clamp_param((int)g_drum_params[action.index][action.subindex] +
                                action.value);
            }
            g_drum_kit_index = HATE_DRUM_KIT_CUSTOM;
            g_message = "DRUM VOICE MIX";
            start_pixel_fx(34u + (unsigned)action.subindex * 58u, 176u, C_ORANGE);
        }
        break;
    case HATE_UI_ACT_TRANSPORT_TOGGLE:
        g_playing ^= 1u;
        if (g_playing) {
            hate_clip_track_state *drum = &g_live.clips.track[HATE_DRUM];
            if (drum->active_slot == HATE_CLIP_NONE && !drum->queued_valid &&
                hate_live_request_slot(&g_live, HATE_DRUM, 0u, g_target_tick) < 0)
                g_message = "NO CLIP";
            else
                g_message = "PLAY";
            {
                hate_clip_track_state *bass = &g_live.clips.track[HATE_BASS];
                if (bass->active_slot == HATE_CLIP_NONE && !bass->queued_valid &&
                    hate_live_request_slot(&g_live, HATE_BASS, 0u, g_target_tick) < 0)
                    g_message = "BASS CLIP ERR";
            }
            {
                hate_clip_track_state *dx = &g_live.clips.track[HATE_DX];
                if (dx->active_slot == HATE_CLIP_NONE && !dx->queued_valid &&
                    hate_live_request_slot(&g_live, HATE_DX, 0u, g_target_tick) < 0)
                    g_message = "DX CLIP ERR";
            }
            {
                hate_clip_track_state *sampler = &g_live.clips.track[HATE_SAMPLER];
                if (sampler->active_slot == HATE_CLIP_NONE && !sampler->queued_valid &&
                    hate_live_request_slot(&g_live, HATE_SAMPLER, 0u, g_target_tick) < 0)
                    g_message = "SAMPLE CLIP ERR";
            }
        } else {
            (void)hate_live_request_stop_all(&g_live, g_target_tick);
            g_bass_gate_active = 0u;
            g_dx_gate_active = 0u;
            g_message = "STOP";
        }
        start_pixel_fx(120u, 42u, g_playing ? C_LIME : C_MUTED);
        break;
    case HATE_UI_ACT_RECORD_TOGGLE:
        /* MIDI capture/overdub is not implemented yet; never fake a REC state. */
        g_message = "REC NOT READY";
        start_pixel_fx(120u, 42u, C_MUTED);
        break;
    case HATE_UI_ACT_SAVE_REQUEST:
        g_message = "SAVE NOT READY";
        break;
    case HATE_UI_ACT_NONE:
    default:
        return;
    }
    g_dirty = 1u;
}


/* Default target clip: a four-on-the-floor kick pattern. This gives the LIVE
   launcher one real, editable starting point instead of four empty rows. */
static void seed_default_pattern(void)
{
    (void)hate_pattern_set_length(&g_live.patterns, HATE_DRUM, 0u, 16u);
    (void)hate_pattern_set_seed(&g_live.patterns, HATE_DRUM, 0u, 0x4841u);
    (void)hate_pattern_set_swing(&g_live.patterns, HATE_DRUM, 0u, 54u);
    for (uint8_t step = 0; step < 16u; ++step) {
        uint16_t mask = (uint16_t)(1u << 2); /* closed hat on every sixteenth */
        uint16_t accent = 0u;
        uint8_t velocity = (step & 1u) ? 64u : 82u;
        if ((step & 3u) == 0u) {
            mask |= (uint16_t)(1u << 0); /* four-on-the-floor kick */
            velocity = step == 0u ? 112u : 100u;
            if (step == 0u) accent |= (uint16_t)(1u << 0);
        }
        if (step == 4u || step == 12u) {
            mask |= (uint16_t)(1u << 1); /* backbeat snare */
            accent |= (uint16_t)(1u << 1);
        }
        if (step == 14u) {
            mask &= (uint16_t)~(1u << 2);
            mask |= (uint16_t)(1u << 3); /* open-hat pickup */
            velocity = 88u;
        }
        (void)hate_pattern_set_drum_step(&g_live.patterns, 0u, step,
                                         mask, accent, velocity, 100u);
    }
    (void)hate_live_set_available(&g_live, HATE_DRUM, 0u, 1);

    /* A short minor-key acid phrase gives BASS a real target clip. Gate is
       full-step; slide steps replace the pending gate-off before it fires. */
    (void)hate_pattern_set_length(&g_live.patterns, HATE_BASS, 0u, 16u);
    (void)hate_pattern_set_seed(&g_live.patterns, HATE_BASS, 0u, 0xB455u);
    (void)hate_pattern_set_swing(&g_live.patterns, HATE_BASS, 0u, 52u);
    (void)hate_pattern_set_gate(&g_live.patterns, HATE_BASS, 0u, 100u);
    {
        static const uint8_t notes[16] = {
            40u, 40u, 43u, 40u, 47u, 45u, 43u, HATE_PATTERN_EMPTY,
            40u, 40u, 43u, 40u, 35u, 38u, 40u, HATE_PATTERN_EMPTY
        };
        static const uint8_t velocities[16] = {
            112u, 78u, 88u, 92u, 108u, 82u, 88u, 96u,
            104u, 76u, 88u, 92u, 110u, 84u, 92u, 100u
        };
        for (uint8_t step = 0; step < 16u; ++step) {
            uint8_t flags = (step == 0u || step == 8u || step == 12u) ?
                            HATE_STEP_ACCENT : 0u;
            if (step & 1u) flags |= HATE_STEP_SLIDE;
            if (notes[step] != HATE_PATTERN_EMPTY)
                (void)hate_pattern_set_step(&g_live.patterns, HATE_BASS, 0u,
                    step, notes[step], velocities[step], 100u, flags);
        }
    }
    (void)hate_live_set_available(&g_live, HATE_BASS, 0u, 1);

    /* A sparse two-voice FM phrase adds a bright DX layer to the default
       groove; 80% gates leave a small articulation gap between notes. */
    (void)hate_pattern_set_length(&g_live.patterns, HATE_DX, 0u, 16u);
    (void)hate_pattern_set_seed(&g_live.patterns, HATE_DX, 0u, 0xD6A1u);
    (void)hate_pattern_set_swing(&g_live.patterns, HATE_DX, 0u, 50u);
    (void)hate_pattern_set_gate(&g_live.patterns, HATE_DX, 0u, 80u);
    {
        static const uint8_t notes[16] = {
            64u, 67u, 71u, 74u, 71u, 67u, 64u, HATE_PATTERN_EMPTY,
            64u, 67u, 71u, 76u, 74u, 71u, 67u, HATE_PATTERN_EMPTY
        };
        static const uint8_t velocities[16] = {
            100u, 72u, 88u, 96u, 108u, 78u, 90u, 0u,
            104u, 76u, 92u, 100u, 112u, 84u, 96u, 0u
        };
        for (uint8_t step = 0; step < 16u; ++step) {
            uint8_t flags = (step == 0u || step == 4u || step == 8u ||
                             step == 12u) ? HATE_STEP_ACCENT : 0u;
            if (notes[step] != HATE_PATTERN_EMPTY)
                (void)hate_pattern_set_step(&g_live.patterns, HATE_DX, 0u,
                    step, notes[step], velocities[step], 100u, flags);
        }
    }
    (void)hate_live_set_available(&g_live, HATE_DX, 0u, 1);

    /* Four-slot PCM phrase: note 60..63 select the four sample slots. */
    (void)hate_pattern_set_length(&g_live.patterns, HATE_SAMPLER, 0u, 16u);
    (void)hate_pattern_set_seed(&g_live.patterns, HATE_SAMPLER, 0u, 0x5A4Du);
    (void)hate_pattern_set_swing(&g_live.patterns, HATE_SAMPLER, 0u, 50u);
    (void)hate_pattern_set_gate(&g_live.patterns, HATE_SAMPLER, 0u, 70u);
    {
        static const uint8_t notes[16] = {
            60u, HATE_PATTERN_EMPTY, 62u, HATE_PATTERN_EMPTY,
            61u, HATE_PATTERN_EMPTY, 63u, HATE_PATTERN_EMPTY,
            60u, 62u, HATE_PATTERN_EMPTY, 61u,
            HATE_PATTERN_EMPTY, 63u, 62u, HATE_PATTERN_EMPTY
        };
        static const uint8_t velocity[16] = {
            112u, 0u, 92u, 0u, 82u, 0u, 104u, 0u,
            96u, 72u, 0u, 88u, 0u, 108u, 76u, 0u
        };
        for (uint8_t step = 0; step < 16u; ++step)
            if (notes[step] != HATE_PATTERN_EMPTY)
                (void)hate_pattern_set_step(&g_live.patterns, HATE_SAMPLER, 0u,
                    step, notes[step], velocity[step], 100u, 0u);
    }
    (void)hate_live_set_available(&g_live, HATE_SAMPLER, 0u, 1);
}

static void target_event(void *user, const hate_event *event)
{
    (void)user;
    if (event->track == HATE_DRUM && event->kind == HATE_TRIGGER &&
        event->note < HATE_TARGET_DSP_VOICES) {
        if (g_ui.muted_parts & (uint16_t)(1u << HATE_DRUM)) return;
        if (g_ui.muted_parts & (uint16_t)(1u << (4u + event->note))) return;
        if (hate_target_dsp_post_trigger(event->note, event->velocity,
                (event->flags & HATE_EVENT_ACCENT) ? 1u : 0u) < 0)
            g_audio_queue_overflow = 1u;
        return;
    }
    if (event->track == HATE_SAMPLER && event->kind == HATE_NOTE_ON) {
        uint8_t slot = event->note >= 60u && event->note < 64u ?
                       (uint8_t)(event->note - 60u) :
                       (uint8_t)(event->note & 3u);
        if (g_ui.muted_parts & (uint16_t)(1u << HATE_SAMPLER)) return;
        if (hate_target_sampler_post_trigger(slot, event->velocity) < 0)
            g_audio_queue_overflow = 1u;
        return;
    }
    if (event->track == HATE_DX) {
        int result = 0;
        if (event->kind == HATE_NOTE_ON) {
            result = hate_target_dx_post_note_on(event->note, event->velocity,
                (event->flags & HATE_EVENT_ACCENT) ? 1u : 0u);
            if (result == 0 && event->gate_ticks &&
                event->tick <= UINT64_MAX - event->gate_ticks) {
                g_dx_gate_note = event->note;
                g_dx_gate_off_tick = event->tick + event->gate_ticks;
                g_dx_gate_active = 1u;
            } else if (result == 0) {
                g_dx_gate_active = 0u;
            }
        } else if (event->kind == HATE_NOTE_OFF) {
            result = hate_target_dx_post_note_off(event->note);
            g_dx_gate_active = 0u;
        }
        if (result < 0) g_audio_queue_overflow = 1u;
        return;
    }
    if (event->track == HATE_BASS) {
        int result = 0;
        if (event->kind == HATE_NOTE_ON) {
            result = hate_target_bass_post_note_on(event->note, event->velocity,
                (event->flags & HATE_EVENT_SLIDE) ? 1u : 0u,
                (event->flags & HATE_EVENT_ACCENT) ? 1u : 0u);
            if (result == 0 && event->gate_ticks &&
                event->tick <= UINT64_MAX - event->gate_ticks) {
                g_bass_gate_off_tick = event->tick + event->gate_ticks;
                g_bass_gate_active = 1u;
            } else if (result == 0) {
                g_bass_gate_active = 0u;
            }
        } else if (event->kind == HATE_NOTE_OFF) {
            result = hate_target_bass_post_note_off();
            g_bass_gate_active = 0u;
        }
        if (result < 0) g_audio_queue_overflow = 1u;
    }
}

static uint8_t combine_level(uint8_t track, uint8_t voice)
{
    return (uint8_t)(((uint32_t)track * voice + 63u) / 127u);
}

static uint8_t combine_pan(uint8_t track, uint8_t voice)
{
    int value;
    /* A hard-panned track must dominate every per-voice pan position. */
    if (track == 0u) return 0u;
    if (track >= 127u) return 127u;
    value = (int)track + (int)voice - 64;
    if (value < 0) value = 0;
    if (value > 127) value = 127;
    return (uint8_t)value;
}

static void sync_target_dsp_params(void)
{
    uint16_t master_raw = g_controls.knob > 4095u ? 4095u : g_controls.knob;
    uint8_t master_level = (uint8_t)(((uint32_t)master_raw * 127u + 2047u) / 4095u);
    uint8_t track_level = g_track_params[HATE_DRUM][HATE_UI_MIX_LEVEL];
    uint8_t track_pan = g_track_params[HATE_DRUM][HATE_UI_MIX_PAN];
    uint8_t track_filter = g_track_params[HATE_DRUM][HATE_UI_MIX_FILTER];

    for (uint8_t voice = 0; voice < HATE_TARGET_DSP_VOICES; ++voice) {
        uint8_t values[3];
        uint8_t shape[6];
        values[0] = combine_level(track_level, g_drum_params[voice][HATE_UI_VOICE_LEVEL]);
        values[1] = combine_pan(track_pan, g_drum_params[voice][HATE_UI_VOICE_PAN]);
        values[2] = g_drum_params[voice][HATE_UI_VOICE_TONE];
        if (memcmp(values, g_dsp_voice_cache[voice], sizeof(values)) != 0) {
            if (hate_target_dsp_post_voice_params(voice, values[0], values[1],
                                                  values[2]) < 0) {
                g_audio_queue_overflow = 1u;
            } else {
                memcpy(g_dsp_voice_cache[voice], values, sizeof(values));
            }
        }
        memcpy(shape, g_drum_shape[voice], sizeof(shape));
        if (memcmp(shape, g_dsp_shape_cache[voice], sizeof(shape)) != 0) {
            if (hate_target_dsp_post_voice_shape(voice, shape[0], shape[1],
                                                 shape[2], shape[3], shape[4], shape[5]) < 0) {
                g_audio_queue_overflow = 1u;
            } else {
                memcpy(g_dsp_shape_cache[voice], shape, sizeof(shape));
            }
        }
    }

    {
        uint8_t values[3];
        values[0] = master_level;
        values[1] = 64u;
        values[2] = track_filter;
        if (memcmp(values, g_dsp_master_cache, sizeof(values)) != 0) {
            if (hate_target_dsp_post_master_params(values[0], values[1],
                                                   values[2]) < 0) {
                g_audio_queue_overflow = 1u;
            } else {
                memcpy(g_dsp_master_cache, values, sizeof(values));
            }
        }
    }
    for (uint8_t slot = 0; slot < HATE_TARGET_SAMPLER_SLOTS; ++slot) {
        uint8_t values[8];
        values[0] = combine_level(
            combine_level(g_track_params[HATE_SAMPLER][HATE_UI_MIX_LEVEL],
                          g_sampler_params[slot][0]), master_level);
        values[1] = combine_pan(g_track_params[HATE_SAMPLER][HATE_UI_MIX_PAN],
                                g_sampler_params[slot][1]);
        values[2] = g_sampler_params[slot][2];
        values[3] = g_sampler_params[slot][3];
        values[4] = g_sampler_params[slot][4];
        values[5] = g_sampler_params[slot][5];
        values[6] = g_sampler_params[slot][6];
        values[7] = g_sampler_params[slot][7];
        if (memcmp(values, g_sampler_param_cache[slot], sizeof(values)) != 0) {
            if (hate_target_sampler_post_params(slot, values[0], values[1],
                                                 values[2], values[3], values[4],
                                                 values[5], values[6], values[7]) < 0) {
                g_audio_queue_overflow = 1u;
            } else {
                memcpy(g_sampler_param_cache[slot], values, sizeof(values));
            }
        }
    }
    hate_target_sampler_set_muted((uint8_t)((g_ui.muted_parts >> HATE_SAMPLER) & 1u));
    hate_target_dsp_set_mute_mask(g_ui.muted_parts);
    hate_target_bass_set_muted((uint8_t)((g_ui.muted_parts >> HATE_BASS) & 1u));
    hate_target_dx_set_muted((uint8_t)((g_ui.muted_parts >> HATE_DX) & 1u));
    {
        hate_target_bass_params values = g_bass_params_ui;
        values.level = combine_level(
            combine_level(g_track_params[HATE_BASS][HATE_UI_MIX_LEVEL],
                          g_bass_params_ui.level), master_level);
        values.pan = g_track_params[HATE_BASS][HATE_UI_MIX_PAN];
        if (!g_bass_params_valid ||
            memcmp(&values, &g_bass_params_cache, sizeof(values)) != 0) {
            if (hate_target_bass_post_params(&values) < 0) {
                g_audio_queue_overflow = 1u;
            } else {
                g_bass_params_cache = values;
                g_bass_params_valid = 1u;
            }
        }
    }
    {
        hate_target_dx_params values = g_dx_params_ui;
        values.level = combine_level(g_track_params[HATE_DX][HATE_UI_MIX_LEVEL],
                                     master_level);
        values.pan = g_track_params[HATE_DX][HATE_UI_MIX_PAN];
        if (!g_dx_params_valid ||
            memcmp(&values, &g_dx_params_cache, sizeof(values)) != 0) {
            if (hate_target_dx_post_params(&values) < 0) {
                g_audio_queue_overflow = 1u;
            } else {
                g_dx_params_cache = values;
                g_dx_params_valid = 1u;
            }
        }
    }
}

/* 96 ticks per quarter note. BPM conversion stays in the control task; the
   audio interrupt receives only queued, byte-sized trigger events. */
static void advance_live_clock(void)
{
    uint32_t now = fm1_millis();
    uint32_t elapsed = now - g_clock_last_ms;
    g_clock_last_ms = now;
    g_target_tick += hate_clock_advance_ticks(elapsed, g_tempo_bpm,
                                               &g_clock_remainder);
    if (hate_live_advance(&g_live, g_target_tick, target_event, 0) < 0) {
        g_message = "LIVE ERROR";
        g_dirty = 1u;
    }
    if (g_bass_gate_active && g_bass_gate_off_tick <= g_target_tick) {
        if (hate_target_bass_post_note_off() < 0)
            g_audio_queue_overflow = 1u;
        else
            g_bass_gate_active = 0u;
    }
    if (g_dx_gate_active && g_dx_gate_off_tick <= g_target_tick) {
        if (hate_target_dx_post_note_off(g_dx_gate_note) < 0)
            g_audio_queue_overflow = 1u;
        else
            g_dx_gate_active = 0u;
    }
    if (g_audio_queue_overflow) {
        g_audio_queue_overflow = 0u;
        g_message = "EVENT DROP";
        g_dirty = 1u;
    }
}
static void update_audio_stats(void)
{
    uint32_t now = fm1_millis();
    struct fm1_audio_stats stats;
    uint32_t clock, block_ticks;
    uint16_t peak_percent;
    uint8_t stats_valid;

    if (g_audio_stats_last_ms != 0u &&
        (uint32_t)(now - g_audio_stats_last_ms) < 250u)
        return;
    g_audio_stats_last_ms = now;

    fm1_audio_stats_read(&stats);
    clock = fm1_device_clock();
    block_ticks = (uint32_t)((uint64_t)clock * FM1_BLOCK_FRAMES / HATE_AUDIO_HARDWARE_RATE);
    stats_valid = (uint8_t)(stats.blocks != 0u && block_ticks != 0u);
    peak_percent = 0u;
    if (stats_valid) {
        uint64_t percent = (uint64_t)stats.peak_ticks * 100u / block_ticks;
        peak_percent = (uint16_t)(percent > 999u ? 999u : percent);
    }

    if (g_audio_stats_valid != stats_valid ||
        g_audio_peak_percent != peak_percent ||
        g_audio_overruns != stats.overruns ||
        g_audio_short_intervals != stats.short_intervals) {
        g_audio_stats_valid = stats_valid;
        g_audio_peak_percent = peak_percent;
        g_audio_overruns = stats.overruns;
        g_audio_short_intervals = stats.short_intervals;
        if (g_ui.view == HATE_UI_GLOBAL) g_dirty = 1u;
    }
}


static void draw_header(void)
{
    const char *view = g_ui.view == HATE_UI_CLIPS ? "CLIPS" :
                       g_ui.view == HATE_UI_PART_MUTE ? "PART MUTE" :
                       g_ui.view == HATE_UI_MIXER ? "MIXER" :
                       g_ui.view == HATE_UI_GLOBAL ? "GLOBAL" :
                       g_ui.view == HATE_UI_SOUND ? "SOUND" : "STUDIO";
    char tempo[8];
    fm1_screen_fill(0u, 0u, FM1_SCREEN_WIDTH, FM1_SCREEN_HEIGHT, C_BG);
    fm1_screen_fill(0u, 0u, FM1_SCREEN_WIDTH, 3u, C_CYAN);
    draw_text(9u, 8u, "HATE", 2u, C_WHITE, C_BG);
    draw_text(76u, 17u, view, 1u, C_CYAN, C_BG);
    tempo[0] = (char)('0' + g_tempo_bpm / 100u);
    tempo[1] = (char)('0' + (g_tempo_bpm / 10u) % 10u);
    tempo[2] = (char)('0' + g_tempo_bpm % 10u);
    tempo[3] = ' '; tempo[4] = 'B'; tempo[5] = 'P'; tempo[6] = 'M'; tempo[7] = 0;
    draw_text(177u, 17u, tempo, 1u, C_MUTED, C_BG);
    if (g_playing) draw_text(177u, 8u, "PLAY", 1u, C_LIME, C_BG);
    fm1_screen_fill(8u, 38u, 224u, 1u, C_PANEL_2);
    draw_text(10u, 44u, g_message, 1u, C_MUTED, C_BG);
    if (g_ui.view == HATE_UI_CLIPS) {
        draw_text(177u, 44u, "QNT 16TH", 1u, C_CYAN, C_BG);
    } else if (g_ui.view == HATE_UI_MIXER || g_ui.view == HATE_UI_SOUND ||
               g_ui.view == HATE_UI_GLOBAL) {
        uint16_t raw = g_controls.knob > 4095u ? 4095u : g_controls.knob;
        uint8_t value = (uint8_t)(((uint32_t)raw * 127u + 2047u) / 4095u);
        char digits[4];
        digits[0] = (char)('0' + value / 100u);
        digits[1] = (char)('0' + (value / 10u) % 10u);
        digits[2] = (char)('0' + value % 10u);
        digits[3] = 0;
        draw_text(177u, 44u, "MST", 1u, C_CYAN, C_BG);
        draw_text(199u, 44u, digits, 1u, C_WHITE, C_BG);
    }
    if (g_flash) {
        fm1_screen_fill(218u, 8u, 3u, 3u, C_CYAN);
        fm1_screen_fill(224u, 14u, 3u, 3u, C_ORANGE);
        fm1_screen_fill(230u, 8u, 3u, 3u, C_LIME);
        fm1_screen_fill(218u, 20u, 3u, 3u, C_PURPLE);
    }
}

static void draw_clips(void)
{
    static const char *const slot_name[4] = {"01", "02", "03", "04"};
    for (uint8_t track = 0; track < HATE_UI_TRACKS; ++track) {
        unsigned y = 66u + (unsigned)track * 32u;
        draw_text(8u, y + 10u, track_name[track], 1u, track_colour[track], C_BG);
        for (uint8_t slot = 0; slot < HATE_UI_CLIP_SLOTS; ++slot) {
            unsigned x = 48u + (unsigned)slot * 46u;
            const hate_clip_track_state *state = &g_live.clips.track[track];
            int active = state->active_slot == slot;
            int queued = state->queued_valid && state->queued_slot == slot;
            uint16_t bg = active ? track_colour[track] : C_PANEL;
            uint16_t fg = active ? C_BG : C_MUTED;
            fm1_screen_fill(x, y, 43u, 27u, bg);
            outline(x, y, 43u, 27u, queued ? C_AMBER :
                    (track == g_ui.focused_track ? C_WHITE : C_PANEL_2));
            draw_text(x + 5u, y + 3u, slot_name[slot], 1u,
                      active ? C_BG : C_WHITE, bg);
            if (!(g_live.clips.available_mask[track] & (uint8_t)(1u << slot)))
                draw_text(x + 5u, y + 16u, "EMPTY", 1u, fg, bg);
            else if (active)
                draw_text(x + 5u, y + 16u, "PLAY", 1u, C_BG, bg);
            else if (queued)
                draw_text(x + 5u, y + 16u, "NEXT", 1u, C_WHITE, bg);
            else
                draw_text(x + 5u, y + 16u, "READY", 1u, C_WHITE, bg);
        }
    }
    draw_text(8u, 202u, "SCENES", 1u, C_MUTED, C_BG);
    for (uint8_t scene = 0; scene < 4u; ++scene) {
        unsigned x = 68u + (unsigned)scene * 41u;
        fm1_screen_fill(x, 198u, 34u, 20u, C_PANEL);
        outline(x, 198u, 34u, 20u, C_PANEL_2);
        draw_text(x + 12u, 204u, slot_name[scene], 1u, C_WHITE, C_PANEL);
    }
}

static void draw_mute(void)
{
    static const char *const part_name[16] = {
        "DRUM", "BASS", "DX", "SAMP",
        "KICK", "SNAR", "CHH", "OHH",
        "CLAP", "LTOM", "HTOM", "RIM",
        "PERC1", "PERC2", "CYM", "AUX"
    };
    draw_text(8u, 57u, "TRACKS AND DRUM VOICES", 1u, C_MUTED, C_BG);
    for (uint8_t part = 0; part < HATE_UI_PARTS; ++part) {
        unsigned col = part % 4u, row = part / 4u;
        unsigned x = 8u + col * 58u, y = 72u + row * 37u;
        int muted = (g_ui.muted_parts & (uint16_t)(1u << part)) != 0u;
        uint16_t accent = part < 4u ? track_colour[part] : C_ORANGE;
        uint16_t bg = muted ? C_PANEL_2 : C_PANEL;
        fm1_screen_fill(x, y, 52u, 31u, bg);
        outline(x, y, 52u, 31u, muted ? C_RED : accent);
        draw_text(x + 6u, y + 12u, part_name[part], 1u,
                  muted ? C_MUTED : C_WHITE, bg);
        fm1_screen_fill(x + 43u, y + 5u, 4u, 4u, muted ? C_RED : accent);
    }
}

static void draw_mixer(void)
{
    static const char *const knob_name[4] = {"K1", "K2", "K3", "K4"};
    uint8_t focused_track = g_ui.focused_drum_voice == HATE_UI_NO_DRUM_VOICE ?
                            g_ui.focused_track : HATE_DRUM;
    for (uint8_t track = 0; track < HATE_UI_TRACKS; ++track) {
        unsigned x = 8u + (unsigned)track * 58u;
        uint16_t bg = focused_track == track ? track_colour[track] : C_PANEL;
        fm1_screen_fill(x, 57u, 52u, 23u, bg);
        outline(x, 57u, 52u, 23u, focused_track == track ? C_WHITE : C_PANEL_2);
        draw_text(x + 6u, 65u, track_name[track], 1u,
                  focused_track == track ? C_BG : C_WHITE, bg);
        if (g_ui.muted_parts & (uint16_t)(1u << track))
            draw_text(x + 42u, 65u, "M", 1u, C_RED, bg);
    }

    if (g_ui.focused_drum_voice == HATE_UI_NO_DRUM_VOICE) {
        draw_text(9u, 89u, track_name[focused_track], 1u, C_WHITE, C_BG);
        draw_text(65u, 89u, mix_bank_name[g_ui.mix_bank], 1u, C_CYAN, C_BG);
    } else {
        draw_text(9u, 89u, drum_name[g_ui.focused_drum_voice], 1u, C_WHITE, C_BG);
        draw_text(65u, 89u, "DRUM VOICE", 1u, C_CYAN, C_BG);
        if (g_ui.muted_parts & (uint16_t)(1u << (4u + g_ui.focused_drum_voice)))
            draw_text(170u, 89u, "MUTE", 1u, C_RED, C_BG);
    }

    for (uint8_t knob = 0; knob < 4u; ++knob) {
        unsigned x = 8u + (unsigned)knob * 58u;
        uint8_t value;
        const char *label;
        uint16_t bar_colour;
        if (g_ui.focused_drum_voice == HATE_UI_NO_DRUM_VOICE) {
            value = g_track_params[knob][g_ui.mix_bank];
            label = track_name[knob];
            bar_colour = track_colour[knob];
        } else {
            value = knob == HATE_UI_VOICE_DRIVE ?
                    g_drum_shape[g_ui.focused_drum_voice][4] :
                    g_drum_params[g_ui.focused_drum_voice][knob];
            label = voice_param_name[knob];
            bar_colour = C_ORANGE;
        }
        fm1_screen_fill(x, 108u, 52u, 83u, C_PANEL);
        outline(x, 108u, 52u, 83u, C_PANEL_2);
        draw_text(x + 6u, 116u, knob_name[knob], 1u, C_CYAN, C_PANEL);
        draw_text(x + 6u, 135u, label, 1u, C_WHITE, C_PANEL);
        {
            char digits[4];
            digits[0] = (char)('0' + value / 100u);
            digits[1] = (char)('0' + (value / 10u) % 10u);
            digits[2] = (char)('0' + value % 10u);
            digits[3] = 0;
            draw_text(x + 6u, 151u, digits, 1u, C_WHITE, C_PANEL);
        }
        fm1_screen_fill(x + 6u, 174u, 40u, 5u, C_PANEL_2);
        fm1_screen_fill(x + 6u, 174u, (unsigned)value * 40u / 127u, 5u,
                        bar_colour);
        if (g_ui.focused_drum_voice == HATE_UI_NO_DRUM_VOICE)
            draw_text(x + 6u, 180u, "PK", 1u, C_MUTED, C_PANEL);
    }
    if (g_ui.focused_drum_voice == HATE_UI_NO_DRUM_VOICE) {
        draw_text(8u, 204u, "K1 DRUM K2 BASS K3 DX K4 SAMP", 1u, C_MUTED, C_BG);
        draw_text(8u, 214u, "SELECT BANK", 1u, C_MUTED, C_BG);
    } else {
        draw_text(8u, 204u, "K1 LEVEL K2 PAN K3 SEND K4 TONE", 1u, C_MUTED, C_BG);
    }
}

static void draw_dx_sound(void)
{
    static const char *const bank_name[3] = {"ALGORITHM", "ENVELOPE", "OPERATOR"};
    static const char *const param_name[3][4] = {
        {"ALGORITHM", "FEEDBACK", "OUTPUT", "OPERATOR"},
        {"ATTACK", "DECAY", "SUSTAIN", "RELEASE"},
        {"RATIO", "OP LEVEL", "MOD INDEX", "OPERATOR"}
    };
    uint8_t op = (uint8_t)(g_ui.focused_dx_operator % HATE_UI_DX_OPERATORS);
    uint8_t values[3][4] = {
        {g_dx_params_ui.algorithm, g_dx_params_ui.feedback,
         g_track_params[HATE_DX][HATE_UI_MIX_LEVEL], op},
        {g_dx_params_ui.attack, g_dx_params_ui.decay,
         g_dx_params_ui.sustain, g_dx_params_ui.release},
        {g_dx_params_ui.ratio[op], g_dx_params_ui.op_level[op],
         g_dx_params_ui.mod_index[op], op}
    };

    draw_text(66u, 60u, bank_name[g_ui.sound_bank], 1u, C_CYAN, C_BG);
    draw_text(166u, 60u, dx_preset_label(), 1u, C_MUTED, C_BG);
    for (uint8_t knob = 0; knob < 4u; ++knob) {
        unsigned x = 8u + (unsigned)(knob & 1u) * 112u;
        unsigned y = 78u + (unsigned)(knob >> 1u) * 64u;
        uint8_t value = values[g_ui.sound_bank][knob];
        uint8_t bar = value;
        char digits[6];
        fm1_screen_fill(x, y, 104u, 56u, C_PANEL);
        outline(x, y, 104u, 56u, C_PANEL_2);
        draw_text(x + 7u, y + 7u, param_name[g_ui.sound_bank][knob],
                  1u, C_PURPLE, C_PANEL);
        if (g_ui.sound_bank == 0u && knob == 0u) {
            digits[0] = 'A'; digits[1] = 'L'; digits[2] = 'G'; digits[3] = ' ';
            digits[4] = (char)('0' + value); digits[5] = 0;
            bar = (uint8_t)((uint16_t)value * 127u / 7u);
        } else if ((g_ui.sound_bank == 0u || g_ui.sound_bank == 2u) &&
                   knob == 3u) {
            digits[0] = 'O'; digits[1] = 'P'; digits[2] = ' ';
            digits[3] = (char)('1' + op); digits[4] = 0;
            bar = (uint8_t)((uint16_t)op * 127u / (HATE_UI_DX_OPERATORS - 1u));
        } else {
            digits[0] = (char)('0' + value / 100u);
            digits[1] = (char)('0' + (value / 10u) % 10u);
            digits[2] = (char)('0' + value % 10u);
            digits[3] = 0;
        }
        draw_text(x + 7u, y + 23u, digits, 1u, C_WHITE, C_PANEL);
        fm1_screen_fill(x + 7u, y + 43u, 88u, 5u, C_PANEL_2);
        fm1_screen_fill(x + 7u, y + 43u, (unsigned)bar * 88u / 127u,
                        5u, C_PURPLE);
    }
    draw_text(8u, 204u, "WHITE KEYS 1-6 SELECT OPERATOR", 1u, C_MUTED, C_BG);
    draw_text(8u, 214u, "PRESETS", 1u, C_PURPLE, C_BG);
    draw_text(58u, 214u, dx_preset_label(), 1u, C_WHITE, C_BG);
    draw_text(158u, 214u, "SELECT BANK", 1u, C_MUTED, C_BG);
}

/* DRUM SOUND bank 0 is the kit overview; SOURCE/HIT/AMP edit one voice,
   while MIX intentionally edits the shared DRUM bus used by the target mixer. */
static void draw_drum_sound(void)
{
    static const char *const bank_name[5] = {"KIT", "SOURCE", "HIT", "AMP", "MIX"};
    static const char *const param_name[5][3] = {
        {"KIT", "VOICE", "LEVEL"},
        {"PITCH", "NOISE", "TONE"},
        {"DECAY", "PUNCH", "CHOKE"},
        {"LEVEL", "PAN", "DRIVE"},
        {"LEVEL", "PAN", "FILTER"}
    };
    uint8_t voice = g_ui.focused_drum_voice < HATE_UI_DRUM_VOICES ?
                    g_ui.focused_drum_voice : 0u;
    draw_text(9u, 60u, drum_name[voice], 1u, C_ORANGE, C_BG);
    draw_text(66u, 60u, bank_name[g_ui.sound_bank], 1u, C_CYAN, C_BG);
    draw_text(158u, 60u, drum_kit_label(), 1u, C_MUTED, C_BG);

    if (g_ui.sound_bank == 0u) {
        for (uint8_t part = 0; part < HATE_UI_DRUM_VOICES; ++part) {
            unsigned x = 8u + (unsigned)(part % 4u) * 58u;
            unsigned y = 78u + (unsigned)(part / 4u) * 39u;
            uint8_t level = g_drum_params[part][HATE_UI_VOICE_LEVEL];
            uint16_t border = part == voice ? C_WHITE : C_PANEL_2;
            fm1_screen_fill(x, y, 52u, 32u, C_PANEL);
            outline(x, y, 52u, 32u, border);
            draw_text(x + 5u, y + 5u, drum_name[part], 1u,
                      part == voice ? C_ORANGE : C_WHITE, C_PANEL);
            fm1_screen_fill(x + 5u, y + 22u, 42u, 4u, C_PANEL_2);
            fm1_screen_fill(x + 5u, y + 22u, (unsigned)level * 42u / 127u,
                            4u, C_ORANGE);
        }
        draw_text(8u, 204u, "PRESETS RECALL WHOLE KIT", 1u, C_MUTED, C_BG);
        draw_text(8u, 214u, "K1-K3 VIEW ONLY  K4 NEXT VOICE", 1u, C_MUTED, C_BG);
        return;
    }

    uint8_t values[5][3] = {
        {0u, 0u, 0u},
        {g_drum_shape[voice][0], g_drum_shape[voice][1],
         g_drum_params[voice][HATE_UI_VOICE_TONE]},
        {g_drum_shape[voice][2], g_drum_shape[voice][3], g_drum_shape[voice][5]},
        {g_drum_params[voice][HATE_UI_VOICE_LEVEL],
         g_drum_params[voice][HATE_UI_VOICE_PAN],
         g_drum_shape[voice][4u]},
        {g_track_params[HATE_DRUM][HATE_UI_MIX_LEVEL],
         g_track_params[HATE_DRUM][HATE_UI_MIX_PAN],
         g_track_params[HATE_DRUM][HATE_UI_MIX_FILTER]}
    };
    for (uint8_t knob = 0; knob < 3u; ++knob) {
        unsigned x = 8u + (unsigned)(knob & 1u) * 112u;
        unsigned y = 78u + (unsigned)(knob >> 1u) * 64u;
        uint8_t value = values[g_ui.sound_bank][knob];
        char digits[4];
        fm1_screen_fill(x, y, 104u, 56u, C_PANEL);
        outline(x, y, 104u, 56u, C_PANEL_2);
        draw_text(x + 7u, y + 7u, param_name[g_ui.sound_bank][knob],
                  1u, C_ORANGE, C_PANEL);
        if (g_ui.sound_bank == 2u && knob == 2u) {
            digits[0] = 'G'; digits[1] = 'R'; digits[2] = (char)('0' + value); digits[3] = 0;
            draw_text(x + 7u, y + 23u, digits, 1u, C_WHITE, C_PANEL);
            fm1_screen_fill(x + 7u, y + 43u, 88u, 5u, C_PANEL_2);
            fm1_screen_fill(x + 7u, y + 43u, (unsigned)value * 88u / 3u,
                            5u, C_ORANGE);
        } else {
            digits[0] = (char)('0' + value / 100u);
            digits[1] = (char)('0' + (value / 10u) % 10u);
            digits[2] = (char)('0' + value % 10u);
            digits[3] = 0;
            draw_text(x + 7u, y + 23u, digits, 1u, C_WHITE, C_PANEL);
            fm1_screen_fill(x + 7u, y + 43u, 88u, 5u, C_PANEL_2);
            fm1_screen_fill(x + 7u, y + 43u, (unsigned)value * 88u / 127u,
                            5u, C_ORANGE);
        }
    }
    draw_text(8u, 204u, "WHITE KEYS SELECT DRUM VOICE", 1u, C_MUTED, C_BG);
    draw_text(8u, 214u, "K1-K3 EDIT BANK  K4 NEXT VOICE", 1u, C_MUTED, C_BG);
}

static void draw_mixer_meter_strip(void)
{
    uint8_t peaks[HATE_UI_TRACKS] = {
        hate_target_dsp_peak_level(),
        hate_target_bass_peak_level(),
        hate_target_dx_peak_level(),
        hate_target_sampler_peak_level()
    };
    if (g_ui.view != HATE_UI_MIXER ||
        g_ui.focused_drum_voice != HATE_UI_NO_DRUM_VOICE) return;
    for (uint8_t track = 0; track < HATE_UI_TRACKS; ++track) {
        unsigned x = 8u + (unsigned)track * 58u;
        unsigned width = (unsigned)peaks[track] * 40u / 127u;
        fm1_screen_fill(x + 6u, 188u, 40u, 3u, C_PANEL_2);
        if (width)
            fm1_screen_fill(x + 6u, 188u, width, 3u, track_colour[track]);
        g_meter_drawn[track] = peaks[track];
    }
}

static void update_mixer_meter_strip(void)
{
    uint32_t now = fm1_millis();
    uint8_t peaks[HATE_UI_TRACKS];
    if ((uint32_t)(now - g_meter_last_ms) < 45u) return;
    g_meter_last_ms = now;
    if (g_ui.view != HATE_UI_MIXER ||
        g_ui.focused_drum_voice != HATE_UI_NO_DRUM_VOICE) return;
    peaks[0] = hate_target_dsp_peak_level();
    peaks[1] = hate_target_bass_peak_level();
    peaks[2] = hate_target_dx_peak_level();
    peaks[3] = hate_target_sampler_peak_level();
    for (uint8_t track = 0; track < HATE_UI_TRACKS; ++track) {
        if (peaks[track] == g_meter_drawn[track]) continue;
        unsigned x = 8u + (unsigned)track * 58u;
        unsigned width = (unsigned)peaks[track] * 40u / 127u;
        fm1_screen_fill(x + 6u, 188u, 40u, 3u, C_PANEL_2);
        if (width)
            fm1_screen_fill(x + 6u, 188u, width, 3u, track_colour[track]);
        g_meter_drawn[track] = peaks[track];
    }
}

static void draw_sampler_waveform(uint8_t slot)
{
    fm1_screen_fill(8u, 108u, 224u, 42u, C_PANEL);
    outline(8u, 108u, 224u, 42u, C_PANEL_2);
    fm1_screen_fill(9u, 128u, 222u, 1u, C_PANEL_2);
    for (uint8_t bucket = 0; bucket < 55u; ++bucket) {
        int16_t minimum, maximum;
        if (hate_target_sampler_preview(slot, bucket, 55u,
                                        &minimum, &maximum) == 0) {
            int32_t top = 108 + ((32767 - (int32_t)maximum) * 38) / 65535;
            int32_t bottom = 108 + ((32767 - (int32_t)minimum) * 38) / 65535;
            if (bottom <= top) bottom = top + 1;
            fm1_screen_fill(10u + (unsigned)bucket * 4u, (unsigned)top,
                            3u, (unsigned)(bottom - top), C_LIME);
        }
    }
    if (g_ui.sound_bank == 1u) {
        unsigned start_x = 9u + (unsigned)g_sampler_params[slot][3] * 220u / 127u;
        unsigned end_x = 9u + (unsigned)g_sampler_params[slot][4] * 220u / 127u;
        fm1_screen_fill(start_x, 108u, 1u, 42u, C_CYAN);
        fm1_screen_fill(end_x, 108u, 1u, 42u, C_ORANGE);
    }
}

static void draw_sampler_sound(void)
{
    static const char *const slot_name[4] = {"KICK", "SNARE", "HAT", "CLAP"};
    static const char *const bank_name[3] = {"SOUND", "REGION", "ENVELOPE"};
    static const char *const param_name[3][3] = {
        {"LEVEL", "PAN", "PITCH"}, {"START", "END", "MODE"},
        {"ATTACK", "RELEASE", ""}
    };
    static const char *const mode_name[4] = {"SHOT", "LOOP", "REV", "RLOOP"};
    uint8_t slot = g_ui.focused_sampler_slot < HATE_TARGET_SAMPLER_SLOTS ?
                   g_ui.focused_sampler_slot : 0u;
    draw_text(9u, 60u, slot_name[slot], 1u, C_LIME, C_BG);
    draw_text(66u, 60u, bank_name[g_ui.sound_bank], 1u, C_CYAN, C_BG);
    draw_text(130u, 60u, sampler_preset_label(), 1u, C_MUTED, C_BG);
    for (uint8_t item = 0; item < HATE_TARGET_SAMPLER_SLOTS; ++item) {
        unsigned x = 8u + (unsigned)item * 58u;
        uint16_t border = item == slot ? C_WHITE : C_PANEL_2;
        fm1_screen_fill(x, 78u, 52u, 24u, C_PANEL);
        outline(x, 78u, 52u, 24u, border);
        draw_text(x + 6u, 86u, slot_name[item], 1u,
                  item == slot ? C_LIME : C_WHITE, C_PANEL);
    }
    draw_sampler_waveform(slot);
    if (g_ui.sound_bank == 2u) {
        for (uint8_t knob = 0; knob < 2u; ++knob) {
            unsigned x = 8u + (unsigned)knob * 112u;
            unsigned y = 156u;
            uint8_t value = g_sampler_params[slot][6u + knob];
            char digits[4];
            fm1_screen_fill(x, y, 104u, 56u, C_PANEL);
            outline(x, y, 104u, 56u, C_PANEL_2);
            draw_text(x + 7u, y + 7u, param_name[2][knob],
                      1u, C_LIME, C_PANEL);
            digits[0] = (char)('0' + value / 100u);
            digits[1] = (char)('0' + (value / 10u) % 10u);
            digits[2] = (char)('0' + value % 10u);
            digits[3] = 0;
            draw_text(x + 7u, y + 23u, digits, 1u, C_WHITE, C_PANEL);
            fm1_screen_fill(x + 7u, y + 43u, 88u, 5u, C_PANEL_2);
            fm1_screen_fill(x + 7u, y + 43u, (unsigned)value * 88u / 127u,
                            5u, C_LIME);
        }
        draw_text(8u, 220u, "K1 ATTACK  K2 RELEASE", 1u, C_MUTED, C_BG);
        return;
    }
    for (uint8_t knob = 0; knob < 3u; ++knob) {
        unsigned x = 8u + (unsigned)knob * 76u;
        unsigned y = 156u;
        uint8_t parameter = (uint8_t)(knob + (g_ui.sound_bank == 1u ? 3u : 0u));
        uint8_t value = g_sampler_params[slot][parameter];
        char digits[4];
        fm1_screen_fill(x, y, 68u, 56u, C_PANEL);
        outline(x, y, 68u, 56u, C_PANEL_2);
        draw_text(x + 5u, y + 7u, param_name[g_ui.sound_bank][knob],
                  1u, C_LIME, C_PANEL);
        if (g_ui.sound_bank == 1u && knob == 2u) {
            draw_text(x + 5u, y + 23u, mode_name[value & 3u],
                      1u, C_WHITE, C_PANEL);
        } else {
            digits[0] = (char)('0' + value / 100u);
            digits[1] = (char)('0' + (value / 10u) % 10u);
            digits[2] = (char)('0' + value % 10u);
            digits[3] = 0;
            draw_text(x + 5u, y + 23u, digits, 1u, C_WHITE, C_PANEL);
        }
        fm1_screen_fill(x + 5u, y + 43u, 54u, 5u, C_PANEL_2);
        {
            unsigned width = (g_ui.sound_bank == 1u && knob == 2u) ?
                             ((unsigned)(value & 3u) + 1u) * 54u / 4u :
                             (unsigned)value * 54u / 127u;
            fm1_screen_fill(x + 5u, y + 43u, width, 5u, C_LIME);
        }
    }
    draw_text(8u, 220u, "WHITE KEYS SLOTS  SELECT BANK",
              1u, C_MUTED, C_BG);
}

static void draw_sound(void)
{
    if (g_ui.focused_track == HATE_DRUM) {
        draw_drum_sound();
        return;
    }
    if (g_ui.focused_track == HATE_DX) {
        draw_dx_sound();
        return;
    }
    if (g_ui.focused_track == HATE_SAMPLER) {
        draw_sampler_sound();
        return;
    }
    if (g_ui.focused_track != HATE_BASS) return;

    static const char *const bank_name[3] = {"OSCILLATOR", "FILTER", "ENVELOPE"};
    static const char *const param_name[3][4] = {
        {"MODE", "WAVE", "TUNE", "DETUNE"},
        {"CUTOFF", "RESONANCE", "ENV MOD", "DRIVE"},
        {"DECAY", "ACCENT", "SUB MIX", "VOICE LVL"}
    };
    static const char *const mode_name[3] = {"ACID", "SUB", "REESE"};
    static const char *const wave_name[3] = {"SAW", "SQUARE", "TRI"};
    uint8_t values[3][4] = {
        {g_bass_params_ui.mode, g_bass_params_ui.wave,
         g_bass_params_ui.tune, g_bass_params_ui.detune},
        {g_bass_params_ui.cutoff, g_bass_params_ui.resonance,
         g_bass_params_ui.env_amount, g_bass_params_ui.drive},
        {g_bass_params_ui.decay, g_bass_params_ui.accent,
         g_bass_params_ui.sub_mix, g_bass_params_ui.level}
    };
    draw_text(9u, 60u, track_name[HATE_BASS], 1u, track_colour[HATE_BASS], C_BG);
    draw_text(66u, 60u, bank_name[g_ui.sound_bank], 1u, C_CYAN, C_BG);
    draw_text(166u, 60u, bass_preset_label(), 1u, C_MUTED, C_BG);

    for (uint8_t knob = 0; knob < 4u; ++knob) {
        unsigned x = 8u + (unsigned)(knob & 1u) * 112u;
        unsigned y = 78u + (unsigned)(knob >> 1u) * 64u;
        uint8_t value = values[g_ui.sound_bank][knob];
        uint8_t bar = value;
        const char *display = NULL;
        char digits[4];
        fm1_screen_fill(x, y, 104u, 56u, C_PANEL);
        outline(x, y, 104u, 56u, C_PANEL_2);
        draw_text(x + 7u, y + 7u, param_name[g_ui.sound_bank][knob],
                  1u, C_CYAN, C_PANEL);
        if (g_ui.sound_bank == 0u && knob == 0u) {
            display = mode_name[value <= 2u ? value : 0u];
            bar = (uint8_t)((uint16_t)value * 127u / 2u);
        } else if (g_ui.sound_bank == 0u && knob == 1u) {
            display = wave_name[value <= 2u ? value : 0u];
            bar = (uint8_t)((uint16_t)value * 127u / 2u);
        }
        if (display) {
            draw_text(x + 7u, y + 23u, display, 1u, C_WHITE, C_PANEL);
        } else {
            digits[0] = (char)('0' + value / 100u);
            digits[1] = (char)('0' + (value / 10u) % 10u);
            digits[2] = (char)('0' + value % 10u);
            digits[3] = 0;
            draw_text(x + 7u, y + 23u, digits, 1u, C_WHITE, C_PANEL);
        }
        fm1_screen_fill(x + 7u, y + 43u, 88u, 5u, C_PANEL_2);
        fm1_screen_fill(x + 7u, y + 43u, (unsigned)bar * 88u / 127u,
                        5u, C_ORANGE);
    }
    draw_text(8u, 214u, "PRESETS", 1u, C_CYAN, C_BG);
    draw_text(58u, 214u, bass_preset_label(), 1u, C_WHITE, C_BG);
    draw_text(158u, 214u, "SELECT BANK", 1u, C_MUTED, C_BG);
}

static void draw_global(void)
{
    uint32_t overruns = g_audio_overruns > 999u ? 999u : g_audio_overruns;
    uint32_t short_intervals = g_audio_short_intervals > 999u ? 999u : g_audio_short_intervals;
    uint16_t peak_color = g_audio_peak_percent >= 100u ? C_RED :
                          g_audio_peak_percent >= 80u ? C_AMBER : C_WHITE;
    uint16_t overrun_color = overruns ? C_RED : C_WHITE;
    uint16_t short_color = short_intervals ? C_AMBER : C_WHITE;
    char digits[4];

    fm1_screen_fill(8u, 66u, 104u, 72u, C_PANEL);
    outline(8u, 66u, 104u, 72u, C_PANEL_2);
    fm1_screen_fill(120u, 66u, 104u, 72u, C_PANEL);
    outline(120u, 66u, 104u, 72u, C_PANEL_2);

    draw_text(15u, 75u, "TEMPO", 1u, C_CYAN, C_PANEL);
    digits[0] = (char)('0' + g_tempo_bpm / 100u);
    digits[1] = (char)('0' + (g_tempo_bpm / 10u) % 10u);
    digits[2] = (char)('0' + g_tempo_bpm % 10u);
    digits[3] = 0;
    draw_text(15u, 94u, digits, 2u, C_WHITE, C_PANEL);
    draw_text(65u, 109u, "BPM", 1u, C_MUTED, C_PANEL);

    draw_text(127u, 75u, "SWING", 1u, C_CYAN, C_PANEL);
    digits[0] = (char)('0' + g_global_swing / 100u);
    digits[1] = (char)('0' + (g_global_swing / 10u) % 10u);
    digits[2] = (char)('0' + g_global_swing % 10u);
    digits[3] = 0;
    draw_text(127u, 94u, digits, 2u, C_WHITE, C_PANEL);

    draw_text(9u, 154u, "CLOCK", 1u, C_CYAN, C_BG);
    draw_text(63u, 154u, "INTERNAL", 1u, C_WHITE, C_BG);
    /* MASTER is already visible in the persistent header; use this slot for
       the fixed hardware rate instead of repeating the same control value. */
    draw_text(145u, 154u, "RATE", 1u, C_CYAN, C_BG);
    draw_text(195u, 154u, "44K", 1u, C_WHITE, C_BG);

    draw_text(9u, 174u, "AUDIO PEAK", 1u, C_CYAN, C_BG);
    if (g_audio_stats_valid) {
        digits[0] = (char)('0' + g_audio_peak_percent / 100u);
        digits[1] = (char)('0' + (g_audio_peak_percent / 10u) % 10u);
        digits[2] = (char)('0' + g_audio_peak_percent % 10u);
        digits[3] = 0;
        draw_text(82u, 174u, digits, 1u, peak_color, C_BG);
        draw_text(101u, 174u, "PCT", 1u, C_MUTED, C_BG);
    } else {
        draw_text(82u, 174u, "WAIT", 1u, C_MUTED, C_BG);
    }
    draw_text(143u, 174u, "OVR", 1u, C_CYAN, C_BG);
    digits[0] = (char)('0' + overruns / 100u);
    digits[1] = (char)('0' + (overruns / 10u) % 10u);
    digits[2] = (char)('0' + overruns % 10u);
    digits[3] = 0;
    draw_text(165u, 174u, digits, 1u, overrun_color, C_BG);

    draw_text(9u, 190u, "SHORT", 1u, C_CYAN, C_BG);
    digits[0] = (char)('0' + short_intervals / 100u);
    digits[1] = (char)('0' + (short_intervals / 10u) % 10u);
    digits[2] = (char)('0' + short_intervals % 10u);
    digits[3] = 0;
    draw_text(45u, 190u, digits, 1u, short_color, C_BG);
    draw_text(9u, 212u, "K1 TEMPO  K2 SWING", 1u, C_MUTED, C_BG);
}

static void draw_studio(void)
{
    draw_text(10u, 59u, "TRACK OVERVIEW", 1u, C_MUTED, C_BG);
    draw_text(10u, 84u, track_name[g_ui.focused_track], 2u,
              track_colour[g_ui.focused_track], C_BG);
    draw_text(10u, 122u, "EDIT OPENS SOUND PAGE", 1u, C_WHITE, C_BG);
    draw_text(10u, 169u, "ALGORITHM SELECTS TRACK", 1u, C_CYAN, C_BG);
}

static void draw_ui_screen(void)
{
    draw_header();
    if (g_ui.view == HATE_UI_CLIPS) draw_clips();
    else if (g_ui.view == HATE_UI_PART_MUTE) draw_mute();
    else if (g_ui.view == HATE_UI_MIXER) draw_mixer();
    else if (g_ui.view == HATE_UI_GLOBAL) draw_global();
    else if (g_ui.view == HATE_UI_SOUND) draw_sound();
    else draw_studio();
    if (g_ui.view == HATE_UI_MIXER) draw_mixer_meter_strip();
    draw_pixel_fx();
    if (g_ui.view == HATE_UI_SOUND)
        draw_text(8u, 227u, "SOUND / SELECT BANK / K1-K4", 1u, C_MUTED, C_BG);
    else if (g_ui.view == HATE_UI_GLOBAL)
        draw_text(8u, 227u, "GLOBAL / AUDIO / CLOCK", 1u, C_MUTED, C_BG);
    else
        draw_text(8u, 227u, "HOME MIX  SAVE CLIPS  SEQ MUTE", 1u, C_MUTED, C_BG);
    g_dirty = 0u;
}

static void press_button(hate_ui_button button)
{
    handle_ui_action(hate_ui_press_button(&g_ui, button));
}

static void press_white_key(uint8_t key)
{
    handle_ui_action(hate_ui_press_white_key(&g_ui, key));
}

static void turn_encoder(hate_ui_encoder encoder, int16_t delta)
{
    if (delta) handle_ui_action(hate_ui_turn_encoder(&g_ui, encoder, delta));
}

void groove_screen_init(void)
{
    fm1_controls_init();
    fm1_screen_init();
    hate_target_dsp_init();
    hate_target_bass_init();
    hate_target_dx_init();
    hate_target_sampler_init();
    g_seen_beat_count = hate_target_dsp_beat_count();
    g_bass_gate_active = 0u;
    g_bass_params_valid = 0u;
    g_dx_gate_active = 0u;
    g_dx_params_valid = 0u;
    g_bass_preset_index = 0u;
    g_dx_preset_index = 0u;
    g_bass_params_ui.mode = HATE_TARGET_BASS_ACID;
    g_bass_params_ui.wave = HATE_TARGET_BASS_SAW;
    g_bass_params_ui.tune = 64u;
    g_bass_params_ui.cutoff = 76u;
    g_bass_params_ui.resonance = 38u;
    g_bass_params_ui.env_amount = 72u;
    g_bass_params_ui.decay = 62u;
    g_bass_params_ui.accent = 82u;
    g_bass_params_ui.drive = 18u;
    g_bass_params_ui.detune = 42u;
    g_bass_params_ui.level = 100u;
    g_bass_params_ui.sub_mix = 28u;
    g_bass_params_ui.pan = 64u;
    g_dx_params_ui.algorithm = 2u;
    g_dx_params_ui.feedback = 24u;
    g_dx_params_ui.attack = 12u;
    g_dx_params_ui.decay = 55u;
    g_dx_params_ui.sustain = 72u;
    g_dx_params_ui.release = 10u;
    g_dx_params_ui.level = 88u;
    g_dx_params_ui.pan = 64u;
    {
        static const uint8_t ratio[6] = {42u,42u,84u,42u,42u,84u};
        static const uint8_t level[6] = {127u,96u,96u,90u,90u,90u};
        static const uint8_t index[6] = {36u,28u,30u,24u,20u,16u};
        for (unsigned op=0;op<6u;op++) {
            g_dx_params_ui.ratio[op] = ratio[op];
            g_dx_params_ui.op_level[op] = level[op];
            g_dx_params_ui.mod_index[op] = index[op];
        }
    }
    hate_ui_init(&g_ui);
    (void)hate_ui_press_button(&g_ui, HATE_UI_BTN_HOME);
    (void)hate_live_init(&g_live, 24u, 24u);
    seed_default_pattern();
    g_target_tick = 0u;
    g_clock_remainder = 0u;
    g_tempo_bpm = 120u;
    g_global_swing = 50u;
    g_clock_last_ms = fm1_millis();
    g_audio_peak_percent = 0u;
    g_audio_overruns = 0u;
    g_audio_short_intervals = 0u;
    g_audio_stats_last_ms = 0u;
    g_audio_stats_valid = 0u;
    for (uint8_t track = 0; track < HATE_UI_TRACKS; ++track) {
        for (uint8_t parameter = 0; parameter < 16u; ++parameter)
            g_track_params[track][parameter] = 64u;
        g_track_params[track][HATE_UI_MIX_LEVEL] = 100u;
        g_track_params[track][HATE_UI_MIX_PAN] = 64u;
        g_track_params[track][HATE_UI_MIX_SEND] = 0u;
        g_track_params[track][HATE_UI_MIX_FILTER] = track == HATE_BASS ? 76u : 64u;
    }
    g_sampler_preset_index = 0u;
    for (uint8_t slot = 0; slot < HATE_TARGET_SAMPLER_SLOTS; ++slot) {
        g_sampler_params[slot][0] = 100u;
        g_sampler_params[slot][1] = 64u;
        g_sampler_params[slot][2] = 64u;
        g_sampler_params[slot][3] = 0u;
        g_sampler_params[slot][4] = 127u;
        g_sampler_params[slot][5] = 0u;
        g_sampler_params[slot][6] = 0u;
        g_sampler_params[slot][7] = 0u;
    }
    apply_sampler_bank(0u);
    memset(g_sampler_param_cache, 0xFF, sizeof(g_sampler_param_cache));
    for (uint8_t voice = 0; voice < HATE_UI_DRUM_VOICES; ++voice) {
        for (uint8_t parameter = 0; parameter < 3u; ++parameter)
            g_drum_params[voice][parameter] = 64u;
        g_drum_params[voice][HATE_UI_VOICE_LEVEL] = 100u;
        g_drum_shape[voice][0] = 64u; /* pitch */
        g_drum_shape[voice][1] = voice == 1u ? 96u :
                                 (voice == 2u || voice == 3u || voice == 10u) ? 112u :
                                 voice == 4u ? 120u :
                                 (voice == 8u || voice == 9u) ? 32u :
                                 voice == 11u ? 64u : 0u;
        g_drum_shape[voice][2] = 64u; /* decay */
        g_drum_shape[voice][3] = 64u; /* punch */
        g_drum_shape[voice][4] = 0u;  /* drive */
        g_drum_shape[voice][5] = (voice == 2u || voice == 3u) ? 1u : 0u;
    }
    g_drum_kit_index = HATE_DRUM_KIT_CUSTOM;
    apply_drum_kit(0u);
    memset(g_dsp_shape_cache, 0xFF, sizeof(g_dsp_shape_cache));
    memset(g_dsp_voice_cache, 0xFF, sizeof(g_dsp_voice_cache));
    memset(g_dsp_master_cache, 0xFF, sizeof(g_dsp_master_cache));
    memset(&g_controls, 0, sizeof(g_controls));
    g_message = "LIVE READY";
    g_meter_last_ms = fm1_millis();
    for (uint8_t track = 0; track < HATE_UI_TRACKS; ++track)
        g_meter_drawn[track] = 0xFFu;
    g_initialized = 1u;
    g_dirty = 1u;
    draw_ui_screen();
}

void groove_screen_control(void)
{
    uint32_t button_edges, key_edges;
    if (!g_initialized) return;
    if (g_flash) {
        g_flash = 0u;
        g_dirty = 1u;
    }
    fm1_controls_read(&g_controls);
    update_audio_stats();
    button_edges = g_controls.buttons & ~g_previous_buttons;
    key_edges = g_controls.keys & ~g_previous_keys;

    if (button_edges & (1u << BTN_HOME_BIT)) press_button(HATE_UI_BTN_HOME);
    if (button_edges & (1u << BTN_EDIT_BIT)) press_button(HATE_UI_BTN_EDIT);
    if (button_edges & (1u << BTN_SEQ_BIT)) press_button(HATE_UI_BTN_SEQ);
    if (button_edges & (1u << BTN_GLO_BIT)) press_button(HATE_UI_BTN_GLO);
    if (button_edges & (1u << BTN_PLAY_BIT)) press_button(HATE_UI_BTN_PLAY);
    if (button_edges & (1u << BTN_REC_BIT)) press_button(HATE_UI_BTN_REC);
    if (button_edges & (1u << BTN_SAVE_BIT)) press_button(HATE_UI_BTN_SAVE);

    for (uint8_t white = 0; white < 16u; ++white) {
        if (key_edges & (1u << white_key_bit[white]))
            press_white_key(white);
    }

    turn_encoder(HATE_UI_ENC_SELECT, g_controls.encoders[0]);
    turn_encoder(HATE_UI_ENC_ALGORITHM, g_controls.encoders[1]);
    turn_encoder(HATE_UI_ENC_K1, g_controls.encoders[2]);
    turn_encoder(HATE_UI_ENC_K2, g_controls.encoders[3]);
    turn_encoder(HATE_UI_ENC_K3, g_controls.encoders[4]);
    turn_encoder(HATE_UI_ENC_K4, g_controls.encoders[5]);
    turn_encoder(HATE_UI_ENC_PRESETS, g_controls.encoders[6]);

    g_previous_buttons = g_controls.buttons;
    g_previous_keys = g_controls.keys;
    sync_target_dsp_params();
    advance_live_clock();
    {
        uint8_t beat = hate_target_dsp_beat_count();
        if (g_playing && beat != g_seen_beat_count) {
            g_seen_beat_count = beat;
            start_pixel_fx(120u, 48u, C_LIME);
        }
    }
    update_pixel_fx();
    if (g_dirty) draw_ui_screen();
    update_mixer_meter_strip();
}

/* Target audio path: four fixed-point tracks accumulate into a wider
   signed buffer. One final soft limiter owns the Q23 output boundary. */
FM1_AUDIO_CODE static inline __attribute__((always_inline)) int32_t
soft_clip_q23(int32_t sample)
{
    const uint32_t limit = 8388607u;
    const uint32_t knee = 6710885u; /* 80%: leave ordinary peaks linear */
    uint32_t magnitude = sample < 0 ?
        (uint32_t)(-(sample + 1)) + 1u : (uint32_t)sample;
    uint32_t compressed;
    if (magnitude <= knee) return sample;
    if (magnitude <= limit) {
        compressed = knee + ((magnitude - knee) >> 1);
    } else {
        /* A shallow 1/64 slope above full scale smoothly absorbs the sum of
           four tracks (including four simultaneous sampler voices) without
           a variable divide or a libgcc helper in the audio interrupt. */
        compressed = knee + ((limit - knee) >> 1) +
                     ((magnitude - limit) >> 6);
    }
    if (compressed > limit) compressed = limit;
    return sample < 0 ? -(int32_t)compressed : (int32_t)compressed;
}

FM1_AUDIO_CODE int fm1_app_render(int32_t *output, unsigned frames)
{
    int result;
    if (!output || frames != FM1_BLOCK_FRAMES) return -1;
    result = hate_target_dsp_render(output, frames, g_playing);
    if (result < 0) return result;
    result = hate_target_bass_render(output, frames, g_playing);
    if (result < 0) return result;
    result = hate_target_dx_render(output, frames, g_playing);
    if (result < 0) return result;
    result = hate_target_sampler_render(output, frames, g_playing);
    if (result < 0) return result;

    /* Four individually bounded engines can sum beyond Q23. Limit only once,
       after the complete track sum, so simultaneous hits cannot hard-clip. */
    for (unsigned i = 0; i < frames * 2u; ++i)
        output[i] = soft_clip_q23(output[i]);
    return 0;
}
