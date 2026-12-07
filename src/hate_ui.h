#ifndef HATE_UI_H
#define HATE_UI_H

#include <stdint.h>

#define HATE_UI_TRACKS 4u
#define HATE_UI_CLIP_SLOTS 4u
#define HATE_UI_DRUM_VOICES 12u
#define HATE_UI_PARTS (HATE_UI_TRACKS + HATE_UI_DRUM_VOICES)
#define HATE_UI_NO_DRUM_VOICE 0xFFu
#define HATE_UI_DX_TRACK 2u
#define HATE_UI_DX_OPERATORS 6u
#define HATE_UI_MIX_BANKS 2u /* Only LEVEL and PAN are currently routed on all tracks. */

typedef enum {
    HATE_UI_STUDIO = 0,
    HATE_UI_CLIPS,
    HATE_UI_PART_MUTE,
    HATE_UI_MIXER,
    HATE_UI_GLOBAL,
    HATE_UI_SOUND
} hate_ui_view;

typedef enum {
    HATE_UI_BTN_HOME = 0,
    HATE_UI_BTN_GLO,
    HATE_UI_BTN_SEQ,
    HATE_UI_BTN_PLAY,
    HATE_UI_BTN_REC,
    HATE_UI_BTN_SAVE,
    HATE_UI_BTN_EDIT,
    HATE_UI_BTN_OTHER
} hate_ui_button;

typedef enum {
    HATE_UI_ENC_SELECT = 0,
    HATE_UI_ENC_ALGORITHM,
    HATE_UI_ENC_K1,
    HATE_UI_ENC_K2,
    HATE_UI_ENC_K3,
    HATE_UI_ENC_K4,
    HATE_UI_ENC_PRESETS
} hate_ui_encoder;

typedef enum {
    HATE_UI_MIX_LEVEL = 0,
    HATE_UI_MIX_PAN,
    HATE_UI_MIX_SEND,
    HATE_UI_MIX_FILTER
} hate_ui_mix_bank;

/* The four focused-voice mixer encoders map to live DSP parameters. */
typedef enum {
    HATE_UI_VOICE_LEVEL = 0,
    HATE_UI_VOICE_PAN,
    HATE_UI_VOICE_TONE,
    HATE_UI_VOICE_DRIVE
} hate_ui_voice_param;

typedef enum {
    HATE_UI_ACT_NONE = 0,
    HATE_UI_ACT_VIEW_CHANGED,
    HATE_UI_ACT_TRACK_CHANGED,
    HATE_UI_ACT_CLIP_LAUNCH,
    HATE_UI_ACT_SCENE_LAUNCH,
    HATE_UI_ACT_PART_MUTE_CHANGED,
    HATE_UI_ACT_MIX_BANK_CHANGED,
    HATE_UI_ACT_MIX_TRACK_FOCUS,
    HATE_UI_ACT_MIX_DRUM_FOCUS,
    HATE_UI_ACT_MIX_TRACK_DELTA,
    HATE_UI_ACT_MIX_DRUM_DELTA,
    HATE_UI_ACT_SOUND_BANK_CHANGED,
    HATE_UI_ACT_SOUND_PARAM_DELTA,
    HATE_UI_ACT_GLOBAL_PARAM_DELTA,
    HATE_UI_ACT_PRESET_STEP,
    HATE_UI_ACT_DX_OPERATOR_FOCUS,
    HATE_UI_ACT_DRUM_SOUND_VOICE_FOCUS,
    HATE_UI_ACT_SAMPLER_SLOT_FOCUS,
    HATE_UI_ACT_TRANSPORT_TOGGLE,
    HATE_UI_ACT_RECORD_TOGGLE,
    HATE_UI_ACT_SAVE_REQUEST
} hate_ui_action_type;

typedef struct {
    hate_ui_action_type type;
    uint8_t index;
    uint8_t subindex;
    int16_t value;
} hate_ui_action;

typedef struct {
    hate_ui_view view;
    hate_ui_mix_bank mix_bank;
    uint16_t muted_parts; /* bits 0..3 tracks; bits 4..15 individual DRUM voices */
    uint8_t focused_track; /* also the ALGORITHM-selected track */
    uint8_t focused_drum_voice;
    uint8_t focused_sampler_slot;
    uint8_t sound_bank;
    uint8_t focused_dx_operator;
} hate_ui_state;

void hate_ui_init(hate_ui_state *ui);
hate_ui_action hate_ui_press_button(hate_ui_state *ui, hate_ui_button button);
hate_ui_action hate_ui_press_white_key(hate_ui_state *ui, uint8_t white_key);
hate_ui_action hate_ui_press_scene_key(hate_ui_state *ui, uint8_t scene);
hate_ui_action hate_ui_turn_encoder(hate_ui_state *ui, hate_ui_encoder encoder, int16_t delta);

#endif
