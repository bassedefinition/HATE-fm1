#include "hate_drum.h"
#include <string.h>

/* 256-point Q15 sine table. The render loop uses integer interpolation, not per-sample sin(). */
static const int16_t sine_q15[256] = {
0, 804, 1608, 2410, 3212, 4011, 4808, 5602,
6393, 7179, 7962, 8739, 9512, 10278, 11039, 11793,
12539, 13279, 14010, 14732, 15446, 16151, 16846, 17530,
18204, 18868, 19519, 20159, 20787, 21403, 22005, 22594,
23170, 23731, 24279, 24811, 25329, 25832, 26319, 26790,
27245, 27683, 28105, 28510, 28898, 29268, 29621, 29956,
30273, 30571, 30852, 31113, 31356, 31580, 31785, 31971,
32137, 32285, 32412, 32521, 32609, 32678, 32728, 32757,
32767, 32757, 32728, 32678, 32609, 32521, 32412, 32285,
32137, 31971, 31785, 31580, 31356, 31113, 30852, 30571,
30273, 29956, 29621, 29268, 28898, 28510, 28105, 27683,
27245, 26790, 26319, 25832, 25329, 24811, 24279, 23731,
23170, 22594, 22005, 21403, 20787, 20159, 19519, 18868,
18204, 17530, 16846, 16151, 15446, 14732, 14010, 13279,
12539, 11793, 11039, 10278, 9512, 8739, 7962, 7179,
6393, 5602, 4808, 4011, 3212, 2410, 1608, 804,
0, -804, -1608, -2410, -3212, -4011, -4808, -5602,
-6393, -7179, -7962, -8739, -9512, -10278, -11039, -11793,
-12539, -13279, -14010, -14732, -15446, -16151, -16846, -17530,
-18204, -18868, -19519, -20159, -20787, -21403, -22005, -22594,
-23170, -23731, -24279, -24811, -25329, -25832, -26319, -26790,
-27245, -27683, -28105, -28510, -28898, -29268, -29621, -29956,
-30273, -30571, -30852, -31113, -31356, -31580, -31785, -31971,
-32137, -32285, -32412, -32521, -32609, -32678, -32728, -32757,
-32767, -32757, -32728, -32678, -32609, -32521, -32412, -32285,
-32137, -31971, -31785, -31580, -31356, -31113, -30852, -30571,
-30273, -29956, -29621, -29268, -28898, -28510, -28105, -27683,
-27245, -26790, -26319, -25832, -25329, -24811, -24279, -23731,
-23170, -22594, -22005, -21403, -20787, -20159, -19519, -18868,
-18204, -17530, -16846, -16151, -15446, -14732, -14010, -13279,
-12539, -11793, -11039, -10278, -9512, -8739, -7962, -7179,
-6393, -5602, -4808, -4011, -3212, -2410, -1608, -804

};

typedef struct {
    float freq[3];
    float pitch_end;
    float sweep_ms;
    float decay_ms;
    float osc_mix[3];
    float noise_mix;
} drum_model;

static const drum_model models[HATE_DRUM_VOICE_COUNT] = {
    {{150.0f, 0.0f, 0.0f}, 48.0f, 28.0f, 190.0f, {1.0f, 0.0f, 0.0f}, 0.32f},
    {{190.0f, 330.0f, 0.0f}, 150.0f, 4.0f, 155.0f, {0.50f, 0.18f, 0.0f}, 0.82f},
    {{4200.0f, 6100.0f, 7900.0f}, 0.0f, 0.0f, 58.0f, {0.32f, 0.24f, 0.18f}, 0.78f},
    {{4200.0f, 6100.0f, 7900.0f}, 0.0f, 0.0f, 410.0f, {0.32f, 0.24f, 0.18f}, 0.78f},
    {{0.0f, 0.0f, 0.0f}, 0.0f, 0.0f, 210.0f, {0.0f, 0.0f, 0.0f}, 1.0f},
    {{175.0f, 0.0f, 0.0f}, 92.0f, 24.0f, 285.0f, {1.0f, 0.0f, 0.0f}, 0.10f},
    {{360.0f, 0.0f, 0.0f}, 185.0f, 16.0f, 185.0f, {1.0f, 0.0f, 0.0f}, 0.10f},
    {{1750.0f, 2650.0f, 0.0f}, 0.0f, 0.0f, 72.0f, {0.65f, 0.20f, 0.0f}, 0.30f},
    {{620.0f, 930.0f, 1320.0f}, 0.0f, 0.0f, 145.0f, {0.45f, 0.25f, 0.12f}, 0.28f},
    {{880.0f, 1270.0f, 1710.0f}, 0.0f, 0.0f, 175.0f, {0.42f, 0.24f, 0.14f}, 0.36f},
    {{4300.0f, 5700.0f, 7300.0f}, 0.0f, 0.0f, 620.0f, {0.30f, 0.22f, 0.18f}, 0.90f},
    {{440.0f, 660.0f, 990.0f}, 0.0f, 0.0f, 220.0f, {0.40f, 0.24f, 0.12f}, 0.30f}
};

static float sine_lookup(uint32_t phase)
{
    uint8_t index = (uint8_t)(phase >> 24);
    uint16_t frac = (uint16_t)(phase >> 8);
    int32_t a = sine_q15[index];
    int32_t b = sine_q15[(uint8_t)(index + 1u)];
    int32_t sample = a + (int32_t)(((int64_t)(b - a) * frac) >> 16);
    return (float)sample * (1.0f / 32768.0f);
}

static uint32_t noise_next(uint32_t *state)
{
    uint32_t x = *state;
    if (!x) x = 0x6D2B79F5u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

static float noise_sample(uint32_t *state)
{
    int32_t v = (int32_t)(noise_next(state) >> 8) - 8388608;
    return (float)v * (1.0f / 8388608.0f);
}

static float clamp_sample(float x)
{
    if (x > 1.0f) return 1.0f;
    if (x < -1.0f) return -1.0f;
    return x;
}

int hate_drum_init(hate_drum *d, float sample_rate_hz)
{
    if (!d || sample_rate_hz < 8000.0f || sample_rate_hz > 192000.0f) return -1;
    memset(d, 0, sizeof(*d));
    d->sample_rate = sample_rate_hz;
    d->phase_scale = 4294967296.0f / sample_rate_hz;
    for (uint8_t i = 0; i < HATE_DRUM_VOICE_COUNT; ++i) {
        d->params[i].tune = 64u;
        d->params[i].decay = 64u;
        d->params[i].tone = 80u;
        d->params[i].transient = 80u;
        d->params[i].drive = 16u;
        d->params[i].level = 100u;
        d->voice[i].noise_state = 0x9E3779B9u ^ ((uint32_t)i * 0x85EBCA6Bu);
    }
    return 0;
}

int hate_drum_set_params(hate_drum *d, uint8_t voice,
                         const hate_drum_params *p)
{
    if (!d || !p || voice >= HATE_DRUM_VOICE_COUNT ||
        p->tune > 127u || p->decay > 127u || p->tone > 127u ||
        p->transient > 127u || p->drive > 127u || p->level > 127u) return -1;
    d->params[voice] = *p;
    return 0;
}

int hate_drum_trigger(hate_drum *d, uint8_t id, uint8_t velocity, int accent)
{
    const drum_model *m;
    hate_drum_voice_state *v;
    const hate_drum_params *p;
    float tune, decay_scale, decay_samples, noise_gain, drive_gain;
    uint32_t sweep_samples;

    if (!d || id >= HATE_DRUM_VOICE_COUNT) return -1;
    if (!velocity) return 0;

    m = &models[id];
    v = &d->voice[id];
    p = &d->params[id];

    if (id == HATE_DRUM_CLOSED_HAT) d->voice[HATE_DRUM_OPEN_HAT].active = 0u;
    if (id == HATE_DRUM_OPEN_HAT) d->voice[HATE_DRUM_OPEN_HAT].active = 0u;

    memset(v->phase, 0, sizeof(v->phase));
    tune = 0.5f + 1.5f * ((float)p->tune / 127.0f);
    decay_scale = 0.25f + 1.75f * ((float)p->decay / 127.0f);
    decay_samples = d->sample_rate * (m->decay_ms * decay_scale) * 0.001f;
    if (decay_samples < 8.0f) decay_samples = 8.0f;
    v->envelope = 1.0f;
    v->envelope_step = 1.0f / decay_samples;
    v->sample_count = 0u;
    v->hp_input = 0.0f;
    v->hp_output = 0.0f;
    v->noise_alpha = 0.90f + 0.095f * ((float)p->tone / 127.0f);
    noise_gain = m->noise_mix * (0.20f + 0.80f * ((float)p->transient / 127.0f));
    drive_gain = 1.0f + 3.0f * ((float)p->drive / 127.0f);
    v->gain = ((float)velocity / 127.0f) * ((float)p->level / 127.0f) *
              (accent ? 1.20f : 1.0f) * drive_gain;
    v->gain *= (noise_gain + m->osc_mix[0] + m->osc_mix[1] + m->osc_mix[2]) > 0.0f
                   ? 0.72f : 0.0f;
    for (uint8_t k = 0; k < 3u; ++k) {
        float f0 = m->freq[k] * tune;
        float f1 = (k == 0u && m->pitch_end > 0.0f) ? m->pitch_end * tune : f0;
        float max_freq = d->sample_rate * 0.45f;
        if (f0 > max_freq) f0 = max_freq;
        if (f1 > max_freq) f1 = max_freq;
        uint32_t inc0 = (uint32_t)(f0 * d->phase_scale);
        uint32_t inc1 = (uint32_t)(f1 * d->phase_scale);
        v->phase_inc[k] = inc0;
        v->phase_target[k] = inc1;
        v->phase_step[k] = 0;
    }
    sweep_samples = (uint32_t)(d->sample_rate * m->sweep_ms * 0.001f);
    if (sweep_samples > 0u) {
        v->sweep_left = (uint16_t)(sweep_samples > 65535u ? 65535u : sweep_samples);
        v->phase_step[0] = (int32_t)(((int64_t)v->phase_target[0] -
                                      (int64_t)v->phase_inc[0]) / (int64_t)v->sweep_left);
    } else {
        v->sweep_left = 0u;
    }
    d->trigger_count[id]++;
    v->noise_state ^= d->trigger_count[id] * 0x27D4EB2Du;
    if (!v->noise_state) v->noise_state = 0xA341316Cu;
    v->active = 1u;
    return 0;
}

int hate_drum_render(hate_drum *d, float *out, size_t frames)
{
    if (!d || !out || frames > HATE_DRUM_MAX_BLOCK) return -1;
    for (size_t i = 0; i < frames; ++i) {
        float mixed = 0.0f;
        for (uint8_t id = 0; id < HATE_DRUM_VOICE_COUNT; ++id) {
            hate_drum_voice_state *v = &d->voice[id];
            const drum_model *m = &models[id];
            const hate_drum_params *p = &d->params[id];
            float osc = 0.0f, noise, hp, sample;
            if (!v->active) continue;

            for (uint8_t k = 0; k < 3u; ++k) {
                if (m->osc_mix[k] != 0.0f) {
                    osc += sine_lookup(v->phase[k]) * m->osc_mix[k];
                    v->phase[k] += v->phase_inc[k];
                }
            }
            if (v->sweep_left) {
                int64_t next = (int64_t)v->phase_inc[0] + v->phase_step[0];
                v->phase_inc[0] = next < 0 ? 0u : (uint32_t)next;
                if (--v->sweep_left == 0u) v->phase_inc[0] = v->phase_target[0];
            }

            noise = noise_sample(&v->noise_state);
            hp = v->noise_alpha * (v->hp_output + noise - v->hp_input);
            v->hp_input = noise;
            v->hp_output = hp;

            if (id == HATE_DRUM_CLAP) {
                uint32_t period = (uint32_t)(d->sample_rate * 0.008f);
                uint32_t width = (uint32_t)(d->sample_rate * 0.0025f);
                if (period && v->sample_count < period * 4u &&
                    (v->sample_count % period) >= width) hp *= 0.18f;
            }
            sample = (osc + hp * m->noise_mix *
                      (0.20f + 0.80f * ((float)p->transient / 127.0f))) *
                     v->envelope * v->gain;
            mixed += clamp_sample(sample);
            v->envelope -= v->envelope_step;
            v->sample_count++;
            if (v->envelope <= 0.0f) {
                v->envelope = 0.0f;
                v->active = 0u;
            }
        }
        out[i] = clamp_sample(mixed);
    }
    return 0;
}

int hate_drum_voice_active(const hate_drum *d, uint8_t voice)
{
    if (!d || voice >= HATE_DRUM_VOICE_COUNT) return 0;
    return d->voice[voice].active != 0u;
}
