#include "hate_live.h"
#include <assert.h>
#include <stdio.h>
typedef struct { unsigned count; uint8_t tracks[32],notes[32]; uint64_t ticks[32]; } capture;
static void record(void *user,const hate_event *e)
{
    capture *c=(capture *)user; assert(c->count<32u);
    c->tracks[c->count]=e->track;c->notes[c->count]=e->note;c->ticks[c->count]=e->tick;c->count++;
}
static void test_internal_clock_accumulator(void)
{
    uint32_t remainder = 0u;
    uint64_t ticks = 0u;
    assert(hate_clock_advance_ticks(1000u, 120u, &remainder) == 192u);
    assert(remainder == 0u);
    remainder = 0u;
    for (unsigned i = 0; i < 1000u; ++i)
        ticks += hate_clock_advance_ticks(1u, 120u, &remainder);
    assert(ticks == 192u && remainder == 0u);
    remainder = 0u;
    assert(hate_clock_advance_ticks(1000u, 40u, &remainder) == 64u);
    remainder = 0u;
    assert(hate_clock_advance_ticks(1000u, 240u, &remainder) == 384u);
    remainder = 0u;
    ticks = hate_clock_advance_ticks(1000u, 120u, &remainder);
    ticks += hate_clock_advance_ticks(1000u, 60u, &remainder);
    assert(ticks == 288u && remainder == 0u);
    assert(hate_clock_advance_ticks(1000u, 39u, &remainder) == 0u);
}

static void test_clip_launch_drives_pattern_scheduler(void)
{
    hate_live l; capture c={0};
    assert(hate_live_init(&l,24u,6u)==0);
    assert(hate_live_set_available(&l,HATE_DRUM,0u,1)==0);
    assert(hate_pattern_set_length(&l.patterns,HATE_DRUM,0u,4u)==0);
    for(uint8_t i=0;i<4u;++i)
        assert(hate_pattern_set_step(&l.patterns,HATE_DRUM,0u,i,(uint8_t)(i+1u),100u,100u,0u)==0);
    assert(hate_live_request_slot(&l,HATE_DRUM,0u,0u)==0);
    assert(hate_live_advance(&l,6u,record,&c)==0);
    assert(hate_live_advance(&l,24u,record,&c)==1);
    assert(c.count==1u&&c.notes[0]==1u&&c.ticks[0]==24u);
    assert(hate_live_advance(&l,30u,record,&c)==1);
    assert(c.count==2u&&c.notes[1]==2u&&c.ticks[1]==30u);
    assert(hate_live_advance(&l,48u,record,&c)==3);
    assert(c.count==5u&&c.notes[2]==3u&&c.ticks[2]==36u);
    assert(c.notes[3]==4u&&c.ticks[3]==42u);
    assert(c.notes[4]==1u&&c.ticks[4]==48u);
}
static void test_stop_cancels_stale_future_events(void)
{
    hate_live l; capture c={0};
    assert(hate_live_init(&l,24u,6u)==0);
    assert(hate_live_set_available(&l,HATE_BASS,1u,1)==0);
    assert(hate_pattern_set_length(&l.patterns,HATE_BASS,1u,4u)==0);
    for(uint8_t i=0;i<4u;++i)
        assert(hate_pattern_set_step(&l.patterns,HATE_BASS,1u,i,(uint8_t)(40u+i),100u,100u,0u)==0);
    assert(hate_live_request_slot(&l,HATE_BASS,1u,0u)==0);
    assert(hate_live_advance(&l,24u,record,&c)==1);
    assert(hate_live_advance(&l,30u,record,&c)==1);
    assert(hate_live_request_stop_all(&l,31u)==0);
    assert(hate_live_advance(&l,48u,record,&c)==2);
    assert(l.clips.track[HATE_BASS].active_slot==HATE_CLIP_NONE);
    assert(hate_live_advance(&l,54u,record,&c)==0);
    assert(c.count==4u);
}
int main(void)
{
    test_internal_clock_accumulator();
    test_clip_launch_drives_pattern_scheduler();
    test_stop_cancels_stale_future_events();
    puts("HATE LIVE clip-to-pattern integration tests passed");
    return 0;
}
