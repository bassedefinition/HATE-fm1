#include "hate_core.h"
#include <assert.h>
#include <stdio.h>
typedef struct { uint8_t notes[8]; size_t n; } capture;
static void record(void *u, const hate_event *e) { capture *c = u; assert(c->n < 8); c->notes[c->n++] = e->note; }
int main(void)
{
    hate_scheduler s; capture c = {{0}, 0}; hate_scheduler_init(&s);
    assert(sizeof(hate_event) == 16u);
    hate_event a = {24, HATE_BASS, HATE_NOTE_ON, 48, 100, 0, 0}, b = {12, HATE_DRUM, HATE_TRIGGER, 36, 127, 0, 0}, d = {24, HATE_DX, HATE_NOTE_OFF, 60, 0, 0, 0};
    assert(!hate_schedule(&s, &a)); assert(!hate_schedule(&s, &b)); assert(!hate_schedule(&s, &d));
    assert(hate_advance(&s, 12, record, &c) == 1); assert(c.notes[0] == 36);
    assert(hate_advance(&s, 24, record, &c) == 2); assert(c.notes[1] == 48 && c.notes[2] == 60);
    assert(hate_advance(&s, 23, record, &c) == -1);
    a.tick = 23; assert(hate_schedule(&s, &a) == -1);
    for (size_t i = 0; i < HATE_EVENT_CAPACITY; ++i) { hate_event e = {25 + i, HATE_SAMPLER, HATE_TRIGGER, (uint8_t)i, 1, 0, 0}; assert(!hate_schedule(&s, &e)); }
    a.tick = 1000; assert(hate_schedule(&s, &a) == -2); assert(s.overflowed == 1 && s.rejected == 1);
    hate_scheduler_init(&s);
    hate_event batch[2] = {
        {10, HATE_DRUM, HATE_TRIGGER, 36, 100, 0, 0},
        {20, HATE_BASS, HATE_NOTE_ON, 48, 90, 0, 0}
    };
    assert(hate_schedule_batch(&s, batch, 2) == 0 && s.count == 2);
    batch[1].track = UINT8_MAX;
    assert(hate_schedule_batch(&s, batch, 2) == -1 && s.count == 2);
    batch[1].track = HATE_BASS; batch[1].flags = 0x80u;
    assert(hate_schedule_batch(&s, batch, 2) == -1 && s.count == 2);
    puts("core: scheduler ordering, monotonic clock, bounds, atomic batches: ok"); return 0;
}
