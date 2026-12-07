#ifndef HATE_DRUM_H
#define HATE_DRUM_H

#include <stddef.h>
#include <stdint.h>

#define HATE_DRUM_VOICE_COUNT 12u
#define HATE_DRUM_MAX_BLOCK 256u

typedef enum {
    HATE_DRUM_KICK = 0,
    HATE_DRUM_SNARE,
    HATE_DRUM_CLOSED_HAT,
    HATE_DRUM_OPEN_HAT,
    HATE_DRUM_CLAP,
    HATE_DRUM_LOW_TOM,
    HATE_DRUM_HIGH_TOM,
    HATE_DRUM_RIM,
    HATE_DRUM_PERC1,
    HATE_DRUM_PERC2,
    HATE_DRUM_CYMBAL,
    HATE_DRUM_AUX
} hate_drum_voice_id;

typedef struct {
    uint8_t tune;      /* 0..127 */
    uint8_t decay;     /* 0..127 */
    uint8_t tone;      /* 0..127 */
    uint8_t transient; /* 0..127 */
    uint8_t drive;     /* 0..127 */
    uint8_t level;     /* 0..127 */
} hate_drum_params;

typedef struct {
    uint32_t phase[3];
    uint32_t phase_inc[3];
    uint32_t phase_target[3];
    int32_t phase_step[3];
    uint16_t sweep_left;
    uint32_t noise_state;
    uint32_t sample_count;
    float envelope;
    float envelope_step;
    float hp_input;
    float hp_output;
    float gain;
    float noise_alpha;
    uint8_t active;
} hate_drum_voice_state;

typedef struct {
    float sample_rate;
    float phase_scale;
    hate_drum_params params[HATE_DRUM_VOICE_COUNT];
    hate_drum_voice_state voice[HATE_DRUM_VOICE_COUNT];
    uint32_t trigger_count[HATE_DRUM_VOICE_COUNT];
} hate_drum;

/* Host-reference synthesis core. No sample playback, allocation, I/O or blocking. */
int hate_drum_init(hate_drum *drum, float sample_rate_hz);
int hate_drum_set_params(hate_drum *drum, uint8_t voice,
                         const hate_drum_params *params);
int hate_drum_trigger(hate_drum *drum, uint8_t voice,
                      uint8_t velocity, int accent);
/* Replaces mono_out with the sum of active voices. frames must not exceed HATE_DRUM_MAX_BLOCK. */
int hate_drum_render(hate_drum *drum, float *mono_out, size_t frames);
int hate_drum_voice_active(const hate_drum *drum, uint8_t voice);

#endif
