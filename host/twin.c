#include "hate_core.h"
#include "hate_ui.h"
#include "hate_clips.h"
#include "hate_drum.h"
#include "fm1_sim.h"
#include <stdio.h>
#include <string.h>
static int boot(void) { hate_fm1_sim s; hate_fm1_sim_init(&s); if (!s.xip_enabled || s.flash[0] != 0xFF || hate_sim_flash_erase(&s, 0) == 0) return 1; puts("TWIN: boot guard ok"); return 0; }
static int flash(void)
{
    hate_fm1_sim s; uint8_t d[16], out[16]; memset(d, 0x3C, sizeof d); hate_fm1_sim_init(&s);
    if (hate_sim_flash_program_begin(&s, 0x10000, d, sizeof d)) return 1;
    if (hate_sim_xip_read(&s, 0x10000, out, sizeof out) != -2 || hate_sim_flash_complete(&s)) return 1;
    if (hate_sim_xip_read(&s, 0x10000, out, sizeof out) || memcmp(d, out, sizeof d)) return 1;
    memset(d, 0xFF, sizeof d); if (hate_sim_flash_program(&s, 0x10000, d, sizeof d) != -2) return 1;
    puts("TWIN: flash roundtrip, busy-window XIP guard, NOR transition guard ok"); return 0;
}
static int scheduler(void)
{
    hate_scheduler s; hate_event e = {0, HATE_DRUM, HATE_TRIGGER, 36, 127, 0, 0}; hate_scheduler_init(&s);
    for (unsigned i = 0; i < HATE_EVENT_CAPACITY; ++i) { e.tick = i; if (hate_schedule(&s, &e)) return 1; }
    e.tick = HATE_EVENT_CAPACITY; if (hate_schedule(&s, &e) != -2) return 1;
    if (hate_advance(&s, HATE_EVENT_CAPACITY, NULL, NULL) != (int)HATE_EVENT_CAPACITY) return 1;
    printf("TWIN: scheduler capacity stress ok (%u events)\n", HATE_EVENT_CAPACITY); return 0;
}
static int drum(void)
{
    hate_drum d;
    float out[128];
    if (hate_drum_init(&d, 44100.0f)) return 1;
    if (hate_drum_trigger(&d, HATE_DRUM_OPEN_HAT, 100u, 0)) return 1;
    if (hate_drum_trigger(&d, HATE_DRUM_CLOSED_HAT, 100u, 0)) return 1;
    if (hate_drum_voice_active(&d, HATE_DRUM_OPEN_HAT) ||
        !hate_drum_voice_active(&d, HATE_DRUM_CLOSED_HAT)) return 1;
    if (hate_drum_trigger(&d, HATE_DRUM_KICK, 120u, 1) ||
        hate_drum_render(&d, out, 128u)) return 1;
    int audible = 0;
    for (size_t i = 0; i < 128u; ++i) if (out[i] != 0.0f) audible = 1;
    if (!audible) return 1;
    puts("TWIN: sample-free drum voices, deterministic trigger and hat choke ok");
    return 0;
}
static int clips(void)
{
    hate_clips c;
    if (hate_clips_init(&c, 384u)) return 1;
    if (hate_clips_set_available(&c, 0u, 1u, 1) ||
        hate_clips_set_available(&c, 1u, 1u, 1) ||
        hate_clips_set_available(&c, 3u, 1u, 1)) return 1;
    if (hate_clips_request_scene(&c, 1u, 90u) != 3) return 1;
    if (!c.track[0].queued_valid || c.track[0].queued_tick != 384u ||
        c.track[2].queued_valid) return 1;
    if (hate_clips_advance(&c, 383u) != 0) return 1;
    if (hate_clips_advance(&c, 384u) != 3) return 1;
    if (c.track[0].active_slot != 1u || c.track[1].active_slot != 1u ||
        c.track[3].active_slot != 1u) return 1;
    puts("TWIN: quantized clip and synchronized scene launch ok");
    return 0;
}
static int ui(void)
{
    hate_ui_state s;
    hate_ui_init(&s);
    if (hate_ui_press_button(&s, HATE_UI_BTN_HOME).type != HATE_UI_ACT_VIEW_CHANGED ||
        s.view != HATE_UI_MIXER) return 1;
    if (hate_ui_press_button(&s, HATE_UI_BTN_SAVE).type != HATE_UI_ACT_VIEW_CHANGED ||
        s.view != HATE_UI_CLIPS) return 1;
    hate_ui_action a = hate_ui_press_white_key(&s, 11u);
    if (a.type != HATE_UI_ACT_CLIP_LAUNCH || a.index != 2u || a.subindex != 3u) return 1;
    if (hate_ui_press_button(&s, HATE_UI_BTN_SEQ).type != HATE_UI_ACT_VIEW_CHANGED ||
        s.view != HATE_UI_PART_MUTE) return 1;
    a = hate_ui_press_white_key(&s, 4u);
    if (a.type != HATE_UI_ACT_PART_MUTE_CHANGED || a.value != 1) return 1;
    if (hate_ui_press_button(&s, HATE_UI_BTN_HOME).type != HATE_UI_ACT_VIEW_CHANGED ||
        s.view != HATE_UI_MIXER) return 1;
    a = hate_ui_turn_encoder(&s, HATE_UI_ENC_K1, 2);
    if (a.type != HATE_UI_ACT_MIX_TRACK_DELTA || a.index != 0u ||
        a.subindex != HATE_UI_MIX_LEVEL || a.value != 2) return 1;
    a = hate_ui_press_white_key(&s, 6u);
    if (a.type != HATE_UI_ACT_MIX_DRUM_FOCUS || a.index != 2u) return 1;
    a = hate_ui_turn_encoder(&s, HATE_UI_ENC_K4, -1);
    if (a.type != HATE_UI_ACT_MIX_DRUM_DELTA || a.index != 2u ||
        a.subindex != HATE_UI_VOICE_DRIVE || a.value != -1) return 1;
    if (hate_ui_press_button(&s, HATE_UI_BTN_GLO).type != HATE_UI_ACT_VIEW_CHANGED ||
        s.view != HATE_UI_GLOBAL) return 1;
    a = hate_ui_turn_encoder(&s, HATE_UI_ENC_ALGORITHM, 1);
    if (a.type != HATE_UI_ACT_TRACK_CHANGED || a.index != 1u) return 1;
    if (hate_ui_press_button(&s, HATE_UI_BTN_EDIT).type != HATE_UI_ACT_VIEW_CHANGED ||
        s.view != HATE_UI_SOUND) return 1;
    a = hate_ui_turn_encoder(&s, HATE_UI_ENC_SELECT, 1);
    if (a.type != HATE_UI_ACT_SOUND_BANK_CHANGED || a.index != 1u) return 1;
    a = hate_ui_turn_encoder(&s, HATE_UI_ENC_PRESETS, 1);
    if (a.type != HATE_UI_ACT_PRESET_STEP || a.index != 1u || a.value != 1) return 1;
    a = hate_ui_turn_encoder(&s, HATE_UI_ENC_ALGORITHM, 1);
    if (a.type != HATE_UI_ACT_TRACK_CHANGED || a.index != 2u) return 1;
    a = hate_ui_turn_encoder(&s, HATE_UI_ENC_PRESETS, -1);
    if (a.type != HATE_UI_ACT_PRESET_STEP || a.index != 2u || a.value != -1) return 1;
    a = hate_ui_press_white_key(&s, 5u);
    if (a.type != HATE_UI_ACT_DX_OPERATOR_FOCUS || a.index != 5u) return 1;
    puts("TWIN: reference firmware-aligned routes, BASS/DX PRESETS and direct DX operator focus ok");
    return 0;
}
int main(int argc, char **argv)
{
    const char *w = argc > 1 ? argv[1] : "all"; int f = 0;
    if (!strcmp(w,"all") || !strcmp(w,"boot")) f |= boot();
    if (!strcmp(w,"all") || !strcmp(w,"flash")) f |= flash();
    if (!strcmp(w,"all") || !strcmp(w,"scheduler")) f |= scheduler();
    if (!strcmp(w,"all") || !strcmp(w,"ui")) f |= ui();
    if (!strcmp(w,"all") || !strcmp(w,"clips")) f |= clips();
    if (!strcmp(w,"all") || !strcmp(w,"drum")) f |= drum();
    if (strcmp(w,"all") && strcmp(w,"boot") && strcmp(w,"flash") && strcmp(w,"scheduler") && strcmp(w,"ui") && strcmp(w,"clips") && strcmp(w,"drum")) return 2;
    if (f) { fprintf(stderr, "TWIN: scenario failure\n"); return 1; }
    if (!strcmp(w,"all")) puts("TWIN: all scenarios passed");
    return 0;
}
