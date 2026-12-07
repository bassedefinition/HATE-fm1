#include "fm1.h"
#include "hate_target_sampler.h"
#include <string.h>
#include <stdatomic.h>

#ifndef FM1_AUDIO_DATA
#define FM1_AUDIO_DATA
#endif

#define SAMPLE_QUEUE_SIZE 16u
#define SAMPLE_QUEUE_MASK 15u
#define SAMPLE_PARAM_QUEUE_SIZE 16u
#define SAMPLE_PARAM_QUEUE_MASK 15u

_Static_assert(HATE_TARGET_SAMPLER_SLOTS == 4u, "sampler slot count is a fixed hardware budget");
_Static_assert(HATE_TARGET_SAMPLER_VOICES == 4u, "sampler polyphony is a fixed ISR budget");
_Static_assert(HATE_TARGET_SAMPLER_MAX_FRAMES == 2048u, "sampler PCM RAM budget changed");
_Static_assert(SAMPLE_QUEUE_SIZE == 16u && SAMPLE_PARAM_QUEUE_SIZE == 16u,
               "sampler SPSC queue budgets changed");
/* Index 24 is unity; indices 0..48 span -24..+24 semitones. */
static const uint32_t sampler_pitch_ratio_q16[49] FM1_AUDIO_DATA = {
    16384u,17358u,18390u,19484u,20643u,21870u,23170u,24548u,26008u,27554u,
    29193u,30929u,32768u,34716u,36781u,38968u,41285u,43740u,46341u,49097u,
    52016u,55109u,58386u,61858u,65536u,69433u,73562u,77936u,82570u,87480u,
    92682u,98193u,104032u,110218u,116772u,123715u,131072u,138866u,147123u,
    155872u,165140u,174960u,185364u,196386u,208064u,220436u,233544u,247431u,
    262144u
};

_Static_assert(sizeof(sampler_pitch_ratio_q16) == 49u * sizeof(uint32_t),
               "sampler semitone ratio table changed");

static const int16_t sampler_sine[64] FM1_AUDIO_DATA = {
    0,3212,6393,9512,12539,15446,18204,20787,
    23170,25329,27245,28898,30273,31356,32137,32609,
    32767,32609,32137,31356,30273,28898,27245,25329,
    23170,20787,18204,15446,12539,9512,6393,3212,
    0,-3212,-6393,-9512,-12539,-15446,-18204,-20787,
    -23170,-25329,-27245,-28898,-30273,-31356,-32137,-32609,
    -32767,-32609,-32137,-31356,-30273,-28898,-27245,-25329,
    -23170,-20787,-18204,-15446,-12539,-9512,-6393,-3212
};

/* Mutable sample RAM is deliberately bounded and never written by the ISR.
   The control task may replace a slot only after its sampler_voices have gone idle. */
static int16_t sampler_sample_ram[HATE_TARGET_SAMPLER_SLOTS][HATE_TARGET_SAMPLER_MAX_FRAMES];
static uint16_t sampler_sample_length[HATE_TARGET_SAMPLER_SLOTS];
static int16_t sampler_preview_min[HATE_TARGET_SAMPLER_SLOTS][55];
static int16_t sampler_preview_max[HATE_TARGET_SAMPLER_SLOTS][55];
_Static_assert(sizeof(sampler_preview_min) == 4u * 55u * sizeof(int16_t),
               "sampler preview min cache budget changed");
_Static_assert(sizeof(sampler_preview_max) == 4u * 55u * sizeof(int16_t),
               "sampler preview max cache budget changed");

typedef struct {
    int32_t position_q16;
    int32_t step_q16;
    uint16_t velocity_gain_q15;
    uint16_t attack_gain_q15;
    uint16_t attack_step_q15;
    uint16_t release_gain_q15;
    uint16_t release_step_q15;
    uint16_t release_frames;
    uint16_t start_frame;
    uint16_t end_frame;
    uint8_t slot;
    uint8_t loop;
    uint8_t reverse;
    uint8_t active;
} sampler_voice;

static sampler_voice sampler_voices[HATE_TARGET_SAMPLER_VOICES];
static volatile uint8_t sampler_trigger_slot[SAMPLE_QUEUE_SIZE];
static volatile uint8_t sampler_trigger_velocity[SAMPLE_QUEUE_SIZE];
static volatile uint8_t sampler_trigger_head, sampler_trigger_tail;
static volatile uint8_t sampler_param_slot[SAMPLE_PARAM_QUEUE_SIZE];
static volatile uint8_t sampler_param_level[SAMPLE_PARAM_QUEUE_SIZE];
static volatile uint8_t sampler_param_pan[SAMPLE_PARAM_QUEUE_SIZE];
static volatile uint8_t sampler_param_pitch[SAMPLE_PARAM_QUEUE_SIZE];
static volatile uint8_t sampler_param_start[SAMPLE_PARAM_QUEUE_SIZE];
static volatile uint8_t sampler_param_end[SAMPLE_PARAM_QUEUE_SIZE];
static volatile uint8_t sampler_param_mode[SAMPLE_PARAM_QUEUE_SIZE];
static volatile uint8_t sampler_param_attack[SAMPLE_PARAM_QUEUE_SIZE];
static volatile uint8_t sampler_param_release[SAMPLE_PARAM_QUEUE_SIZE];
static volatile uint8_t sampler_param_head, sampler_param_tail;
static uint16_t sampler_slot_gain_q15[HATE_TARGET_SAMPLER_SLOTS];
static uint16_t sampler_slot_pan_l_q15[HATE_TARGET_SAMPLER_SLOTS];
static uint16_t sampler_slot_pan_r_q15[HATE_TARGET_SAMPLER_SLOTS];
static uint32_t sampler_slot_step_q16[HATE_TARGET_SAMPLER_SLOTS];
static uint8_t sampler_slot_start[HATE_TARGET_SAMPLER_SLOTS];
static uint8_t sampler_slot_end[HATE_TARGET_SAMPLER_SLOTS];
static uint8_t sampler_slot_mode[HATE_TARGET_SAMPLER_SLOTS];
static uint8_t sampler_slot_attack[HATE_TARGET_SAMPLER_SLOTS];
static uint8_t sampler_slot_release[HATE_TARGET_SAMPLER_SLOTS];
static volatile uint8_t sampler_muted;
static volatile uint8_t sampler_peak_level;
static volatile uint8_t sampler_render_active;
static volatile uint8_t sampler_loading;
static uint8_t sampler_next_voice;

/* FM-1 is single-core: signal fences keep PCM and voice-state accesses on
   the correct side of the volatile ISR/control-task ownership flags. */
static inline __attribute__((always_inline)) void sampler_memory_barrier(void)
{
    atomic_signal_fence(memory_order_seq_cst);
}

static uint32_t noise_next(uint32_t *state)
{
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x ? x : UINT32_C(0x6d2b79f5);
    return *state;
}

/* Preview buckets are refreshed only by init/load, never by the render ISR. */
static void build_preview(uint8_t slot)
{
    uint16_t length = sampler_sample_length[slot];
    for (uint8_t bucket = 0; bucket < 55u; ++bucket) {
        uint16_t first = (uint16_t)(((uint32_t)length * bucket) / 55u);
        uint16_t last = (uint16_t)(((uint32_t)length * (bucket + 1u)) / 55u);
        int16_t low = 32767, high = -32768;
        if (last <= first) last = (uint16_t)(first + 1u);
        if (last > length) last = length;
        for (uint16_t i = first; i < last; ++i) {
            int16_t value = sampler_sample_ram[slot][i];
            if (value < low) low = value;
            if (value > high) high = value;
        }
        sampler_preview_min[slot][bucket] = low;
        sampler_preview_max[slot][bucket] = high;
    }
}

static int16_t clip16(int32_t value)
{
    if (value > 32767) value = 32767;
    if (value < -32768) value = -32768;
    return (int16_t)value;
}

/* Four original factory PCM one-shots are generated outside the render path.
   The fixed RAM slots can later be replaced by a validated sample loader. */
static void generate_factory_samples(void)
{
    static const uint32_t phase_step[4] = {
        0x0B000000u, 0x06000000u, 0x18000000u, 0x0F000000u
    };
    static const uint16_t decay[4] = {11u, 20u, 30u, 24u};
    for (uint8_t slot = 0; slot < HATE_TARGET_SAMPLER_SLOTS; ++slot) {
        uint32_t phase = 0u;
        uint32_t noise = UINT32_C(0x9e3779b9) ^ ((uint32_t)slot * 0x85ebca6bu);
        int32_t previous = 0;
        uint32_t envelope = 32767u;
        for (uint16_t i = 0; i < HATE_TARGET_SAMPLER_MAX_FRAMES; ++i) {
            int32_t sine = sampler_sine[(phase >> 26) & 63u];
            int32_t raw = (int16_t)(noise_next(&noise) >> 16);
            int32_t high = (raw - previous) >> 1;
            int32_t value;
            previous = raw;
            if (slot == 0u) {
                value = (sine * (int32_t)envelope) >> 15;
                phase += phase_step[slot] - (uint32_t)i * 17000u;
            } else if (slot == 1u) {
                value = ((sine * (int32_t)envelope) >> 17) +
                        ((high * (int32_t)envelope) >> 16);
                phase += phase_step[slot];
            } else if (slot == 2u) {
                value = (high * (int32_t)envelope) >> 15;
                phase += phase_step[slot];
            } else {
                uint16_t burst = (uint16_t)(i % 384u);
                value = burst < 64u ? (high * (int32_t)envelope) >> 15 : 0;
                phase += phase_step[slot];
            }
            sampler_sample_ram[slot][i] = clip16(value);
            if (envelope > decay[slot]) envelope -= decay[slot];
            else envelope = 0u;
        }
        sampler_sample_length[slot] = HATE_TARGET_SAMPLER_MAX_FRAMES;
        build_preview(slot);
    }
}

static inline __attribute__((always_inline)) void pan_coefficients(uint8_t pan, uint16_t *left, uint16_t *right)
{
    if (pan <= 64u) {
        *left = 32767u;
        *right = (uint16_t)(((uint32_t)pan * 32767u) / 64u);
    } else {
        *left = (uint16_t)(((uint32_t)(127u - pan) * 32767u) / 63u);
        *right = 32767u;
    }
}

void hate_target_sampler_init(void)
{
    memset(sampler_voices, 0, sizeof(sampler_voices));
    sampler_trigger_head = sampler_trigger_tail = 0u;
    sampler_param_head = sampler_param_tail = 0u;
    sampler_muted = 0u;
    sampler_peak_level = 0u;
    sampler_render_active = 0u;
    sampler_loading = 0u;
    sampler_next_voice = 0u;
    generate_factory_samples();
    for (uint8_t slot = 0; slot < HATE_TARGET_SAMPLER_SLOTS; ++slot) {
        sampler_slot_gain_q15[slot] = 25797u;
        sampler_slot_pan_l_q15[slot] = 32767u;
        sampler_slot_pan_r_q15[slot] = 32767u;
        sampler_slot_step_q16[slot] = 65536u;
        sampler_slot_start[slot] = 0u;
        sampler_slot_end[slot] = 127u;
        sampler_slot_mode[slot] = 0u;
        sampler_slot_attack[slot] = 0u;
        sampler_slot_release[slot] = 0u;
        sampler_slot_attack[slot] = 0u;
        sampler_slot_release[slot] = 0u;
    }
}

int hate_target_sampler_load_sample(uint8_t slot, const int16_t *pcm,
                                    uint16_t frames)
{
    int result = -2;
    if (slot >= HATE_TARGET_SAMPLER_SLOTS || !pcm || frames == 0u ||
        frames > HATE_TARGET_SAMPLER_MAX_FRAMES) return -1;
    if (!sampler_muted) return -3;

    /* Loading and rendering form a single-core interrupt handshake:
       the writer raises loading before checking render_active; the ISR checks
       loading both before and immediately after claiming render ownership.
       Once loading is visible, the ISR returns before reading sample RAM. */
    sampler_loading = 1u;
    sampler_memory_barrier();
    if (!sampler_muted || sampler_render_active) goto unlock;
    for (uint8_t voice = 0; voice < HATE_TARGET_SAMPLER_VOICES; ++voice) {
        if (sampler_voices[voice].active && sampler_voices[voice].slot == slot)
            goto unlock;
    }
    {
        uint8_t tail = sampler_trigger_tail;
        uint8_t head = sampler_trigger_head;
        while (tail != head) {
            if (sampler_trigger_slot[tail] == slot) goto unlock;
            tail = (uint8_t)((tail + 1u) & SAMPLE_QUEUE_MASK);
        }
    }

    memcpy(sampler_sample_ram[slot], pcm, (size_t)frames * sizeof(int16_t));
    if (frames < HATE_TARGET_SAMPLER_MAX_FRAMES)
        memset(&sampler_sample_ram[slot][frames], 0,
               (size_t)(HATE_TARGET_SAMPLER_MAX_FRAMES - frames) * sizeof(int16_t));
    sampler_sample_length[slot] = frames;
    build_preview(slot);
    result = 0;

unlock:
    sampler_memory_barrier();
    sampler_loading = 0u;
    return result;
}

int hate_target_sampler_post_trigger(uint8_t slot, uint8_t velocity)
{
    uint8_t head, next;
    if (slot >= HATE_TARGET_SAMPLER_SLOTS || velocity == 0u || velocity > 127u)
        return -1;
    head = sampler_trigger_head;
    next = (uint8_t)((head + 1u) & SAMPLE_QUEUE_MASK);
    if (next == sampler_trigger_tail) return -2;
    sampler_trigger_slot[head] = slot;
    sampler_trigger_velocity[head] = velocity;
    sampler_trigger_head = next;
    return 0;
}

int hate_target_sampler_post_params(uint8_t slot, uint8_t level,
                                    uint8_t pan, uint8_t pitch, uint8_t start,
                                    uint8_t end, uint8_t mode,
                                    uint8_t attack, uint8_t release)
{
    uint8_t head, next;
    if (slot >= HATE_TARGET_SAMPLER_SLOTS || level > 127u ||
        pan > 127u || pitch > 127u || start > 127u || end > 127u ||
        mode > HATE_TARGET_SAMPLER_MODE_MASK || attack > 127u ||
        release > 127u) return -1;
    head = sampler_param_head;
    next = (uint8_t)((head + 1u) & SAMPLE_PARAM_QUEUE_MASK);
    if (next == sampler_param_tail) return -2;
    sampler_param_slot[head] = slot;
    sampler_param_level[head] = level;
    sampler_param_pan[head] = pan;
    sampler_param_pitch[head] = pitch;
    sampler_param_start[head] = start;
    sampler_param_end[head] = end;
    sampler_param_mode[head] = mode;
    sampler_param_attack[head] = attack;
    sampler_param_release[head] = release;
    sampler_param_attack[head] = attack;
    sampler_param_release[head] = release;
    sampler_param_head = next;
    return 0;
}

void hate_target_sampler_set_muted(uint8_t muted)
{
    sampler_muted = muted ? 1u : 0u;
}

uint16_t hate_target_sampler_slot_length(uint8_t slot)
{
    return slot < HATE_TARGET_SAMPLER_SLOTS ? sampler_sample_length[slot] : 0u;
}

int hate_target_sampler_preview(uint8_t slot, uint8_t bucket,
                                uint8_t buckets, int16_t *minimum,
                                int16_t *maximum)
{
    if (slot >= HATE_TARGET_SAMPLER_SLOTS || buckets != 55u ||
        bucket >= buckets || !minimum || !maximum) return -1;
    if (sampler_sample_length[slot] == 0u) return -1;
    *minimum = sampler_preview_min[slot][bucket];
    *maximum = sampler_preview_max[slot][bucket];
    return 0;
}

static inline __attribute__((always_inline)) void apply_queues(void)
{
    uint8_t tail = sampler_param_tail;
    uint8_t head = sampler_param_head;
    while (tail != head) {
        uint8_t slot = sampler_param_slot[tail];
        if (slot < HATE_TARGET_SAMPLER_SLOTS) {
            uint8_t level = sampler_param_level[tail];
            uint8_t pan = sampler_param_pan[tail];
            uint8_t pitch = sampler_param_pitch[tail];
            uint8_t start = sampler_param_start[tail];
            uint8_t end = sampler_param_end[tail];
            uint8_t mode = sampler_param_mode[tail];
            uint8_t attack = sampler_param_attack[tail];
            uint8_t release = sampler_param_release[tail];
            sampler_slot_gain_q15[slot] = (uint16_t)(((uint32_t)level * 32767u) / 127u);
            pan_coefficients(pan, &sampler_slot_pan_l_q15[slot], &sampler_slot_pan_r_q15[slot]);
            if (pitch <= 64u) {
                uint16_t scaled = (uint16_t)((uint16_t)pitch * 24u);
                uint8_t index = (uint8_t)(scaled / 64u);
                uint8_t fraction = (uint8_t)(scaled % 64u);
                uint32_t a = sampler_pitch_ratio_q16[index];
                uint32_t b = sampler_pitch_ratio_q16[index + (index < 24u ? 1u : 0u)];
                sampler_slot_step_q16[slot] = a + ((b - a) * fraction) / 64u;
            } else {
                uint16_t scaled = (uint16_t)((uint16_t)(pitch - 64u) * 24u);
                uint8_t index = (uint8_t)(24u + scaled / 63u);
                uint8_t fraction = (uint8_t)(scaled % 63u);
                uint32_t a = sampler_pitch_ratio_q16[index];
                uint32_t b = sampler_pitch_ratio_q16[index < 48u ? index + 1u : index];
                sampler_slot_step_q16[slot] = a + ((b - a) * fraction) / 63u;
            }
            sampler_slot_start[slot] = start;
            sampler_slot_end[slot] = end;
            sampler_slot_mode[slot] = mode;
            sampler_slot_attack[slot] = attack;
            sampler_slot_release[slot] = release;
        }
        tail = (uint8_t)((tail + 1u) & SAMPLE_PARAM_QUEUE_MASK);
    }
    sampler_param_tail = tail;
}

static inline __attribute__((always_inline)) void start_voice(uint8_t slot,
                                                               uint8_t velocity)
{
    uint8_t index = sampler_next_voice;
    uint16_t length = sampler_sample_length[slot];
    uint16_t start, end;
    uint8_t mode = sampler_slot_mode[slot];
    sampler_next_voice = (uint8_t)((sampler_next_voice + 1u) % HATE_TARGET_SAMPLER_VOICES);
    if (length == 0u) {
        sampler_voices[index].active = 0u;
        return;
    }
    start = (uint16_t)(((uint32_t)sampler_slot_start[slot] * length) / 127u);
    end = (uint16_t)(((uint32_t)sampler_slot_end[slot] * length) / 127u);
    if (start >= length) start = (uint16_t)(length - 1u);
    if (end <= start) end = (uint16_t)(start + 1u);
    if (end > length) end = length;
    sampler_voices[index].start_frame = start;
    sampler_voices[index].end_frame = end;
    sampler_voices[index].loop = (uint8_t)(mode & HATE_TARGET_SAMPLER_MODE_LOOP);
    sampler_voices[index].reverse = (uint8_t)((mode & HATE_TARGET_SAMPLER_MODE_REVERSE) != 0u);
    sampler_voices[index].step_q16 = (int32_t)sampler_slot_step_q16[slot];
    sampler_voices[index].position_q16 =
        sampler_voices[index].reverse ?
        (int32_t)(((uint32_t)(end - 1u)) << 16) :
        (int32_t)(((uint32_t)start) << 16);
    if (sampler_voices[index].reverse)
        sampler_voices[index].step_q16 = -sampler_voices[index].step_q16;
    {
        uint32_t step = (uint32_t)(sampler_voices[index].step_q16 < 0 ?
                                   -sampler_voices[index].step_q16 :
                                   sampler_voices[index].step_q16);
        uint16_t attack_frames = (uint16_t)(((uint32_t)sampler_slot_attack[slot] *
                                             length) / 127u);
        uint16_t release_frames = (uint16_t)(((uint32_t)sampler_slot_release[slot] *
                                              length) / 127u);
        if (release_frames >= length) release_frames = (uint16_t)(length - 1u);
        sampler_voices[index].attack_gain_q15 = attack_frames ? 0u : 32767u;
        sampler_voices[index].attack_step_q15 = 32767u;
        if (attack_frames) {
            uint32_t ramp_samples = ((uint32_t)attack_frames << 16) / step;
            if (ramp_samples == 0u) ramp_samples = 1u;
            sampler_voices[index].attack_step_q15 =
                (uint16_t)((32767u + ramp_samples - 1u) / ramp_samples);
        }
        sampler_voices[index].release_gain_q15 = 32767u;
        sampler_voices[index].release_step_q15 = 32767u;
        sampler_voices[index].release_frames = release_frames;
        if (release_frames) {
            uint32_t ramp_samples = ((uint32_t)release_frames << 16) / step;
            if (ramp_samples == 0u) ramp_samples = 1u;
            sampler_voices[index].release_step_q15 =
                (uint16_t)((32767u + ramp_samples - 1u) / ramp_samples);
        }
    }
    sampler_voices[index].velocity_gain_q15 =
        (uint16_t)(((uint32_t)velocity * 32767u) / 127u);
    sampler_voices[index].slot = slot;
    sampler_voices[index].active = 1u;
}

static inline __attribute__((always_inline)) int32_t sample_voice(sampler_voice *voice)
{
    int32_t start_q16 = (int32_t)((uint32_t)voice->start_frame << 16);
    int32_t end_q16 = (int32_t)((uint32_t)voice->end_frame << 16);
    int32_t position = voice->position_q16;
    uint16_t index, next;
    uint32_t fraction;
    int32_t a, b, sample;
    if (!voice->active) return 0;

    index = (uint16_t)(position >> 16);
    /* Positions are absolute sample coordinates in both directions.
       Fractional positions always interpolate toward the next higher frame;
       reverse changes the position step, not the interpolation neighbour. */
    next = index + 1u < voice->end_frame ? (uint16_t)(index + 1u) :
           (voice->loop ? voice->start_frame : index);
    fraction = (uint32_t)position & 0xFFFFu;
    a = sampler_sample_ram[voice->slot][index];
    b = sampler_sample_ram[voice->slot][next];
    sample = a + (((b - a) * (int32_t)(fraction >> 8)) >> 8);
    sample = (sample * voice->velocity_gain_q15) >> 15;
    /* Slot level is live: master/track/slot gain changes affect ringing voices. */
    sample = (sample * sampler_slot_gain_q15[voice->slot]) >> 15;

    /* Precomputed per-trigger ramps: the sample loop does no division. */
    sample = (sample * voice->attack_gain_q15) >> 15;
    if (!voice->loop && voice->release_frames) {
        uint32_t total_progress = (uint32_t)(voice->end_frame - voice->start_frame - 1u);
        uint32_t progress = voice->reverse ?
            (uint32_t)(voice->end_frame - 1u - index) :
            (uint32_t)(index - voice->start_frame);
        uint32_t remaining = total_progress > progress ?
                            total_progress - progress : 0u;
        if (remaining < voice->release_frames) {
            if (voice->release_gain_q15 > voice->release_step_q15)
                voice->release_gain_q15 =
                    (uint16_t)(voice->release_gain_q15 - voice->release_step_q15);
            else
                voice->release_gain_q15 = 0u;
            sample = (sample * voice->release_gain_q15) >> 15;
        }
    }
    if (voice->attack_gain_q15 < 32767u) {
        uint32_t next_gain = (uint32_t)voice->attack_gain_q15 +
                             voice->attack_step_q15;
        voice->attack_gain_q15 = (uint16_t)(next_gain > 32767u ? 32767u : next_gain);
    }

    /* Loop wrap correction is bounded by the 4x playback ceiling. */
    if (voice->reverse) {
        voice->position_q16 += voice->step_q16;
        if (voice->position_q16 < start_q16) {
            if (voice->loop) {
                int32_t span_q16 = end_q16 - start_q16;
                uint8_t wraps = 0u;
                do {
                    voice->position_q16 += span_q16;
                    ++wraps;
                } while (voice->position_q16 < start_q16 && wraps < 4u);
                if (voice->position_q16 < start_q16)
                    voice->position_q16 = end_q16 - 65536;
            } else {
                voice->active = 0u;
            }
        }
    } else {
        voice->position_q16 += voice->step_q16;
        if (voice->position_q16 >= end_q16) {
            if (voice->loop) {
                int32_t span_q16 = end_q16 - start_q16;
                uint8_t wraps = 0u;
                do {
                    voice->position_q16 -= span_q16;
                    ++wraps;
                } while (voice->position_q16 >= end_q16 && wraps < 4u);
                if (voice->position_q16 >= end_q16)
                    voice->position_q16 = start_q16;
            } else {
                voice->active = 0u;
            }
        }
    }
    return sample;
}

FM1_AUDIO_CODE int hate_target_sampler_render(int32_t *stereo_q23,
                                               unsigned frames,
                                               uint8_t running)
{
    uint32_t block_peak = 0u;
    if (!stereo_q23 || frames > HATE_TARGET_SAMPLER_BLOCK_FRAMES) return -1;
    sampler_memory_barrier();
    if (sampler_loading) {
        sampler_peak_level = 0u;
        return 0;
    }
    sampler_render_active = 1u;
    sampler_memory_barrier();
    if (sampler_loading) {
        sampler_peak_level = 0u;
        sampler_memory_barrier();
        sampler_render_active = 0u;
        return 0;
    }
    apply_queues();
    /* Whole-track mute and STOP discard queued hits and terminate one-shots;
       no residual sample tail is allowed to leak into the next transport state. */
    if (sampler_muted || !running) {
        sampler_peak_level = 0u;
        sampler_trigger_tail = sampler_trigger_head;
        for (uint8_t voice = 0; voice < HATE_TARGET_SAMPLER_VOICES; ++voice)
            sampler_voices[voice].active = 0u;
        sampler_memory_barrier();
        sampler_render_active = 0u;
        return 0;
    }
    {
        uint8_t tail = sampler_trigger_tail;
        uint8_t head = sampler_trigger_head;
        while (tail != head) {
            uint8_t slot = sampler_trigger_slot[tail];
            uint8_t velocity = sampler_trigger_velocity[tail];
            tail = (uint8_t)((tail + 1u) & SAMPLE_QUEUE_MASK);
            if (slot < HATE_TARGET_SAMPLER_SLOTS && velocity)
                start_voice(slot, velocity);
        }
        sampler_trigger_tail = tail;
    }
    for (unsigned frame = 0; frame < frames; ++frame) {
        int32_t left = 0, right = 0;
        for (uint8_t voice = 0; voice < HATE_TARGET_SAMPLER_VOICES; ++voice) {
            int32_t sample = sample_voice(&sampler_voices[voice]);
            uint8_t slot = sampler_voices[voice].slot;
            left += (sample * sampler_slot_pan_l_q15[slot]) >> 15;
            right += (sample * sampler_slot_pan_r_q15[slot]) >> 15;
        }
        {
            uint32_t left_peak = (uint32_t)(left < 0 ? -(int64_t)left : left) << 8;
            uint32_t right_peak = (uint32_t)(right < 0 ? -(int64_t)right : right) << 8;
            if (left_peak > 8388607u) left_peak = 8388607u;
            if (right_peak > 8388607u) right_peak = 8388607u;
            if (left_peak > block_peak) block_peak = left_peak;
            if (right_peak > block_peak) block_peak = right_peak;
        }
        left = (left * 256) + stereo_q23[frame * 2u];
        right = (right * 256) + stereo_q23[frame * 2u + 1u];
        if (left > 8388607) left = 8388607;
        if (left < -8388608) left = -8388608;
        if (right > 8388607) right = 8388607;
        if (right < -8388608) right = -8388608;
        stereo_q23[frame * 2u] = left;
        stereo_q23[frame * 2u + 1u] = right;
    }
    {
        uint8_t level = (uint8_t)(block_peak >> 16);
        if (level > sampler_peak_level) sampler_peak_level = level;
        else if (sampler_peak_level) sampler_peak_level--;
    }
    sampler_memory_barrier();
    sampler_render_active = 0u;
    return 0;
}

uint8_t hate_target_sampler_peak_level(void)
{
    return sampler_peak_level;
}
