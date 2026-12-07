#ifndef HATE_LIVE_H
#define HATE_LIVE_H
#include "hate_clips.h"
#include "hate_pattern.h"
#include <stdint.h>
typedef struct {
    hate_clips clips;
    hate_pattern_store patterns;
    hate_scheduler scheduler;
    uint64_t next_cycle_tick[HATE_CLIP_TRACKS];
    uint32_t cycle_index[HATE_CLIP_TRACKS];
    uint8_t scheduled_slot[HATE_CLIP_TRACKS];
    uint32_t ticks_per_step;
    uint64_t now_tick;
} hate_live;
int hate_live_init(hate_live *live, uint64_t launch_quantize_ticks, uint32_t ticks_per_step);
int hate_live_set_available(hate_live *live, uint8_t track, uint8_t slot, int available);
int hate_live_request_slot(hate_live *live, uint8_t track, uint8_t slot, uint64_t now_tick);
int hate_live_request_scene(hate_live *live, uint8_t slot, uint64_t now_tick);
int hate_live_request_stop_all(hate_live *live, uint64_t now_tick);
/* Advance once per audio block. Clip changes cancel stale future events before new cycles are queued. */
int hate_live_advance(hate_live *live, uint64_t target_tick, hate_event_fn callback, void *user);
#endif
