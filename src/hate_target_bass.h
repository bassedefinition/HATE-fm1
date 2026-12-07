#ifndef HATE_TARGET_BASS_H
#define HATE_TARGET_BASS_H

#include <stdint.h>

#define HATE_TARGET_BASS_MAX_FRAMES 128u

extern const uint32_t hate_target_pitch_increment[128];

typedef enum {
    HATE_TARGET_BASS_ACID = 0,
    HATE_TARGET_BASS_SUB = 1,
    HATE_TARGET_BASS_REESE = 2
} hate_target_bass_mode;

typedef enum {
    HATE_TARGET_BASS_SAW = 0,
    HATE_TARGET_BASS_SQUARE = 1,
    HATE_TARGET_BASS_TRIANGLE = 2
} hate_target_bass_wave;

typedef struct {
    uint8_t mode, wave, tune, cutoff, resonance, env_amount;
    uint8_t decay, accent, drive, detune, level, sub_mix, pan;
} hate_target_bass_params;

void hate_target_bass_init(void);
int hate_target_bass_post_note_on(uint8_t note, uint8_t velocity,
                                  uint8_t slide, uint8_t accent);
int hate_target_bass_post_note_off(void);
int hate_target_bass_post_params(const hate_target_bass_params *params);
void hate_target_bass_set_muted(uint8_t muted);
uint8_t hate_target_bass_peak_level(void);
/* Adds this track to a wide signed accumulator; the app hook owns final Q23 limiting. */
int hate_target_bass_render(int32_t *stereo_q23, unsigned frames, uint8_t running);
uint8_t hate_target_bass_is_active(void);

#endif
