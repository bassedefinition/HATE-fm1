#include "hate_drum.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static void render_many(hate_drum *d, unsigned total, float *buffer)
{
    while (total) {
        size_t n = total > HATE_DRUM_MAX_BLOCK ? HATE_DRUM_MAX_BLOCK : total;
        assert(hate_drum_render(d, buffer, n) == 0);
        total -= (unsigned)n;
    }
}

static void test_deterministic_sample_free_kick(void)
{
    hate_drum a, b;
    float xa[256], xb[256];
    assert(hate_drum_init(&a, 44100.0f) == 0);
    assert(hate_drum_init(&b, 44100.0f) == 0);
    assert(hate_drum_trigger(&a, HATE_DRUM_KICK, 110u, 1) == 0);
    assert(hate_drum_trigger(&b, HATE_DRUM_KICK, 110u, 1) == 0);
    assert(hate_drum_render(&a, xa, 256u) == 0);
    assert(hate_drum_render(&b, xb, 256u) == 0);
    assert(memcmp(xa, xb, sizeof xa) == 0);
    int nonzero = 0;
    for (size_t i = 0; i < 256u; ++i) {
        assert(isfinite(xa[i]));
        if (xa[i] != 0.0f) nonzero = 1;
    }
    assert(nonzero);
}

static void test_hat_choke_and_independent_voice_state(void)
{
    hate_drum d;
    float out[128];
    assert(hate_drum_init(&d, 44100.0f) == 0);
    assert(hate_drum_trigger(&d, HATE_DRUM_OPEN_HAT, 100u, 0) == 0);
    assert(hate_drum_voice_active(&d, HATE_DRUM_OPEN_HAT));
    assert(hate_drum_trigger(&d, HATE_DRUM_CLOSED_HAT, 100u, 0) == 0);
    assert(!hate_drum_voice_active(&d, HATE_DRUM_OPEN_HAT));
    assert(hate_drum_voice_active(&d, HATE_DRUM_CLOSED_HAT));
    assert(hate_drum_render(&d, out, 128u) == 0);
    assert(hate_drum_voice_active(&d, HATE_DRUM_CLOSED_HAT));
}

static void test_every_voice_model_renders(void)
{
    hate_drum d;
    float out[256];
    for (uint8_t voice = 0; voice < HATE_DRUM_VOICE_COUNT; ++voice) {
        assert(hate_drum_init(&d, 44100.0f) == 0);
        assert(hate_drum_trigger(&d, voice, 96u, 0) == 0);
        assert(hate_drum_render(&d, out, 256u) == 0);
        int audible = 0;
        for (size_t i = 0; i < 256u; ++i) {
            assert(isfinite(out[i]));
            if (out[i] != 0.0f) audible = 1;
        }
        assert(audible);
    }
}

static void test_decay_and_parameter_bounds(void)
{
    hate_drum d;
    float out[HATE_DRUM_MAX_BLOCK];
    hate_drum_params p = {64u, 127u, 127u, 127u, 32u, 127u};
    assert(hate_drum_init(&d, 44100.0f) == 0);
    assert(hate_drum_set_params(&d, HATE_DRUM_SNARE, &p) == 0);
    assert(hate_drum_trigger(&d, HATE_DRUM_SNARE, 127u, 0) == 0);
    render_many(&d, 44100u * 3u, out);
    assert(!hate_drum_voice_active(&d, HATE_DRUM_SNARE));
    p.level = 128u;
    assert(hate_drum_set_params(&d, HATE_DRUM_SNARE, &p) == -1);
    assert(hate_drum_trigger(&d, HATE_DRUM_VOICE_COUNT, 100u, 0) == -1);
    assert(hate_drum_trigger(&d, HATE_DRUM_KICK, 0u, 0) == 0);
    assert(hate_drum_init(&d, 1000.0f) == -1);
    assert(hate_drum_render(&d, out, HATE_DRUM_MAX_BLOCK + 1u) == -1);
}

int main(void)
{
    test_deterministic_sample_free_kick();
    test_hat_choke_and_independent_voice_state();
    test_every_voice_model_renders();
    test_decay_and_parameter_bounds();
    puts("HATE DRUM synthesis tests passed");
    return 0;
}
