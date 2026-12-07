#include "hate_clips.h"
#include <string.h>

static int next_boundary(const hate_clips *c, uint64_t now, uint64_t *out)
{
    uint64_t q, boundary;
    if (!c || !out || !c->quantize_ticks || now < c->now_tick) return -1;
    q = now / c->quantize_ticks;
    if (q == UINT64_MAX) return -1;
    q++;
    if (q > UINT64_MAX / c->quantize_ticks) return -1;
    boundary = q * c->quantize_ticks;
    *out = boundary;
    return 0;
}

int hate_clips_init(hate_clips *c, uint64_t quantize_ticks)
{
    if (!c || !quantize_ticks) return -1;
    memset(c, 0, sizeof(*c));
    c->quantize_ticks = quantize_ticks;
    for (uint8_t t = 0; t < HATE_CLIP_TRACKS; ++t) {
        c->track[t].active_slot = HATE_CLIP_NONE;
        c->track[t].queued_slot = HATE_CLIP_NONE;
    }
    return 0;
}

int hate_clips_set_available(hate_clips *c, uint8_t track, uint8_t slot,
                             int available)
{
    if (!c || track >= HATE_CLIP_TRACKS || slot >= HATE_CLIP_SLOTS) return -1;
    if (available) c->available_mask[track] |= (uint8_t)(1u << slot);
    else c->available_mask[track] &= (uint8_t)~(1u << slot);
    return 0;
}

int hate_clips_request_slot(hate_clips *c, uint8_t track, uint8_t slot,
                            uint64_t now_tick)
{
    uint64_t at;
    if (!c || track >= HATE_CLIP_TRACKS || slot >= HATE_CLIP_SLOTS ||
        !(c->available_mask[track] & (uint8_t)(1u << slot))) return -1;
    if (next_boundary(c, now_tick, &at)) return -1;
    c->track[track].queued_slot = slot;
    c->track[track].queued_tick = at;
    c->track[track].queued_valid = 1u;
    return 0;
}

int hate_clips_request_scene(hate_clips *c, uint8_t slot, uint64_t now_tick)
{
    uint64_t at;
    uint8_t count = 0u;
    if (!c || slot >= HATE_CLIP_SLOTS || next_boundary(c, now_tick, &at)) return -1;
    for (uint8_t t = 0; t < HATE_CLIP_TRACKS; ++t)
        if (c->available_mask[t] & (uint8_t)(1u << slot)) count++;
    if (!count) return 0;
    for (uint8_t t = 0; t < HATE_CLIP_TRACKS; ++t) {
        if (c->available_mask[t] & (uint8_t)(1u << slot)) {
            c->track[t].queued_slot = slot;
            c->track[t].queued_tick = at;
            c->track[t].queued_valid = 1u;
        }
    }
    return (int)count;
}

int hate_clips_request_stop(hate_clips *c, uint8_t track, uint64_t now_tick)
{
    uint64_t at;
    if (!c || track >= HATE_CLIP_TRACKS || next_boundary(c, now_tick, &at)) return -1;
    c->track[track].queued_slot = HATE_CLIP_NONE;
    c->track[track].queued_tick = at;
    c->track[track].queued_valid = 1u;
    return 0;
}

int hate_clips_request_stop_all(hate_clips *c, uint64_t now_tick)
{
    uint64_t at;
    if (!c || next_boundary(c, now_tick, &at)) return -1;
    for (uint8_t t = 0; t < HATE_CLIP_TRACKS; ++t) {
        c->track[t].queued_slot = HATE_CLIP_NONE;
        c->track[t].queued_tick = at;
        c->track[t].queued_valid = 1u;
    }
    return 0;
}

int hate_clips_advance(hate_clips *c, uint64_t target_tick)
{
    int changed = 0;
    if (!c || target_tick < c->now_tick) return -1;
    c->now_tick = target_tick;
    for (uint8_t t = 0; t < HATE_CLIP_TRACKS; ++t) {
        hate_clip_track_state *s = &c->track[t];
        if (s->queued_valid && s->queued_tick <= target_tick) {
            s->active_slot = s->queued_slot;
            s->queued_slot = HATE_CLIP_NONE;
            s->queued_tick = 0u;
            s->queued_valid = 0u;
            changed++;
        }
    }
    return changed;
}
