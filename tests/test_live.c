#include "hate_ui.h"
#include "hate_clips.h"
#include <assert.h>
#include <stdio.h>

static void test_clip_key_routes_to_quantized_launcher(void)
{
    hate_ui_state ui;
    hate_clips clips;
    hate_ui_action a;

    hate_ui_init(&ui);
    assert(hate_clips_init(&clips, 384u) == 0);
    assert(hate_clips_set_available(&clips, 2u, 3u, 1) == 0);

    a = hate_ui_press_button(&ui, HATE_UI_BTN_SAVE);
    assert(a.type == HATE_UI_ACT_VIEW_CHANGED && ui.view == HATE_UI_CLIPS);
    a = hate_ui_press_white_key(&ui, 11u);
    assert(a.type == HATE_UI_ACT_CLIP_LAUNCH && a.index == 2u && a.subindex == 3u);
    assert(hate_clips_request_slot(&clips, a.index, a.subindex, 100u) == 0);
    assert(clips.track[2].queued_valid == 1u);
    assert(clips.track[2].active_slot == HATE_CLIP_NONE);
    assert(hate_clips_advance(&clips, 384u) == 1);
    assert(clips.track[2].active_slot == 3u);

    /* A black-key scene action routes to the synchronized scene scheduler. */
    assert(hate_clips_set_available(&clips, 0u, 1u, 1) == 0);
    assert(hate_clips_set_available(&clips, 2u, 1u, 1) == 0);
    a = hate_ui_press_scene_key(&ui, 1u);
    assert(a.type == HATE_UI_ACT_SCENE_LAUNCH && a.index == 1u);
    assert(hate_clips_request_scene(&clips, a.index, 400u) == 2);
    assert(clips.track[0].queued_tick == 768u && clips.track[2].queued_tick == 768u);
    assert(hate_clips_advance(&clips, 768u) == 2);
    assert(clips.track[0].active_slot == 1u && clips.track[2].active_slot == 1u);
}

static void test_part_mute_and_drum_voice_mixer_flow(void)
{
    hate_ui_state ui;
    hate_ui_action a;
    hate_ui_init(&ui);

    a = hate_ui_press_button(&ui, HATE_UI_BTN_SEQ);
    assert(a.type == HATE_UI_ACT_VIEW_CHANGED && ui.view == HATE_UI_PART_MUTE);
    a = hate_ui_press_white_key(&ui, 4u);
    assert(a.type == HATE_UI_ACT_PART_MUTE_CHANGED && a.index == 4u && a.value == 1);
    assert((ui.muted_parts & (1u << 4)) != 0u);
    assert((ui.muted_parts & 1u) == 0u);

    a = hate_ui_press_button(&ui, HATE_UI_BTN_HOME);
    assert(a.type == HATE_UI_ACT_VIEW_CHANGED && ui.view == HATE_UI_MIXER);
    a = hate_ui_press_white_key(&ui, 7u);
    assert(a.type == HATE_UI_ACT_MIX_DRUM_FOCUS && a.index == 3u);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_K4, -2);
    assert(a.type == HATE_UI_ACT_MIX_DRUM_DELTA);
    assert(a.index == 3u && a.subindex == HATE_UI_VOICE_DRIVE && a.value == -2);
    assert(ui.mix_bank == HATE_UI_MIX_LEVEL);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_SELECT, 2);
    assert(a.type == HATE_UI_ACT_NONE);
    assert(ui.mix_bank == HATE_UI_MIX_LEVEL);
}

int main(void)
{
    test_clip_key_routes_to_quantized_launcher();
    test_part_mute_and_drum_voice_mixer_flow();
    puts("HATE integrated LIVE flow tests passed");
    return 0;
}
