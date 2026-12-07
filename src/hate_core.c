#include "hate_core.h"
#include <string.h>
void hate_scheduler_init(hate_scheduler *s) { if (s) memset(s, 0, sizeof(*s)); }
int hate_schedule(hate_scheduler *s, const hate_event *e)
{
    size_t at;
    if (!s || !e || e->track >= HATE_TRACK_COUNT || e->kind < HATE_NOTE_ON ||
        e->kind > HATE_TRIGGER || (e->flags & (uint8_t)~(HATE_EVENT_ACCENT | HATE_EVENT_SLIDE)) || e->tick < s->now) { if (s) s->rejected++; return -1; }
    if (s->count >= HATE_EVENT_CAPACITY) { s->overflowed++; return -2; }
    at = s->count;
    while (at && s->events[at - 1].tick > e->tick) { s->events[at] = s->events[at - 1]; --at; }
    s->events[at] = *e; s->count++; return 0;
}
int hate_schedule_batch(hate_scheduler *s, const hate_event *events, size_t count)
{
    if (!s || (count && !events)) return -1;
    if (s->count > HATE_EVENT_CAPACITY) { s->rejected++; return -1; }
    if (count > HATE_EVENT_CAPACITY - s->count) { s->overflowed++; return -2; }
    for (size_t i = 0; i < count; ++i) {
        if (events[i].track >= HATE_TRACK_COUNT ||
            events[i].kind < HATE_NOTE_ON || events[i].kind > HATE_TRIGGER ||
            (events[i].flags & (uint8_t)~(HATE_EVENT_ACCENT | HATE_EVENT_SLIDE)) ||
            events[i].tick < s->now) {
            s->rejected++;
            return -1;
        }
    }
    for (size_t i = 0; i < count; ++i) {
        if (hate_schedule(s, &events[i])) return -1;
    }
    return 0;
}
int hate_scheduler_cancel_track_from(hate_scheduler *s, uint8_t track, uint64_t from_tick)
{
    size_t kept = 0u, removed = 0u;
    if (!s || track >= HATE_TRACK_COUNT || from_tick < s->now) return -1;
    for (size_t i = 0; i < s->count; ++i) {
        const hate_event e = s->events[i];
        if (e.track == track && e.tick >= from_tick) { ++removed; continue; }
        s->events[kept++] = e;
    }
    s->count = kept;
    return (int)removed;
}
int hate_advance(hate_scheduler *s, uint64_t target, hate_event_fn cb, void *user)
{
    size_t n = 0;
    if (!s || target < s->now) return -1;
    s->now = target;
    while (s->count && s->events[0].tick <= target) {
        hate_event e = s->events[0];
        for (size_t i = 1; i < s->count; ++i) s->events[i - 1] = s->events[i];
        s->count--; if (cb) cb(user, &e); n++;
    }
    return (int)n;
}
