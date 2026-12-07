#ifndef HATE_PATTERN_H
#define HATE_PATTERN_H
#include "hate_core.h"
#include <stdint.h>
#define HATE_PATTERN_TRACKS 4u
#define HATE_PATTERN_SLOTS 4u
#define HATE_PATTERN_STEPS 64u
#define HATE_PATTERN_EMPTY 0xFFu
#define HATE_PATTERN_DRUM_VOICES 12u
#define HATE_PATTERN_DRUM_MAX_HITS_PER_STEP 4u
#define HATE_PATTERN_DRUM_MASK 0x0FFFu
#define HATE_STEP_ACCENT 0x01u
#define HATE_STEP_SLIDE 0x02u
typedef struct { uint8_t note; uint8_t velocity_accent; uint8_t chance_slide; } hate_pattern_step;
typedef struct {
    uint8_t length;
    uint8_t swing;
    uint16_t seed;
    uint8_t mode;
    uint8_t gate;
    uint8_t reserved[2];
    hate_pattern_step step[HATE_PATTERN_STEPS];
} hate_pattern_clip;
typedef struct {
    hate_pattern_clip clip[HATE_PATTERN_TRACKS][HATE_PATTERN_SLOTS];
    uint64_t drum_masked_steps[HATE_PATTERN_SLOTS];
    uint8_t drum_velocity[HATE_PATTERN_SLOTS][HATE_PATTERN_STEPS];
    uint8_t drum_probability[HATE_PATTERN_SLOTS][HATE_PATTERN_STEPS];
} hate_pattern_store;
void hate_pattern_init(hate_pattern_store *store);
int hate_pattern_set_length(hate_pattern_store *store, uint8_t track, uint8_t slot, uint8_t length);
int hate_pattern_set_swing(hate_pattern_store *store, uint8_t track, uint8_t slot, uint8_t swing);
int hate_pattern_set_seed(hate_pattern_store *store, uint8_t track, uint8_t slot, uint16_t seed);
int hate_pattern_set_mode(hate_pattern_store *store, uint8_t track, uint8_t slot, uint8_t mode);
int hate_pattern_set_gate(hate_pattern_store *store, uint8_t track, uint8_t slot, uint8_t gate_percent);
int hate_pattern_set_step(hate_pattern_store *store, uint8_t track, uint8_t slot, uint8_t step, uint8_t note, uint8_t velocity, uint8_t probability, uint8_t flags);
int hate_pattern_clear_step(hate_pattern_store *store, uint8_t track, uint8_t slot, uint8_t step);
int hate_pattern_set_drum_step(hate_pattern_store *store, uint8_t slot, uint8_t step,
                               uint16_t voice_mask, uint16_t accent_mask,
                               uint8_t velocity, uint8_t probability);
int hate_pattern_clear_drum_step(hate_pattern_store *store, uint8_t slot, uint8_t step);
int hate_pattern_schedule_cycle(const hate_pattern_store *store, uint8_t track, uint8_t slot, uint32_t cycle_index, uint64_t first_tick, uint32_t ticks_per_step, hate_scheduler *scheduler);
uint32_t hate_pattern_store_bytes(void);
#endif
