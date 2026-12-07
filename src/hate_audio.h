#ifndef HATE_AUDIO_H
#define HATE_AUDIO_H
#include "hate_bass.h"
#include "hate_core.h"
#include "hate_drum.h"
#include "hate_live.h"
#include <stddef.h>
#include <stdint.h>
#define HATE_AUDIO_MAX_BLOCK 256u
#define HATE_AUDIO_EVENT_QUEUE_CAPACITY 256u
#define HATE_AUDIO_MIX_QUEUE_CAPACITY 32u
typedef struct {
    uint8_t level;
    uint8_t pan;
    uint8_t mute;
    uint8_t solo;
    float gain;
    float pan_left;
    float pan_right;
    float peak;
} hate_audio_track_mix;
typedef struct {
    uint8_t type, track, level, pan, mute, solo;
    float gain, pan_left, pan_right;
} hate_audio_mix_command;
typedef struct {
    hate_drum drum;
    hate_bass bass;
    hate_audio_track_mix track[HATE_TRACK_COUNT];
    float drum_scratch[HATE_AUDIO_MAX_BLOCK];
    float bass_scratch[HATE_AUDIO_MAX_BLOCK];
    float master_gain;
    float master_peak;
    uint64_t current_tick;
    uint64_t bass_gate_off_tick;
    uint8_t bass_gate_active;
    uint8_t master_level;
    hate_event event_queue[HATE_AUDIO_EVENT_QUEUE_CAPACITY];
    volatile uint16_t event_head;
    volatile uint16_t event_tail;
    uint32_t events_queued;
    uint32_t queue_overflows;
    hate_audio_mix_command mix_queue[HATE_AUDIO_MIX_QUEUE_CAPACITY];
    volatile uint16_t mix_head;
    volatile uint16_t mix_tail;
    uint32_t mix_queue_overflows;
    uint32_t events_received;
    uint32_t events_unhandled;
    uint32_t invalid_events;
} hate_audio;
int hate_audio_init(hate_audio *audio, float sample_rate_hz);
int hate_audio_set_track_mix(hate_audio *audio, uint8_t track, uint8_t level,
                             uint8_t pan, int mute, int solo);
int hate_audio_set_master_level(hate_audio *audio, uint8_t level);
int hate_audio_advance_tick(hate_audio *audio, uint64_t tick);
void hate_audio_event_callback(void *user, const hate_event *event);
/* Drives clip/pattern scheduling, dispatches events, then expires note gates. */
int hate_audio_live_advance(hate_audio *audio, hate_live *live, uint64_t target_tick);
/* Writes interleaved stereo signed Q23 samples; frames must be <= MAX_BLOCK. */
int hate_audio_render_q23_at(hate_audio *audio, int32_t *output, size_t frames,
                             uint64_t block_tick);
int hate_audio_render_q23(hate_audio *audio, int32_t *output, size_t frames);
#endif
