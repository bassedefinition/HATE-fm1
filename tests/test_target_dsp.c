#include "hate_target_dsp.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static void test_silence_without_queued_events(void)
{
    int32_t out[HATE_TARGET_DSP_MAX_FRAMES * 2u];
    hate_target_dsp_init();
    assert(hate_target_dsp_render(out, HATE_TARGET_DSP_MAX_FRAMES, 1u) == 0);
    for (unsigned i = 0; i < HATE_TARGET_DSP_MAX_FRAMES * 2u; ++i)
        assert(out[i] == 0);
    assert(hate_target_dsp_beat_count() == 0u);
    assert(hate_target_dsp_peak_level() == 0u);
}

static void test_deterministic_bounded_kick(void)
{
    int32_t a[HATE_TARGET_DSP_MAX_FRAMES * 2u];
    int32_t b[HATE_TARGET_DSP_MAX_FRAMES * 2u];
    int audible = 0;
    hate_target_dsp_init();
    assert(hate_target_dsp_post_kick(100u) == 0);
    assert(hate_target_dsp_beat_count() == 0u);
    assert(hate_target_dsp_render(a, HATE_TARGET_DSP_MAX_FRAMES, 1u) == 0);
    assert(hate_target_dsp_beat_count() == 1u);
    hate_target_dsp_init();
    assert(hate_target_dsp_post_kick(100u) == 0);
    assert(hate_target_dsp_render(b, HATE_TARGET_DSP_MAX_FRAMES, 1u) == 0);
    assert(memcmp(a, b, sizeof(a)) == 0);
    for (unsigned i = 0; i < HATE_TARGET_DSP_MAX_FRAMES; ++i) {
        assert(a[i * 2u] == a[i * 2u + 1u]);
        assert(a[i * 2u] >= -8388608 && a[i * 2u] <= 8388607);
        if (a[i * 2u] != 0) audible = 1;
    }
    assert(audible);
    assert(hate_target_dsp_peak_level() > 0u);
}

static void test_spsc_queue_bounds_and_velocity(void)
{
    int32_t out[HATE_TARGET_DSP_MAX_FRAMES * 2u];
    hate_target_dsp_init();
    assert(hate_target_dsp_post_kick(0u) == -1);
    assert(hate_target_dsp_post_kick(128u) == -1);
    for (unsigned i = 0; i < 31u; ++i)
        assert(hate_target_dsp_post_kick(80u) == 0);
    assert(hate_target_dsp_post_kick(80u) == -2);
    assert(hate_target_dsp_render(out, HATE_TARGET_DSP_MAX_FRAMES, 1u) == 0);
    assert(hate_target_dsp_beat_count() == 31u);
}

static void test_stop_flushes_queue_and_finishes_tail(void)
{
    int32_t out[HATE_TARGET_DSP_MAX_FRAMES * 2u];
    hate_target_dsp_init();
    assert(hate_target_dsp_post_kick(100u) == 0);
    assert(hate_target_dsp_render(out, HATE_TARGET_DSP_MAX_FRAMES, 0u) == 0);
    assert(hate_target_dsp_beat_count() == 0u);
    for (unsigned i = 0; i < HATE_TARGET_DSP_MAX_FRAMES * 2u; ++i)
        assert(out[i] == 0);

    assert(hate_target_dsp_post_kick(100u) == 0);
    assert(hate_target_dsp_render(out, HATE_TARGET_DSP_MAX_FRAMES, 1u) == 0);
    assert(hate_target_dsp_beat_count() == 1u);
    for (unsigned block = 0; block < 80u; ++block)
        assert(hate_target_dsp_render(out, HATE_TARGET_DSP_MAX_FRAMES, 0u) == 0);
    for (unsigned i = 0; i < HATE_TARGET_DSP_MAX_FRAMES * 2u; ++i)
        assert(out[i] == 0);
    assert(hate_target_dsp_beat_count() == 1u);
}

static void test_all_twelve_synthesized_voices(void)
{
    int32_t out[HATE_TARGET_DSP_MAX_FRAMES * 2u];
    for (uint8_t voice = 0; voice < HATE_TARGET_DSP_VOICES; ++voice) {
        int audible = 0;
        hate_target_dsp_init();
        assert(hate_target_dsp_post_trigger(voice, 100u, 0u) == 0);
        assert(hate_target_dsp_render(out, HATE_TARGET_DSP_MAX_FRAMES, 1u) == 0);
        assert(hate_target_dsp_beat_count() == (voice == 0u ? 1u : 0u));
        for (unsigned frame = 0; frame < HATE_TARGET_DSP_MAX_FRAMES; ++frame) {
            assert(out[frame * 2u] == out[frame * 2u + 1u]);
            assert(out[frame * 2u] >= -8388608 && out[frame * 2u] <= 8388607);
            if (out[frame * 2u] != 0) audible = 1;
        }
        assert(audible);
    }
}

static int32_t peak_abs(const int32_t *samples, unsigned frames)
{
    int32_t peak = 0;
    for (unsigned i = 0; i < frames * 2u; ++i) {
        int32_t value = samples[i] < 0 ? -samples[i] : samples[i];
        if (value > peak) peak = value;
    }
    return peak;
}

static void test_polyphonic_mix_and_accent(void)
{
    int32_t dry[HATE_TARGET_DSP_MAX_FRAMES * 2u];
    int32_t accented[HATE_TARGET_DSP_MAX_FRAMES * 2u];
    int32_t poly[HATE_TARGET_DSP_MAX_FRAMES * 2u];
    hate_target_dsp_init();
    assert(hate_target_dsp_post_trigger(0u, 100u, 0u) == 0);
    assert(hate_target_dsp_render(dry, HATE_TARGET_DSP_MAX_FRAMES, 1u) == 0);
    hate_target_dsp_init();
    assert(hate_target_dsp_post_trigger(0u, 100u, 1u) == 0);
    assert(hate_target_dsp_render(accented, HATE_TARGET_DSP_MAX_FRAMES, 1u) == 0);
    assert(peak_abs(accented, HATE_TARGET_DSP_MAX_FRAMES) >
           peak_abs(dry, HATE_TARGET_DSP_MAX_FRAMES));

    hate_target_dsp_init();
    for (uint8_t voice = 0; voice < 4u; ++voice)
        assert(hate_target_dsp_post_trigger(voice, 112u, voice == 0u) == 0);
    assert(hate_target_dsp_render(poly, HATE_TARGET_DSP_MAX_FRAMES, 1u) == 0);
    assert(peak_abs(poly, HATE_TARGET_DSP_MAX_FRAMES) > 0);
    for (unsigned frame = 0; frame < HATE_TARGET_DSP_MAX_FRAMES; ++frame) {
        assert(poly[frame * 2u] == poly[frame * 2u + 1u]);
        assert(poly[frame * 2u] >= -8388608 && poly[frame * 2u] <= 8388607);
    }
}

static void test_maximum_polyphony_block(void)
{
    int32_t out[HATE_TARGET_DSP_MAX_FRAMES * 2u];
    int audible = 0;

    hate_target_dsp_init();

    /* Exercise the complete 12-voice render loop in one maximum-size block.
       Queue every voice and a parameter update for each before entering render. */
    for (uint8_t voice = 0; voice < HATE_TARGET_DSP_VOICES; ++voice) {
        assert(hate_target_dsp_post_voice_params(
            voice, (uint8_t)(88u + voice * 3u),
            (uint8_t)(8u + voice * 10u), (uint8_t)(40u + voice * 5u)) == 0);
        assert(hate_target_dsp_post_trigger(
            voice, (uint8_t)(96u + voice * 2u), voice == 0u) == 0);
    }
    assert(hate_target_dsp_render(out, HATE_TARGET_DSP_MAX_FRAMES, 1u) == 0);

    for (unsigned frame = 0; frame < HATE_TARGET_DSP_MAX_FRAMES; ++frame) {
        int32_t left = out[frame * 2u];
        int32_t right = out[frame * 2u + 1u];
        assert(left >= -8388608 && left <= 8388607);
        assert(right >= -8388608 && right <= 8388607);
        if (left != 0 || right != 0) audible = 1;
    }
    assert(audible);
    assert(hate_target_dsp_beat_count() == 1u);

    /* Keep all envelopes active across consecutive full blocks. */
    for (unsigned block = 0; block < 8u; ++block) {
        assert(hate_target_dsp_render(out, HATE_TARGET_DSP_MAX_FRAMES, 1u) == 0);
        for (unsigned i = 0; i < HATE_TARGET_DSP_MAX_FRAMES * 2u; ++i)
            assert(out[i] >= -8388608 && out[i] <= 8388607);
    }
}

static void test_mute_mask_gates_all_voices(void)
{
    int32_t out[HATE_TARGET_DSP_MAX_FRAMES * 2u];
    for (uint8_t voice = 0; voice < HATE_TARGET_DSP_VOICES; ++voice) {
        hate_target_dsp_init();
        hate_target_dsp_set_mute_mask(1u); /* whole DRUM part */
        assert(hate_target_dsp_post_trigger(voice, 110u, 0u) == 0);
        assert(hate_target_dsp_render(out, HATE_TARGET_DSP_MAX_FRAMES, 1u) == 0);
        assert(hate_target_dsp_beat_count() == 0u);
        for (unsigned i = 0; i < HATE_TARGET_DSP_MAX_FRAMES * 2u; ++i)
            assert(out[i] == 0);

        hate_target_dsp_init();
        hate_target_dsp_set_mute_mask((uint16_t)(1u << (4u + voice)));
        assert(hate_target_dsp_post_trigger(voice, 110u, 0u) == 0);
        assert(hate_target_dsp_render(out, HATE_TARGET_DSP_MAX_FRAMES, 1u) == 0);
        assert(hate_target_dsp_beat_count() == 0u);
        for (unsigned i = 0; i < HATE_TARGET_DSP_MAX_FRAMES * 2u; ++i)
            assert(out[i] == 0);
    }
}

static void test_parameter_queue_stereo_and_gain(void)
{
    int32_t out[HATE_TARGET_DSP_MAX_FRAMES * 2u];
    int32_t left_peak = 0, right_peak = 0;

    hate_target_dsp_init();
    assert(hate_target_dsp_post_voice_params(0u, 127u, 0u, 64u) == 0);
    assert(hate_target_dsp_post_trigger(0u, 110u, 0u) == 0);
    assert(hate_target_dsp_render(out, HATE_TARGET_DSP_MAX_FRAMES, 1u) == 0);
    for (unsigned i = 0; i < HATE_TARGET_DSP_MAX_FRAMES; ++i) {
        if (out[i * 2u] > left_peak) left_peak = out[i * 2u];
        if (out[i * 2u + 1u] > right_peak) right_peak = out[i * 2u + 1u];
    }
    assert(left_peak > 0 && right_peak == 0);

    hate_target_dsp_init();
    assert(hate_target_dsp_post_voice_params(0u, 127u, 127u, 64u) == 0);
    assert(hate_target_dsp_post_trigger(0u, 110u, 0u) == 0);
    assert(hate_target_dsp_render(out, HATE_TARGET_DSP_MAX_FRAMES, 1u) == 0);
    left_peak = 0; right_peak = 0;
    for (unsigned i = 0; i < HATE_TARGET_DSP_MAX_FRAMES; ++i) {
        if (out[i * 2u] > left_peak) left_peak = out[i * 2u];
        if (out[i * 2u + 1u] > right_peak) right_peak = out[i * 2u + 1u];
    }
    assert(left_peak == 0 && right_peak > 0);

    hate_target_dsp_init();
    assert(hate_target_dsp_post_master_params(0u, 64u, 64u) == 0);
    assert(hate_target_dsp_post_trigger(0u, 110u, 0u) == 0);
    assert(hate_target_dsp_render(out, HATE_TARGET_DSP_MAX_FRAMES, 1u) == 0);
    for (unsigned i = 0; i < HATE_TARGET_DSP_MAX_FRAMES * 2u; ++i)
        assert(out[i] == 0);

    hate_target_dsp_init();
    assert(hate_target_dsp_post_master_params(127u, 0u, 64u) == 0);
    assert(hate_target_dsp_post_trigger(0u, 110u, 0u) == 0);
    assert(hate_target_dsp_render(out, HATE_TARGET_DSP_MAX_FRAMES, 1u) == 0);
    left_peak = 0; right_peak = 0;
    for (unsigned i = 0; i < HATE_TARGET_DSP_MAX_FRAMES; ++i) {
        if (out[i * 2u] > left_peak) left_peak = out[i * 2u];
        if (out[i * 2u + 1u] > right_peak) right_peak = out[i * 2u + 1u];
    }
    assert(left_peak > 0 && right_peak == 0);

    assert(hate_target_dsp_post_voice_params(HATE_TARGET_DSP_VOICES, 100u, 64u, 64u) == -1);
    assert(hate_target_dsp_post_voice_params(0u, 128u, 64u, 64u) == -1);
    assert(hate_target_dsp_post_master_params(100u, 128u, 64u) == -1);

    hate_target_dsp_init();
    for (unsigned i = 0; i < 31u; ++i)
        assert(hate_target_dsp_post_voice_params(0u, 100u, 64u, 64u) == 0);
    assert(hate_target_dsp_post_voice_params(0u, 100u, 64u, 64u) == -2);
    assert(hate_target_dsp_render(out, 1u, 1u) == 0);
    assert(hate_target_dsp_post_voice_params(0u, 100u, 64u, 64u) == 0);
}

static void test_invalid_block(void)
{
    int32_t out[HATE_TARGET_DSP_MAX_FRAMES * 2u];
    assert(hate_target_dsp_render(out, HATE_TARGET_DSP_MAX_FRAMES + 1u, 1u) == -1);
    assert(hate_target_dsp_render(0, 1u, 1u) == -1);
}

int main(void)
{
    test_silence_without_queued_events();
    test_deterministic_bounded_kick();
    test_spsc_queue_bounds_and_velocity();
    test_stop_flushes_queue_and_finishes_tail();
    test_all_twelve_synthesized_voices();
    test_polyphonic_mix_and_accent();
    test_maximum_polyphony_block();
    test_mute_mask_gates_all_voices();
    test_parameter_queue_stereo_and_gain();
    test_invalid_block();
    puts("HATE target twelve-voice fixed-point DRUM tests passed");
    return 0;
}
