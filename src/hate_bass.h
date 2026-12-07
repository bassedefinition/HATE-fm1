#ifndef HATE_BASS_H
#define HATE_BASS_H

#include <stddef.h>
#include <stdint.h>

#define HATE_BASS_MAX_BLOCK 256u

typedef enum {
    HATE_BASS_ACID = 0,
    HATE_BASS_SUB,
    HATE_BASS_REESE
} hate_bass_mode;

typedef enum {
    HATE_BASS_SAW = 0,
    HATE_BASS_SQUARE,
    HATE_BASS_TRIANGLE
} hate_bass_wave;

typedef struct {
    hate_bass_mode mode;
    hate_bass_wave wave;
    uint8_t tune;       /* 0..127, centered at 64 */
    uint8_t cutoff;     /* 0..127 */
    uint8_t resonance;  /* 0..127 */
    uint8_t env_amount; /* 0..127 */
    uint8_t decay;      /* 0..127 */
    uint8_t accent;     /* 0..127 */
    uint8_t drive;      /* 0..127 */
    uint8_t detune;     /* 0..127, REESE */
    uint8_t width;      /* 0..127, REESE */
    uint8_t level;      /* 0..127 */
    uint8_t sub_mix;    /* 0..127, SUB */
} hate_bass_params;

typedef struct {
    uint32_t phase[2];
    uint32_t increment[2];
    uint32_t glide_target;
    uint32_t pitch_increment[128];
    int32_t glide_step;
    uint16_t glide_left;
    float sample_rate;
    float tune_ratio;
    float detune_ratio;
    float filter_f;
    float filter_q;
    float filter_low;
    float filter_band;
    float envelope;
    float envelope_decay;
    float release_step;
    float accent_gain;
    float drive_gain;
    float level_gain;
    float last_output;
    uint8_t gate;
    uint8_t active;
    uint8_t accented;
    hate_bass_params params;
    uint32_t note_count;
} hate_bass;

int hate_bass_init(hate_bass *bass, float sample_rate_hz);
int hate_bass_set_params(hate_bass *bass, const hate_bass_params *params);
/* Slide glides the currently sounding monophonic note without resetting phase/envelope. */
int hate_bass_note_on(hate_bass *bass, uint8_t midi_note, uint8_t velocity,
                      int slide, int accent);
/* A bounded release; note-off is ignored when the voice is already idle. */
void hate_bass_note_off(hate_bass *bass);
/* Replaces mono_out with the rendered voice. frames must not exceed MAX_BLOCK. */
int hate_bass_render(hate_bass *bass, float *mono_out, size_t frames);
int hate_bass_is_active(const hate_bass *bass);

#endif
