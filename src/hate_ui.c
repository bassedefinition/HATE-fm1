#include "hate_ui.h"

typedef struct {
    hate_ui_button button;
    hate_ui_view view;
} hate_ui_route;

/* One authoritative top-level route table. Each page has one obvious entry
   point; SAVE is the global launch doorway. */
static const hate_ui_route HATE_UI_GROUPS[] = {
    {HATE_UI_BTN_HOME, HATE_UI_MIXER},
    {HATE_UI_BTN_GLO,  HATE_UI_GLOBAL},
    {HATE_UI_BTN_SEQ,  HATE_UI_PART_MUTE},
    {HATE_UI_BTN_SAVE, HATE_UI_CLIPS},
    {HATE_UI_BTN_EDIT, HATE_UI_SOUND}
};

static uint8_t wrap_index(uint8_t current, int16_t delta, uint8_t count)
{
    int next;
    if (count == 0u) return 0u;
    next = ((int)current + (int)delta) % (int)count;
    if (next < 0) next += (int)count;
    return (uint8_t)next;
}

static hate_ui_action action(hate_ui_action_type type, uint8_t index,
                             uint8_t subindex, int16_t value)
{
    hate_ui_action out;
    out.type = type;
    out.index = index;
    out.subindex = subindex;
    out.value = value;
    return out;
}

void hate_ui_init(hate_ui_state *ui)
{
    if (!ui) return;
    ui->view = HATE_UI_STUDIO;
    ui->mix_bank = HATE_UI_MIX_LEVEL;
    ui->muted_parts = 0u;
    ui->focused_track = 0u;
    ui->focused_drum_voice = HATE_UI_NO_DRUM_VOICE;
    ui->focused_sampler_slot = 0u;
    ui->focused_dx_operator = 0u;
    ui->sound_bank = 0u;
}

hate_ui_action hate_ui_press_button(hate_ui_state *ui, hate_ui_button button)
{
    if (!ui) return action(HATE_UI_ACT_NONE, 0u, 0u, 0);
    if (button == HATE_UI_BTN_PLAY)
        return action(HATE_UI_ACT_TRANSPORT_TOGGLE, 0u, 0u, 0);
    if (button == HATE_UI_BTN_REC)
        return action(HATE_UI_ACT_RECORD_TOGGLE, 0u, 0u, 0);

    for (unsigned i = 0; i < sizeof(HATE_UI_GROUPS) / sizeof(HATE_UI_GROUPS[0]); ++i) {
        if (HATE_UI_GROUPS[i].button != button) continue;
        hate_ui_view next = HATE_UI_GROUPS[i].view;
        if (ui->view == next)
            return action(HATE_UI_ACT_NONE, 0u, 0u, 0);
        ui->view = next;
        if (next == HATE_UI_MIXER)
            ui->focused_drum_voice = HATE_UI_NO_DRUM_VOICE;
        if (next == HATE_UI_SOUND && ui->focused_track == 0u) {
            ui->focused_drum_voice = 0u;
            ui->sound_bank = 0u;
        }
        return action(HATE_UI_ACT_VIEW_CHANGED, (uint8_t)next, 0u, 0);
    }

    return action(HATE_UI_ACT_NONE, 0u, 0u, 0);
}

hate_ui_action hate_ui_press_white_key(hate_ui_state *ui, uint8_t white_key)
{
    if (!ui || white_key >= 16u)
        return action(HATE_UI_ACT_NONE, 0u, 0u, 0);

    if (ui->view == HATE_UI_CLIPS) {
        uint8_t track = (uint8_t)(white_key / HATE_UI_CLIP_SLOTS);
        uint8_t slot = (uint8_t)(white_key % HATE_UI_CLIP_SLOTS);
        ui->focused_track = track;
        ui->focused_drum_voice = HATE_UI_NO_DRUM_VOICE;
        return action(HATE_UI_ACT_CLIP_LAUNCH, track, slot, 0);
    }

    if (ui->view == HATE_UI_PART_MUTE) {
        uint16_t bit = (uint16_t)(1u << white_key);
        ui->muted_parts ^= bit;
        return action(HATE_UI_ACT_PART_MUTE_CHANGED, white_key,
                      (uint8_t)((ui->muted_parts & bit) != 0u),
                      (int16_t)((ui->muted_parts & bit) != 0u));
    }

    if (ui->view == HATE_UI_SOUND && ui->focused_track == HATE_UI_TRACKS - 1u &&
        white_key < 4u) {
        ui->focused_sampler_slot = white_key;
        return action(HATE_UI_ACT_SAMPLER_SLOT_FOCUS, white_key, 0u, 0);
    }

    if (ui->view == HATE_UI_SOUND && ui->focused_track == 0u &&
        white_key < HATE_UI_DRUM_VOICES) {
        ui->focused_drum_voice = white_key;
        return action(HATE_UI_ACT_DRUM_SOUND_VOICE_FOCUS, white_key, 0u, 0);
    }

    if (ui->view == HATE_UI_SOUND && ui->focused_track == HATE_UI_DX_TRACK &&
        white_key < HATE_UI_DX_OPERATORS) {
        ui->focused_dx_operator = white_key;
        return action(HATE_UI_ACT_DX_OPERATOR_FOCUS, white_key, 0u, 0);
    }

    if (ui->view == HATE_UI_MIXER) {
        if (white_key < HATE_UI_TRACKS) {
            ui->focused_track = white_key;
            ui->focused_drum_voice = HATE_UI_NO_DRUM_VOICE;
            return action(HATE_UI_ACT_MIX_TRACK_FOCUS, white_key, 0u, 0);
        }
        ui->focused_track = 0u;
        ui->focused_drum_voice = (uint8_t)(white_key - HATE_UI_TRACKS);
        return action(HATE_UI_ACT_MIX_DRUM_FOCUS, ui->focused_drum_voice, 0u, 0);
    }

    return action(HATE_UI_ACT_NONE, 0u, 0u, 0);
}

hate_ui_action hate_ui_press_scene_key(hate_ui_state *ui, uint8_t scene)
{
    if (!ui || ui->view != HATE_UI_CLIPS || scene >= HATE_UI_CLIP_SLOTS)
        return action(HATE_UI_ACT_NONE, 0u, 0u, 0);
    return action(HATE_UI_ACT_SCENE_LAUNCH, scene, 0u, 0);
}

hate_ui_action hate_ui_turn_encoder(hate_ui_state *ui, hate_ui_encoder encoder,
                                    int16_t delta)
{
    if (!ui || delta == 0)
        return action(HATE_UI_ACT_NONE, 0u, 0u, 0);

    if (encoder == HATE_UI_ENC_ALGORITHM) {
        int next = ((int)ui->focused_track + (int)delta) % (int)HATE_UI_TRACKS;
        if (next < 0) next += (int)HATE_UI_TRACKS;
        if ((uint8_t)next == ui->focused_track)
            return action(HATE_UI_ACT_NONE, 0u, 0u, 0);
        ui->focused_track = (uint8_t)next;
        ui->focused_drum_voice = HATE_UI_NO_DRUM_VOICE;
        if (ui->view == HATE_UI_GLOBAL) {
        if (encoder == HATE_UI_ENC_K1)
            return action(HATE_UI_ACT_GLOBAL_PARAM_DELTA, 0u, 0u, delta);
        if (encoder == HATE_UI_ENC_K2)
            return action(HATE_UI_ACT_GLOBAL_PARAM_DELTA, 1u, 0u, delta);
        return action(HATE_UI_ACT_NONE, 0u, 0u, 0);
    }

    if (ui->view == HATE_UI_SOUND) {
            ui->sound_bank = 0u;
            if (ui->focused_track == 0u) ui->focused_drum_voice = 0u;
            if (ui->focused_track == HATE_UI_TRACKS - 1u) ui->focused_sampler_slot = 0u;
        }
        return action(HATE_UI_ACT_TRACK_CHANGED, ui->focused_track, 0u, delta);
    }

    /* PRESETS is the one global sound-selection control. The active engine
       owns the catalog and decides whether a preset is available. */
    if (encoder == HATE_UI_ENC_PRESETS)
        return action(HATE_UI_ACT_PRESET_STEP, ui->focused_track, 0u, delta);

    if (ui->view == HATE_UI_SOUND) {
        if (ui->focused_track == HATE_UI_TRACKS - 1u && encoder == HATE_UI_ENC_K4) {
            ui->focused_sampler_slot = wrap_index(ui->focused_sampler_slot, delta, 4u);
            return action(HATE_UI_ACT_SAMPLER_SLOT_FOCUS, ui->focused_sampler_slot, 0u, 0);
        }
        if (ui->focused_track == HATE_UI_TRACKS - 1u &&
            encoder >= HATE_UI_ENC_K1 && encoder <= HATE_UI_ENC_K3) {
            if (ui->sound_bank == 2u && encoder == HATE_UI_ENC_K3)
                return action(HATE_UI_ACT_NONE, 0u, 0u, 0);
            return action(HATE_UI_ACT_SOUND_PARAM_DELTA,
                          (uint8_t)(encoder - HATE_UI_ENC_K1), ui->sound_bank, delta);
        }
        if (ui->focused_track == 0u && encoder == HATE_UI_ENC_K4) {
            uint8_t voice = ui->focused_drum_voice == HATE_UI_NO_DRUM_VOICE ? 0u :
                            wrap_index(ui->focused_drum_voice, delta,
                                       HATE_UI_DRUM_VOICES);
            ui->focused_drum_voice = voice;
            return action(HATE_UI_ACT_DRUM_SOUND_VOICE_FOCUS, voice, 0u, 0);
        }
        if (encoder == HATE_UI_ENC_SELECT) {
            uint8_t bank_count = ui->focused_track == HATE_UI_TRACKS - 1u ? 3u :
                                 ui->focused_track == 0u ? 5u : 3u;
            ui->sound_bank = wrap_index(ui->sound_bank, delta, bank_count);
            return action(HATE_UI_ACT_SOUND_BANK_CHANGED, ui->sound_bank, 0u, 0);
        }
        if (ui->focused_track == 0u && encoder >= HATE_UI_ENC_K1 &&
            encoder <= HATE_UI_ENC_K3) {
            if (ui->sound_bank == 0u)
                return action(HATE_UI_ACT_NONE, 0u, 0u, 0);
            return action(HATE_UI_ACT_SOUND_PARAM_DELTA,
                          (uint8_t)(encoder - HATE_UI_ENC_K1), ui->sound_bank, delta);
        }
        if (encoder >= HATE_UI_ENC_K1 && encoder <= HATE_UI_ENC_K4)
            return action(HATE_UI_ACT_SOUND_PARAM_DELTA,
                          (uint8_t)(encoder - HATE_UI_ENC_K1), ui->sound_bank, delta);
        return action(HATE_UI_ACT_NONE, 0u, 0u, 0);
    }

    if (ui->view != HATE_UI_MIXER)
        return action(HATE_UI_ACT_NONE, 0u, 0u, 0);

    if (encoder == HATE_UI_ENC_SELECT) {
        /* The focused DRUM-voice mixer has a fixed four-knob map; SELECT
           must not change a hidden bank that has no visible effect. */
        if (ui->focused_drum_voice != HATE_UI_NO_DRUM_VOICE)
            return action(HATE_UI_ACT_NONE, 0u, 0u, 0);
        ui->mix_bank = (hate_ui_mix_bank)wrap_index((uint8_t)ui->mix_bank,
                                                    delta, HATE_UI_MIX_BANKS);
        return action(HATE_UI_ACT_MIX_BANK_CHANGED, (uint8_t)ui->mix_bank, 0u, 0);
    }

    if (encoder < HATE_UI_ENC_K1 || encoder > HATE_UI_ENC_K4)
        return action(HATE_UI_ACT_NONE, 0u, 0u, 0);

    uint8_t knob = (uint8_t)(encoder - HATE_UI_ENC_K1);
    if (ui->focused_drum_voice != HATE_UI_NO_DRUM_VOICE) {
        return action(HATE_UI_ACT_MIX_DRUM_DELTA, ui->focused_drum_voice,
                      knob, delta);
    }

    return action(HATE_UI_ACT_MIX_TRACK_DELTA, knob,
                  (uint8_t)ui->mix_bank, delta);
}
