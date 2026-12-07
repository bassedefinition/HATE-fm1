#include "hate_pattern.h"
#include <assert.h>
#include <stdio.h>
static void test_compact_store_and_editing(void)
{
    hate_pattern_store s; assert(sizeof(hate_pattern_step)==3u); hate_pattern_init(&s);
    assert(s.clip[0][0].length==16u && s.clip[3][3].step[63].note==HATE_PATTERN_EMPTY);
    assert(hate_pattern_set_length(&s,HATE_BASS,2u,64u)==0);
    assert(hate_pattern_set_swing(&s,HATE_BASS,2u,54u)==0);
    assert(hate_pattern_set_seed(&s,HATE_BASS,2u,0xBEEFu)==0);
    assert(hate_pattern_set_mode(&s,HATE_BASS,2u,1u)==0);
    assert(hate_pattern_set_gate(&s,HATE_BASS,2u,75u)==0);
    assert(hate_pattern_set_gate(&s,HATE_BASS,2u,0u)==-1);
    assert(hate_pattern_set_step(&s,HATE_BASS,2u,7u,48u,110u,100u,HATE_STEP_ACCENT|HATE_STEP_SLIDE)==0);
    assert(s.clip[HATE_BASS][2].step[7].velocity_accent==238u);
    assert(s.clip[HATE_BASS][2].step[7].chance_slide==228u);
    assert(hate_pattern_clear_step(&s,HATE_BASS,2u,7u)==0);
    assert(s.clip[HATE_BASS][2].step[7].note==HATE_PATTERN_EMPTY);
    assert(hate_pattern_set_length(&s,0u,0u,0u)==-1);
    assert(hate_pattern_set_swing(&s,0u,0u,101u)==-1);
    assert(hate_pattern_set_step(&s,0u,0u,0u,128u,100u,100u,0u)==-1);
    assert(hate_pattern_store_bytes()<4064u);
}
static void test_deterministic_probability_and_swing(void)
{
    hate_pattern_store s; hate_scheduler a,b; hate_pattern_init(&s); hate_scheduler_init(&a); hate_scheduler_init(&b);
    assert(hate_pattern_set_length(&s,HATE_DRUM,0u,4u)==0);
    assert(hate_pattern_set_swing(&s,HATE_DRUM,0u,50u)==0);
    assert(hate_pattern_set_seed(&s,HATE_DRUM,0u,1234u)==0);
    for(uint8_t i=0;i<4u;++i) assert(hate_pattern_set_step(&s,HATE_DRUM,0u,i,0u,100u,100u,0u)==0);
    assert(hate_pattern_schedule_cycle(&s,HATE_DRUM,0u,9u,0u,24u,&a)==0);
    assert(hate_pattern_schedule_cycle(&s,HATE_DRUM,0u,9u,0u,24u,&b)==0);
    assert(a.count==4u&&b.count==a.count);
    for(size_t i=0;i<a.count;++i) { assert(a.events[i].tick==b.events[i].tick); assert(a.events[i].kind==HATE_TRIGGER); assert(a.events[i].track==HATE_DRUM); }
    assert(a.events[1].tick==30u);
    assert(hate_advance(&a,100u,NULL,NULL)==4);
}
static void test_note_gate_duration(void)
{
    hate_pattern_store s; hate_scheduler q; hate_pattern_init(&s); hate_scheduler_init(&q);
    assert(hate_pattern_set_length(&s,HATE_BASS,0u,1u)==0);
    assert(hate_pattern_set_gate(&s,HATE_BASS,0u,75u)==0);
    assert(hate_pattern_set_step(&s,HATE_BASS,0u,0u,48u,100u,100u,HATE_STEP_SLIDE)==0);
    assert(hate_pattern_schedule_cycle(&s,HATE_BASS,0u,0u,0u,24u,&q)==0);
    assert(q.count==1u && q.events[0].gate_ticks==18u);
    assert((q.events[0].flags & HATE_EVENT_SLIDE)!=0u);
}
static void test_multivoice_drum_steps(void)
{
    hate_pattern_store s; hate_scheduler q; hate_pattern_init(&s); hate_scheduler_init(&q);
    uint16_t mask = (uint16_t)((1u << 0) | (1u << 2) | (1u << 4) | (1u << 11));
    uint16_t accents = (uint16_t)((1u << 0) | (1u << 11));
    assert(hate_pattern_set_length(&s, HATE_DRUM, 0u, 1u) == 0);
    assert(hate_pattern_set_drum_step(&s, 0u, 0u, mask, accents, 112u, 100u) == 0);
    assert(hate_pattern_set_drum_step(&s, 0u, 1u, 0x001Fu, 0u, 100u, 100u) == -1);
    assert(hate_pattern_set_drum_step(&s, 0u, 1u, 0x0003u, 0x0004u, 100u, 100u) == -1);
    assert(hate_pattern_schedule_cycle(&s, HATE_DRUM, 0u, 2u, 0u, 24u, &q) == 0);
    assert(q.count == 4u);
    assert(q.events[0].note == 0u && (q.events[0].flags & HATE_EVENT_ACCENT));
    assert(q.events[1].note == 2u && !(q.events[1].flags & HATE_EVENT_ACCENT));
    assert(q.events[2].note == 4u && !(q.events[2].flags & HATE_EVENT_ACCENT));
    assert(q.events[3].note == 11u && (q.events[3].flags & HATE_EVENT_ACCENT));
    for (size_t i = 0; i < q.count; ++i) {
        assert(q.events[i].track == HATE_DRUM);
        assert(q.events[i].kind == HATE_TRIGGER);
        assert(q.events[i].velocity == 112u);
        assert(q.events[i].tick == 0u);
    }
    assert(hate_pattern_clear_drum_step(&s, 0u, 0u) == 0);
    hate_scheduler_init(&q);
    assert(hate_pattern_schedule_cycle(&s, HATE_DRUM, 0u, 2u, 0u, 24u, &q) == 0);
    assert(q.count == 0u);
}

static void test_four_track_full_cycle_capacity(void)
{
    hate_pattern_store s; hate_scheduler q; hate_pattern_init(&s); hate_scheduler_init(&q);
    assert(hate_pattern_set_length(&s, HATE_DRUM, 0u, 64u) == 0);
    for (uint8_t step = 0; step < 64u; ++step) {
        assert(hate_pattern_set_drum_step(&s, 0u, step, 0x000Fu, 0x0001u,
                                          100u, 100u) == 0);
    }
    for (uint8_t track = HATE_BASS; track < HATE_TRACK_COUNT; ++track) {
        assert(hate_pattern_set_length(&s, track, 0u, 64u) == 0);
        for (uint8_t step = 0; step < 64u; ++step)
            assert(hate_pattern_set_step(&s, track, 0u, step,
                    (uint8_t)(36u + step % 12u), 100u, 100u, 0u) == 0);
    }
    assert(hate_pattern_schedule_cycle(&s, HATE_DRUM, 0u, 0u, 0u, 24u, &q) == 0);
    assert(hate_pattern_schedule_cycle(&s, HATE_BASS, 0u, 0u, 0u, 24u, &q) == 0);
    assert(hate_pattern_schedule_cycle(&s, HATE_DX, 0u, 0u, 0u, 24u, &q) == 0);
    assert(hate_pattern_schedule_cycle(&s, HATE_SAMPLER, 0u, 0u, 0u, 24u, &q) == 0);
    assert(q.count == 448u);
}

static void test_atomic_overflow_and_validation(void)
{
    hate_pattern_store s; hate_scheduler q; hate_pattern_init(&s); hate_scheduler_init(&q);
    assert(hate_pattern_set_length(&s,HATE_DX,0u,64u)==0);
    for(uint8_t i=0;i<64u;++i) assert(hate_pattern_set_step(&s,HATE_DX,0u,i,i,100u,100u,0u)==0);
    for(size_t i=0;i<HATE_EVENT_CAPACITY-32u;++i) { hate_event e={(uint64_t)(i+1u),HATE_DRUM,HATE_TRIGGER,36u,80u,0u,0u}; assert(hate_schedule(&q,&e)==0); }
    size_t before=q.count;
    assert(hate_pattern_schedule_cycle(&s,HATE_DX,0u,0u,1000u,24u,&q)==-2);
    assert(q.count==before);
    assert(hate_pattern_schedule_cycle(&s,HATE_DX,0u,0u,1000u,0u,&q)==-1);
}
int main(void)
{
    test_compact_store_and_editing(); test_deterministic_probability_and_swing();
    test_note_gate_duration(); test_multivoice_drum_steps();
    test_four_track_full_cycle_capacity(); test_atomic_overflow_and_validation(); puts("HATE pattern content/scheduler tests passed"); return 0;
}
