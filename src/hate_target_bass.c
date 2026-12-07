#include "fm1.h"
#include "hate_target_bass.h"
#include <string.h>

#ifndef FM1_AUDIO_DATA
#define FM1_AUDIO_DATA
#endif

#define EVENT_QUEUE_SIZE 32u
#define EVENT_QUEUE_MASK 31u
#define PARAM_QUEUE_SIZE 8u
#define PARAM_QUEUE_MASK 7u
#define MAX_PHASE_STEP 944892805u /* 0.22 * 2^32 at 44.1 kHz */
#define GLIDE_SAMPLES 1985u

typedef struct {
    uint8_t kind, note, velocity, flags;
} bass_event;

typedef struct {
    uint32_t phase[2];
    uint32_t increment[2];
    uint32_t glide_target;
    int32_t glide_step;
    uint16_t glide_left;
    int32_t filter_low, filter_band;
    uint16_t envelope, velocity_gain;
    uint8_t gate, active;
} bass_state;

const uint32_t hate_target_pitch_increment[128] FM1_AUDIO_DATA = {
    796254u, 843601u, 893765u, 946911u, 1003217u, 1062871u, 1126073u, 1193033u,
    1263974u, 1339134u, 1418763u, 1503127u, 1592507u, 1687203u, 1787529u, 1893821u,
    2006434u, 2125742u, 2252146u, 2386065u, 2527948u, 2678268u, 2837526u, 3006254u,
    3185015u, 3374406u, 3575058u, 3787642u, 4012867u, 4251485u, 4504291u, 4772130u,
    5055896u, 5356535u, 5675051u, 6012507u, 6370030u, 6748811u, 7150117u, 7575285u,
    8025735u, 8502970u, 9008582u, 9544261u, 10111792u, 10713070u, 11350103u, 12025015u,
    12740059u, 13497623u, 14300233u, 15150569u, 16051469u, 17005939u, 18017165u, 19088521u,
    20223584u, 21426141u, 22700205u, 24050030u, 25480119u, 26995246u, 28600467u, 30301139u,
    32102938u, 34011878u, 36034330u, 38177043u, 40447168u, 42852281u, 45400411u, 48100060u,
    50960238u, 53990491u, 57200933u, 60602278u, 64205876u, 68023757u, 72068660u, 76354085u,
    80894335u, 85704563u, 90800821u, 96200119u, 101920476u, 107980983u, 114401866u, 121204555u,
    128411753u, 136047513u, 144137319u, 152708170u, 161788671u, 171409126u, 181601643u, 192400238u,
    203840952u, 215961966u, 228803732u, 242409110u, 256823506u, 272095026u, 288274639u, 305416341u,
    323577341u, 342818251u, 363203285u, 384800477u, 407681904u, 431923931u, 457607465u, 484818220u,
    513647012u, 544190053u, 576549277u, 610832681u, 647154683u, 685636503u, 726406571u, 769600953u,
    815363807u, 863847862u, 915214929u, 944892805u, 944892805u, 944892805u, 944892805u, 944892805u
};

static volatile bass_event event_queue[EVENT_QUEUE_SIZE];
static volatile uint8_t event_head, event_tail;
static volatile hate_target_bass_params param_queue[PARAM_QUEUE_SIZE];
static volatile uint8_t bass_param_head, bass_param_tail;
static bass_state bass;
static hate_target_bass_params params;
static uint16_t cutoff_q15, resonance_q15, drive_q15, level_q15;
static uint16_t pan_left_q15, pan_right_q15;
static uint16_t env_decay, accent_q15, sub_mix_q15;
static volatile uint8_t bass_muted;
static volatile uint8_t bass_peak_level;

static uint32_t clamp_increment(uint32_t value)
{
    if (value > MAX_PHASE_STEP) value = MAX_PHASE_STEP;
    if (value < 1u) value = 1u;
    return value;
}

/* Tune and detune ratios are 1 +/- N/256. Splitting the multiply before
   scaling keeps pitch setup in 32-bit arithmetic on the PI32v2 core. */
static uint32_t tuned_increment(uint8_t note)
{
    uint32_t base = hate_target_pitch_increment[note];
    int32_t delta = (int32_t)params.tune - 64;
    uint32_t adjustment = (base >> 8) * (uint32_t)(delta < 0 ? -delta : delta);
    return clamp_increment(delta < 0 ? base - adjustment : base + adjustment);
}

static uint32_t detuned_increment(uint32_t base)
{
    uint32_t adjustment = (base >> 8) * params.detune;
    return clamp_increment(base + adjustment);
}

static inline __attribute__((always_inline)) uint16_t sqrt_u32(uint32_t value)
{
    uint32_t remainder = value, root = 0u, bit = 1u << 30;
    while (bit > remainder) bit >>= 2;
    while (bit != 0u) {
        if (remainder >= root + bit) {
            remainder -= root + bit;
            root = (root >> 1) + bit;
        } else root >>= 1;
        bit >>= 2;
    }
    return (uint16_t)root;
}

static void derive_params(void)
{
    cutoff_q15 = (uint16_t)(700u + (uint32_t)params.cutoff * 190u);
    if (cutoff_q15 > 24800u) cutoff_q15 = 24800u;
    resonance_q15 = (uint16_t)(32767u - (uint32_t)params.resonance * 220u);
    drive_q15 = (uint16_t)(32768u + (uint32_t)params.drive * 192u);
    level_q15 = (uint16_t)(((uint32_t)params.level * 32767u) / 127u);
    env_decay = (uint16_t)(1u + (uint32_t)params.decay * 2u);
    accent_q15 = (uint16_t)(32768u + (uint32_t)params.accent * 128u);
    sub_mix_q15 = (uint16_t)(((uint32_t)params.sub_mix * 32767u) / 127u);
    pan_left_q15 = sqrt_u32((((uint32_t)(127u - params.pan) * 32767u) / 127u) * 32767u);
    pan_right_q15 = sqrt_u32((((uint32_t)params.pan * 32767u) / 127u) * 32767u);
}

void hate_target_bass_init(void)
{
    memset(&bass, 0, sizeof(bass));
    event_head = event_tail = 0u;
    bass_param_head = bass_param_tail = 0u;
    bass_muted = 0u;
    bass_peak_level = 0u;
    params.mode = HATE_TARGET_BASS_ACID;
    params.wave = HATE_TARGET_BASS_SAW;
    params.tune = 64u;
    params.cutoff = 76u;
    params.resonance = 38u;
    params.env_amount = 72u;
    params.decay = 62u;
    params.accent = 82u;
    params.drive = 18u;
    params.detune = 42u;
    params.level = 100u;
    params.sub_mix = 28u;
    params.pan = 64u;
    derive_params();
}

int hate_target_bass_post_note_on(uint8_t note, uint8_t velocity,
                                  uint8_t slide, uint8_t accent)
{
    uint8_t head, next;
    if (note > 127u || velocity == 0u || velocity > 127u ||
        slide > 1u || accent > 1u) return -1;
    head = event_head;
    next = (uint8_t)((head + 1u) & EVENT_QUEUE_MASK);
    if (next == event_tail) return -2;
    event_queue[head].kind = 1u;
    event_queue[head].note = note;
    event_queue[head].velocity = velocity;
    event_queue[head].flags = (uint8_t)(slide | (accent << 1));
    event_head = next;
    return 0;
}

int hate_target_bass_post_note_off(void)
{
    uint8_t head, next;
    head = event_head;
    next = (uint8_t)((head + 1u) & EVENT_QUEUE_MASK);
    if (next == event_tail) return -2;
    event_queue[head].kind = 2u;
    event_queue[head].note = 0u;
    event_queue[head].velocity = 0u;
    event_queue[head].flags = 0u;
    event_head = next;
    return 0;
}

int hate_target_bass_post_params(const hate_target_bass_params *p)
{
    uint8_t head, next;
    if (!p || p->mode > HATE_TARGET_BASS_REESE ||
        p->wave > HATE_TARGET_BASS_TRIANGLE || p->tune > 127u ||
        p->cutoff > 127u || p->resonance > 127u || p->env_amount > 127u ||
        p->decay > 127u || p->accent > 127u || p->drive > 127u ||
        p->detune > 127u || p->level > 127u || p->sub_mix > 127u ||
        p->pan > 127u)
        return -1;
    head = bass_param_head;
    next = (uint8_t)((head + 1u) & PARAM_QUEUE_MASK);
    if (next == bass_param_tail) return -2;
    param_queue[head].mode = p->mode;
    param_queue[head].wave = p->wave;
    param_queue[head].tune = p->tune;
    param_queue[head].cutoff = p->cutoff;
    param_queue[head].resonance = p->resonance;
    param_queue[head].env_amount = p->env_amount;
    param_queue[head].decay = p->decay;
    param_queue[head].accent = p->accent;
    param_queue[head].drive = p->drive;
    param_queue[head].detune = p->detune;
    param_queue[head].level = p->level;
    param_queue[head].sub_mix = p->sub_mix;
    param_queue[head].pan = p->pan;
    bass_param_head = next;
    return 0;
}

void hate_target_bass_set_muted(uint8_t muted)
{
    bass_muted = muted ? 1u : 0u;
}

static void set_increment_pair(uint32_t base)
{
    bass.increment[0] = base;
    if (params.mode == HATE_TARGET_BASS_SUB)
        bass.increment[1] = base >> 1;
    else if (params.mode == HATE_TARGET_BASS_REESE)
        bass.increment[1] = detuned_increment(base);
    else
        bass.increment[1] = base;
}

static void start_note(uint8_t note, uint8_t velocity, uint8_t slide, uint8_t accent)
{
    uint32_t target = tuned_increment(note);
    if (!slide || !bass.active) {
        bass.phase[0] = bass.phase[1] = 0u;
        bass.increment[0] = target;
        set_increment_pair(target);
        bass.glide_left = 0u;
        bass.glide_step = 0;
        bass.glide_target = target;
        bass.filter_low = bass.filter_band = 0;
        bass.envelope = 32767u;
    } else {
        int32_t delta = (int32_t)target - (int32_t)bass.increment[0];
        bass.glide_target = target;
        bass.glide_left = GLIDE_SAMPLES;
        bass.glide_step = (int32_t)(delta / (int32_t)GLIDE_SAMPLES);
        if (params.mode == HATE_TARGET_BASS_SUB)
            bass.increment[1] = target >> 1;
        else if (params.mode == HATE_TARGET_BASS_REESE)
            bass.increment[1] = detuned_increment(target);
        else
            bass.increment[1] = target;
    }
    bass.velocity_gain = (uint16_t)(((uint32_t)velocity * 32767u) / 127u);
    if (accent) bass.velocity_gain = (uint16_t)(((uint32_t)bass.velocity_gain *
        accent_q15) >> 15);
    bass.gate = 1u;
    bass.active = 1u;
}

static inline __attribute__((always_inline)) int32_t osc_saw(uint32_t phase)
{
    return (int32_t)(phase >> 16) - 32768;
}

static inline __attribute__((always_inline)) int32_t osc_square(uint32_t phase)
{
    return (phase & 0x80000000u) ? -32767 : 32767;
}

static inline __attribute__((always_inline)) int32_t osc_triangle(uint32_t phase)
{
    uint16_t p = (uint16_t)(phase >> 16);
    return p < 32768u ? -32768 + (int32_t)p * 2 :
                        98303 - (int32_t)p * 2;
}

static inline __attribute__((always_inline)) int32_t clip16(int32_t x)
{
    if (x > 32767) return 32767;
    if (x < -32768) return -32768;
    return x;
}

static void apply_queues(uint8_t running)
{
    uint8_t tail = bass_param_tail, head = bass_param_head;
    while (tail != head) {
        params.mode = param_queue[tail].mode;
        params.wave = param_queue[tail].wave;
        params.tune = param_queue[tail].tune;
        params.cutoff = param_queue[tail].cutoff;
        params.resonance = param_queue[tail].resonance;
        params.env_amount = param_queue[tail].env_amount;
        params.decay = param_queue[tail].decay;
        params.accent = param_queue[tail].accent;
        params.drive = param_queue[tail].drive;
        params.detune = param_queue[tail].detune;
        params.level = param_queue[tail].level;
        params.sub_mix = param_queue[tail].sub_mix;
        params.pan = param_queue[tail].pan;
        derive_params();
        tail = (uint8_t)((tail + 1u) & PARAM_QUEUE_MASK);
    }
    bass_param_tail = tail;

    if (bass_muted) {
        event_tail = event_head;
        bass.gate = 0u;
        bass.active = 0u;
        bass.envelope = 0u;
        bass.filter_low = 0;
        bass.filter_band = 0;
        return;
    }
    if (!running) {
        event_tail = event_head;
        bass.gate = 0u;
        return;
    }
    tail = event_tail;
    head = event_head;
    while (tail != head) {
        uint8_t kind = event_queue[tail].kind;
        uint8_t note = event_queue[tail].note;
        uint8_t velocity = event_queue[tail].velocity;
        uint8_t flags = event_queue[tail].flags;
        tail = (uint8_t)((tail + 1u) & EVENT_QUEUE_MASK);
        if (kind == 1u)
            start_note(note, velocity, flags & 1u, (flags >> 1) & 1u);
        else if (kind == 2u)
            bass.gate = 0u;
    }
    event_tail = tail;
}

FM1_AUDIO_CODE int hate_target_bass_render(int32_t *stereo_q23,
                                            unsigned frames, uint8_t running)
{
    uint32_t block_peak = 0u;
    if (!stereo_q23 || frames > HATE_TARGET_BASS_MAX_FRAMES) return -1;
    apply_queues(running);

    for (unsigned frame = 0; frame < frames; ++frame) {
        int32_t source, input, high, band, low, env_mod, sample;
        uint32_t inc0, inc1;
        if (!bass.active) continue;

        inc0 = bass.increment[0];
        inc1 = bass.increment[1];
        if (params.mode == HATE_TARGET_BASS_SUB) {
            int32_t tri0 = osc_triangle(bass.phase[0]);
            int32_t tri1 = osc_triangle(bass.phase[1]);
            source = (tri0 * (32767 - (int32_t)sub_mix_q15) +
                      tri1 * (int32_t)sub_mix_q15) >> 15;
        } else if (params.mode == HATE_TARGET_BASS_REESE) {
            source = (osc_saw(bass.phase[0]) + osc_saw(bass.phase[1])) / 2;
        } else if (params.wave == HATE_TARGET_BASS_SQUARE) {
            source = osc_square(bass.phase[0]);
        } else if (params.wave == HATE_TARGET_BASS_TRIANGLE) {
            source = osc_triangle(bass.phase[0]);
        } else {
            source = osc_saw(bass.phase[0]);
        }

        bass.phase[0] += inc0;
        bass.phase[1] += inc1;
        if (bass.glide_left) {
            int32_t next = (int32_t)bass.increment[0] + bass.glide_step;
            bass.increment[0] = next < 1 ? 1u : (uint32_t)next;
            if (--bass.glide_left == 0u) bass.increment[0] = bass.glide_target;
            set_increment_pair(bass.increment[0]);
        }

        if (bass.gate) {
            uint16_t sustain = (uint16_t)(9000u +
                ((uint32_t)params.env_amount * 90u));
            if (bass.envelope > sustain + env_decay)
                bass.envelope = (uint16_t)(bass.envelope - env_decay);
            else
                bass.envelope = sustain;
        } else if (bass.envelope > 8u) {
            bass.envelope = (uint16_t)(bass.envelope - 8u);
        } else {
            bass.envelope = 0u;
            bass.active = 0u;
            bass.filter_low = bass.filter_band = 0;
            continue;
        }

        input = (source * (int32_t)drive_q15) >> 15;
        input = clip16(input);
        env_mod = (int32_t)(((uint32_t)bass.envelope * params.env_amount) / 127u);
        {
            uint32_t f = cutoff_q15 + ((uint32_t)env_mod >> 3);
            if (f > 27000u) f = 27000u;
            high = clip16(input - bass.filter_low -
                   ((int32_t)resonance_q15 * bass.filter_band >> 15));
            band = bass.filter_band + ((int32_t)f * high >> 15);
            low = bass.filter_low + ((int32_t)f * band >> 15);
        }
        bass.filter_band = clip16(band);
        bass.filter_low = clip16(low);
        sample = (bass.filter_low * (int32_t)bass.envelope) >> 15;
        sample = (sample * (int32_t)bass.velocity_gain) >> 15;
        sample = (sample * (int32_t)level_q15) >> 15;
        if (sample > 32767) sample = 32767;
        if (sample < -32768) sample = -32768;

        {
            int32_t left_sample = (sample * (int32_t)pan_left_q15) >> 15;
            int32_t right_sample = (sample * (int32_t)pan_right_q15) >> 15;
            uint32_t left_peak = (uint32_t)(left_sample < 0 ? -left_sample : left_sample) << 8;
            uint32_t right_peak = (uint32_t)(right_sample < 0 ? -right_sample : right_sample) << 8;
            int32_t left = stereo_q23[frame * 2u] + left_sample * 256;
            if (left_peak > block_peak) block_peak = left_peak;
            if (right_peak > block_peak) block_peak = right_peak;
            int32_t right = stereo_q23[frame * 2u + 1u] + right_sample * 256;
            if (left > 8388607) left = 8388607;
            if (left < -8388608) left = -8388608;
            if (right > 8388607) right = 8388607;
            if (right < -8388608) right = -8388608;
            stereo_q23[frame * 2u] = left;
            stereo_q23[frame * 2u + 1u] = right;
        }
    }
    {
        uint8_t level = (uint8_t)(block_peak >> 16);
        if (level > bass_peak_level) bass_peak_level = level;
        else if (bass_peak_level) bass_peak_level--;
    }
    return 0;
}

uint8_t hate_target_bass_peak_level(void)
{
    return bass_peak_level;
}

uint8_t hate_target_bass_is_active(void)
{
    return bass.active;
}
