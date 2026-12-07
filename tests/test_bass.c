#include "hate_bass.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static void render_all(hate_bass *b, unsigned frames, float *out)
{
    while (frames) {
        size_t n = frames > HATE_BASS_MAX_BLOCK ? HATE_BASS_MAX_BLOCK : frames;
        assert(hate_bass_render(b, out, n) == 0);
        frames -= (unsigned)n;
    }
}

static void test_modes_are_deterministic_and_bounded(void)
{
    for (unsigned mode = 0; mode < 3u; ++mode) {
        hate_bass a, b;
        float x[256], y[256];
        hate_bass_params p;
        assert(hate_bass_init(&a, 44100.0f) == 0);
        assert(hate_bass_init(&b, 44100.0f) == 0);
        p = a.params; p.mode = (hate_bass_mode)mode;
        if (mode == HATE_BASS_SUB) p.sub_mix = 64u;
        if (mode == HATE_BASS_REESE) p.detune = 48u;
        assert(hate_bass_set_params(&a, &p) == 0);
        assert(hate_bass_set_params(&b, &p) == 0);
        assert(hate_bass_note_on(&a, 36u, 110u, 0, 1) == 0);
        assert(hate_bass_note_on(&b, 36u, 110u, 0, 1) == 0);
        assert(hate_bass_render(&a, x, 256u) == 0);
        assert(hate_bass_render(&b, y, 256u) == 0);
        assert(memcmp(x, y, sizeof x) == 0);
        int audible = 0;
        for (size_t i = 0; i < 256u; ++i) {
            assert(isfinite(x[i]));
            assert(x[i] >= -1.0f && x[i] <= 1.0f);
            if (fabsf(x[i]) > 1.0e-6f) audible = 1;
        }
        assert(audible);
    }
}

static void test_acid_slide_and_retrigger(void)
{
    hate_bass b;
    float out[256];
    uint32_t before;
    assert(hate_bass_init(&b, 48000.0f) == 0);
    assert(b.pitch_increment[69] > 39000000u && b.pitch_increment[69] < 40000000u);
    assert(hate_bass_note_on(&b, 36u, 100u, 0, 0) == 0);
    render_all(&b, 128u, out);
    before = b.increment[0];
    assert(hate_bass_note_on(&b, 43u, 100u, 1, 1) == 0);
    assert(b.glide_left > 0u && b.glide_target != before);
    assert(hate_bass_render(&b, out, 256u) == 0);
    assert(b.increment[0] != before && b.glide_left < 2160u);
    assert(b.note_count == 2u);
    assert(hate_bass_note_on(&b, 48u, 100u, 0, 0) == 0);
    assert(b.phase[0] == 0u);
}

static void test_release_and_filter_extremes(void)
{
    hate_bass b;
    float out[256];
    hate_bass_params p;
    assert(hate_bass_init(&b, 44100.0f) == 0);
    p = b.params; p.resonance = 127u; p.cutoff = 0u; p.drive = 127u;
    assert(hate_bass_set_params(&b, &p) == 0);
    assert(hate_bass_note_on(&b, 24u, 127u, 0, 1) == 0);
    render_all(&b, 44100u / 2u, out);
    for (size_t i = 0; i < 256u; ++i) assert(isfinite(out[i]));
    hate_bass_note_off(&b);
    render_all(&b, 6000u, out);
    assert(!hate_bass_is_active(&b));
    assert(hate_bass_render(&b, out, HATE_BASS_MAX_BLOCK + 1u) == -1);
    assert(hate_bass_note_on(&b, 128u, 100u, 0, 0) == -1);
    p.mode = (hate_bass_mode)9;
    assert(hate_bass_set_params(&b, &p) == -1);
}

static void test_pitch_and_parameter_validation(void)
{
    hate_bass b;
    hate_bass_params p;
    assert(hate_bass_init(&b, 96000.0f) == 0);
    assert(hate_bass_note_on(&b, 69u, 127u, 0, 0) == 0);
    assert(b.increment[0] > 0u);
    p = b.params; p.level = 128u;
    assert(hate_bass_set_params(&b, &p) == -1);
    assert(hate_bass_init(&b, 1000.0f) == -1);
}

int main(void)
{
    test_modes_are_deterministic_and_bounded();
    test_acid_slide_and_retrigger();
    test_release_and_filter_extremes();
    test_pitch_and_parameter_validation();
    puts("HATE BASS synthesis tests passed");
    return 0;
}
