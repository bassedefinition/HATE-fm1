#include "hate_audio.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void test_drum_event_to_stereo_q23(void)
{
    hate_audio audio;
    int32_t out[HATE_AUDIO_MAX_BLOCK * 2u];
    assert(hate_audio_init(&audio, 44100.0f) == 0);
    hate_event kick = {0u, HATE_DRUM, HATE_TRIGGER, HATE_DRUM_KICK, 120u,
                       HATE_EVENT_ACCENT, 0u};
    hate_audio_event_callback(&audio, &kick);
    assert(audio.events_queued == 1u && audio.events_received == 0u);
    assert(hate_audio_render_q23_at(&audio, out, 128u, 0u) == 0);
    assert(audio.events_received == 1u);
    int audible = 0;
    for (size_t i = 0; i < 256u; ++i) {
        assert(out[i] >= -8388608 && out[i] <= 8388607);
        if (out[i] != 0) audible = 1;
    }
    assert(audible);
    assert(audio.track[HATE_DRUM].peak > 0.0f);
    assert(audio.master_peak > 0.0f);
}

static void test_bass_gate_and_slide_dispatch(void)
{
    hate_audio audio; int32_t out[2];
    hate_event note = {100u, HATE_BASS, HATE_NOTE_ON, 36u, 110u,
                       HATE_EVENT_ACCENT | HATE_EVENT_SLIDE, 12u};
    assert(hate_audio_init(&audio, 48000.0f) == 0);
    hate_audio_event_callback(&audio, &note);
    assert(audio.bass.gate == 0u && audio.events_queued == 1u);
    assert(hate_audio_render_q23_at(&audio, out, 0u, 100u) == 0);
    assert(audio.bass.gate == 1u);
    assert(audio.bass_gate_active == 1u);
    assert(audio.bass_gate_off_tick == 112u);
    assert(hate_audio_render_q23_at(&audio, out, 0u, 111u) == 0);
    assert(audio.bass.gate == 1u);
    assert(hate_audio_render_q23_at(&audio, out, 0u, 112u) == 0);
    assert(audio.bass.gate == 0u);
    assert(audio.bass_gate_active == 0u);
    assert(hate_audio_render_q23_at(&audio, out, 0u, 111u) == -1);
}

static void test_mixer_mute_solo_master_and_pan(void)
{
    hate_audio audio;
    int32_t out[256];
    hate_event kick = {0u, HATE_DRUM, HATE_TRIGGER, HATE_DRUM_KICK, 127u, 0u, 0u};
    assert(hate_audio_init(&audio, 44100.0f) == 0);
    assert(hate_audio_set_track_mix(&audio, HATE_DRUM, 100u, 0u, 1, 0) == 0);
    assert(hate_audio_set_track_mix(&audio, HATE_BASS, 100u, 64u, 0, 0) == 0);
    hate_audio_event_callback(&audio, &kick);
    assert(hate_audio_render_q23(&audio, out, 128u) == 0);
    for (size_t i = 0; i < 256u; ++i) assert(out[i] == 0);
    assert(hate_audio_set_track_mix(&audio, HATE_DRUM, 100u, 0u, 0, 1) == 0);
    assert(hate_audio_set_master_level(&audio, 0u) == 0);
    assert(hate_audio_render_q23(&audio, out, 128u) == 0);
    for (size_t i = 0; i < 256u; ++i) assert(out[i] == 0);
    assert(hate_audio_set_master_level(&audio, 127u) == 0);
    assert(hate_audio_set_track_mix(&audio, HATE_DRUM, 100u, 0u, 0, 0) == 0);
    assert(hate_audio_render_q23(&audio, out, 128u) == 0);
    int left = 0, right = 0;
    for (size_t i = 0; i < 128u; ++i) {
        if (out[i * 2u] != 0) left = 1;
        if (out[i * 2u + 1u] != 0) right = 1;
    }
    assert(left && !right);
}

static void test_end_to_end_clip_pattern_to_bass_voice(void)
{
    hate_audio audio; hate_live live; int32_t out[2];
    assert(hate_audio_init(&audio, 48000.0f) == 0);
    assert(hate_live_init(&live, 24u, 24u) == 0);
    assert(hate_live_set_available(&live, HATE_BASS, 0u, 1) == 0);
    assert(hate_pattern_set_length(&live.patterns, HATE_BASS, 0u, 1u) == 0);
    assert(hate_pattern_set_gate(&live.patterns, HATE_BASS, 0u, 50u) == 0);
    assert(hate_pattern_set_step(&live.patterns, HATE_BASS, 0u, 0u, 36u, 110u, 100u, 0u) == 0);
    assert(hate_live_request_slot(&live, HATE_BASS, 0u, 0u) == 0);
    assert(hate_audio_live_advance(&audio, &live, 24u) == 1);
    assert(audio.bass.gate == 0u);
    assert(hate_audio_render_q23_at(&audio, out, 0u, 24u) == 0);
    assert(audio.bass.gate == 1u && audio.bass_gate_off_tick == 36u);
    assert(hate_audio_live_advance(&audio, &live, 35u) == 0);
    assert(hate_audio_render_q23_at(&audio, out, 0u, 35u) == 0);
    assert(audio.bass.gate == 1u);
    assert(hate_audio_live_advance(&audio, &live, 36u) == 0);
    assert(hate_audio_render_q23_at(&audio, out, 0u, 36u) == 0);
    assert(audio.bass.gate == 0u);
}

static void test_spsc_queue_capacity_and_control_updates(void)
{
    hate_audio audio; int32_t out[2];
    hate_event event = {0u, HATE_DX, HATE_TRIGGER, 60u, 100u, 0u, 0u};
    assert(hate_audio_init(&audio, 44100.0f) == 0);
    for (unsigned i = 0; i < HATE_AUDIO_EVENT_QUEUE_CAPACITY; ++i)
        hate_audio_event_callback(&audio, &event);
    hate_audio_event_callback(&audio, &event);
    assert(audio.events_queued == HATE_AUDIO_EVENT_QUEUE_CAPACITY);
    assert(audio.queue_overflows == 1u);
    assert(hate_audio_render_q23_at(&audio, out, 0u, 0u) == 0);
    assert(audio.events_received == HATE_AUDIO_EVENT_QUEUE_CAPACITY);
    assert(audio.events_unhandled == HATE_AUDIO_EVENT_QUEUE_CAPACITY);

    for (unsigned i = 0; i < HATE_AUDIO_MIX_QUEUE_CAPACITY; ++i)
        assert(hate_audio_set_track_mix(&audio, HATE_DRUM, (uint8_t)i, 64u, 0, 0) == 0);
    assert(hate_audio_set_track_mix(&audio, HATE_DRUM, 100u, 64u, 0, 0) == -2);
    assert(audio.mix_queue_overflows == 1u);
    assert(hate_audio_render_q23_at(&audio, out, 0u, 0u) == 0);
    assert(audio.track[HATE_DRUM].level == HATE_AUDIO_MIX_QUEUE_CAPACITY - 1u);
}

static void test_invalid_events_and_bounds(void)
{
    hate_audio audio;
    int32_t out[HATE_AUDIO_MAX_BLOCK * 2u];
    hate_event invalid = {0u, HATE_DRUM, HATE_TRIGGER, 99u, 100u, 0u, 0u};
    assert(hate_audio_init(&audio, 44100.0f) == 0);
    hate_audio_event_callback(&audio, &invalid);
    assert(audio.invalid_events == 0u);
    assert(hate_audio_render_q23_at(&audio, out, 0u, 0u) == 0);
    assert(audio.invalid_events == 1u);
    assert(hate_audio_render_q23(&audio, out, HATE_AUDIO_MAX_BLOCK + 1u) == -1);
    assert(hate_audio_set_master_level(&audio, 128u) == -1);
    assert(hate_audio_set_track_mix(&audio, HATE_DX, 100u, 128u, 0, 0) == -1);
    invalid.track = HATE_DX;
    hate_audio_event_callback(&audio, &invalid);
    assert(hate_audio_render_q23_at(&audio, out, 0u, 0u) == 0);
    assert(audio.events_unhandled == 1u);
}

int main(void)
{
    test_drum_event_to_stereo_q23();
    test_bass_gate_and_slide_dispatch();
    test_mixer_mute_solo_master_and_pan();
    test_end_to_end_clip_pattern_to_bass_voice();
    test_spsc_queue_capacity_and_control_updates();
    test_invalid_events_and_bounds();
    puts("HATE audio graph, gate dispatch and mixer tests passed");
    return 0;
}
