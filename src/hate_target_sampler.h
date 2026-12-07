#ifndef HATE_TARGET_SAMPLER_H
#define HATE_TARGET_SAMPLER_H

#include <stdint.h>

#define HATE_TARGET_SAMPLER_SLOTS 4u
#define HATE_TARGET_SAMPLER_VOICES 4u
#define HATE_TARGET_SAMPLER_MAX_FRAMES 2048u
#define HATE_TARGET_SAMPLER_BLOCK_FRAMES 128u

#define HATE_TARGET_SAMPLER_MODE_SHOT 0u
#define HATE_TARGET_SAMPLER_MODE_LOOP 1u
#define HATE_TARGET_SAMPLER_MODE_REVERSE 2u
#define HATE_TARGET_SAMPLER_MODE_REVERSE_LOOP 3u
#define HATE_TARGET_SAMPLER_MODE_MASK 3u

void hate_target_sampler_init(void);
/* Replace a slot only after muting it and allowing a quiescent render block;
   active voices and queued triggers are rejected. PCM is mono signed-16 at the engine's native sample rate; no resampling is performed. */
int hate_target_sampler_load_sample(uint8_t slot, const int16_t *pcm, uint16_t frames);
int hate_target_sampler_post_trigger(uint8_t slot, uint8_t velocity);
int hate_target_sampler_post_params(uint8_t slot, uint8_t level,
                                    uint8_t pan, uint8_t pitch, uint8_t start,
                                    uint8_t end, uint8_t mode, uint8_t attack,
                                    uint8_t release); /* SHOT / LOOP / REVERSE / REVERSE_LOOP */
void hate_target_sampler_set_muted(uint8_t muted);
uint8_t hate_target_sampler_peak_level(void);
uint16_t hate_target_sampler_slot_length(uint8_t slot);
int hate_target_sampler_preview(uint8_t slot, uint8_t bucket,
                                uint8_t buckets, int16_t *minimum,
                                int16_t *maximum);
/* Adds this track to a wide signed accumulator; the app hook owns final Q23 limiting. */
int hate_target_sampler_render(int32_t *stereo_q23, unsigned frames,
                               uint8_t running);

#endif
