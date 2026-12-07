#include "hate_live.h"
#include <string.h>

uint64_t hate_clock_advance_ticks(uint32_t elapsed_ms, uint16_t bpm,
                                  uint32_t *remainder)
{
    uint64_t scaled;
    if (!remainder || bpm < 40u || bpm > 240u) return 0u;
    scaled = (uint64_t)elapsed_ms * (uint64_t)bpm * 96u + *remainder;
    *remainder = (uint32_t)(scaled % 60000u);
    return scaled / 60000u;
}

int hate_live_init(hate_live *live, uint64_t quantize_ticks,
                   uint32_t ticks_per_step)
{
    if (!live || !quantize_ticks || !ticks_per_step) return -1;
    memset(live, 0, sizeof(*live));
    if (hate_clips_init(&live->clips, quantize_ticks)) return -1;
    hate_pattern_init(&live->patterns);
    hate_scheduler_init(&live->scheduler);
    live->ticks_per_step = ticks_per_step;
    for (uint8_t track = 0; track < HATE_CLIP_TRACKS; ++track)
        live->scheduled_slot[track] = HATE_CLIP_NONE;
    return 0;
}

int hate_live_set_available(hate_live *live, uint8_t track, uint8_t slot,
                            int available)
{
    if (!live) return -1;
    return hate_clips_set_available(&live->clips, track, slot, available);
}

int hate_live_request_slot(hate_live *live, uint8_t track, uint8_t slot,
                           uint64_t now_tick)
{
    if (!live) return -1;
    return hate_clips_request_slot(&live->clips, track, slot, now_tick);
}

int hate_live_request_scene(hate_live *live, uint8_t slot, uint64_t now_tick)
{
    if (!live) return -1;
    return hate_clips_request_scene(&live->clips, slot, now_tick);
}

int hate_live_request_stop_all(hate_live *live, uint64_t now_tick)
{
    if (!live) return -1;
    return hate_clips_request_stop_all(&live->clips, now_tick);
}

int hate_live_advance(hate_live *live, uint64_t target_tick,
                      hate_event_fn callback, void *user)
{
    int changed, dispatched, newly_dispatched;
    if (!live || target_tick < live->now_tick ||
        target_tick < live->scheduler.now) return -1;

    changed = hate_clips_advance(&live->clips, target_tick);
    if (changed < 0) return -1;

    /* Cancel obsolete future material, then drain due events before refilling
       the bounded queue. This prevents a full 4-track cycle from overflowing
       while the previous cycle's final steps are still pending. */
    for (uint8_t track = 0; track < HATE_CLIP_TRACKS; ++track) {
        uint8_t active = live->clips.track[track].active_slot;
        if (active != live->scheduled_slot[track]) {
            if (hate_scheduler_cancel_track_from(&live->scheduler, track,
                                                 target_tick) < 0) return -1;
            live->scheduled_slot[track] = active;
            live->cycle_index[track] = 0u;
            live->next_cycle_tick[track] = target_tick;
        }
    }

    dispatched = hate_advance(&live->scheduler, target_tick, callback, user);
    if (dispatched < 0) return -1;

    for (uint8_t track = 0; track < HATE_CLIP_TRACKS; ++track) {
        uint8_t active = live->clips.track[track].active_slot;
        if (active != HATE_CLIP_NONE &&
            live->next_cycle_tick[track] <= target_tick) {
            const hate_pattern_clip *clip = &live->patterns.clip[track][active];
            uint64_t cycle_ticks;
            uint64_t start = live->next_cycle_tick[track] < target_tick ?
                             target_tick : live->next_cycle_tick[track];

            if (!clip->length || clip->length > HATE_PATTERN_STEPS) return -1;
            cycle_ticks = (uint64_t)clip->length * live->ticks_per_step;
            if (!cycle_ticks || start > UINT64_MAX - cycle_ticks) return -1;

            if (hate_pattern_schedule_cycle(&live->patterns, track, active,
                    live->cycle_index[track], start, live->ticks_per_step,
                    &live->scheduler) < 0) return -1;

            live->next_cycle_tick[track] = start + cycle_ticks;
            live->cycle_index[track]++;
        }
    }

    newly_dispatched = hate_advance(&live->scheduler, target_tick, callback, user);
    if (newly_dispatched < 0) return -1;
    live->now_tick = target_tick;
    return dispatched + newly_dispatched;
}
