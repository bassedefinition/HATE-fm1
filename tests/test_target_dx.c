#include "fm1.h"
#include "hate_target_dx.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int any_signal(const int32_t *p,unsigned n)
{
    for(unsigned i=0;i<n;i++)if(p[i])return 1;
    return 0;
}

static void test_silence_bounds_and_validation(void)
{
    int32_t out[HATE_TARGET_DX_MAX_FRAMES*2u]={0};
    hate_target_dx_init();
    assert(hate_target_dx_render(out,HATE_TARGET_DX_MAX_FRAMES,1u)==0);
    assert(!any_signal(out,HATE_TARGET_DX_MAX_FRAMES*2u));
    assert(hate_target_dx_render(out,HATE_TARGET_DX_MAX_FRAMES+1u,1u)==-1);
    assert(hate_target_dx_render(NULL,1u,1u)==-1);
    {
        hate_target_dx_params p;
        memset(&p,0,sizeof(p));
        p.algorithm=8u;
        assert(hate_target_dx_post_params(&p)==-1);
        assert(hate_target_dx_post_params(NULL)==-1);
    }
}

static void test_all_algorithms_render(void)
{
    int32_t out[HATE_TARGET_DX_MAX_FRAMES*2u];
    hate_target_dx_params p;
    for(uint8_t algorithm=0;algorithm<8u;algorithm++) {
        hate_target_dx_init();
        memset(&p,0,sizeof(p));
        p.algorithm=algorithm;p.feedback=40u;p.attack=8u;p.decay=45u;
        p.sustain=70u;p.release=12u;p.level=127u;p.pan=64u;
        for(unsigned op=0;op<6u;op++) {
            p.ratio[op]=(uint8_t)(42u+(op%3u)*21u);
            p.op_level[op]=110u;
            p.mod_index[op]=(uint8_t)(30u+op*8u);
        }
        assert(hate_target_dx_post_params(&p)==0);
        assert(hate_target_dx_post_note_on(64u,110u,1u)==0);
        memset(out,0,sizeof(out));
        assert(hate_target_dx_render(out,HATE_TARGET_DX_MAX_FRAMES,1u)==0);
        assert(any_signal(out,HATE_TARGET_DX_MAX_FRAMES*2u));
        assert(hate_target_dx_peak_level() > 0u);
        for(unsigned i=0;i<HATE_TARGET_DX_MAX_FRAMES*2u;i++)
            assert(out[i]>=-8388608&&out[i]<=8388607);
        assert(hate_target_dx_active_voices()==1u);
    }
}

static void test_hard_pan_edges(void)
{
    int32_t out[HATE_TARGET_DX_MAX_FRAMES*2u];
    hate_target_dx_params p;
    memset(&p,0,sizeof(p));
    p.algorithm=7u;p.attack=8u;p.decay=45u;p.sustain=70u;
    p.release=12u;p.level=127u;p.pan=0u;
    for(unsigned op=0;op<6u;op++){p.ratio[op]=42u;p.op_level[op]=110u;p.mod_index[op]=32u;}
    hate_target_dx_init();
    assert(hate_target_dx_post_params(&p)==0);
    assert(hate_target_dx_post_note_on(64u,110u,0u)==0);
    memset(out,0,sizeof(out));
    assert(hate_target_dx_render(out,HATE_TARGET_DX_MAX_FRAMES,1u)==0);
    assert(any_signal(out,HATE_TARGET_DX_MAX_FRAMES));
    for(unsigned i=0;i<HATE_TARGET_DX_MAX_FRAMES;i++)assert(out[i*2u+1u]==0);
    p.pan=127u;
    hate_target_dx_init();
    assert(hate_target_dx_post_params(&p)==0);
    assert(hate_target_dx_post_note_on(64u,110u,0u)==0);
    memset(out,0,sizeof(out));
    assert(hate_target_dx_render(out,HATE_TARGET_DX_MAX_FRAMES,1u)==0);
    assert(any_signal(out+1,HATE_TARGET_DX_MAX_FRAMES));
    for(unsigned i=0;i<HATE_TARGET_DX_MAX_FRAMES;i++)assert(out[i*2u]==0);
}

static void test_polyphony_voice_steal_and_release(void)
{
    int32_t out[HATE_TARGET_DX_MAX_FRAMES*2u];
    hate_target_dx_init();
    assert(hate_target_dx_post_note_on(60u,100u,0u)==0);
    assert(hate_target_dx_post_note_on(64u,100u,0u)==0);
    assert(hate_target_dx_render(out,HATE_TARGET_DX_MAX_FRAMES,1u)==0);
    assert(hate_target_dx_active_voices()==2u);
    assert(hate_target_dx_post_note_on(67u,100u,1u)==0);
    assert(hate_target_dx_render(out,HATE_TARGET_DX_MAX_FRAMES,1u)==0);
    assert(hate_target_dx_active_voices()==2u);
    assert(hate_target_dx_post_note_off(67u)==0);
    assert(hate_target_dx_post_note_off(64u)==0);
    assert(hate_target_dx_post_note_off(60u)==0);
    for(unsigned i=0;i<80u;i++)
        assert(hate_target_dx_render(out,HATE_TARGET_DX_MAX_FRAMES,1u)==0);
    assert(hate_target_dx_active_voices()==0u);
}

static void test_queue_capacity_transport_stop_and_mute(void)
{
    int32_t out[HATE_TARGET_DX_MAX_FRAMES*2u];
    hate_target_dx_init();
    for(unsigned i=0;i<31u;i++)
        assert(hate_target_dx_post_note_on(60u,90u,0u)==0);
    assert(hate_target_dx_post_note_on(60u,90u,0u)==-2);
    assert(hate_target_dx_render(out,HATE_TARGET_DX_MAX_FRAMES,0u)==0);
    assert(hate_target_dx_active_voices()==0u);
    assert(hate_target_dx_post_note_on(60u,90u,0u)==0);
    assert(hate_target_dx_render(out,HATE_TARGET_DX_MAX_FRAMES,1u)==0);
    assert(hate_target_dx_active_voices()==1u);
    hate_target_dx_set_muted(1u);
    memset(out,0,sizeof(out));
    assert(hate_target_dx_render(out,HATE_TARGET_DX_MAX_FRAMES,1u)==0);
    assert(hate_target_dx_active_voices()==0u);
    assert(!any_signal(out,HATE_TARGET_DX_MAX_FRAMES*2u));
    hate_target_dx_set_muted(0u);
}

int main(void)
{
    test_silence_bounds_and_validation();
    test_all_algorithms_render();
    test_hard_pan_edges();
    test_polyphony_voice_steal_and_release();
    test_queue_capacity_transport_stop_and_mute();
    puts("HATE target six-operator FM DX tests passed");
    return 0;
}
