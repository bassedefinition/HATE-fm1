#ifndef HATE_RHYTHM_H
#define HATE_RHYTHM_H
#include "hate_core.h"
#include <stdint.h>
#define HATE_RHYTHM_MAX_STEPS 64u
typedef struct {
    uint8_t steps;
    uint8_t pulses;
    uint8_t rotation;
    uint8_t probability[HATE_RHYTHM_MAX_STEPS];
    uint8_t velocity[HATE_RHYTHM_MAX_STEPS];
} hate_rhythm_pattern;
/* Pure deterministic render: same pattern, seed and bar always give same bar. */
int hate_rhythm_render(const hate_rhythm_pattern *pattern, uint32_t seed,
                       uint32_t bar_index,
                       uint8_t output[HATE_RHYTHM_MAX_STEPS]);
/* Render and atomically queue one bar as trigger events. */
int hate_rhythm_schedule_bar(hate_scheduler *scheduler,
                             const hate_rhythm_pattern *pattern,
                             uint32_t seed, uint32_t bar_index,
                             uint64_t first_tick, uint32_t ticks_per_step,
                             uint8_t track, uint8_t note);
#endif
