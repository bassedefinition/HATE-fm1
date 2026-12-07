#ifndef HATE_TARGET_DX_H
#define HATE_TARGET_DX_H

#include <stdint.h>

#define HATE_TARGET_DX_MAX_FRAMES 128u
#define HATE_TARGET_DX_VOICES 2u

typedef struct {
    uint8_t algorithm, feedback, attack, decay, sustain, release, level;
    uint8_t ratio[6];
    uint8_t op_level[6];
    uint8_t mod_index[6];
    uint8_t pan;
} hate_target_dx_params;

void hate_target_dx_init(void);
int hate_target_dx_post_note_on(uint8_t note, uint8_t velocity, uint8_t accent);
int hate_target_dx_post_note_off(uint8_t note);
int hate_target_dx_post_params(const hate_target_dx_params *params);
void hate_target_dx_set_muted(uint8_t muted);
uint8_t hate_target_dx_peak_level(void);
/* Adds this track to a wide signed accumulator; the app hook owns final Q23 limiting. */
int hate_target_dx_render(int32_t *stereo_q23, unsigned frames, uint8_t running);
uint8_t hate_target_dx_active_voices(void);

#endif
