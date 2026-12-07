#include "hate_ui.h"
#include <assert.h>
#include <stdio.h>

static void test_one_tap_destinations(void)
{
    hate_ui_state ui;
    hate_ui_init(&ui);
    assert(ui.view == HATE_UI_STUDIO);

    assert(hate_ui_press_button(&ui, HATE_UI_BTN_HOME).type == HATE_UI_ACT_VIEW_CHANGED);
    assert(ui.view == HATE_UI_MIXER);
    assert(hate_ui_press_button(&ui, HATE_UI_BTN_SEQ).type == HATE_UI_ACT_VIEW_CHANGED);
    assert(ui.view == HATE_UI_PART_MUTE);
    assert(hate_ui_press_button(&ui, HATE_UI_BTN_SAVE).type == HATE_UI_ACT_VIEW_CHANGED);
    assert(ui.view == HATE_UI_CLIPS);
    assert(hate_ui_press_button(&ui, HATE_UI_BTN_GLO).type == HATE_UI_ACT_VIEW_CHANGED);
    assert(ui.view == HATE_UI_GLOBAL);
    assert(hate_ui_press_button(&ui, HATE_UI_BTN_EDIT).type == HATE_UI_ACT_VIEW_CHANGED);
    assert(ui.view == HATE_UI_SOUND);

    assert(hate_ui_press_button(&ui, HATE_UI_BTN_HOME).type == HATE_UI_ACT_VIEW_CHANGED);
    assert(hate_ui_press_button(&ui, HATE_UI_BTN_HOME).type == HATE_UI_ACT_NONE);
    assert(ui.view == HATE_UI_MIXER);
}

static void test_live_destinations_are_global_from_every_context(void)
{
    static const hate_ui_button contexts[] = {
        HATE_UI_BTN_EDIT, HATE_UI_BTN_HOME, HATE_UI_BTN_GLO, HATE_UI_BTN_SEQ
    };
    hate_ui_state ui;
    hate_ui_init(&ui);
    for (unsigned i = 0; i < sizeof(contexts) / sizeof(contexts[0]); ++i) {
        (void)hate_ui_press_button(&ui, contexts[i]);
        (void)hate_ui_press_button(&ui, HATE_UI_BTN_SAVE);
        assert(ui.view == HATE_UI_CLIPS);

        (void)hate_ui_press_button(&ui, contexts[i]);
        (void)hate_ui_press_button(&ui, HATE_UI_BTN_HOME);
        assert(ui.view == HATE_UI_MIXER);

        (void)hate_ui_press_button(&ui, contexts[i]);
        (void)hate_ui_press_button(&ui, HATE_UI_BTN_SEQ);
        assert(ui.view == HATE_UI_PART_MUTE);
    }
}

static void test_clip_key_matrix(void)
{
    hate_ui_state ui;
    hate_ui_init(&ui);
    (void)hate_ui_press_button(&ui, HATE_UI_BTN_SAVE);

    hate_ui_action a = hate_ui_press_white_key(&ui, 0u);
    assert(a.type == HATE_UI_ACT_CLIP_LAUNCH && a.index == 0u && a.subindex == 0u);
    a = hate_ui_press_white_key(&ui, 15u);
    assert(a.type == HATE_UI_ACT_CLIP_LAUNCH && a.index == 3u && a.subindex == 3u);
    assert(hate_ui_press_white_key(&ui, 16u).type == HATE_UI_ACT_NONE);
    a = hate_ui_press_scene_key(&ui, 2u);
    assert(a.type == HATE_UI_ACT_SCENE_LAUNCH && a.index == 2u);
}

static void test_track_and_drum_mutes_are_independent(void)
{
    hate_ui_state ui;
    hate_ui_init(&ui);
    (void)hate_ui_press_button(&ui, HATE_UI_BTN_SEQ);

    hate_ui_action a = hate_ui_press_white_key(&ui, 0u);
    assert(a.type == HATE_UI_ACT_PART_MUTE_CHANGED && a.index == 0u && a.value == 1);
    a = hate_ui_press_white_key(&ui, 4u);
    assert(a.type == HATE_UI_ACT_PART_MUTE_CHANGED && a.index == 4u && a.value == 1);
    assert((ui.muted_parts & 1u) != 0u);
    assert((ui.muted_parts & (1u << 4)) != 0u);

    a = hate_ui_press_white_key(&ui, 0u);
    assert(a.value == 0);
    assert((ui.muted_parts & 1u) == 0u);
    assert((ui.muted_parts & (1u << 4)) != 0u);
}

static void test_home_mixer_and_encoder_banks(void)
{
    hate_ui_state ui;
    hate_ui_init(&ui);
    (void)hate_ui_press_button(&ui, HATE_UI_BTN_HOME);

    hate_ui_action a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_K4, 3);
    assert(a.type == HATE_UI_ACT_MIX_TRACK_DELTA);
    assert(a.index == 3u && a.subindex == HATE_UI_MIX_LEVEL && a.value == 3);

    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_SELECT, 3);
    assert(a.type == HATE_UI_ACT_MIX_BANK_CHANGED && a.index == HATE_UI_MIX_PAN);
    assert(ui.mix_bank == HATE_UI_MIX_PAN);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_SELECT, -5);
    assert(a.type == HATE_UI_ACT_MIX_BANK_CHANGED && a.index == HATE_UI_MIX_LEVEL);
    assert(ui.mix_bank == HATE_UI_MIX_LEVEL);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_K2, -2);
    assert(a.type == HATE_UI_ACT_MIX_TRACK_DELTA);
    assert(a.index == 1u && a.subindex == HATE_UI_MIX_LEVEL && a.value == -2);

    a = hate_ui_press_white_key(&ui, 7u);
    assert(a.type == HATE_UI_ACT_MIX_DRUM_FOCUS && a.index == 3u);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_K1, 1);
    assert(a.type == HATE_UI_ACT_MIX_DRUM_DELTA);
    assert(a.index == 3u && a.subindex == 0u && a.value == 1);
}

static void test_algorithm_and_presets_controls(void)
{
    hate_ui_state ui;
    hate_ui_init(&ui);
    hate_ui_action a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_ALGORITHM, 1);
    assert(a.type == HATE_UI_ACT_TRACK_CHANGED && a.index == 1u);
    assert(ui.focused_track == 1u);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_ALGORITHM, -2);
    assert(a.type == HATE_UI_ACT_TRACK_CHANGED && a.index == 3u);
    assert(ui.focused_track == 3u);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_PRESETS, 1);
    assert(a.type == HATE_UI_ACT_PRESET_STEP && a.index == 3u && a.value == 1);
}

static void test_bass_sound_page_controls(void)
{
    hate_ui_state ui;
    hate_ui_init(&ui);
    (void)hate_ui_turn_encoder(&ui, HATE_UI_ENC_ALGORITHM, 1); /* BASS */
    hate_ui_action a = hate_ui_press_button(&ui, HATE_UI_BTN_EDIT);
    assert(a.type == HATE_UI_ACT_VIEW_CHANGED);
    assert(a.index == HATE_UI_SOUND && ui.view == HATE_UI_SOUND);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_SELECT, 2);
    assert(a.type == HATE_UI_ACT_SOUND_BANK_CHANGED && a.index == 2u);
    assert(ui.sound_bank == 2u);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_SELECT, -4);
    assert(a.type == HATE_UI_ACT_SOUND_BANK_CHANGED && a.index == 1u);
    assert(ui.sound_bank == 1u);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_K2, 7);
    assert(a.type == HATE_UI_ACT_SOUND_PARAM_DELTA);
    assert(a.index == 1u && a.subindex == 1u && a.value == 7);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_SELECT, -1);
    assert(a.type == HATE_UI_ACT_SOUND_BANK_CHANGED && a.index == 0u);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_ALGORITHM, 1);
    assert(a.type == HATE_UI_ACT_TRACK_CHANGED && a.index == 2u);
    a = hate_ui_press_white_key(&ui, 4u);
    assert(a.type == HATE_UI_ACT_DX_OPERATOR_FOCUS && a.index == 4u);
    assert(ui.focused_dx_operator == 4u);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_SELECT, 1);
    assert(a.type == HATE_UI_ACT_SOUND_BANK_CHANGED && a.index == 1u);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_SELECT, 1);
    assert(a.type == HATE_UI_ACT_SOUND_BANK_CHANGED && a.index == 2u);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_SELECT, 1);
    assert(a.type == HATE_UI_ACT_SOUND_BANK_CHANGED && a.index == 0u);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_K4, 1);
    assert(a.type == HATE_UI_ACT_SOUND_PARAM_DELTA && a.index == 3u &&
           a.subindex == 0u && a.value == 1);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_PRESETS, -1);
    assert(a.type == HATE_UI_ACT_PRESET_STEP && a.index == 2u && a.value == -1);
}

static void test_drum_sound_voice_editor_controls(void)
{
    hate_ui_state ui;
    hate_ui_init(&ui);
    (void)hate_ui_press_button(&ui, HATE_UI_BTN_EDIT);
    assert(ui.focused_drum_voice == 0u);
    hate_ui_action a = hate_ui_press_white_key(&ui, 11u);
    assert(a.type == HATE_UI_ACT_DRUM_SOUND_VOICE_FOCUS && a.index == 11u);
    assert(ui.focused_drum_voice == 11u);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_K1, 5);
    assert(a.type == HATE_UI_ACT_NONE); /* KIT overview is read-only */
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_SELECT, 1);
    assert(a.type == HATE_UI_ACT_SOUND_BANK_CHANGED && a.index == 1u);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_K1, 5);
    assert(a.type == HATE_UI_ACT_SOUND_PARAM_DELTA && a.index == 0u &&
           a.subindex == 1u && a.value == 5);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_K3, -3);
    assert(a.type == HATE_UI_ACT_SOUND_PARAM_DELTA && a.index == 2u &&
           a.subindex == 1u && a.value == -3);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_SELECT, 1);
    assert(a.type == HATE_UI_ACT_SOUND_BANK_CHANGED && a.index == 2u);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_K1, 7);
    assert(a.type == HATE_UI_ACT_SOUND_PARAM_DELTA && a.index == 0u &&
           a.subindex == 2u);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_K3, 1);
    assert(a.type == HATE_UI_ACT_SOUND_PARAM_DELTA && a.index == 2u &&
           a.subindex == 2u);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_SELECT, 1);
    assert(a.type == HATE_UI_ACT_SOUND_BANK_CHANGED && a.index == 3u);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_K3, 8);
    assert(a.type == HATE_UI_ACT_SOUND_PARAM_DELTA && a.index == 2u &&
           a.subindex == 3u);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_SELECT, 1);
    assert(a.type == HATE_UI_ACT_SOUND_BANK_CHANGED && a.index == 4u);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_K3, -6);
    assert(a.type == HATE_UI_ACT_SOUND_PARAM_DELTA && a.index == 2u &&
           a.subindex == 4u);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_PRESETS, 1);
    assert(a.type == HATE_UI_ACT_PRESET_STEP && a.index == 0u && a.value == 1);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_K4, 3);
    assert(a.type == HATE_UI_ACT_DRUM_SOUND_VOICE_FOCUS && a.index == 2u);
    assert(ui.focused_drum_voice == 2u);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_K4, -4);
    assert(a.type == HATE_UI_ACT_DRUM_SOUND_VOICE_FOCUS && a.index == 10u);
    assert(ui.focused_drum_voice == 10u);
    (void)hate_ui_turn_encoder(&ui, HATE_UI_ENC_ALGORITHM, 1);
    assert(ui.focused_track == 1u && ui.focused_drum_voice == HATE_UI_NO_DRUM_VOICE);
    assert(ui.sound_bank == 0u);
    (void)hate_ui_turn_encoder(&ui, HATE_UI_ENC_ALGORITHM, -1);
    assert(ui.focused_track == 0u && ui.focused_drum_voice == 0u);
    assert(ui.sound_bank == 0u);
    assert(hate_ui_press_white_key(&ui, 12u).type == HATE_UI_ACT_NONE);
}

static void test_global_tempo_and_swing_controls(void)
{
    hate_ui_state ui;
    hate_ui_init(&ui);
    (void)hate_ui_press_button(&ui, HATE_UI_BTN_GLO);
    hate_ui_action a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_K1, 12);
    assert(a.type == HATE_UI_ACT_GLOBAL_PARAM_DELTA);
    assert(a.index == 0u && a.value == 12);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_K2, -8);
    assert(a.type == HATE_UI_ACT_GLOBAL_PARAM_DELTA);
    assert(a.index == 1u && a.value == -8);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_K3, 1);
    assert(a.type == HATE_UI_ACT_NONE);
}

static void test_sampler_sound_page_controls(void)
{
    hate_ui_state ui;
    hate_ui_init(&ui);
    (void)hate_ui_turn_encoder(&ui, HATE_UI_ENC_ALGORITHM, 3);
    assert(ui.focused_track == 3u);
    hate_ui_action a = hate_ui_press_button(&ui, HATE_UI_BTN_EDIT);
    assert(a.type == HATE_UI_ACT_VIEW_CHANGED && ui.view == HATE_UI_SOUND);
    a = hate_ui_press_white_key(&ui, 2u);
    assert(a.type == HATE_UI_ACT_SAMPLER_SLOT_FOCUS && a.index == 2u);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_K1, 5);
    assert(a.type == HATE_UI_ACT_SOUND_PARAM_DELTA && a.index == 0u &&
           a.subindex == 0u && a.value == 5);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_K3, -4);
    assert(a.type == HATE_UI_ACT_SOUND_PARAM_DELTA && a.index == 2u &&
           a.subindex == 0u);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_SELECT, 2);
    assert(a.type == HATE_UI_ACT_SOUND_BANK_CHANGED && a.index == 2u);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_K1, 4);
    assert(a.type == HATE_UI_ACT_SOUND_PARAM_DELTA && a.index == 0u &&
           a.subindex == 2u);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_K2, -6);
    assert(a.type == HATE_UI_ACT_SOUND_PARAM_DELTA && a.index == 1u &&
           a.subindex == 2u);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_K3, 1);
    assert(a.type == HATE_UI_ACT_NONE);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_SELECT, -1);
    assert(a.type == HATE_UI_ACT_SOUND_BANK_CHANGED && a.index == 1u);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_K1, 4);
    assert(a.type == HATE_UI_ACT_SOUND_PARAM_DELTA && a.index == 0u &&
           a.subindex == 1u);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_K3, 1);
    assert(a.type == HATE_UI_ACT_SOUND_PARAM_DELTA && a.index == 2u &&
           a.subindex == 1u);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_SELECT, -1);
    assert(a.type == HATE_UI_ACT_SOUND_BANK_CHANGED && a.index == 0u);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_K4, 3);
    assert(a.type == HATE_UI_ACT_SAMPLER_SLOT_FOCUS && a.index == 1u);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_K4, -2);
    assert(a.type == HATE_UI_ACT_SAMPLER_SLOT_FOCUS && a.index == 3u);
    a = hate_ui_turn_encoder(&ui, HATE_UI_ENC_PRESETS, 1);
    assert(a.type == HATE_UI_ACT_PRESET_STEP && a.index == 3u);
}

static void test_voice_focus_does_not_leak_into_main_mixer(void)
{
    hate_ui_state ui;
    hate_ui_init(&ui);
    (void)hate_ui_press_button(&ui, HATE_UI_BTN_HOME);
    hate_ui_action a = hate_ui_press_white_key(&ui, 7u);
    assert(a.type == HATE_UI_ACT_MIX_DRUM_FOCUS && a.index == 3u);
    assert(ui.focused_drum_voice == 3u);

    (void)hate_ui_press_button(&ui, HATE_UI_BTN_SAVE);
    (void)hate_ui_press_button(&ui, HATE_UI_BTN_HOME);
    assert(ui.view == HATE_UI_MIXER);
    assert(ui.focused_drum_voice == HATE_UI_NO_DRUM_VOICE);

    (void)hate_ui_press_button(&ui, HATE_UI_BTN_SAVE);
    a = hate_ui_press_white_key(&ui, 4u);
    assert(a.type == HATE_UI_ACT_CLIP_LAUNCH && a.index == 1u);
    assert(ui.focused_track == 1u);
    assert(ui.focused_drum_voice == HATE_UI_NO_DRUM_VOICE);
    (void)hate_ui_press_button(&ui, HATE_UI_BTN_HOME);
    assert(ui.focused_track == 1u);
    assert(ui.focused_drum_voice == HATE_UI_NO_DRUM_VOICE);
}

static void test_transport_buttons(void)
{
    hate_ui_state ui;
    hate_ui_init(&ui);
    assert(hate_ui_press_button(&ui, HATE_UI_BTN_PLAY).type == HATE_UI_ACT_TRANSPORT_TOGGLE);
    assert(hate_ui_press_button(&ui, HATE_UI_BTN_REC).type == HATE_UI_ACT_RECORD_TOGGLE);
}

int main(void)
{
    test_love_aligned_one_tap_destinations();
    test_live_destinations_are_global_from_every_context();
    test_clip_key_matrix();
    test_track_and_drum_mutes_are_independent();
    test_home_mixer_and_encoder_banks();
    test_algorithm_and_presets_controls();
    test_bass_sound_page_controls();
    test_drum_sound_voice_editor_controls();
    test_global_tempo_and_swing_controls();
    test_sampler_sound_page_controls();
    test_voice_focus_does_not_leak_into_main_mixer();
    test_transport_buttons();
    puts("HATE UI tests passed");
    return 0;
}
