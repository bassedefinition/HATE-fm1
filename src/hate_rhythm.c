#include "hate_rhythm.h"
#include <string.h>

static uint32_t mix32(uint32_t x)
{
    x ^= x >> 16;
    x *= UINT32_C(0x7feb352d);
    x ^= x >> 15;
    x *= UINT32_C(0x846ca68b);
    x ^= x >> 16;
    return x;
}

int hate_rhythm_render(const hate_rhythm_pattern *p, uint32_t seed,
                       uint32_t bar_index,
                       uint8_t output[HATE_RHYTHM_MAX_STEPS])
{
    if (!p || !output || p->steps == 0u ||
        p->steps > HATE_RHYTHM_MAX_STEPS || p->pulses > p->steps ||
        p->rotation >= p->steps) return -1;
    for (uint32_t i = 0; i < p->steps; ++i)
        if (p->probability[i] > 100u) return -1;
    memset(output, 0, HATE_RHYTHM_MAX_STEPS);
    for (uint32_t i = 0; i < p->steps; ++i) {
        uint32_t slot = (i + p->rotation) % p->steps;
        uint32_t before = (slot * p->pulses) / p->steps;
        uint32_t after = ((slot + 1u) * p->pulses) / p->steps;
        if (after != before) {
            uint32_t random_value = mix32(seed ^
                (bar_index * UINT32_C(0x9e3779b9)) ^ i);
            if ((random_value % 100u) < p->probability[i])
                output[i] = p->velocity[i];
        }
    }
    return 0;
}

int hate_rhythm_schedule_bar(hate_scheduler *s, const hate_rhythm_pattern *p,
                             uint32_t seed, uint32_t bar_index,
                             uint64_t first_tick, uint32_t ticks_per_step,
                             uint8_t track, uint8_t note)
{
    uint8_t velocities[HATE_RHYTHM_MAX_STEPS];
    hate_event events[HATE_RHYTHM_MAX_STEPS];
    size_t count = 0;
    if (!s || !p || !ticks_per_step || track >= HATE_TRACK_COUNT) return -1;
    if (hate_rhythm_render(p, seed, bar_index, velocities)) return -1;
    for (uint32_t i = 0; i < p->steps; ++i) {
        if (velocities[i]) {
            if (i > (UINT64_MAX - first_tick) / ticks_per_step) return -1;
            events[count++] = (hate_event){
                first_tick + (uint64_t)i * ticks_per_step,
                track, HATE_TRIGGER, note, velocities[i], 0u, 0u
            };
        }
    }
    return hate_schedule_batch(s, events, count);
}
