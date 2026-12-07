#include "hate_rhythm.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    hate_rhythm_pattern p = {0};
    uint8_t a[HATE_RHYTHM_MAX_STEPS], b[HATE_RHYTHM_MAX_STEPS];
    p.steps = 8; p.pulses = 3;
    for (unsigned i = 0; i < HATE_RHYTHM_MAX_STEPS; ++i) {
        p.probability[i] = 100; p.velocity[i] = 96;
    }
    assert(hate_rhythm_render(&p, 1234, 0, a) == 0);
    assert(a[2] == 96 && a[5] == 96 && a[7] == 96);
    assert(a[0] == 0 && a[1] == 0 && a[3] == 0 && a[4] == 0 && a[6] == 0);
    assert(hate_rhythm_render(&p, 1234, 0, b) == 0);
    assert(memcmp(a, b, sizeof a) == 0);
    p.rotation = 1;
    assert(hate_rhythm_render(&p, 1234, 0, a) == 0);
    assert(a[1] == 96 && a[4] == 96 && a[6] == 96);
    p.rotation = 0; p.probability[2] = 0;
    assert(hate_rhythm_render(&p, 1234, 0, a) == 0);
    assert(a[2] == 0 && a[5] == 96 && a[7] == 96);
    p.probability[0] = 101;
    assert(hate_rhythm_render(&p, 1234, 0, a) == -1);
    p.probability[0] = 100; p.steps = 0;
    assert(hate_rhythm_render(&p, 1234, 0, a) == -1);

    hate_scheduler scheduler;
    hate_scheduler_init(&scheduler);
    p.steps = 8; p.pulses = 3; p.rotation = 0;
    for (unsigned i = 0; i < 8; ++i) p.probability[i] = 100;
    assert(hate_rhythm_schedule_bar(&scheduler, &p, 7, 0, 100, 6,
                                    HATE_DRUM, 36) == 0);
    assert(scheduler.count == 3);
    assert(scheduler.events[0].tick == 112);
    assert(scheduler.events[1].tick == 130);
    assert(scheduler.events[2].tick == 142);
    assert(scheduler.events[0].kind == HATE_TRIGGER);
    assert(scheduler.events[0].track == HATE_DRUM);
    assert(scheduler.events[0].note == 36 && scheduler.events[0].velocity == 96);
    assert(hate_advance(&scheduler, 200, NULL, NULL) == 3);

    hate_scheduler_init(&scheduler);
    for (unsigned i = 0; i < HATE_EVENT_CAPACITY - 2; ++i) {
        hate_event e = {0, HATE_BASS, HATE_NOTE_ON, 40, 100, 0, 0};
        assert(hate_schedule(&scheduler, &e) == 0);
    }
    assert(hate_rhythm_schedule_bar(&scheduler, &p, 7, 0, 100, 6,
                                    HATE_DRUM, 36) == -2);
    assert(scheduler.count == HATE_EVENT_CAPACITY - 2);
    puts("rhythm: Euclidean render, probability, determinism, atomic scheduling: ok");
    return 0;
}
