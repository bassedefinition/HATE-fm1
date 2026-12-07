#include "fm1.h"
#include "hate_target_bass.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int any_signal(const int32_t *p, unsigned n)
{
    for (unsigned i=0;i<n;i++) if (p[i]) return 1;
    return 0;
}

static void test_silence_and_bounds(void)
{
    int32_t out[HATE_TARGET_BASS_MAX_FRAMES*2u]={0};
    hate_target_bass_init();
    assert(hate_target_bass_render(out,HATE_TARGET_BASS_MAX_FRAMES,1u)==0);
    assert(!any_signal(out,HATE_TARGET_BASS_MAX_FRAMES*2u));
    assert(hate_target_bass_render(out,HATE_TARGET_BASS_MAX_FRAMES+1u,1u)==-1);
    assert(hate_target_bass_render(NULL,1u,1u)==-1);
}

static void test_all_three_modes_render(void)
{
    int32_t out[HATE_TARGET_BASS_MAX_FRAMES*2u];
    hate_target_bass_params p;
    for(uint8_t mode=0;mode<3u;mode++) {
        hate_target_bass_init();
        memset(out,0,sizeof(out));
        memset(&p,0,sizeof(p));
        p.mode=mode; p.wave=HATE_TARGET_BASS_SAW; p.tune=64u;
        p.cutoff=100u; p.resonance=24u; p.env_amount=80u;
        p.decay=50u; p.accent=100u; p.drive=30u;
        p.detune=48u; p.level=127u; p.sub_mix=80u; p.pan=64u;
        assert(hate_target_bass_post_params(&p)==0);
        assert(hate_target_bass_post_note_on(45u,110u,0u,1u)==0);
        assert(hate_target_bass_render(out,HATE_TARGET_BASS_MAX_FRAMES,1u)==0);
        assert(any_signal(out,HATE_TARGET_BASS_MAX_FRAMES*2u));
        assert(hate_target_bass_peak_level() > 0u);
        for(unsigned i=0;i<HATE_TARGET_BASS_MAX_FRAMES*2u;i++)
            assert(out[i]>=-8388608 && out[i]<=8388607);
        assert(hate_target_bass_is_active());
    }
}

static void test_slide_and_release(void)
{
    int32_t out[HATE_TARGET_BASS_MAX_FRAMES*2u];
    hate_target_bass_init();
    assert(hate_target_bass_post_note_on(36u,100u,0u,0u)==0);
    assert(hate_target_bass_render(out,HATE_TARGET_BASS_MAX_FRAMES,1u)==0);
    assert(hate_target_bass_post_note_on(43u,100u,1u,1u)==0);
    for(unsigned i=0;i<20u;i++)
        assert(hate_target_bass_render(out,HATE_TARGET_BASS_MAX_FRAMES,1u)==0);
    assert(hate_target_bass_is_active());
    assert(hate_target_bass_post_note_off()==0);
    for(unsigned i=0;i<20u;i++)
        assert(hate_target_bass_render(out,HATE_TARGET_BASS_MAX_FRAMES,1u)==0);
    assert(!hate_target_bass_is_active());
}

static void test_queue_capacity_and_transport_stop(void)
{
    int32_t out[HATE_TARGET_BASS_MAX_FRAMES*2u];
    hate_target_bass_init();
    for(unsigned i=0;i<31u;i++)
        assert(hate_target_bass_post_note_on(40u,90u,0u,0u)==0);
    assert(hate_target_bass_post_note_on(40u,90u,0u,0u)==-2);
    assert(hate_target_bass_render(out,HATE_TARGET_BASS_MAX_FRAMES,0u)==0);
    assert(!hate_target_bass_is_active());
    assert(hate_target_bass_post_note_on(40u,90u,0u,0u)==0);
    assert(hate_target_bass_render(out,HATE_TARGET_BASS_MAX_FRAMES,1u)==0);
    assert(hate_target_bass_is_active());
}

static void test_part_mute_flushes_and_silences_bass(void)
{
    int32_t out[HATE_TARGET_BASS_MAX_FRAMES*2u];
    hate_target_bass_init();
    assert(hate_target_bass_post_note_on(40u,110u,0u,0u)==0);
    assert(hate_target_bass_render(out,HATE_TARGET_BASS_MAX_FRAMES,1u)==0);
    assert(hate_target_bass_is_active());
    hate_target_bass_set_muted(1u);
    assert(hate_target_bass_post_note_on(43u,110u,0u,0u)==0);
    memset(out,0,sizeof(out));
    assert(hate_target_bass_render(out,HATE_TARGET_BASS_MAX_FRAMES,1u)==0);
    assert(!hate_target_bass_is_active());
    assert(!any_signal(out,HATE_TARGET_BASS_MAX_FRAMES*2u));
    hate_target_bass_set_muted(0u);
    assert(hate_target_bass_post_note_on(43u,110u,0u,0u)==0);
    memset(out,0,sizeof(out));
    assert(hate_target_bass_render(out,HATE_TARGET_BASS_MAX_FRAMES,1u)==0);
    assert(hate_target_bass_is_active());
    assert(any_signal(out,HATE_TARGET_BASS_MAX_FRAMES*2u));
}

static void test_equal_power_pan_hard_edges(void)
{
    int32_t out[HATE_TARGET_BASS_MAX_FRAMES*2u];
    hate_target_bass_params p;
    memset(&p,0,sizeof(p));
    p.mode=HATE_TARGET_BASS_ACID; p.wave=HATE_TARGET_BASS_SAW;
    p.level=127u; p.pan=0u;
    hate_target_bass_init();
    assert(hate_target_bass_post_params(&p)==0);
    assert(hate_target_bass_post_note_on(48u,127u,0u,0u)==0);
    memset(out,0,sizeof(out));
    assert(hate_target_bass_render(out,HATE_TARGET_BASS_MAX_FRAMES,1u)==0);
    assert(any_signal(out,HATE_TARGET_BASS_MAX_FRAMES));
    for(unsigned i=0;i<HATE_TARGET_BASS_MAX_FRAMES;i++) assert(out[i*2u+1u]==0);
    p.pan=127u;
    hate_target_bass_init();
    assert(hate_target_bass_post_params(&p)==0);
    assert(hate_target_bass_post_note_on(48u,127u,0u,0u)==0);
    memset(out,0,sizeof(out));
    assert(hate_target_bass_render(out,HATE_TARGET_BASS_MAX_FRAMES,1u)==0);
    assert(any_signal(out+1,HATE_TARGET_BASS_MAX_FRAMES));
    for(unsigned i=0;i<HATE_TARGET_BASS_MAX_FRAMES;i++) assert(out[i*2u]==0);
}

static void test_zero_level_and_parameter_validation(void)
{
    int32_t out[HATE_TARGET_BASS_MAX_FRAMES*2u];
    hate_target_bass_params p;
    hate_target_bass_init();
    memset(&p,0,sizeof(p));
    p.mode=HATE_TARGET_BASS_ACID; p.wave=HATE_TARGET_BASS_SAW;
    p.level=0u;
    memset(out,0,sizeof(out));
    assert(hate_target_bass_post_params(&p)==0);
    assert(hate_target_bass_post_note_on(48u,127u,0u,0u)==0);
    assert(hate_target_bass_render(out,HATE_TARGET_BASS_MAX_FRAMES,1u)==0);
    assert(!any_signal(out,HATE_TARGET_BASS_MAX_FRAMES*2u));
    p.mode=3u;
    assert(hate_target_bass_post_params(&p)==-1);
    assert(hate_target_bass_post_params(NULL)==-1);
}

int main(void)
{
    test_silence_and_bounds();
    test_all_three_modes_render();
    test_slide_and_release();
    test_queue_capacity_and_transport_stop();
    test_part_mute_flushes_and_silences_bass();
    test_equal_power_pan_hard_edges();
    test_zero_level_and_parameter_validation();
    puts("HATE target fixed-point BASS tests passed");
    return 0;
}
