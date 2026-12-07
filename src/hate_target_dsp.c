#include "fm1.h"
#include "hate_target_dsp.h"
#include <string.h>

#ifndef FM1_AUDIO_DATA
#define FM1_AUDIO_DATA
#endif

#define TRIGGER_QUEUE_SIZE 32u
#define TRIGGER_QUEUE_MASK 31u
#define TRIGGER_ACCENT 1u

static const int16_t kick_sine[64] FM1_AUDIO_DATA = {
    0, 3212, 6393, 9512, 12539, 15446, 18204, 20787,
    23170, 25329, 27245, 28898, 30273, 31356, 32137, 32609,
    32767, 32609, 32137, 31356, 30273, 28898, 27245, 25329,
    23170, 20787, 18204, 15446, 12539, 9512, 6393, 3212,
    0, -3212, -6393, -9512, -12539, -15446, -18204, -20787,
    -23170, -25329, -27245, -28898, -30273, -31356, -32137, -32609,
    -32767, -32609, -32137, -31356, -30273, -28898, -27245, -25329,
    -23170, -20787, -18204, -15446, -12539, -9512, -6393, -3212
};

/* Q0.32 phase increments at 44.1 kHz. All lookup data is copied into the
   platform's volatile-RAM audio section; the ISR never fetches it from XIP. */
static const uint32_t voice_start_step[HATE_TARGET_DSP_VOICES] FM1_AUDIO_DATA = {
    14608732u, 17530479u, 603827602u, 418783659u,
    107130704u, 13634817u, 24347887u, 92521971u,
    42852281u, 64278422u, 467479434u, 32139211u
};
static const uint32_t voice_end_step[HATE_TARGET_DSP_VOICES] FM1_AUDIO_DATA = {
    4674794u, 17530479u, 603827602u, 418783659u,
    107130704u, 8278282u, 14608732u, 92521971u,
    42852281u, 64278422u, 467479434u, 32139211u
};
static const uint32_t voice_step_delta[HATE_TARGET_DSP_VOICES] FM1_AUDIO_DATA = {
    8050u, 0u, 0u, 0u, 0u, 3000u, 6000u, 0u,
    0u, 0u, 0u, 0u
};
static const uint16_t voice_env_start[HATE_TARGET_DSP_VOICES] FM1_AUDIO_DATA = {
    14000u, 11000u, 8000u, 9000u, 10000u, 12000u,
    11000u, 8000u, 9000u, 9000u, 10000u, 9000u
};
static const uint16_t voice_env_delta[HATE_TARGET_DSP_VOICES] FM1_AUDIO_DATA = {
    2u, 3u, 6u, 1u, 5u, 3u, 4u, 12u, 5u, 5u, 1u, 4u
};

typedef struct {
    uint32_t phase;
    uint32_t phase_step;
    uint32_t noise_state;
    int16_t noise_previous;
    uint16_t envelope;
    int32_t filter_state;
    uint8_t active;
} target_voice_state;

static target_voice_state voices[HATE_TARGET_DSP_VOICES];
static volatile uint8_t trigger_queue_voice[TRIGGER_QUEUE_SIZE];
static volatile uint8_t trigger_queue_velocity[TRIGGER_QUEUE_SIZE];
static volatile uint8_t trigger_queue_flags[TRIGGER_QUEUE_SIZE];
static volatile uint8_t trigger_head;
static volatile uint8_t trigger_tail;
static volatile uint8_t param_queue_target[TRIGGER_QUEUE_SIZE];
static volatile uint16_t param_queue_gain[TRIGGER_QUEUE_SIZE];
static volatile uint16_t param_queue_pan_l[TRIGGER_QUEUE_SIZE];
static volatile uint16_t param_queue_pan_r[TRIGGER_QUEUE_SIZE];
static volatile uint16_t param_queue_tone[TRIGGER_QUEUE_SIZE];
static volatile uint8_t shape_queue_voice[TRIGGER_QUEUE_SIZE];
static volatile uint8_t shape_queue_pitch[TRIGGER_QUEUE_SIZE];
static volatile uint8_t shape_queue_noise[TRIGGER_QUEUE_SIZE];
static volatile uint8_t shape_queue_decay[TRIGGER_QUEUE_SIZE];
static volatile uint8_t shape_queue_punch[TRIGGER_QUEUE_SIZE];
static volatile uint8_t shape_queue_drive[TRIGGER_QUEUE_SIZE];
static volatile uint8_t shape_queue_choke[TRIGGER_QUEUE_SIZE];
static volatile uint8_t shape_head, shape_tail;
static volatile uint8_t param_head;
static volatile uint8_t param_tail;
static uint16_t voice_gain_q15[HATE_TARGET_DSP_VOICES];
static uint16_t voice_pan_l_q15[HATE_TARGET_DSP_VOICES];
static uint16_t voice_pan_r_q15[HATE_TARGET_DSP_VOICES];
static uint16_t voice_tone_q15[HATE_TARGET_DSP_VOICES];
static uint8_t voice_pitch[HATE_TARGET_DSP_VOICES];
static uint8_t voice_noise[HATE_TARGET_DSP_VOICES];
static uint8_t voice_decay[HATE_TARGET_DSP_VOICES];
static uint8_t voice_punch[HATE_TARGET_DSP_VOICES];
static uint8_t voice_drive[HATE_TARGET_DSP_VOICES];
static uint8_t voice_choke_group[HATE_TARGET_DSP_VOICES];
static uint16_t master_gain_q15;
static uint16_t master_pan_l_q15;
static uint16_t master_pan_r_q15;
static uint16_t master_tone_q15;
static int32_t master_filter_l;
static int32_t master_filter_r;
static volatile uint8_t kick_count;
static volatile uint8_t mute_mask_low;
static volatile uint8_t mute_mask_high;
static volatile uint8_t drum_peak_level;
static uint32_t trigger_sequence;

/* One control-task producer and one audio-ISR consumer. Each queue slot is
   written completely before publishing head; indices are naturally atomic. */
void hate_target_dsp_init(void)
{
    memset(voices, 0, sizeof(voices));
    trigger_head = 0u;
    trigger_tail = 0u;
    param_head = 0u;
    param_tail = 0u;
    shape_head = 0u;
    shape_tail = 0u;
    kick_count = 0u;
    drum_peak_level = 0u;
    for (uint8_t voice = 0; voice < HATE_TARGET_DSP_VOICES; ++voice) {
        voice_gain_q15[voice] = 25797u;
        voice_pan_l_q15[voice] = 32767u;
        voice_pan_r_q15[voice] = 32767u;
        voice_tone_q15[voice] = 17360u;
        voice_pitch[voice] = 64u;
        voice_noise[voice] = voice == 1u ? 96u :
                             (voice == 2u || voice == 3u || voice == 10u) ? 112u :
                             voice == 4u ? 120u :
                             (voice == 8u || voice == 9u) ? 32u :
                             voice == 11u ? 64u : 0u;
        voice_decay[voice] = 64u;
        voice_punch[voice] = 64u;
        voice_drive[voice] = 0u;
        voice_choke_group[voice] = (voice == 2u || voice == 3u) ? 1u : 0u;
    }
    master_gain_q15 = 25797u;
    master_pan_l_q15 = 32767u;
    master_pan_r_q15 = 32767u;
    master_tone_q15 = 17360u;
    master_filter_l = 0;
    master_filter_r = 0;
    mute_mask_low = 0u;
    mute_mask_high = 0u;
    trigger_sequence = 0u;
}

int hate_target_dsp_post_trigger(uint8_t voice, uint8_t velocity, uint8_t accent)
{
    uint8_t head, next;
    if (voice >= HATE_TARGET_DSP_VOICES || !velocity || velocity > 127u ||
        accent > 1u) return -1;
    head = trigger_head;
    next = (uint8_t)((head + 1u) & TRIGGER_QUEUE_MASK);
    if (next == trigger_tail) return -2;
    trigger_queue_voice[head] = voice;
    trigger_queue_velocity[head] = velocity;
    trigger_queue_flags[head] = accent ? TRIGGER_ACCENT : 0u;
    trigger_head = next;
    return 0;
}

static int post_params(uint8_t target, uint8_t level, uint8_t pan, uint8_t tone)
{
    uint8_t head, next;
    uint16_t pan_l, pan_r;
    uint16_t gain;
    if (target > HATE_TARGET_DSP_VOICES || level > 127u || pan > 127u ||
        tone > 127u) return -1;
    gain = (uint16_t)(((uint32_t)level * 32767u) / 127u);
    if (pan <= 64u) {
        pan_l = 32767u;
        pan_r = (uint16_t)(((uint32_t)pan * 32767u) / 64u);
    } else {
        pan_l = (uint16_t)(((uint32_t)(127u - pan) * 32767u) / 63u);
        pan_r = 32767u;
    }
    head = param_head;
    next = (uint8_t)((head + 1u) & TRIGGER_QUEUE_MASK);
    if (next == param_tail) return -2;
    param_queue_target[head] = target;
    param_queue_gain[head] = gain;
    param_queue_pan_l[head] = pan_l;
    param_queue_pan_r[head] = pan_r;
    param_queue_tone[head] = (uint16_t)(1000u + (uint32_t)tone * 240u);
    param_head = next;
    return 0;
}

int hate_target_dsp_post_voice_params(uint8_t voice, uint8_t level,
                                      uint8_t pan, uint8_t tone)
{
    if (voice >= HATE_TARGET_DSP_VOICES) return -1;
    return post_params(voice, level, pan, tone);
}

int hate_target_dsp_post_voice_shape(uint8_t voice, uint8_t pitch,
                                      uint8_t noise, uint8_t decay,
                                      uint8_t punch, uint8_t drive, uint8_t choke_group)
{
    uint8_t head, next;
    if (voice >= HATE_TARGET_DSP_VOICES || pitch > 127u || noise > 127u ||
        decay > 127u || punch > 127u || drive > 127u || choke_group > 3u) return -1;
    head = shape_head;
    next = (uint8_t)((head + 1u) & TRIGGER_QUEUE_MASK);
    if (next == shape_tail) return -2;
    shape_queue_voice[head] = voice;
    shape_queue_pitch[head] = pitch;
    shape_queue_noise[head] = noise;
    shape_queue_decay[head] = decay;
    shape_queue_punch[head] = punch;
    shape_queue_drive[head] = drive;
    shape_queue_choke[head] = choke_group;
    shape_head = next;
    return 0;
}

int hate_target_dsp_post_master_params(uint8_t level, uint8_t pan,
                                       uint8_t filter)
{
    return post_params(HATE_TARGET_DSP_VOICES, level, pan, filter);
}

int hate_target_dsp_post_kick(uint8_t velocity)
{
    return hate_target_dsp_post_trigger(0u, velocity, 0u);
}

void hate_target_dsp_set_mute_mask(uint16_t mute_mask)
{
    mute_mask_low = (uint8_t)mute_mask;
    mute_mask_high = (uint8_t)(mute_mask >> 8);
}

uint8_t hate_target_dsp_beat_count(void)
{
    return kick_count;
}

static inline __attribute__((always_inline)) uint8_t voice_is_muted(uint8_t index,
                                                                      uint16_t mute_mask)
{
    return (uint8_t)((mute_mask & 1u) != 0u ||
                     (mute_mask & (uint16_t)(1u << (4u + index))) != 0u);
}

static inline __attribute__((always_inline)) uint32_t noise_next(target_voice_state *voice)
{
    uint32_t x = voice->noise_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    voice->noise_state = x;
    return x;
}

static inline __attribute__((always_inline)) int32_t noise_highpass(target_voice_state *voice)
{
    int16_t raw = (int16_t)(noise_next(voice) >> 16);
    int32_t high = ((int32_t)raw - voice->noise_previous) >> 1;
    voice->noise_previous = raw;
    return high;
}

/* SOURCE pitch/noise and HIT decay/punch are control-task parameters. Their
   bounded SPSC queue is consumed only at audio-block boundaries; pitch and
   punch are latched at trigger time, while noise and decay evolve per voice. */
static inline __attribute__((always_inline)) void voice_trigger(uint8_t index,
                                                                 uint8_t velocity,
                                                                 uint8_t accent)
{
    target_voice_state *voice = &voices[index];
    uint8_t choke_group = voice_choke_group[index];
    uint32_t envelope = ((uint32_t)voice_env_start[index] * velocity) / 127u;
    voice->phase = 0u;
    voice->phase_step = (uint32_t)(((uint64_t)voice_start_step[index] *
                         (uint32_t)(64u + voice_pitch[index])) / 128u);
    voice->noise_state = UINT32_C(0x9e3779b9) ^
        ((uint32_t)index * UINT32_C(0x85ebca6b)) ^
        (++trigger_sequence * UINT32_C(0xc2b2ae35));
    if (!voice->noise_state) voice->noise_state = UINT32_C(0x6d2b79f5);
    voice->noise_previous = 0;
    voice->filter_state = 0;
    envelope = (envelope * (uint32_t)(64u + voice_punch[index])) / 128u;
    if (accent) envelope += envelope >> 2;
    if (envelope > 32767u) envelope = 32767u;
    voice->envelope = (uint16_t)envelope;
    voice->active = 1u;

    /* Any non-zero choke group is mutually exclusive at trigger time.
       This work is bounded by the fixed twelve-voice count and occurs only
       on a trigger, never in the per-sample inner loop. */
    if (choke_group) {
        for (uint8_t other = 0; other < HATE_TARGET_DSP_VOICES; ++other) {
            if (other != index && voice_choke_group[other] == choke_group)
                voices[other].active = 0u;
        }
    }
    if (index == 0u) ++kick_count;
}

static inline __attribute__((always_inline)) void apply_param_queue(void)
{
    uint8_t tail = param_tail;
    uint8_t head = param_head;
    while (tail != head) {
        uint8_t target = param_queue_target[tail];
        uint16_t gain = param_queue_gain[tail];
        if (target < HATE_TARGET_DSP_VOICES) {
            voice_gain_q15[target] = gain;
            voice_pan_l_q15[target] = param_queue_pan_l[tail];
            voice_pan_r_q15[target] = param_queue_pan_r[tail];
            voice_tone_q15[target] = param_queue_tone[tail];
        } else {
            master_gain_q15 = gain;
            master_pan_l_q15 = param_queue_pan_l[tail];
            master_pan_r_q15 = param_queue_pan_r[tail];
            master_tone_q15 = param_queue_tone[tail];
        }
        tail = (uint8_t)((tail + 1u) & TRIGGER_QUEUE_MASK);
    }
    param_tail = tail;
    tail = shape_tail;
    head = shape_head;
    while (tail != head) {
        uint8_t voice = shape_queue_voice[tail];
        if (voice < HATE_TARGET_DSP_VOICES) {
            voice_pitch[voice] = shape_queue_pitch[tail];
            voice_noise[voice] = shape_queue_noise[tail];
            voice_decay[voice] = shape_queue_decay[tail];
            voice_punch[voice] = shape_queue_punch[tail];
            voice_drive[voice] = shape_queue_drive[tail];
            voice_choke_group[voice] = shape_queue_choke[tail];
        }
        tail = (uint8_t)((tail + 1u) & TRIGGER_QUEUE_MASK);
    }
    shape_tail = tail;
}

static inline __attribute__((always_inline)) int32_t voice_sample(uint8_t index)
{
    target_voice_state *voice = &voices[index];
    uint8_t table_index;
    int32_t oscillator, noise = 0, sample;
    uint32_t delta;

    if (!voice->active) return 0;
    table_index = (uint8_t)(voice->phase >> 26);
    oscillator = ((int32_t)kick_sine[table_index] * voice->envelope) >> 15;

    if (index == 1u || index == 2u || index == 3u || index == 4u ||
        index == 8u || index == 9u || index == 10u || index == 11u) {
        uint16_t noise_mix = voice_noise[index];
        noise = (noise_highpass(voice) * voice->envelope) >> 15;
        sample = (oscillator * (int32_t)(127u - noise_mix) +
                  noise * (int32_t)noise_mix) / 127;
    } else {
        sample = oscillator;
    }

    {
        int32_t difference = sample - voice->filter_state;
        voice->filter_state += (difference * voice_tone_q15[index]) >> 15;
        sample = voice->filter_state;
        sample = (sample * voice_gain_q15[index]) >> 15;
        /* Drive is a bounded pre-saturation gain, giving the AMP page a real
           nonlinear control without floating point or unbounded arithmetic. */
        sample = (sample * (int32_t)(128u + (uint16_t)voice_drive[index] * 3u)) >> 7;
        if (sample > 32767) sample = 32767;
        if (sample < -32768) sample = -32768;
    }

    voice->phase += voice->phase_step;
    delta = voice_step_delta[index];
    if (delta) {
        uint32_t end = voice_end_step[index];
        if (voice->phase_step > end + delta) voice->phase_step -= delta;
        else voice->phase_step = end;
    }

    delta = (uint32_t)voice_env_delta[index] *
            (uint32_t)(64u + voice_decay[index]) / 128u;
    if (!delta) delta = 1u;
    if (voice->envelope > delta) voice->envelope = (uint16_t)(voice->envelope - delta);
    else {
        voice->envelope = 0u;
        voice->active = 0u;
    }
    return sample;
}

FM1_AUDIO_CODE int hate_target_dsp_render(int32_t *stereo_q23,
                                           unsigned frames, uint8_t running)
{
    uint16_t mute_mask = (uint16_t)mute_mask_low | ((uint16_t)mute_mask_high << 8);
    uint32_t block_peak = 0u;
    if (!stereo_q23 || frames > HATE_TARGET_DSP_MAX_FRAMES) return -1;

    apply_param_queue();
    /* Whole-DRUM mute is an immediate gate: clear the master filter memory
       from the audio owner so no panned residual leaks into the next track. */
    if (mute_mask & 1u) {
        master_filter_l = 0;
        master_filter_r = 0;
    }
    if (!running) {
        trigger_tail = trigger_head;
    } else {
        uint8_t tail = trigger_tail;
        uint8_t head = trigger_head;
        while (tail != head) {
            uint8_t voice = trigger_queue_voice[tail];
            uint8_t velocity = trigger_queue_velocity[tail];
            uint8_t flags = trigger_queue_flags[tail];
            tail = (uint8_t)((tail + 1u) & TRIGGER_QUEUE_MASK);
            if (voice < HATE_TARGET_DSP_VOICES && velocity &&
                !voice_is_muted(voice, mute_mask))
                voice_trigger(voice, velocity, (flags & TRIGGER_ACCENT) != 0u);
        }
        trigger_tail = tail;
    }

    for (unsigned frame = 0; frame < frames; ++frame) {
        int32_t left = 0;
        int32_t right = 0;
        for (uint8_t voice = 0; voice < HATE_TARGET_DSP_VOICES; ++voice) {
            int32_t sample;
            if (voice_is_muted(voice, mute_mask)) voices[voice].active = 0u;
            sample = voice_sample(voice);
            left += (sample * voice_pan_l_q15[voice]) >> 15;
            right += (sample * voice_pan_r_q15[voice]) >> 15;
        }
        left = (left * 3) >> 2;
        right = (right * 3) >> 2;
        if (left > 32767) left = 32767;
        if (left < -32768) left = -32768;
        if (right > 32767) right = 32767;
        if (right < -32768) right = -32768;

        master_filter_l += ((left - master_filter_l) * master_tone_q15) >> 15;
        master_filter_r += ((right - master_filter_r) * master_tone_q15) >> 15;
        left = (master_filter_l * master_gain_q15) >> 15;
        right = (master_filter_r * master_gain_q15) >> 15;
        left = (left * master_pan_l_q15) >> 15;
        right = (right * master_pan_r_q15) >> 15;
        if (left > 32767) left = 32767;
        if (left < -32768) left = -32768;
        if (right > 32767) right = 32767;
        if (right < -32768) right = -32768;
        {
            uint32_t left_peak = (uint32_t)(left < 0 ? -left : left) << 8;
            uint32_t right_peak = (uint32_t)(right < 0 ? -right : right) << 8;
            if (left_peak > block_peak) block_peak = left_peak;
            if (right_peak > block_peak) block_peak = right_peak;
        }
        stereo_q23[frame * 2u] = left * 256;
        stereo_q23[frame * 2u + 1u] = right * 256;
    }
    {
        uint8_t level = (uint8_t)(block_peak >> 16);
        if (level > drum_peak_level) drum_peak_level = level;
        else if (drum_peak_level) drum_peak_level--;
    }
    return 0;
}

uint8_t hate_target_dsp_peak_level(void)
{
    return drum_peak_level;
}
