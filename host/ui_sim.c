#include "fm1.h"
#include "fm1_device.h"
#include "fm1_app.h"
#include "fm1_block.h"
#include "hate_target_dsp.h"
#include "hate_target_bass.h"
#include "hate_target_dx.h"
#include "hate_target_sampler.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint16_t framebuffer[FM1_SCREEN_WIDTH * FM1_SCREEN_HEIGHT];
static struct fm1_controls sim_controls;
static uint32_t sim_time_ms;
static uint32_t sim_peak_ticks = 40u;
static uint32_t sim_overruns;
static uint32_t sim_short_intervals;
static uint32_t sim_device_clock = 44118u;

uint32_t fm1_millis(void)
{
    sim_time_ms += 10u;
    return sim_time_ms;
}

/* Synthetic stats exercise the GLOBAL diagnostics layout only. */
void fm1_audio_stats_read(struct fm1_audio_stats *out)
{
    if (!out) return;
    out->blocks = 100u;
    out->short_intervals = sim_short_intervals;
    out->overruns = sim_overruns;
    out->peak_ticks = sim_peak_ticks;
}

uint32_t fm1_device_clock(void)
{
    return sim_device_clock; /* yields a 128-tick block budget in this UI-only simulator */
}

/* Service bounded DSP queues between UI steps so long gesture sequences
   do not create artificial EVENT DROP warnings. This is queue-service coverage,
   not a simulation of the real interrupt cadence or an audio deadline test. */
static int32_t sim_audio_drain[FM1_BLOCK_WORDS];
static uint32_t sim_audio_peak;
static uint32_t sim_audio_clipped_samples;
static void sim_control_tick(void)
{
    groove_screen_control();
    memset(sim_audio_drain, 0, sizeof(sim_audio_drain));
    assert(fm1_app_render(sim_audio_drain, FM1_BLOCK_FRAMES) == 0);
    for (unsigned i = 0; i < FM1_BLOCK_WORDS; ++i) {
        assert(sim_audio_drain[i] >= -8388608 && sim_audio_drain[i] <= 8388607);
        int64_t sample = sim_audio_drain[i];
        uint32_t magnitude = (uint32_t)(sample < 0 ? -sample : sample);
        if (magnitude > sim_audio_peak) sim_audio_peak = magnitude;
        if (sample >= 8388607 || sample <= -8388608)
            ++sim_audio_clipped_samples;
    }
}

void fm1_controls_init(void)
{
    memset(&sim_controls, 0, sizeof(sim_controls));
    sim_controls.knob = 4095u;
}

void fm1_screen_init(void)
{
    fm1_screen_fill(0u, 0u, FM1_SCREEN_WIDTH, FM1_SCREEN_HEIGHT, 0u);
}

int fm1_controls_read(struct fm1_controls *out)
{
    if (!out) return -1;
    *out = sim_controls;
    memset(sim_controls.encoders, 0, sizeof(sim_controls.encoders));
    return 0;
}

void fm1_screen_fill(unsigned x, unsigned y, unsigned w, unsigned h, uint16_t colour)
{
    if (x >= FM1_SCREEN_WIDTH || y >= FM1_SCREEN_HEIGHT) return;
    if (w > FM1_SCREEN_WIDTH - x) w = FM1_SCREEN_WIDTH - x;
    if (h > FM1_SCREEN_HEIGHT - y) h = FM1_SCREEN_HEIGHT - y;
    for (unsigned row = 0; row < h; ++row)
        for (unsigned col = 0; col < w; ++col)
            framebuffer[(y + row) * FM1_SCREEN_WIDTH + x + col] = colour;
}

int fm1_screen_blit(unsigned x, unsigned y, unsigned w, unsigned h,
                    const uint16_t *pixels, size_t count)
{
    if (!pixels || x >= FM1_SCREEN_WIDTH || y >= FM1_SCREEN_HEIGHT ||
        w > FM1_SCREEN_WIDTH - x || h > FM1_SCREEN_HEIGHT - y ||
        count < (size_t)w * h) return -1;
    for (unsigned row = 0; row < h; ++row)
        memcpy(&framebuffer[(y + row) * FM1_SCREEN_WIDTH + x],
               &pixels[row * w], w * sizeof(uint16_t));
    return 0;
}

static uint16_t pixel(unsigned x, unsigned y)
{
    return framebuffer[y * FM1_SCREEN_WIDTH + x];
}

static void save_ppm(const char *path)
{
    FILE *file = fopen(path, "wb");
    assert(file);
    fprintf(file, "P6\n%u %u\n255\n", FM1_SCREEN_WIDTH, FM1_SCREEN_HEIGHT);
    for (size_t i = 0; i < FM1_SCREEN_WIDTH * FM1_SCREEN_HEIGHT; ++i) {
        uint16_t c = framebuffer[i];
        unsigned char rgb[3] = {
            (unsigned char)((((c >> 11) & 31u) * 255u) / 31u),
            (unsigned char)((((c >> 5) & 63u) * 255u) / 63u),
            (unsigned char)(((c & 31u) * 255u) / 31u)
        };
        assert(fwrite(rgb, 1u, sizeof(rgb), file) == sizeof(rgb));
    }
    assert(fclose(file) == 0);
}

int main(void)
{
    int32_t audio[FM1_BLOCK_WORDS];
    groove_screen_init();
    sim_controls.knob = 4095u; /* full master pot; zero is intentionally silent */
    assert(pixel(0u, 0u) == 0x07FFu);

    sim_controls.buttons = 1u << 9; /* SAVE -> CLIPS */
    sim_control_tick();
    sim_controls.buttons = 0u;
    sim_control_tick();
    save_ppm("build/ui-clips.ppm");

    sim_controls.buttons = 1u << 7; /* GLO -> GLOBAL */
    sim_control_tick();
    sim_controls.buttons = 0u;
    sim_control_tick();
    save_ppm("build/ui-global.ppm");
    sim_controls.encoders[2] = 15; /* K1 raises tempo to 135 BPM */
    sim_control_tick();
    sim_controls.encoders[2] = 0;
    sim_control_tick();
    sim_controls.encoders[3] = 10; /* K2 raises global swing to 60 */
    sim_control_tick();
    sim_controls.encoders[3] = 0;
    sim_control_tick();
    save_ppm("build/ui-global-tempo-swing.ppm");
    sim_controls.encoders[2] = -15;
    sim_control_tick();
    sim_controls.encoders[2] = 0;
    sim_control_tick();
    sim_controls.encoders[3] = -10;
    sim_control_tick();
    sim_controls.encoders[3] = 0;
    sim_control_tick();

    sim_controls.buttons = 1u << 6; /* EDIT -> DRUM SOUND */
    sim_control_tick();
    sim_controls.buttons = 0u;
    sim_control_tick();
    save_ppm("build/ui-sound-drum-kick.ppm");

    sim_controls.keys = 1u << 19; /* white key 12 selects DRUM voice 12 */
    sim_control_tick();
    sim_controls.keys = 0u;
    sim_control_tick();
    sim_controls.encoders[0] = 1; /* SELECT -> SOURCE bank */
    sim_control_tick();
    sim_controls.encoders[0] = 0;
    sim_control_tick();
    sim_controls.encoders[2] = 8; /* K1 shifts voice PITCH */
    sim_control_tick();
    sim_controls.encoders[2] = 0;
    sim_control_tick();
    sim_controls.encoders[3] = 10; /* K2 increases SOURCE NOISE */
    sim_control_tick();
    sim_controls.encoders[3] = 0;
    sim_control_tick();
    sim_controls.encoders[4] = -6; /* K3 edits voice TONE */
    sim_control_tick();
    sim_controls.encoders[4] = 0;
    sim_control_tick();
    save_ppm("build/ui-sound-drum-aux-edited.ppm");

    sim_controls.encoders[5] = 1; /* K4 cycles to the next DRUM voice */
    sim_control_tick();
    sim_controls.encoders[5] = 0;
    sim_control_tick();
    save_ppm("build/ui-sound-drum-next-voice.ppm");

    sim_controls.encoders[0] = 1; /* SELECT -> HIT bank */
    sim_control_tick();
    sim_controls.encoders[0] = 0;
    sim_control_tick();
    save_ppm("build/ui-sound-drum-hit.ppm");
    sim_controls.encoders[2] = 12; /* K1 increases voice decay */
    sim_control_tick();
    sim_controls.encoders[2] = 0;
    sim_control_tick();
    sim_controls.encoders[3] = 9; /* K2 increases punch */
    sim_control_tick();
    sim_controls.encoders[3] = 0;
    sim_control_tick();
    sim_controls.encoders[4] = 1; /* K3 assigns a choke group */
    sim_control_tick();
    sim_controls.encoders[4] = 0;
    sim_control_tick();
    save_ppm("build/ui-sound-drum-hit-shaped.ppm");

    sim_controls.encoders[0] = 1; /* SELECT -> AMP bank */
    sim_control_tick();
    sim_controls.encoders[0] = 0;
    sim_control_tick();
    save_ppm("build/ui-sound-drum-amp.ppm");
    sim_controls.encoders[2] = 7; /* K1 changes voice level */
    sim_control_tick();
    sim_controls.encoders[2] = 0;
    sim_control_tick();
    sim_controls.encoders[4] = 18; /* K3 adds per-voice saturation DRIVE */
    sim_control_tick();
    sim_controls.encoders[4] = 0;
    sim_control_tick();
    save_ppm("build/ui-sound-drum-amp-edited.ppm");

    sim_controls.encoders[0] = 1; /* SELECT -> MIX bank */
    sim_control_tick();
    sim_controls.encoders[0] = 0;
    sim_control_tick();
    save_ppm("build/ui-sound-drum-mix.ppm");
    sim_controls.encoders[4] = -8; /* K3 adjusts DRUM bus filter */
    sim_control_tick();
    sim_controls.encoders[4] = 0;
    sim_control_tick();
    save_ppm("build/ui-sound-drum-mix-edited.ppm");

    sim_controls.encoders[6] = 1; /* PRESETS recalls DARK ROOM kit */
    sim_control_tick();
    sim_controls.encoders[6] = 0;
    sim_control_tick();
    save_ppm("build/ui-sound-drum-dark-room-kit.ppm");
    sim_controls.encoders[2] = 5; /* manual edit marks kit CUSTOM */
    sim_control_tick();
    sim_controls.encoders[2] = 0;
    sim_control_tick();
    save_ppm("build/ui-sound-drum-custom-kit.ppm");
    sim_controls.encoders[6] = 1; /* recall PULSE RAW from CUSTOM */
    sim_control_tick();
    sim_controls.encoders[6] = 0;
    sim_control_tick();
    save_ppm("build/ui-sound-drum-kit-recalled.ppm");

    sim_controls.encoders[1] = 1; /* ALGORITHM selects BASS */
    sim_control_tick();
    save_ppm("build/ui-sound-bass.ppm");

    sim_controls.encoders[6] = 1; /* PRESETS -> DEEP SUB */
    sim_control_tick();
    save_ppm("build/ui-sound-bass-preset.ppm");

    sim_controls.encoders[2] = 1; /* edit the mode; the preset becomes CUSTOM */
    sim_control_tick();
    save_ppm("build/ui-sound-bass-custom.ppm");

    sim_controls.encoders[6] = 1; /* PRESETS recalls ACID RAW from CUSTOM */
    sim_control_tick();
    save_ppm("build/ui-sound-bass-recalled.ppm");

    sim_controls.encoders[1] = 1; /* ALGORITHM selects DX */
    sim_control_tick();
    save_ppm("build/ui-sound-dx-editor.ppm");

    sim_controls.encoders[6] = 1; /* PRESETS -> GLASS BELL */
    sim_control_tick();
    save_ppm("build/ui-sound-dx-preset.ppm");

    sim_controls.keys = 1u << 7; /* white key 5 selects operator 5 */
    sim_control_tick();
    sim_controls.keys = 0u;
    sim_control_tick();
    save_ppm("build/ui-sound-dx-op5.ppm");

    sim_controls.encoders[0] = 1; /* SELECT -> ENVELOPE bank */
    sim_control_tick();
    sim_controls.encoders[0] = 1; /* SELECT -> OPERATOR bank */
    sim_control_tick();
    sim_controls.encoders[5] = 1; /* K4 cycles selected operator to 6 */
    sim_control_tick();
    save_ppm("build/ui-sound-dx-op6.ppm");

    sim_controls.encoders[0] = -1; /* return to ENVELOPE bank */
    sim_control_tick();
    sim_controls.encoders[3] = 1; /* K2 edits DECAY -> CUSTOM */
    sim_control_tick();
    save_ppm("build/ui-sound-dx-custom.ppm");

    sim_controls.encoders[6] = 1; /* PRESETS recalls FM INIT */
    sim_control_tick();
    save_ppm("build/ui-sound-dx-recalled.ppm");

    sim_controls.encoders[1] = 1; /* DX -> SAMPLER */
    sim_control_tick();
    save_ppm("build/ui-sound-sampler-kick.ppm");
    sim_controls.keys = 1u << 6; /* white key 4 selects CLAP slot */
    sim_control_tick();
    sim_controls.keys = 0u;
    sim_control_tick();
    sim_controls.encoders[2] = 8; /* K1 edits sample level */
    sim_control_tick();
    sim_controls.encoders[2] = 0;
    sim_control_tick();
    sim_controls.encoders[3] = -10; /* K2 edits sample pan */
    sim_control_tick();
    sim_controls.encoders[3] = 0;
    sim_control_tick();
    sim_controls.encoders[4] = 12; /* K3 edits sample pitch */
    sim_control_tick();
    sim_controls.encoders[4] = 0;
    sim_control_tick();
    save_ppm("build/ui-sound-sampler-clap-edited.ppm");
    sim_controls.encoders[0] = 1; /* SELECT -> REGION bank */
    sim_control_tick();
    sim_controls.encoders[0] = 0;
    sim_control_tick();
    sim_controls.encoders[2] = 5; /* K1 trims sample start */
    sim_control_tick();
    sim_controls.encoders[2] = 0;
    sim_control_tick();
    sim_controls.encoders[3] = -8; /* K2 trims sample end */
    sim_control_tick();
    sim_controls.encoders[3] = 0;
    sim_control_tick();
    sim_controls.encoders[4] = 1; /* K3 cycles to LOOP mode */
    sim_control_tick();
    sim_controls.encoders[4] = 0;
    sim_control_tick();
    save_ppm("build/ui-sound-sampler-region-loop.ppm");
    sim_controls.encoders[4] = 1; /* LOOP -> REVERSE */
    sim_control_tick();
    sim_controls.encoders[4] = 0;
    sim_control_tick();
    save_ppm("build/ui-sound-sampler-region-reverse.ppm");
    sim_controls.encoders[4] = 1; /* REVERSE -> REVERSE LOOP */
    sim_control_tick();
    sim_controls.encoders[4] = 0;
    sim_control_tick();
    save_ppm("build/ui-sound-sampler-region-reverse-loop.ppm");
    sim_controls.encoders[0] = 1; /* SELECT -> ENVELOPE bank */
    sim_control_tick();
    sim_controls.encoders[0] = 0;
    sim_control_tick();
    sim_controls.encoders[2] = 10; /* K1 sets sample attack */
    sim_control_tick();
    sim_controls.encoders[2] = 0;
    sim_control_tick();
    sim_controls.encoders[3] = 24; /* K2 sets sample release */
    sim_control_tick();
    sim_controls.encoders[3] = 0;
    sim_control_tick();
    save_ppm("build/ui-sound-sampler-envelope.ppm");
    sim_controls.encoders[0] = -1; /* return to REGION bank */
    sim_control_tick();
    sim_controls.encoders[0] = 0;
    sim_control_tick();
    sim_controls.encoders[5] = 1; /* K4 next sample slot */
    sim_control_tick();
    sim_controls.encoders[5] = 0;
    sim_control_tick();
    save_ppm("build/ui-sound-sampler-next-slot.ppm");
    sim_controls.encoders[0] = -1; /* return to SOUND bank */
    sim_control_tick();
    sim_controls.encoders[0] = 0;
    sim_control_tick();
    sim_controls.encoders[6] = 1; /* PRESETS recalls RAW BANK from CUSTOM */
    sim_control_tick();
    sim_controls.encoders[6] = 0;
    sim_control_tick();
    save_ppm("build/ui-sound-sampler-raw-recalled.ppm");
    sim_controls.encoders[6] = 1; /* PRESETS -> DUST BANK */
    sim_control_tick();
    sim_controls.encoders[6] = 0;
    sim_control_tick();
    save_ppm("build/ui-sound-sampler-dust-bank.ppm");
    sim_controls.encoders[6] = 1; /* PRESETS -> TIGHT BANK */
    sim_control_tick();
    sim_controls.encoders[6] = 0;
    sim_control_tick();
    save_ppm("build/ui-sound-sampler-tight-bank.ppm");
    sim_controls.encoders[6] = 1; /* PRESETS -> METAL BANK */
    sim_control_tick();
    sim_controls.encoders[6] = 0;
    sim_control_tick();
    save_ppm("build/ui-sound-sampler-metal-bank.ppm");

    sim_controls.encoders[1] = -2; /* SAMPLER -> BASS */
    sim_control_tick();
    sim_controls.buttons = 1u << 8; /* HOME -> MIXER */
    sim_control_tick();
    sim_controls.buttons = 0u;
    sim_control_tick();
    save_ppm("build/ui-mixer.ppm");

    sim_controls.buttons = 1u << 11; /* SEQ -> PART MUTE */
    sim_control_tick();
    sim_controls.buttons = 0u;
    sim_control_tick();
    assert(pixel(8u, 72u) == 0xFD20u);
    save_ppm("build/ui-mute.ppm");

    sim_controls.keys = 1u << 0; /* first white key: DRUM mute */
    sim_control_tick();
    sim_controls.keys = 0u;
    sim_control_tick();
    sim_controls.keys = 1u << 2; /* raw key bit 2 is white key 2: BASS mute */
    sim_control_tick();
    sim_controls.keys = 0u;
    sim_control_tick();
    sim_controls.keys = 1u << 4; /* raw key bit 4 is white key 3: DX mute */
    sim_control_tick();
    sim_controls.keys = 0u;
    sim_control_tick();
    sim_controls.keys = 1u << 6; /* raw key bit 6 is white key 4: SAMPLER mute */
    sim_control_tick();
    sim_controls.keys = 0u;
    sim_control_tick();
    assert(pixel(8u, 72u) == 0xF800u);
    /* Advance the event-driven pixel burst without continuous redraw. */
    for (unsigned frame = 0; frame < 4u; ++frame) sim_control_tick();
    save_ppm("build/ui-mute-drum-muted.ppm");
    save_ppm("build/ui-mute-pixel-fx.ppm");
    for (unsigned frame = 0; frame < 12u; ++frame) sim_control_tick();
    assert(pixel(216u, 40u) == 0x0841u);
    save_ppm("build/ui-mute-pixel-fx-expired.ppm");

    /* With the DRUM master muted, the scheduled clip must remain silent. */
    sim_controls.buttons = 1u << 12;
    sim_control_tick();
    sim_controls.buttons = 0u;
    sim_control_tick();
    for (unsigned tick = 0; tick < 100u; ++tick) sim_control_tick();
    memset(audio, 0x7f, sizeof(audio));
    assert(fm1_app_render(audio, FM1_BLOCK_FRAMES) == 0);
    for (unsigned i = 0; i < FM1_BLOCK_WORDS; ++i) assert(audio[i] == 0);

    /* Stop, unmute DRUM, then relaunch with BASS still muted. */
    sim_controls.buttons = 1u << 12;
    sim_control_tick();
    sim_controls.buttons = 0u;
    sim_control_tick();
    for (unsigned tick = 0; tick < 100u; ++tick) sim_control_tick();

    sim_controls.buttons = 1u << 11; /* SEQ -> PART MUTE */
    sim_control_tick();
    sim_controls.buttons = 0u;
    sim_control_tick();
    sim_controls.keys = 1u << 0;
    sim_control_tick();
    sim_controls.keys = 0u;
    sim_control_tick();
    assert(pixel(8u, 72u) == 0xFD20u);
    save_ppm("build/ui-mute-drum-unmuted.ppm");

    sim_controls.buttons = 1u << 8; /* HOME -> MIXER */
    sim_control_tick();
    sim_controls.buttons = 0u;
    sim_control_tick();
    sim_controls.encoders[2] = 8; /* raw encoder 2 is K1: DRUM track level */
    sim_control_tick();
    (void)fm1_app_render(audio, FM1_BLOCK_FRAMES); /* drain bounded parameter queue */
    save_ppm("build/ui-mixer-k1.ppm");

    /* SELECT changes LEVEL -> PAN; K1 hard-pans the DRUM track left. */
    sim_controls.encoders[0] = 1;
    sim_control_tick();
    sim_controls.encoders[2] = -64;
    sim_control_tick();
    (void)fm1_app_render(audio, FM1_BLOCK_FRAMES); /* apply the new pan */
    save_ppm("build/ui-mixer-pan-left.ppm");

    /* GLOBAL must redraw when the live audio-health counters change. */
    sim_controls.buttons = 1u << 7; /* GLO -> GLOBAL */
    sim_control_tick();
    sim_controls.buttons = 0u;
    for (unsigned tick = 0; tick < 30u; ++tick) sim_control_tick();
    save_ppm("build/ui-global-audio-health.ppm");
    {
        unsigned changed = 0u;
        uint16_t before[32u * 224u];
        unsigned index = 0u;
        for (unsigned y = 168u; y < 200u; ++y)
            for (unsigned x = 8u; x < 232u; ++x)
                before[index++] = pixel(x, y);
        sim_peak_ticks = 144u;
        sim_overruns = 3u;
        sim_short_intervals = 5u;
        for (unsigned tick = 0; tick < 30u; ++tick) sim_control_tick();
        index = 0u;
        for (unsigned y = 168u; y < 200u; ++y) {
            for (unsigned x = 8u; x < 232u; ++x) {
                if (before[index++] != pixel(x, y)) ++changed;
            }
        }
        assert(changed > 0u);
    }
    save_ppm("build/ui-global-audio-health-updated.ppm");

    /* If the platform clock is unavailable, show WAIT rather than a false
       zero-percent load reading. */
    {
        unsigned changed = 0u;
        uint16_t before[32u * 224u];
        unsigned index = 0u;
        for (unsigned y = 168u; y < 200u; ++y)
            for (unsigned x = 8u; x < 232u; ++x)
                before[index++] = pixel(x, y);
        sim_device_clock = 0u;
        for (unsigned tick = 0; tick < 30u; ++tick) sim_control_tick();
        index = 0u;
        for (unsigned y = 168u; y < 200u; ++y) {
            for (unsigned x = 8u; x < 232u; ++x) {
                if (before[index++] != pixel(x, y)) ++changed;
            }
        }
        assert(changed > 0u);
    }
    save_ppm("build/ui-global-audio-health-wait.ppm");
    sim_device_clock = 44118u;
    for (unsigned tick = 0; tick < 30u; ++tick) sim_control_tick();

    /* REC is deliberately honest until MIDI capture/overdub exists. */
    sim_controls.buttons = 1u << 13;
    sim_control_tick();
    sim_controls.buttons = 0u;
    sim_control_tick();
    save_ppm("build/ui-global-rec-not-ready.ppm");

    sim_controls.buttons = 1u << 12; /* PLAY queues the default DRUM clip */
    sim_control_tick();
    sim_controls.buttons = 0u;
    sim_control_tick();
    for (unsigned tick = 0; tick < 100u; ++tick) sim_control_tick();
    assert(fm1_app_render(audio, FM1_BLOCK_FRAMES) == 0);
    {
        int audible = 0;
        for (unsigned i = 0; i < FM1_BLOCK_FRAMES; ++i) {
            assert(audio[i * 2u + 1u] == 0);
            assert(audio[i * 2u] >= -8388608 && audio[i * 2u] <= 8388607);
            if (audio[i * 2u] != 0) audible = 1;
        }
        assert(audible);
    }

    /* Stop, mute DRUM, unmute BASS and prove the seeded acid clip reaches
       both output channels with centered mono routing. */
    sim_controls.buttons = 1u << 12;
    sim_control_tick();
    sim_controls.buttons = 0u;
    sim_control_tick();
    sim_controls.buttons = 1u << 11;
    sim_control_tick();
    sim_controls.buttons = 0u;
    sim_control_tick();
    sim_controls.keys = 1u << 0; /* mute DRUM */
    sim_control_tick();
    sim_controls.keys = 0u;
    sim_control_tick();
    sim_controls.keys = 1u << 2; /* unmute BASS */
    sim_control_tick();
    sim_controls.keys = 0u;
    sim_control_tick();
    assert(pixel(8u, 72u) == 0xF800u); /* DRUM muted */
    assert(pixel(66u, 72u) == 0x07FFu); /* BASS unmuted */
    sim_controls.buttons = 1u << 12;
    sim_control_tick();
    sim_controls.buttons = 0u;
    for (unsigned tick = 0; tick < 100u; ++tick) sim_control_tick();
    memset(audio, 0, sizeof(audio));
    assert(fm1_app_render(audio, FM1_BLOCK_FRAMES) == 0);
    {
        int audible = 0;
        for (unsigned i = 0; i < FM1_BLOCK_FRAMES; ++i) {
            assert(audio[i * 2u] >= -8388608 && audio[i * 2u] <= 8388607);
            assert(audio[i * 2u + 1u] >= -8388608 && audio[i * 2u + 1u] <= 8388607);
            if (audio[i * 2u] != 0 || audio[i * 2u + 1u] != 0) audible = 1;
        }
        assert(audible);
    }

    /* Stop, mute BASS and unmute DX while DRUM remains muted. The seeded
       two-voice FM phrase must render centered stereo on its own. */
    sim_controls.buttons = 1u << 12;
    sim_control_tick();
    sim_controls.buttons = 0u;
    sim_control_tick();
    sim_controls.buttons = 1u << 11;
    sim_control_tick();
    sim_controls.buttons = 0u;
    sim_control_tick();
    sim_controls.keys = 1u << 2; /* mute BASS */
    sim_control_tick();
    sim_controls.keys = 0u;
    sim_control_tick();
    sim_controls.keys = 1u << 4; /* unmute DX */
    sim_control_tick();
    sim_controls.keys = 0u;
    sim_control_tick();
    assert(pixel(8u, 72u) == 0xF800u);
    assert(pixel(66u, 72u) == 0xF800u);
    assert(pixel(124u, 72u) != 0xF800u);
    sim_controls.buttons = 1u << 12;
    sim_control_tick();
    sim_controls.buttons = 0u;
    for (unsigned tick = 0; tick < 100u; ++tick) sim_control_tick();
    memset(audio, 0, sizeof(audio));
    assert(fm1_app_render(audio, FM1_BLOCK_FRAMES) == 0);
    {
        int audible = 0;
        for (unsigned i = 0; i < FM1_BLOCK_FRAMES; ++i) {
            assert(audio[i * 2u] >= -8388608 && audio[i * 2u] <= 8388607);
            assert(audio[i * 2u + 1u] >= -8388608 && audio[i * 2u + 1u] <= 8388607);
            if (audio[i * 2u] != 0 || audio[i * 2u + 1u] != 0) audible = 1;
        }
        assert(audible);
    }
    sim_control_tick(); /* observe the beat counter from the control task */
    save_ppm("build/ui-play-pixel-pulse.ppm");

    /* Stop DX, keep DRUM/BASS/DX muted and prove the seeded PCM sampler clip
       reaches the stereo target output on its own. */
    sim_controls.buttons = 1u << 12;
    sim_control_tick();
    sim_controls.buttons = 0u;
    sim_control_tick();
    sim_controls.buttons = 1u << 11;
    sim_control_tick();
    sim_controls.buttons = 0u;
    sim_control_tick();
    sim_controls.keys = 1u << 4; /* mute DX */
    sim_control_tick();
    sim_controls.keys = 0u;
    sim_control_tick();
    sim_controls.keys = 1u << 6; /* unmute SAMPLER */
    sim_control_tick();
    sim_controls.keys = 0u;
    sim_control_tick();
    sim_controls.buttons = 1u << 12;
    sim_control_tick();
    sim_controls.buttons = 0u;
    for (unsigned tick = 0; tick < 100u; ++tick) sim_control_tick();
    memset(audio, 0, sizeof(audio));
    assert(fm1_app_render(audio, FM1_BLOCK_FRAMES) == 0);
    {
        int audible = 0;
        for (unsigned i = 0; i < FM1_BLOCK_FRAMES; ++i) {
            assert(audio[i * 2u] >= -8388608 && audio[i * 2u] <= 8388607);
            assert(audio[i * 2u + 1u] >= -8388608 && audio[i * 2u + 1u] <= 8388607);
            if (audio[i * 2u] != 0 || audio[i * 2u + 1u] != 0) audible = 1;
        }
        assert(audible);
    }
    sim_controls.buttons = 1u << 12;
    sim_control_tick();
    sim_controls.buttons = 0u;
    sim_control_tick();

    /* The main mixer must carry explicit mute markers for the three silent
       tracks while the SAMPLER remains live. */
    sim_controls.buttons = 1u << 8; /* HOME -> MIXER */
    sim_control_tick();
    sim_controls.buttons = 0u;
    sim_control_tick();
    assert(pixel(50u, 65u) == 0xF800u);  /* DRUM M marker */
    assert(pixel(108u, 65u) == 0xF800u); /* BASS M marker */
    assert(pixel(166u, 65u) == 0xF800u); /* DX M marker */
    save_ppm("build/ui-mixer-muted.ppm");

    /* EDIT is a one-tap route to the BASS sound page. Capture the three
       oscillator/filter/envelope banks and exercise the mode selector. */
    sim_controls.buttons = 1u << 6; /* EDIT */
    sim_control_tick();
    sim_controls.buttons = 0u;
    sim_control_tick();
    save_ppm("build/ui-sound-osc.ppm");
    sim_controls.encoders[0] = 1; /* SELECT -> FILTER bank */
    sim_control_tick();
    sim_controls.encoders[0] = 0;
    sim_control_tick();
    sim_controls.encoders[2] = 12; /* K1 -> cutoff */
    sim_control_tick();
    sim_controls.encoders[2] = 0;
    sim_control_tick();
    save_ppm("build/ui-sound-filter.ppm");
    sim_controls.encoders[0] = -1; /* SELECT -> OSC bank */
    sim_control_tick();
    sim_controls.encoders[0] = 0;
    sim_control_tick();
    sim_controls.encoders[2] = 1; /* K1 -> SUB mode */
    sim_control_tick();
    sim_controls.encoders[2] = 0;
    sim_control_tick();
    save_ppm("build/ui-sound-sub.ppm");

    /* Bring all four engines back together and measure the actual combined
       target output over a full second of simulated control/audio service. */
    sim_controls.buttons = 1u << 11; /* SEQ -> PART MUTE */
    sim_control_tick();
    sim_controls.buttons = 0u;
    sim_control_tick();
    sim_controls.keys = 1u << 0; /* unmute DRUM */
    sim_control_tick();
    sim_controls.keys = 0u;
    sim_control_tick();
    sim_controls.keys = 1u << 2; /* unmute BASS */
    sim_control_tick();
    sim_controls.keys = 0u;
    sim_control_tick();
    sim_controls.keys = 1u << 4; /* unmute DX */
    sim_control_tick();
    sim_controls.keys = 0u;
    sim_control_tick();
    assert(pixel(8u, 72u) != 0xF800u);
    assert(pixel(66u, 72u) != 0xF800u);
    assert(pixel(124u, 72u) != 0xF800u);
    assert(pixel(182u, 72u) != 0xF800u);
    sim_audio_peak = 0u;
    sim_audio_clipped_samples = 0u;
    sim_controls.buttons = 1u << 12; /* launch all four seeded slot-01 clips */
    sim_control_tick();
    sim_controls.buttons = 0u;

    /* Force every target voice class at once: twelve DRUM voices, monophonic
       BASS, both DX voices and all four PCM sampler voices. */
    for (uint8_t voice = 0; voice < HATE_TARGET_DSP_VOICES; ++voice)
        assert(hate_target_dsp_post_trigger(voice, 127u, 1u) == 0);
    assert(hate_target_bass_post_note_on(48u, 127u, 0u, 1u) == 0);
    assert(hate_target_dx_post_note_on(60u, 127u, 1u) == 0);
    assert(hate_target_dx_post_note_on(67u, 127u, 0u) == 0);
    for (uint8_t slot = 0; slot < HATE_TARGET_SAMPLER_SLOTS; ++slot)
        assert(hate_target_sampler_post_trigger(slot, 127u) == 0);

    for (unsigned tick = 0; tick < 100u; ++tick) sim_control_tick();
    assert(sim_audio_peak > 0u);
    assert(sim_audio_clipped_samples == 0u);
    printf("four-engine mix: peak=%u / 8388608, Q23 rail hits=%u\\n",
           sim_audio_peak, sim_audio_clipped_samples);
    save_ppm("build/ui-four-engine-mix.ppm");
    puts("HATE target UI and fixed-point audio proof tests passed");
    return 0;
}
