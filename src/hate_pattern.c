#include "hate_pattern.h"
#include <string.h>

typedef int (*pattern_emit_fn)(void *context, const hate_event *event);

static int valid_clip(const hate_pattern_store *store, uint8_t track, uint8_t slot)
{
    return store && track < HATE_PATTERN_TRACKS && slot < HATE_PATTERN_SLOTS;
}

static uint32_t mix32(uint32_t x)
{
    x ^= x >> 16;
    x *= UINT32_C(0x7feb352d);
    x ^= x >> 15;
    x *= UINT32_C(0x846ca68b);
    x ^= x >> 16;
    return x;
}

static uint8_t bit_count12(uint16_t mask)
{
    uint8_t count = 0u;
    for (uint8_t bit = 0; bit < HATE_PATTERN_DRUM_VOICES; ++bit)
        if (mask & (uint16_t)(1u << bit)) count++;
    return count;
}

static void clear_drum_data(hate_pattern_store *store, uint8_t slot, uint8_t step)
{
    store->drum_masked_steps[slot] &= ~(UINT64_C(1) << step);
    store->drum_velocity[slot][step] = 0u;
    store->drum_probability[slot][step] = 0u;
}

void hate_pattern_init(hate_pattern_store *store)
{
    if (!store) return;
    memset(store, 0, sizeof(*store));
    for (uint8_t track = 0; track < HATE_PATTERN_TRACKS; ++track) {
        for (uint8_t slot = 0; slot < HATE_PATTERN_SLOTS; ++slot) {
            store->clip[track][slot].length = 16u;
            store->clip[track][slot].gate = 50u;
            for (uint8_t step = 0; step < HATE_PATTERN_STEPS; ++step)
                store->clip[track][slot].step[step].note = HATE_PATTERN_EMPTY;
        }
    }
}

int hate_pattern_set_length(hate_pattern_store *store, uint8_t track,
                            uint8_t slot, uint8_t length)
{
    if (!valid_clip(store, track, slot) || !length ||
        length > HATE_PATTERN_STEPS) return -1;
    store->clip[track][slot].length = length;
    return 0;
}

int hate_pattern_set_swing(hate_pattern_store *store, uint8_t track,
                           uint8_t slot, uint8_t swing)
{
    if (!valid_clip(store, track, slot) || swing > 100u) return -1;
    store->clip[track][slot].swing = swing;
    return 0;
}

int hate_pattern_set_seed(hate_pattern_store *store, uint8_t track,
                          uint8_t slot, uint16_t seed)
{
    if (!valid_clip(store, track, slot)) return -1;
    store->clip[track][slot].seed = seed;
    return 0;
}

int hate_pattern_set_mode(hate_pattern_store *store, uint8_t track,
                          uint8_t slot, uint8_t mode)
{
    if (!valid_clip(store, track, slot)) return -1;
    store->clip[track][slot].mode = mode;
    return 0;
}

int hate_pattern_set_gate(hate_pattern_store *store, uint8_t track,
                          uint8_t slot, uint8_t gate_percent)
{
    if (!valid_clip(store, track, slot) || !gate_percent || gate_percent > 100u)
        return -1;
    store->clip[track][slot].gate = gate_percent;
    return 0;
}

int hate_pattern_set_step(hate_pattern_store *store, uint8_t track,
                          uint8_t slot, uint8_t step, uint8_t note,
                          uint8_t velocity, uint8_t probability, uint8_t flags)
{
    hate_pattern_step *dst;
    if (!valid_clip(store, track, slot) || step >= HATE_PATTERN_STEPS ||
        note > 127u || velocity > 127u || probability > 100u ||
        (flags & (uint8_t)~(HATE_STEP_ACCENT | HATE_STEP_SLIDE))) return -1;

    dst = &store->clip[track][slot].step[step];
    dst->note = note;
    dst->velocity_accent = (uint8_t)(velocity |
        ((flags & HATE_STEP_ACCENT) ? 0x80u : 0u));
    dst->chance_slide = (uint8_t)(probability |
        ((flags & HATE_STEP_SLIDE) ? 0x80u : 0u));
    if (track == HATE_DRUM) clear_drum_data(store, slot, step);
    return 0;
}

int hate_pattern_clear_drum_step(hate_pattern_store *store, uint8_t slot,
                                 uint8_t step)
{
    if (!store || slot >= HATE_PATTERN_SLOTS || step >= HATE_PATTERN_STEPS)
        return -1;
    store->clip[HATE_DRUM][slot].step[step].note = HATE_PATTERN_EMPTY;
    store->clip[HATE_DRUM][slot].step[step].velocity_accent = 0u;
    store->clip[HATE_DRUM][slot].step[step].chance_slide = 0u;
    clear_drum_data(store, slot, step);
    return 0;
}

int hate_pattern_set_drum_step(hate_pattern_store *store, uint8_t slot,
                               uint8_t step, uint16_t voice_mask,
                               uint16_t accent_mask, uint8_t velocity,
                               uint8_t probability)
{
    if (!store || slot >= HATE_PATTERN_SLOTS || step >= HATE_PATTERN_STEPS ||
        (voice_mask & (uint16_t)~HATE_PATTERN_DRUM_MASK) ||
        (accent_mask & (uint16_t)~voice_mask) || velocity > 127u ||
        probability > 100u ||
        bit_count12(voice_mask) > HATE_PATTERN_DRUM_MAX_HITS_PER_STEP ||
        (voice_mask && !velocity)) return -1;

    {
        hate_pattern_step *packed = &store->clip[HATE_DRUM][slot].step[step];
        packed->note = (uint8_t)voice_mask;
        packed->velocity_accent = (uint8_t)(((voice_mask >> 8) & 0x0Fu) |
                                             ((accent_mask & 0x0Fu) << 4));
        packed->chance_slide = (uint8_t)(accent_mask >> 4);
    }
    store->drum_masked_steps[slot] |= UINT64_C(1) << step;
    store->drum_velocity[slot][step] = voice_mask ? velocity : 0u;
    store->drum_probability[slot][step] = voice_mask ? probability : 0u;
    return 0;
}

int hate_pattern_clear_step(hate_pattern_store *store, uint8_t track,
                            uint8_t slot, uint8_t step)
{
    hate_pattern_step *dst;
    if (!valid_clip(store, track, slot) || step >= HATE_PATTERN_STEPS)
        return -1;
    dst = &store->clip[track][slot].step[step];
    dst->note = HATE_PATTERN_EMPTY;
    dst->velocity_accent = 0u;
    dst->chance_slide = 0u;
    if (track == HATE_DRUM) clear_drum_data(store, slot, step);
    return 0;
}

static int walk_cycle(const hate_pattern_store *store, uint8_t track,
                      uint8_t slot, uint32_t cycle_index, uint64_t first_tick,
                      uint32_t ticks_per_step, uint64_t scheduler_now,
                      pattern_emit_fn emit, void *context)
{
    const hate_pattern_clip *clip = &store->clip[track][slot];
    if (!clip->length || clip->length > HATE_PATTERN_STEPS ||
        clip->swing > 100u || !clip->gate || clip->gate > 100u) return -1;

    for (uint32_t i = 0; i < clip->length; ++i) {
        uint64_t offset, event_tick;
        uint32_t random_value;
        uint8_t velocity, probability;

        if (i > (UINT64_MAX - first_tick) / ticks_per_step) return -1;
        offset = (uint64_t)i * ticks_per_step;
        if ((i & 1u) && clip->swing) {
            uint64_t swing = ((uint64_t)ticks_per_step * clip->swing) / 200u;
            if (offset > UINT64_MAX - swing) return -1;
            offset += swing;
        }
        if (first_tick > UINT64_MAX - offset) return -1;
        event_tick = first_tick + offset;
        if (event_tick < scheduler_now) return -1;
        random_value = mix32(((uint32_t)clip->seed << 16) ^
            (cycle_index * UINT32_C(0x9e3779b9)) ^ i);

        if (track == HATE_DRUM &&
            (store->drum_masked_steps[slot] & (UINT64_C(1) << i))) {
            const hate_pattern_step *packed = &clip->step[i];
            uint16_t mask = (uint16_t)packed->note |
                (uint16_t)((packed->velocity_accent & 0x0Fu) << 8);
            uint16_t accents = (uint16_t)((packed->velocity_accent >> 4) & 0x0Fu) |
                (uint16_t)((uint16_t)packed->chance_slide << 4);
            velocity = store->drum_velocity[slot][i];
            probability = store->drum_probability[slot][i];
            if (!mask) continue;
            if ((mask & (uint16_t)~HATE_PATTERN_DRUM_MASK) ||
                (accents & (uint16_t)~mask) ||
                bit_count12(mask) > HATE_PATTERN_DRUM_MAX_HITS_PER_STEP ||
                !velocity || velocity > 127u || probability > 100u) return -1;
            if ((random_value % 100u) >= probability) continue;
            for (uint8_t voice = 0; voice < HATE_PATTERN_DRUM_VOICES; ++voice) {
                uint16_t bit = (uint16_t)(1u << voice);
                hate_event event;
                if (!(mask & bit)) continue;
                event = (hate_event){
                    event_tick, HATE_DRUM, HATE_TRIGGER, voice, velocity,
                    (accents & bit) ? HATE_EVENT_ACCENT : 0u, 0u
                };
                if (emit(context, &event) < 0) return -1;
            }
            continue;
        }

        /* Legacy single-voice DRUM steps remain readable for old patterns. */
        {
            const hate_pattern_step *step = &clip->step[i];
            uint8_t flags = 0u;
            uint16_t gate_ticks = 0u;
            hate_event event;
            if (step->note == HATE_PATTERN_EMPTY) continue;
            velocity = (uint8_t)(step->velocity_accent & 0x7Fu);
            probability = (uint8_t)(step->chance_slide & 0x7Fu);
            if (!velocity || probability > 100u) return -1;
            if ((random_value % 100u) >= probability) continue;
            if (step->velocity_accent & 0x80u) flags |= HATE_EVENT_ACCENT;
            if (step->chance_slide & 0x80u) flags |= HATE_EVENT_SLIDE;
            if (track != HATE_DRUM) {
                uint64_t gate = ((uint64_t)ticks_per_step * clip->gate) / 100u;
                if (!gate) gate = 1u;
                if (gate > UINT16_MAX) return -1;
                gate_ticks = (uint16_t)gate;
            }
            event = (hate_event){
                event_tick, track,
                track == HATE_DRUM ? HATE_TRIGGER : HATE_NOTE_ON,
                step->note, velocity, flags, gate_ticks
            };
            if (emit(context, &event) < 0) return -1;
        }
    }
    return 0;
}

static int count_event(void *context, const hate_event *event)
{
    size_t *count = (size_t *)context;
    (void)event;
    (*count)++;
    return 0;
}

static int schedule_event(void *context, const hate_event *event)
{
    return hate_schedule((hate_scheduler *)context, event);
}

int hate_pattern_schedule_cycle(const hate_pattern_store *store, uint8_t track,
                                uint8_t slot, uint32_t cycle_index,
                                uint64_t first_tick, uint32_t ticks_per_step,
                                hate_scheduler *scheduler)
{
    size_t count = 0u;
    if (!valid_clip(store, track, slot) || !scheduler || !ticks_per_step)
        return -1;
    if (scheduler->count > HATE_EVENT_CAPACITY ||
        walk_cycle(store, track, slot, cycle_index, first_tick, ticks_per_step,
                   scheduler->now, count_event, &count) < 0) {
        scheduler->rejected++;
        return -1;
    }
    if (count > HATE_EVENT_CAPACITY - scheduler->count) {
        scheduler->overflowed++;
        return -2;
    }
    /* The validation/count pass plus single scheduler ownership makes this
       second pass failure-free without a multi-kilobyte stack event array. */
    if (walk_cycle(store, track, slot, cycle_index, first_tick, ticks_per_step,
                   scheduler->now, schedule_event, scheduler) < 0) {
        scheduler->rejected++;
        return -1;
    }
    return 0;
}

uint32_t hate_pattern_store_bytes(void)
{
    return (uint32_t)sizeof(hate_pattern_store);
}
