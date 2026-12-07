#include "hate_bass.h"
#include <math.h>
#include <string.h>

#define HATE_PI 3.14159265358979323846f

static float clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static float soft_clip(float x)
{
    /* Rational saturator: bounded, continuous, and cheaper than tanhf(). */
    return x / (1.0f + 0.35f * fabsf(x));
}

static float poly_blep(float t, float dt)
{
    if (t < dt) {
        float x = t / dt;
        return x + x - x * x - 1.0f;
    }
    if (t > 1.0f - dt) {
        float x = (t - 1.0f) / dt;
        return x * x + x + x + 1.0f;
    }
    return 0.0f;
}

static float osc_saw(uint32_t phase, uint32_t increment)
{
    float t = (float)phase * (1.0f / 4294967296.0f);
    float dt = (float)increment * (1.0f / 4294967296.0f);
    return 2.0f * t - 1.0f - poly_blep(t, dt);
}

static float osc_square(uint32_t phase, uint32_t increment)
{
    float t = (float)phase * (1.0f / 4294967296.0f);
    float dt = (float)increment * (1.0f / 4294967296.0f);
    float y = t < 0.5f ? 1.0f : -1.0f;
    y += poly_blep(t, dt);
    {
        float t2 = t + 0.5f;
        if (t2 >= 1.0f) t2 -= 1.0f;
        y -= poly_blep(t2, dt);
    }
    return y;
}

static float osc_triangle(uint32_t phase)
{
    float t = (float)phase * (1.0f / 4294967296.0f);
    return 1.0f - 4.0f * fabsf(t - 0.5f);
}

static uint32_t tuned_increment(const hate_bass *bass, uint8_t note,
                                    float extra_ratio)
{
    float increment = (float)bass->pitch_increment[note] *
                      bass->tune_ratio * extra_ratio;
    const float max_increment = 0.22f * 4294967296.0f;
    if (increment > max_increment) increment = max_increment;
    return (uint32_t)increment;
}

static void update_coefficients(hate_bass *b)
{
    float cutoff = (float)b->params.cutoff / 127.0f;
    float tune = ((float)b->params.tune - 64.0f) / 64.0f;
    float hz = 35.0f + cutoff * cutoff * 15000.0f;
    float f;
    b->tune_ratio = powf(2.0f, tune);
    {
        float detune_semitones = 0.15f + 17.0f * ((float)b->params.detune / 127.0f);
        b->detune_ratio = powf(2.0f, detune_semitones / 12.0f);
    }
    hz *= powf(2.0f, tune * 0.5f);
    hz = clampf(hz, 20.0f, b->sample_rate * 0.18f);
    f = 2.0f * sinf(HATE_PI * hz / b->sample_rate);
    b->filter_f = clampf(f, 0.0001f, 0.72f);
    /* Chamberlin SVF damping remains positive at the top of the control range. */
    b->filter_q = 1.98f - 1.90f * ((float)b->params.resonance / 127.0f);
    b->drive_gain = 1.0f + 5.0f * ((float)b->params.drive / 127.0f);
    b->level_gain = ((float)b->params.level / 127.0f);
    b->envelope_decay = 1.0f / (b->sample_rate *
        (0.035f + 1.65f * ((float)b->params.decay / 127.0f)));
}

int hate_bass_init(hate_bass *b, float sample_rate_hz)
{
    hate_bass_params p = {
        HATE_BASS_ACID, HATE_BASS_SAW, 64u, 76u, 38u, 72u,
        62u, 82u, 18u, 42u, 64u, 100u, 28u
    };
    if (!b || sample_rate_hz < 8000.0f || sample_rate_hz > 192000.0f)
        return -1;
    memset(b, 0, sizeof(*b));
    b->sample_rate = sample_rate_hz;
    b->params = p;
    for (uint32_t note = 0; note < 128u; ++note) {
        float frequency = 440.0f * powf(2.0f, ((float)note - 69.0f) / 12.0f);
        float maximum = sample_rate_hz * 0.22f;
        if (frequency > maximum) frequency = maximum;
        b->pitch_increment[note] = (uint32_t)(frequency *
            (4294967296.0 / (double)sample_rate_hz));
    }
    update_coefficients(b);
    return 0;
}

int hate_bass_set_params(hate_bass *b, const hate_bass_params *p)
{
    if (!b || !p || p->mode > HATE_BASS_REESE || p->wave > HATE_BASS_TRIANGLE ||
        p->tune > 127u || p->cutoff > 127u || p->resonance > 127u ||
        p->env_amount > 127u || p->decay > 127u || p->accent > 127u ||
        p->drive > 127u || p->detune > 127u || p->width > 127u ||
        p->level > 127u || p->sub_mix > 127u)
        return -1;
    b->params = *p;
    update_coefficients(b);
    return 0;
}

int hate_bass_note_on(hate_bass *b, uint8_t midi_note, uint8_t velocity,
                      int slide, int accent)
{
    float reese_ratio;
    uint32_t target;
    if (!b || midi_note > 127u) return -1;
    if (!velocity) { hate_bass_note_off(b); return 0; }
    reese_ratio = b->params.mode == HATE_BASS_REESE ? b->detune_ratio : 1.0f;
    target = tuned_increment(b, midi_note, 1.0f);
    if (!slide || !b->active) {
        b->phase[0] = 0u;
        b->phase[1] = 0u;
        b->increment[0] = target;
        b->increment[1] = tuned_increment(b, midi_note, reese_ratio);
        if (b->params.mode == HATE_BASS_SUB) b->increment[1] /= 2u;
        b->glide_left = 0u;
        b->glide_step = 0;
        b->glide_target = target;
        b->envelope = 0.0f;
        b->filter_low = 0.0f;
        b->filter_band = 0.0f;
    } else {
        /* Linear, bounded 45 ms portamento; the render loop performs only integer work. */
        int64_t delta = (int64_t)target - (int64_t)b->increment[0];
        uint32_t glide_samples = (uint32_t)(b->sample_rate * 0.045f);
        if (glide_samples < 1u) glide_samples = 1u;
        b->glide_target = target;
        b->glide_left = (uint16_t)(glide_samples > 65535u ? 65535u : glide_samples);
        b->glide_step = (int32_t)(delta / (int64_t)b->glide_left);
        b->increment[1] = tuned_increment(b, midi_note, reese_ratio);
        if (b->params.mode == HATE_BASS_SUB) b->increment[1] /= 2u;
    }
    b->gate = 1u;
    b->active = 1u;
    b->accented = accent ? 1u : 0u;
    b->accent_gain = accent ? (1.0f + 0.75f *
        ((float)b->params.accent / 127.0f)) : 1.0f;
    if (!slide || b->envelope < 0.05f) b->envelope = 1.0f;
    b->release_step = 0.0f;
    b->note_count++;
    (void)velocity; /* Velocity is applied below through the level envelope. */
    b->level_gain = ((float)b->params.level / 127.0f) *
                    ((float)velocity / 127.0f);
    return 0;
}

void hate_bass_note_off(hate_bass *b)
{
    if (!b || !b->active || !b->gate) return;
    b->gate = 0u;
    b->release_step = 1.0f / (b->sample_rate * 0.085f);
}

int hate_bass_render(hate_bass *b, float *out, size_t frames)
{
    if (!b || !out || frames > HATE_BASS_MAX_BLOCK) return -1;
    for (size_t i = 0; i < frames; ++i) {
        float source = 0.0f, input, high, band, low, env_mod, sample;
        uint32_t inc0 = b->increment[0], inc1 = b->increment[1];
        if (!b->active) { out[i] = 0.0f; continue; }

        if (b->params.mode == HATE_BASS_ACID) {
            source = b->params.wave == HATE_BASS_SQUARE ?
                osc_square(b->phase[0], inc0) : osc_saw(b->phase[0], inc0);
        } else if (b->params.mode == HATE_BASS_SUB) {
            source = osc_triangle(b->phase[0]);
            source = source * (1.0f - (float)b->params.sub_mix / 254.0f) +
                osc_triangle(b->phase[1]) * ((float)b->params.sub_mix / 254.0f);
        } else {
            source = 0.5f * (osc_saw(b->phase[0], inc0) +
                             osc_saw(b->phase[1], inc1));
        }
        b->phase[0] += inc0;
        b->phase[1] += inc1;
        if (b->glide_left) {
            int64_t next = (int64_t)b->increment[0] + b->glide_step;
            b->increment[0] = next < 0 ? 0u : (uint32_t)next;
            if (--b->glide_left == 0u) b->increment[0] = b->glide_target;
        }

        if (b->gate) {
            b->envelope -= b->envelope_decay;
            if (b->envelope < 0.28f) b->envelope = 0.28f;
        } else {
            b->envelope -= b->release_step;
            if (b->envelope <= 0.0f) {
                b->envelope = 0.0f;
                b->active = 0u;
                b->filter_band = 0.0f;
                b->filter_low = 0.0f;
                out[i] = 0.0f;
                continue;
            }
        }

        env_mod = 1.0f + ((float)b->params.env_amount / 127.0f) * b->envelope;
        input = source * b->drive_gain;
        /* Stable, bounded state-variable low-pass; coefficients change only on control updates. */
        high = soft_clip(input - b->filter_low -
                         b->filter_q * b->filter_band);
        band = b->filter_band + b->filter_f * high;
        low = b->filter_low + b->filter_f * band;
        b->filter_band = clampf(band, -8.0f, 8.0f);
        b->filter_low = clampf(low, -8.0f, 8.0f);
        sample = low * env_mod * b->accent_gain * b->level_gain;
        if (b->params.mode == HATE_BASS_SUB)
            sample = soft_clip(sample * 1.6f);
        else
            sample = soft_clip(sample);
        out[i] = clampf(sample, -1.0f, 1.0f);
        b->last_output = out[i];
    }
    return 0;
}

int hate_bass_is_active(const hate_bass *b)
{
    return b && b->active;
}
