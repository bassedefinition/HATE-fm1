#ifndef HATE_TARGET_DSP_H
#define HATE_TARGET_DSP_H

#include <stdint.h>

#define HATE_TARGET_DSP_MAX_FRAMES 128u
#define HATE_TARGET_DSP_VOICES 12u

void hate_target_dsp_init(void);
/* Single control-task producer -> audio-ISR consumer, fixed-capacity SPSC. */
int hate_target_dsp_post_trigger(uint8_t voice, uint8_t velocity, uint8_t accent);
int hate_target_dsp_post_voice_params(uint8_t voice, uint8_t level, uint8_t pan,
                                      uint8_t tone);
int hate_target_dsp_post_voice_shape(uint8_t voice, uint8_t pitch,
                                      uint8_t noise, uint8_t decay,
                                      uint8_t punch, uint8_t drive, uint8_t choke_group);
int hate_target_dsp_post_master_params(uint8_t level, uint8_t pan,
                                       uint8_t filter);
int hate_target_dsp_post_kick(uint8_t velocity);
void hate_target_dsp_set_mute_mask(uint16_t mute_mask);
uint8_t hate_target_dsp_beat_count(void);
/* Peak hold in 0..127, updated by the audio renderer without UI work. */
uint8_t hate_target_dsp_peak_level(void);
/* Twelve-voice sample-free fixed-point DRUM engine; stereo signed Q23. */
int hate_target_dsp_render(int32_t *stereo_q23, unsigned frames, uint8_t running);

#endif
