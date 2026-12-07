#include "fm1.h"
#include "hate_target_sampler.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int any_signal(const int32_t *samples, unsigned words)
{
    for (unsigned i = 0; i < words; ++i)
        if (samples[i] != 0) return 1;
    return 0;
}

static void test_factory_slots_render_and_bounds(void)
{
    int32_t out[HATE_TARGET_SAMPLER_BLOCK_FRAMES * 2u];
    for (uint8_t slot = 0; slot < HATE_TARGET_SAMPLER_SLOTS; ++slot) {
        hate_target_sampler_init();
        assert(hate_target_sampler_slot_length(slot) ==
               HATE_TARGET_SAMPLER_MAX_FRAMES);
        memset(out, 0, sizeof(out));
        assert(hate_target_sampler_post_trigger(slot, 110u) == 0);
        assert(hate_target_sampler_render(out, HATE_TARGET_SAMPLER_BLOCK_FRAMES, 1u) == 0);
        assert(any_signal(out, HATE_TARGET_SAMPLER_BLOCK_FRAMES * 2u));
        assert(hate_target_sampler_peak_level() > 0u);
        for (unsigned i = 0; i < HATE_TARGET_SAMPLER_BLOCK_FRAMES * 2u; ++i)
            assert(out[i] >= -8388608 && out[i] <= 8388607);
    }
}

static void test_load_sample_and_validation(void)
{
    static const int16_t pcm[4] = {32767, 0, -32768, 0};
    int32_t out[HATE_TARGET_SAMPLER_BLOCK_FRAMES * 2u];
    int16_t minimum, maximum;
    hate_target_sampler_init();
    assert(hate_target_sampler_load_sample(0u, pcm, 4u) == -3);
    assert(hate_target_sampler_load_sample(HATE_TARGET_SAMPLER_SLOTS, pcm, 4u) == -1);
    assert(hate_target_sampler_load_sample(0u, NULL, 4u) == -1);
    assert(hate_target_sampler_load_sample(0u, pcm, 0u) == -1);
    assert(hate_target_sampler_load_sample(0u, pcm,
        HATE_TARGET_SAMPLER_MAX_FRAMES + 1u) == -1);

    hate_target_sampler_set_muted(1u);
    memset(out, 0, sizeof(out));
    assert(hate_target_sampler_render(out, HATE_TARGET_SAMPLER_BLOCK_FRAMES, 1u) == 0);
    assert(hate_target_sampler_load_sample(0u, pcm, 4u) == 0);
    assert(hate_target_sampler_slot_length(0u) == 4u);
    assert(hate_target_sampler_preview(0u, 0u, 55u, &minimum, &maximum) == 0);
    assert(minimum == 32767 && maximum == 32767);
    assert(hate_target_sampler_preview(0u, 35u, 55u, &minimum, &maximum) == 0);
    assert(minimum == -32768 && maximum == -32768);
    assert(hate_target_sampler_preview(0u, 55u, 55u, &minimum, &maximum) == -1);
    assert(hate_target_sampler_preview(0u, 0u, 0u, &minimum, &maximum) == -1);
    assert(hate_target_sampler_preview(4u, 0u, 55u, &minimum, &maximum) == -1);

    assert(hate_target_sampler_post_trigger(0u, 127u) == 0);
    assert(hate_target_sampler_load_sample(0u, pcm, 4u) == -2); /* queued hit */
    assert(hate_target_sampler_render(out, HATE_TARGET_SAMPLER_BLOCK_FRAMES, 1u) == 0);
    assert(hate_target_sampler_load_sample(0u, pcm, 4u) == 0);

    hate_target_sampler_set_muted(0u);
    assert(hate_target_sampler_post_trigger(0u, 127u) == 0);
    memset(out, 0, sizeof(out));
    assert(hate_target_sampler_render(out, 1u, 1u) == 0);
    assert(any_signal(out, 2u));
    hate_target_sampler_set_muted(1u);
    assert(hate_target_sampler_load_sample(0u, pcm, 4u) == -2); /* active voice */
    assert(hate_target_sampler_render(out, HATE_TARGET_SAMPLER_BLOCK_FRAMES, 1u) == 0);
    assert(hate_target_sampler_load_sample(0u, pcm, 4u) == 0);
    assert(hate_target_sampler_load_sample(0u, pcm,
        HATE_TARGET_SAMPLER_MAX_FRAMES + 1u) == -1);
}

static void test_trigger_queue_mute_and_transport(void)
{
    int32_t out[HATE_TARGET_SAMPLER_BLOCK_FRAMES * 2u];
    hate_target_sampler_init();
    for (unsigned i = 0; i < 15u; ++i)
        assert(hate_target_sampler_post_trigger(0u, 90u) == 0);
    assert(hate_target_sampler_post_trigger(0u, 90u) == -2);
    memset(out, 0, sizeof(out));
    assert(hate_target_sampler_render(out, HATE_TARGET_SAMPLER_BLOCK_FRAMES, 0u) == 0);
    assert(!any_signal(out, HATE_TARGET_SAMPLER_BLOCK_FRAMES * 2u));
    assert(hate_target_sampler_post_trigger(1u, 100u) == 0);
    hate_target_sampler_set_muted(1u);
    memset(out, 0, sizeof(out));
    assert(hate_target_sampler_render(out, HATE_TARGET_SAMPLER_BLOCK_FRAMES, 1u) == 0);
    assert(!any_signal(out, HATE_TARGET_SAMPLER_BLOCK_FRAMES * 2u));
    hate_target_sampler_set_muted(0u);
}

static void test_trim_and_loop_playback(void)
{
    static const int16_t trimmed_pcm[8] = {
        0, 0, 0, 0, 12000, 12000, 12000, 12000
    };
    static const int16_t loop_pcm[4] = {0, 12000, 0, -12000};
    static const int16_t short_loop_pcm[3] = {1000, 2000, 3000};
    int32_t out[HATE_TARGET_SAMPLER_BLOCK_FRAMES * 2u];
    hate_target_sampler_init();
    hate_target_sampler_set_muted(1u);
    assert(hate_target_sampler_render(out, HATE_TARGET_SAMPLER_BLOCK_FRAMES, 1u) == 0);
    assert(hate_target_sampler_load_sample(0u, trimmed_pcm, 8u) == 0);
    hate_target_sampler_set_muted(0u);
    assert(hate_target_sampler_post_params(0u, 127u, 64u, 64u,
                                           64u, 127u, 0u, 0u, 0u) == 0);
    assert(hate_target_sampler_post_trigger(0u, 127u) == 0);
    memset(out, 0, sizeof(out));
    assert(hate_target_sampler_render(out, 1u, 1u) == 0);
    assert(out[0] > 0 && out[1] > 0); /* starts at frame four, not frame zero */

    hate_target_sampler_init();
    hate_target_sampler_set_muted(1u);
    assert(hate_target_sampler_render(out, HATE_TARGET_SAMPLER_BLOCK_FRAMES, 1u) == 0);
    assert(hate_target_sampler_load_sample(0u, loop_pcm, 4u) == 0);
    hate_target_sampler_set_muted(0u);
    assert(hate_target_sampler_post_params(0u, 127u, 64u, 64u,
                                           0u, 127u, 1u, 0u, 0u) == 0);
    assert(hate_target_sampler_post_trigger(0u, 127u) == 0);
    memset(out, 0, sizeof(out));
    assert(hate_target_sampler_render(out, 16u, 1u) == 0);
    assert(any_signal(out, 16u * 2u));
    assert(out[10] != 0 || out[11] != 0); /* looped tail remains audible */

    /* A 3-frame loop must wrap correctly even at the 4x pitch ceiling. */
    hate_target_sampler_init();
    hate_target_sampler_set_muted(1u);
    assert(hate_target_sampler_render(out, HATE_TARGET_SAMPLER_BLOCK_FRAMES, 1u) == 0);
    assert(hate_target_sampler_load_sample(0u, short_loop_pcm, 3u) == 0);
    hate_target_sampler_set_muted(0u);
    assert(hate_target_sampler_post_params(0u, 127u, 64u, 127u,
                                           0u, 127u, 1u, 0u, 0u) == 0);
    assert(hate_target_sampler_post_trigger(0u, 127u) == 0);
    memset(out, 0, sizeof(out));
    assert(hate_target_sampler_render(out, 2u, 1u) == 0);
    assert(out[2] > out[0]); /* frame 1 is sample 2, not a clamped restart */
}

static void render_pitch_variant(uint8_t pitch, int32_t *out)
{
    static int16_t pcm[256];
    for (unsigned i = 0; i < 256u; ++i)
        pcm[i] = (int16_t)((int)i * 90 - 11000);
    hate_target_sampler_init();
    hate_target_sampler_set_muted(1u);
    assert(hate_target_sampler_render(out, HATE_TARGET_SAMPLER_BLOCK_FRAMES, 1u) == 0);
    assert(hate_target_sampler_load_sample(0u, pcm, 256u) == 0);
    hate_target_sampler_set_muted(0u);
    assert(hate_target_sampler_post_params(0u, 127u, 64u, pitch,
                                            0u, 127u, 0u, 0u, 0u) == 0);
    assert(hate_target_sampler_post_trigger(0u, 127u) == 0);
    memset(out, 0, HATE_TARGET_SAMPLER_BLOCK_FRAMES * 2u * sizeof(int32_t));
    assert(hate_target_sampler_render(out, HATE_TARGET_SAMPLER_BLOCK_FRAMES, 1u) == 0);
}

static void test_pitch_is_musical_and_bounded(void)
{
    int32_t slow[HATE_TARGET_SAMPLER_BLOCK_FRAMES * 2u];
    int32_t fast[HATE_TARGET_SAMPLER_BLOCK_FRAMES * 2u];
    render_pitch_variant(0u, slow);   /* -24 semitones, 0.25x */
    render_pitch_variant(127u, fast); /* +24 semitones, 4x */
    assert(memcmp(slow, fast, sizeof(slow)) != 0);
}

static int32_t render_first_sample_mode(uint8_t mode)
{
    static const int16_t pcm[4] = {1000, 4000, 8000, 16000};
    int32_t out[HATE_TARGET_SAMPLER_BLOCK_FRAMES * 2u];
    hate_target_sampler_init();
    hate_target_sampler_set_muted(1u);
    assert(hate_target_sampler_render(out, HATE_TARGET_SAMPLER_BLOCK_FRAMES, 1u) == 0);
    assert(hate_target_sampler_load_sample(0u, pcm, 4u) == 0);
    hate_target_sampler_set_muted(0u);
    assert(hate_target_sampler_post_params(0u, 127u, 64u, 64u,
                                           0u, 127u, mode, 0u, 0u) == 0);
    assert(hate_target_sampler_post_trigger(0u, 127u) == 0);
    memset(out, 0, sizeof(out));
    assert(hate_target_sampler_render(out, 1u, 1u) == 0);
    return out[0];
}

static void test_reverse_fractional_interpolation(void)
{
    static const int16_t pcm[4] = {1000, 4000, 8000, 16000};
    int32_t out[HATE_TARGET_SAMPLER_BLOCK_FRAMES * 2u];
    hate_target_sampler_init();
    hate_target_sampler_set_muted(1u);
    assert(hate_target_sampler_render(out, HATE_TARGET_SAMPLER_BLOCK_FRAMES, 1u) == 0);
    assert(hate_target_sampler_load_sample(0u, pcm, 4u) == 0);
    hate_target_sampler_set_muted(0u);
    assert(hate_target_sampler_post_params(0u, 127u, 64u, 63u,
                                           0u, 127u,
                                           HATE_TARGET_SAMPLER_MODE_REVERSE, 0u, 0u) == 0);
    assert(hate_target_sampler_post_trigger(0u, 127u) == 0);
    memset(out, 0, sizeof(out));
    assert(hate_target_sampler_render(out, 2u, 1u) == 0);
    assert(out[0] > 0);
    /* At just under 1x, the second reverse frame lies fractionally between
       samples 2 and 3. Interpolation toward sample 1 would fall below 8k. */
    assert(out[2] > 1440000);
}

static void test_reverse_and_mode_bitfield(void)
{
    static const int16_t short_pcm[3] = {1000, 2000, 3000};
    int32_t out[HATE_TARGET_SAMPLER_BLOCK_FRAMES * 2u];
    int32_t forward = render_first_sample_mode(0u);
    int32_t reverse = render_first_sample_mode(2u);
    assert(reverse > forward); /* reverse begins at the final trimmed frame */

    hate_target_sampler_init();
    hate_target_sampler_set_muted(1u);
    assert(hate_target_sampler_render(out, HATE_TARGET_SAMPLER_BLOCK_FRAMES, 1u) == 0);
    assert(hate_target_sampler_load_sample(0u, short_pcm, 3u) == 0);
    hate_target_sampler_set_muted(0u);
    assert(hate_target_sampler_post_params(0u, 127u, 64u, 127u,
                                           0u, 127u, 3u, 0u, 0u) == 0);
    assert(hate_target_sampler_post_trigger(0u, 127u) == 0);
    memset(out, 0, sizeof(out));
    assert(hate_target_sampler_render(out, 2u, 1u) == 0);
    assert(out[0] > 0 && out[2] > 0);
    assert(out[0] > out[2] && out[2] > 0); /* reverse-loop steps backward through a short region */

    assert(hate_target_sampler_post_params(0u, 127u, 64u, 64u,
                                           0u, 127u, 4u, 0u, 0u) == -1);
}

static void test_slot_level_controls_audio_gain(void)
{
    int32_t out[HATE_TARGET_SAMPLER_BLOCK_FRAMES * 2u];
    hate_target_sampler_init();
    assert(hate_target_sampler_post_params(0u, 0u, 64u, 64u,
                                           0u, 127u,
                                           HATE_TARGET_SAMPLER_MODE_SHOT, 0u, 0u) == 0);
    assert(hate_target_sampler_post_trigger(0u, 127u) == 0);
    memset(out, 0, sizeof(out));
    assert(hate_target_sampler_render(out, HATE_TARGET_SAMPLER_BLOCK_FRAMES, 1u) == 0);
    assert(!any_signal(out, HATE_TARGET_SAMPLER_BLOCK_FRAMES * 2u));

    hate_target_sampler_init();
    assert(hate_target_sampler_post_params(0u, 127u, 64u, 64u,
                                           0u, 127u,
                                           HATE_TARGET_SAMPLER_MODE_SHOT, 0u, 0u) == 0);
    assert(hate_target_sampler_post_trigger(0u, 127u) == 0);
    memset(out, 0, sizeof(out));
    assert(hate_target_sampler_render(out, HATE_TARGET_SAMPLER_BLOCK_FRAMES, 1u) == 0);
    assert(any_signal(out, HATE_TARGET_SAMPLER_BLOCK_FRAMES * 2u));
}

static void test_four_voice_polyphony_and_voice_stealing(void)
{
    int32_t out[HATE_TARGET_SAMPLER_BLOCK_FRAMES * 2u];
    hate_target_sampler_init();
    for (uint8_t slot = 0; slot < HATE_TARGET_SAMPLER_SLOTS; ++slot) {
        uint8_t pan = (slot & 1u) ? 127u : 0u;
        assert(hate_target_sampler_post_params(
            slot, 127u, pan, 64u, 0u, 127u,
            HATE_TARGET_SAMPLER_MODE_LOOP, 0u, 0u) == 0);
        assert(hate_target_sampler_post_trigger(slot, 127u) == 0);
    }
    memset(out, 0, sizeof(out));
    assert(hate_target_sampler_render(out, HATE_TARGET_SAMPLER_BLOCK_FRAMES, 1u) == 0);
    assert(any_signal(out, HATE_TARGET_SAMPLER_BLOCK_FRAMES * 2u));
    for (unsigned i = 0; i < HATE_TARGET_SAMPLER_BLOCK_FRAMES * 2u; ++i)
        assert(out[i] >= -33554432 && out[i] <= 33554428);

    /* A fifth trigger wraps the four-voice round-robin allocator to voice 0. */
    assert(hate_target_sampler_post_trigger(3u, 127u) == 0);
    memset(out, 0, sizeof(out));
    assert(hate_target_sampler_render(out, HATE_TARGET_SAMPLER_BLOCK_FRAMES, 1u) == 0);
    assert(any_signal(out, HATE_TARGET_SAMPLER_BLOCK_FRAMES * 2u));
    for (unsigned i = 0; i < HATE_TARGET_SAMPLER_BLOCK_FRAMES * 2u; ++i)
        assert(out[i] >= -33554432 && out[i] <= 33554428);
}

static void test_level_and_pan_are_live_on_active_voice(void)
{
    static const int16_t pcm[4] = {10000, 15000, 12000, 8000};
    int32_t out[HATE_TARGET_SAMPLER_BLOCK_FRAMES * 2u];
    hate_target_sampler_init();
    hate_target_sampler_set_muted(1u);
    assert(hate_target_sampler_render(out, HATE_TARGET_SAMPLER_BLOCK_FRAMES, 1u) == 0);
    assert(hate_target_sampler_load_sample(0u, pcm, 4u) == 0);
    hate_target_sampler_set_muted(0u);
    assert(hate_target_sampler_post_params(0u, 127u, 64u, 64u,
                                           0u, 127u, HATE_TARGET_SAMPLER_MODE_LOOP, 0u, 0u) == 0);
    assert(hate_target_sampler_post_trigger(0u, 127u) == 0);
    memset(out, 0, sizeof(out));
    assert(hate_target_sampler_render(out, 1u, 1u) == 0);
    assert(out[0] != 0 && out[1] != 0);

    assert(hate_target_sampler_post_params(0u, 0u, 64u, 64u,
                                           0u, 127u, HATE_TARGET_SAMPLER_MODE_LOOP, 0u, 0u) == 0);
    memset(out, 0, sizeof(out));
    assert(hate_target_sampler_render(out, 1u, 1u) == 0);
    assert(out[0] == 0 && out[1] == 0); /* live level reaches an already-active voice */

    assert(hate_target_sampler_post_params(0u, 127u, 0u, 64u,
                                           0u, 127u, HATE_TARGET_SAMPLER_MODE_LOOP, 0u, 0u) == 0);
    memset(out, 0, sizeof(out));
    assert(hate_target_sampler_render(out, 1u, 1u) == 0);
    assert(out[0] != 0 && out[1] == 0); /* live pan hard-left on same voice */
}

static void test_attack_release_envelopes(void)
{
    static int16_t pcm[HATE_TARGET_SAMPLER_MAX_FRAMES];
    int32_t out[HATE_TARGET_SAMPLER_BLOCK_FRAMES * 2u];
    for (unsigned i = 0; i < HATE_TARGET_SAMPLER_MAX_FRAMES; ++i)
        pcm[i] = 20000;

    hate_target_sampler_init();
    hate_target_sampler_set_muted(1u);
    assert(hate_target_sampler_render(out, HATE_TARGET_SAMPLER_BLOCK_FRAMES, 1u) == 0);
    assert(hate_target_sampler_load_sample(0u, pcm, HATE_TARGET_SAMPLER_MAX_FRAMES) == 0);
    hate_target_sampler_set_muted(0u);
    assert(hate_target_sampler_post_params(0u, 127u, 64u, 64u, 0u, 127u,
        HATE_TARGET_SAMPLER_MODE_SHOT, 127u, 0u) == 0);
    assert(hate_target_sampler_post_trigger(0u, 127u) == 0);
    memset(out, 0, sizeof(out));
    assert(hate_target_sampler_render(out, HATE_TARGET_SAMPLER_BLOCK_FRAMES, 1u) == 0);
    assert(out[0] == 0 && out[1] == 0);
    assert(out[254] > out[2]); /* attack ramps up over the first 128 frames */

    hate_target_sampler_init();
    hate_target_sampler_set_muted(1u);
    assert(hate_target_sampler_render(out, HATE_TARGET_SAMPLER_BLOCK_FRAMES, 1u) == 0);
    assert(hate_target_sampler_load_sample(0u, pcm, HATE_TARGET_SAMPLER_MAX_FRAMES) == 0);
    hate_target_sampler_set_muted(0u);
    assert(hate_target_sampler_post_params(0u, 127u, 64u, 64u, 0u, 127u,
        HATE_TARGET_SAMPLER_MODE_SHOT, 0u, 127u) == 0);
    assert(hate_target_sampler_post_trigger(0u, 127u) == 0);
    memset(out, 0, sizeof(out));
    assert(hate_target_sampler_render(out, HATE_TARGET_SAMPLER_BLOCK_FRAMES, 1u) == 0);
    assert(out[0] > out[254]); /* release fades the one-shot from its start region */
}

static void test_parameter_queue_and_stereo_pan(void)
{
    int32_t out[HATE_TARGET_SAMPLER_BLOCK_FRAMES * 2u];
    int32_t left = 0, right = 0;
    hate_target_sampler_init();
    assert(hate_target_sampler_post_params(0u, 127u, 0u, 64u, 0u, 127u, 0u, 0u, 0u) == 0);
    assert(hate_target_sampler_post_trigger(0u, 127u) == 0);
    memset(out, 0, sizeof(out));
    assert(hate_target_sampler_render(out, HATE_TARGET_SAMPLER_BLOCK_FRAMES, 1u) == 0);
    for (unsigned i = 0; i < HATE_TARGET_SAMPLER_BLOCK_FRAMES; ++i) {
        if (out[i * 2u] > left) left = out[i * 2u];
        if (out[i * 2u + 1u] > right) right = out[i * 2u + 1u];
    }
    assert(left > 0 && right == 0);

    hate_target_sampler_init();
    assert(hate_target_sampler_post_params(0u, 127u, 127u, 64u, 0u, 127u, 0u, 0u, 0u) == 0);
    assert(hate_target_sampler_post_trigger(0u, 127u) == 0);
    memset(out, 0, sizeof(out));
    assert(hate_target_sampler_render(out, HATE_TARGET_SAMPLER_BLOCK_FRAMES, 1u) == 0);
    left = right = 0;
    for (unsigned i = 0; i < HATE_TARGET_SAMPLER_BLOCK_FRAMES; ++i) {
        if (out[i * 2u] > left) left = out[i * 2u];
        if (out[i * 2u + 1u] > right) right = out[i * 2u + 1u];
    }
    assert(left == 0 && right > 0);

    assert(hate_target_sampler_post_params(4u, 100u, 64u, 64u, 0u, 127u, 0u, 0u, 0u) == -1);
    assert(hate_target_sampler_post_params(0u, 128u, 64u, 64u, 0u, 127u, 0u, 0u, 0u) == -1);
    hate_target_sampler_init();
    for (unsigned i = 0; i < 15u; ++i)
        assert(hate_target_sampler_post_params(0u, 100u, 64u, 64u, 0u, 127u, 0u, 0u, 0u) == 0);
    assert(hate_target_sampler_post_params(0u, 100u, 64u, 64u, 0u, 127u, 0u, 0u, 0u) == -2);
}

int main(void)
{
    test_factory_slots_render_and_bounds();
    test_load_sample_and_validation();
    test_trigger_queue_mute_and_transport();
    test_trim_and_loop_playback();
    test_pitch_is_musical_and_bounded();
    test_reverse_fractional_interpolation();
    test_reverse_and_mode_bitfield();
    test_slot_level_controls_audio_gain();
    test_four_voice_polyphony_and_voice_stealing();
    test_level_and_pan_are_live_on_active_voice();
    test_attack_release_envelopes();
    test_parameter_queue_and_stereo_pan();
    puts("HATE target fixed-point PCM sampler tests passed");
    return 0;
}
