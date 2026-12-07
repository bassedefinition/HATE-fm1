#include "hate_audio.h"
#include <math.h>
#include <stdatomic.h>
#include <string.h>

static float clampf(float value, float low, float high)
{
    return value < low ? low : (value > high ? high : value);
}

static float soft_clip(float value)
{
    return value / (1.0f + 0.25f * fabsf(value));
}

static int32_t to_q23(float value)
{
    int32_t sample;
    value = clampf(value, -1.0f, 1.0f);
    sample = (int32_t)(value * 8388607.0f);
    if (sample > 8388607) sample = 8388607;
    if (sample < -8388608) sample = -8388608;
    return sample;
}

static void update_track_mix(hate_audio_track_mix *mix)
{
    float pan;
    mix->gain = (float)mix->level / 127.0f;
    pan = (float)mix->pan / 127.0f;
    mix->pan_left = sqrtf(1.0f - pan);
    mix->pan_right = sqrtf(pan);
}

int hate_audio_init(hate_audio *audio, float sample_rate_hz)
{
    if (!audio) return -1;
    memset(audio, 0, sizeof(*audio));
    if (hate_drum_init(&audio->drum, sample_rate_hz) ||
        hate_bass_init(&audio->bass, sample_rate_hz)) return -1;
    for (uint8_t track = 0; track < HATE_TRACK_COUNT; ++track) {
        audio->track[track].level = 100u;
        audio->track[track].pan = 64u;
        update_track_mix(&audio->track[track]);
    }
    audio->master_level = 100u;
    audio->master_gain = 100.0f / 127.0f;
    return 0;
}

static int enqueue_mix_command(hate_audio *audio,
                                const hate_audio_mix_command *command)
{
    uint16_t head = audio->mix_head;
    uint16_t tail = audio->mix_tail;
    if ((uint16_t)(head - tail) >= HATE_AUDIO_MIX_QUEUE_CAPACITY) {
        audio->mix_queue_overflows++;
        return -2;
    }
    audio->mix_queue[head & (HATE_AUDIO_MIX_QUEUE_CAPACITY - 1u)] = *command;
    atomic_signal_fence(memory_order_release);
    audio->mix_head = (uint16_t)(head + 1u);
    return 0;
}

int hate_audio_set_track_mix(hate_audio *audio, uint8_t track, uint8_t level,
                             uint8_t pan, int mute, int solo)
{
    hate_audio_mix_command command;
    float normalized_pan;
    if (!audio || track >= HATE_TRACK_COUNT || level > 127u || pan > 127u)
        return -1;
    memset(&command, 0, sizeof(command));
    command.type = 1u;
    command.track = track;
    command.level = level;
    command.pan = pan;
    command.mute = mute ? 1u : 0u;
    command.solo = solo ? 1u : 0u;
    command.gain = (float)level / 127.0f;
    normalized_pan = (float)pan / 127.0f;
    command.pan_left = sqrtf(1.0f - normalized_pan);
    command.pan_right = sqrtf(normalized_pan);
    return enqueue_mix_command(audio, &command);
}

int hate_audio_set_master_level(hate_audio *audio, uint8_t level)
{
    hate_audio_mix_command command;
    if (!audio || level > 127u) return -1;
    memset(&command, 0, sizeof(command));
    command.type = 2u;
    command.level = level;
    command.gain = (float)level / 127.0f;
    return enqueue_mix_command(audio, &command);
}

int hate_audio_advance_tick(hate_audio *audio, uint64_t tick)
{
    if (!audio || tick < audio->current_tick) return -1;
    if (audio->bass_gate_active && tick >= audio->bass_gate_off_tick) {
        hate_bass_note_off(&audio->bass);
        audio->bass_gate_active = 0u;
    }
    audio->current_tick = tick;
    return 0;
}

/* Single-producer (scheduler/control task), single-consumer (audio callback).
   Event payload is copied before the producer publishes the new head index. */
void hate_audio_event_callback(void *user, const hate_event *event)
{
    hate_audio *audio = (hate_audio *)user;
    uint16_t head, tail;
    if (!audio || !event) return;
    if (event->track >= HATE_TRACK_COUNT ||
        event->kind < HATE_NOTE_ON || event->kind > HATE_TRIGGER ||
        (event->flags & (uint8_t)~(HATE_EVENT_ACCENT | HATE_EVENT_SLIDE))) {
        audio->invalid_events++;
        return;
    }
    head = audio->event_head;
    tail = audio->event_tail;
    if ((uint16_t)(head - tail) >= HATE_AUDIO_EVENT_QUEUE_CAPACITY) {
        audio->queue_overflows++;
        return;
    }
    audio->event_queue[head & (HATE_AUDIO_EVENT_QUEUE_CAPACITY - 1u)] = *event;
    atomic_signal_fence(memory_order_release);
    audio->event_head = (uint16_t)(head + 1u);
    audio->events_queued++;
}

static void dispatch_event(hate_audio *audio, const hate_event *event)
{
    if (hate_audio_advance_tick(audio, event->tick)) {
        audio->invalid_events++;
        return;
    }
    audio->events_received++;

    if (event->track == HATE_DRUM && event->kind == HATE_TRIGGER) {
        if (event->note >= HATE_DRUM_VOICE_COUNT ||
            hate_drum_trigger(&audio->drum, event->note, event->velocity,
                              (event->flags & HATE_EVENT_ACCENT) != 0u))
            audio->invalid_events++;
        return;
    }

    if (event->track == HATE_BASS) {
        if (event->kind == HATE_NOTE_ON) {
            if (hate_bass_note_on(&audio->bass, event->note, event->velocity,
                    (event->flags & HATE_EVENT_SLIDE) != 0u,
                    (event->flags & HATE_EVENT_ACCENT) != 0u)) {
                audio->invalid_events++;
                return;
            }
            audio->bass_gate_active = event->gate_ticks ? 1u : 0u;
            if (event->gate_ticks) {
                if (event->tick > UINT64_MAX - event->gate_ticks) {
                    audio->bass_gate_active = 0u;
                    audio->invalid_events++;
                } else {
                    audio->bass_gate_off_tick = event->tick + event->gate_ticks;
                }
            }
        } else if (event->kind == HATE_NOTE_OFF) {
            hate_bass_note_off(&audio->bass);
            audio->bass_gate_active = 0u;
        } else {
            audio->events_unhandled++;
        }
        return;
    }
    audio->events_unhandled++;
}

static int drain_mix_commands(hate_audio *audio)
{
    int applied = 0;
    for (;;) {
        uint16_t tail = audio->mix_tail;
        uint16_t head;
        hate_audio_mix_command command;
        atomic_signal_fence(memory_order_acquire);
        head = audio->mix_head;
        if (tail == head) break;
        command = audio->mix_queue[tail & (HATE_AUDIO_MIX_QUEUE_CAPACITY - 1u)];
        audio->mix_tail = (uint16_t)(tail + 1u);
        if (command.type == 1u && command.track < HATE_TRACK_COUNT) {
            hate_audio_track_mix *mix = &audio->track[command.track];
            mix->level = command.level;
            mix->pan = command.pan;
            mix->mute = command.mute;
            mix->solo = command.solo;
            mix->gain = command.gain;
            mix->pan_left = command.pan_left;
            mix->pan_right = command.pan_right;
            applied++;
        } else if (command.type == 2u) {
            audio->master_level = command.level;
            audio->master_gain = command.gain;
            applied++;
        } else {
            audio->invalid_events++;
        }
    }
    return applied;
}

static int drain_events(hate_audio *audio, uint64_t block_tick)
{
    int dispatched = 0;
    for (;;) {
        uint16_t tail = audio->event_tail;
        uint16_t head;
        hate_event event;
        atomic_signal_fence(memory_order_acquire);
        head = audio->event_head;
        if (tail == head) break;
        event = audio->event_queue[tail & (HATE_AUDIO_EVENT_QUEUE_CAPACITY - 1u)];
        if (event.tick > block_tick) break;
        audio->event_tail = (uint16_t)(tail + 1u);
        dispatch_event(audio, &event);
        dispatched++;
    }
    if (hate_audio_advance_tick(audio, block_tick)) return -1;
    return dispatched;
}

int hate_audio_live_advance(hate_audio *audio, hate_live *live, uint64_t target_tick)
{
    uint32_t overflows_before;
    int dispatched;
    if (!audio || !live) return -1;
    overflows_before = audio->queue_overflows;
    dispatched = hate_live_advance(live, target_tick, hate_audio_event_callback, audio);
    if (dispatched < 0) return -1;
    return audio->queue_overflows == overflows_before ? dispatched : -2;
}

int hate_audio_render_q23_at(hate_audio *audio, int32_t *output, size_t frames,
                             uint64_t block_tick)
{
    int any_solo = 0;
    float peak[HATE_TRACK_COUNT] = {0.0f, 0.0f, 0.0f, 0.0f};
    float master_peak = 0.0f;
    if (!audio || !output || frames > HATE_AUDIO_MAX_BLOCK ||
        block_tick < audio->current_tick) return -1;
    if (drain_mix_commands(audio) < 0 || drain_events(audio, block_tick) < 0) return -1;
    if (hate_drum_render(&audio->drum, audio->drum_scratch, frames) ||
        hate_bass_render(&audio->bass, audio->bass_scratch, frames)) return -1;

    for (uint8_t track = 0; track < HATE_TRACK_COUNT; ++track)
        if (audio->track[track].solo) any_solo = 1;

    for (size_t frame = 0; frame < frames; ++frame) {
        float source[HATE_TRACK_COUNT] = {
            audio->drum_scratch[frame], audio->bass_scratch[frame], 0.0f, 0.0f
        };
        float left = 0.0f, right = 0.0f;
        for (uint8_t track = 0; track < HATE_TRACK_COUNT; ++track) {
            hate_audio_track_mix *mix = &audio->track[track];
            float value = source[track];
            float magnitude = fabsf(value);
            if (magnitude > peak[track]) peak[track] = magnitude;
            if (mix->mute || (any_solo && !mix->solo)) continue;
            value *= mix->gain;
            left += value * mix->pan_left;
            right += value * mix->pan_right;
        }
        left = soft_clip(left * audio->master_gain);
        right = soft_clip(right * audio->master_gain);
        if (fabsf(left) > master_peak) master_peak = fabsf(left);
        if (fabsf(right) > master_peak) master_peak = fabsf(right);
        output[frame * 2u] = to_q23(left);
        output[frame * 2u + 1u] = to_q23(right);
    }

    for (uint8_t track = 0; track < HATE_TRACK_COUNT; ++track)
        audio->track[track].peak = peak[track];
    audio->master_peak = master_peak;
    return 0;
}

int hate_audio_render_q23(hate_audio *audio, int32_t *output, size_t frames)
{
    if (!audio) return -1;
    return hate_audio_render_q23_at(audio, output, frames, audio->current_tick);
}
