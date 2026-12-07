#include "fm1.h"
#include "fm1_device.h"
#include "fm1_app.h"
#include "fm1_block.h"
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
    groove_screen_control();
    sim_controls.buttons = 0u;
    groove_screen_control();
    save_ppm("build/ui-clips.ppm");

    sim_controls.buttons = 1u << 7; /* GLO -> GLOBAL */
    groove_screen_control();
    sim_controls.buttons = 0u;
    groove_screen_control();
    save_ppm("build/ui-global.ppm");
    sim_controls.encoders[2] = 15; /* K1 raises tempo to 135 BPM */
    groove_screen_control();
    sim_controls.encoders[2] = 0;
    groove_screen_control();
    sim_controls.encoders[3] = 10; /* K2 raises global swing to 60 */
    groove_screen_control();
    sim_controls.encoders[3] = 0;
    groove_screen_control();
    save_ppm("build/ui-global-tempo-swing.ppm");
    sim_controls.encoders[2] = -15;
    groove_screen_control();
    sim_controls.encoders[2] = 0;
    groove_screen_control();
    sim_controls.encoders[3] = -10;
    groove_screen_control();
    sim_controls.encoders[3] = 0;
    groove_screen_control();

    sim_controls.buttons = 1u << 6; /* EDIT -> DRUM SOUND */
    groove_screen_control();
    sim_controls.buttons = 0u;
    groove_screen_control();
    save_ppm("build/ui-sound-drum-kick.ppm");

    sim_controls.keys = 1u << 19; /* white key 12 selects DRUM voice 12 */
    groove_screen_control();
    sim_controls.keys = 0u;
    groove_screen_control();
    sim_controls.encoders[0] = 1; /* SELECT -> SOURCE bank */
    groove_screen_control();
    sim_controls.encoders[0] = 0;
    groove_screen_control();
    sim_controls.encoders[2] = 8; /* K1 shifts voice PITCH */
    groove_screen_control();
    sim_controls.encoders[2] = 0;
    groove_screen_control();
    sim_controls.encoders[3] = 10; /* K2 increases SOURCE NOISE */
    groove_screen_control();
    sim_controls.encoders[3] = 0;
    groove_screen_control();
    sim_controls.encoders[4] = -6; /* K3 edits voice TONE */
    groove_screen_control();
    sim_controls.encoders[4] = 0;
    groove_screen_control();
    save_ppm("build/ui-sound-drum-aux-edited.ppm");

    sim_controls.encoders[5] = 1; /* K4 cycles to the next DRUM voice */
    groove_screen_control();
    sim_controls.encoders[5] = 0;
    groove_screen_control();
    save_ppm("build/ui-sound-drum-next-voice.ppm");

    sim_controls.encoders[0] = 1; /* SELECT -> HIT bank */
    groove_screen_control();
    sim_controls.encoders[0] = 0;
    groove_screen_control();
    save_ppm("build/ui-sound-drum-hit.ppm");
    sim_controls.encoders[2] = 12; /* K1 increases voice decay */
    groove_screen_control();
    sim_controls.encoders[2] = 0;
    groove_screen_control();
    sim_controls.encoders[3] = 9; /* K2 increases punch */
    groove_screen_control();
    sim_controls.encoders[3] = 0;
    groove_screen_control();
    sim_controls.encoders[4] = 1; /* K3 assigns a choke group */
    groove_screen_control();
    sim_controls.encoders[4] = 0;
    groove_screen_control();
    save_ppm("build/ui-sound-drum-hit-shaped.ppm");

    sim_controls.encoders[0] = 1; /* SELECT -> AMP bank */
    groove_screen_control();
    sim_controls.encoders[0] = 0;
    groove_screen_control();
    save_ppm("build/ui-sound-drum-amp.ppm");
    sim_controls.encoders[2] = 7; /* K1 changes voice level */
    groove_screen_control();
    sim_controls.encoders[2] = 0;
    groove_screen_control();
    sim_controls.encoders[4] = 18; /* K3 adds per-voice saturation DRIVE */
    groove_screen_control();
    sim_controls.encoders[4] = 0;
    groove_screen_control();
    save_ppm("build/ui-sound-drum-amp-edited.ppm");

    sim_controls.encoders[0] = 1; /* SELECT -> MIX bank */
    groove_screen_control();
    sim_controls.encoders[0] = 0;
    groove_screen_control();
    save_ppm("build/ui-sound-drum-mix.ppm");
    sim_controls.encoders[4] = -8; /* K3 adjusts DRUM bus filter */
    groove_screen_control();
    sim_controls.encoders[4] = 0;
    groove_screen_control();
    save_ppm("build/ui-sound-drum-mix-edited.ppm");

    sim_controls.encoders[6] = 1; /* PRESETS recalls DARK ROOM kit */
    groove_screen_control();
    sim_controls.encoders[6] = 0;
    groove_screen_control();
    save_ppm("build/ui-sound-drum-dark-room-kit.ppm");
    sim_controls.encoders[2] = 5; /* manual edit marks kit CUSTOM */
    groove_screen_control();
    sim_controls.encoders[2] = 0;
    groove_screen_control();
    save_ppm("build/ui-sound-drum-custom-kit.ppm");
    sim_controls.encoders[6] = 1; /* recall PULSE RAW from CUSTOM */
    groove_screen_control();
    sim_controls.encoders[6] = 0;
    groove_screen_control();
    save_ppm("build/ui-sound-drum-kit-recalled.ppm");

    sim_controls.encoders[1] = 1; /* ALGORITHM selects BASS */
    groove_screen_control();
    save_ppm("build/ui-sound-bass.ppm");

    sim_controls.encoders[6] = 1; /* PRESETS -> DEEP SUB */
    groove_screen_control();
    save_ppm("build/ui-sound-bass-preset.ppm");

    sim_controls.encoders[2] = 1; /* edit the mode; the preset becomes CUSTOM */
    groove_screen_control();
    save_ppm("build/ui-sound-bass-custom.ppm");

    sim_controls.encoders[6] = 1; /* PRESETS recalls ACID RAW from CUSTOM */
    groove_screen_control();
    save_ppm("build/ui-sound-bass-recalled.ppm");

    sim_controls.encoders[1] = 1; /* ALGORITHM selects DX */
    groove_screen_control();
    save_ppm("build/ui-sound-dx-editor.ppm");

    sim_controls.encoders[6] = 1; /* PRESETS -> GLASS BELL */
    groove_screen_control();
    save_ppm("build/ui-sound-dx-preset.ppm");

    sim_controls.keys = 1u << 7; /* white key 5 selects operator 5 */
    groove_screen_control();
    sim_controls.keys = 0u;
    groove_screen_control();
    save_ppm("build/ui-sound-dx-op5.ppm");

    sim_controls.encoders[0] = 1; /* SELECT -> ENVELOPE bank */
    groove_screen_control();
    sim_controls.encoders[0] = 1; /* SELECT -> OPERATOR bank */
    groove_screen_control();
    sim_controls.encoders[5] = 1; /* K4 cycles selected operator to 6 */
    groove_screen_control();
    save_ppm("build/ui-sound-dx-op6.ppm");

    sim_controls.encoders[0] = -1; /* return to ENVELOPE bank */
    groove_screen_control();
    sim_controls.encoders[3] = 1; /* K2 edits DECAY -> CUSTOM */
    groove_screen_control();
    save_ppm("build/ui-sound-dx-custom.ppm");

    sim_controls.encoders[6] = 1; /* PRESETS recalls FM INIT */
    groove_screen_control();
    save_ppm("build/ui-sound-dx-recalled.ppm");

    sim_controls.encoders[1] = 1; /* DX -> SAMPLER */
    groove_screen_control();
    save_ppm("build/ui-sound-sampler-kick.ppm");
    sim_controls.keys = 1u << 6; /* white key 4 selects CLAP slot */
    groove_screen_control();
    sim_controls.keys = 0u;
    groove_screen_control();
    sim_controls.encoders[2] = 8; /* K1 edits sample level */
    groove_screen_control();
    sim_controls.encoders[2] = 0;
    groove_screen_control();
    sim_controls.encoders[3] = -10; /* K2 edits sample pan */
    groove_screen_control();
    sim_controls.encoders[3] = 0;
    groove_screen_control();
    sim_controls.encoders[4] = 12; /* K3 edits sample pitch */
    groove_screen_control();
    sim_controls.encoders[4] = 0;
    groove_screen_control();
    save_ppm("build/ui-sound-sampler-clap-edited.ppm");
    sim_controls.encoders[0] = 1; /* SELECT -> REGION bank */
    groove_screen_control();
    sim_controls.encoders[0] = 0;
    groove_screen_control();
    sim_controls.encoders[2] = 5; /* K1 trims sample start */
    groove_screen_control();
    sim_controls.encoders[2] = 0;
    groove_screen_control();
    sim_controls.encoders[3] = -8; /* K2 trims sample end */
    groove_screen_control();
    sim_controls.encoders[3] = 0;
    groove_screen_control();
    sim_controls.encoders[4] = 1; /* K3 cycles to LOOP mode */
    groove_screen_control();
    sim_controls.encoders[4] = 0;
    groove_screen_control();
    save_ppm("build/ui-sound-sampler-region-loop.ppm");
    sim_controls.encoders[4] = 1; /* LOOP -> REVERSE */
    groove_screen_control();
    sim_controls.encoders[4] = 0;
    groove_screen_control();
    save_ppm("build/ui-sound-sampler-region-reverse.ppm");
    sim_controls.encoders[4] = 1; /* REVERSE -> REVERSE LOOP */
    groove_screen_control();
    sim_controls.encoders[4] = 0;
    groove_screen_control();
    save_ppm("build/ui-sound-sampler-region-reverse-loop.ppm");
    sim_controls.encoders[0] = 1; /* SELECT -> ENVELOPE bank */
    groove_screen_control();
    sim_controls.encoders[0] = 0;
    groove_screen_control();
    sim_controls.encoders[2] = 10; /* K1 sets sample attack */
    groove_screen_control();
    sim_controls.encoders[2] = 0;
    groove_screen_control();
    sim_controls.encoders[3] = 24; /* K2 sets sample release */
    groove_screen_control();
    sim_controls.encoders[3] = 0;
    groove_screen_control();
    save_ppm("build/ui-sound-sampler-envelope.ppm");
    sim_controls.encoders[0] = -1; /* return to REGION bank */
    groove_screen_control();
    sim_controls.encoders[0] = 0;
    groove_screen_control();
    sim_controls.encoders[5] = 1; /* K4 next sample slot */
    groove_screen_control();
    sim_controls.encoders[5] = 0;
    groove_screen_control();
    save_ppm("build/ui-sound-sampler-next-slot.ppm");
    sim_controls.encoders[0] = -1; /* return to SOUND bank */
    groove_screen_control();
    sim_controls.encoders[0] = 0;
    groove_screen_control();
    sim_controls.encoders[6] = 1; /* PRESETS recalls RAW BANK from CUSTOM */
    groove_screen_control();
    sim_controls.encoders[6] = 0;
    groove_screen_control();
    save_ppm("build/ui-sound-sampler-raw-recalled.ppm");
    sim_controls.encoders[6] = 1; /* PRESETS -> DUST BANK */
    groove_screen_control();
    sim_controls.encoders[6] = 0;
    groove_screen_control();
    save_ppm("build/ui-sound-sampler-dust-bank.ppm");
    sim_controls.encoders[6] = 1; /* PRESETS -> TIGHT BANK */
    groove_screen_control();
    sim_controls.encoders[6] = 0;
    groove_screen_control();
    save_ppm("build/ui-sound-sampler-tight-bank.ppm");
    sim_controls.encoders[6] = 1; /* PRESETS -> METAL BANK */
    groove_screen_control();
    sim_controls.encoders[6] = 0;
    groove_screen_control();
    save_ppm("build/ui-sound-sampler-metal-bank.ppm");

    sim_controls.encoders[1] = -2; /* SAMPLER -> BASS */
    groove_screen_control();
    sim_controls.buttons = 1u << 8; /* HOME -> MIXER */
    groove_screen_control();
    sim_controls.buttons = 0u;
    groove_screen_control();
    save_ppm("build/ui-mixer.ppm");

    sim_controls.buttons = 1u << 11; /* SEQ -> PART MUTE */
    groove_screen_control();
    sim_controls.buttons = 0u;
    groove_screen_control();
    assert(pixel(8u, 72u) == 0xFD20u);
    save_ppm("build/ui-mute.ppm");

    sim_controls.keys = 1u << 0; /* first white key: DRUM mute */
    groove_screen_control();
    sim_controls.keys = 0u;
    groove_screen_control();
    sim_controls.keys = 1u << 2; /* raw key bit 2 is white key 2: BASS mute */
    groove_screen_control();
    sim_controls.keys = 0u;
    groove_screen_control();
    sim_controls.keys = 1u << 4; /* raw key bit 4 is white key 3: DX mute */
    groove_screen_control();
    sim_controls.keys = 0u;
    groove_screen_control();
    sim_controls.keys = 1u << 6; /* raw key bit 6 is white key 4: SAMPLER mute */
    groove_screen_control();
    sim_controls.keys = 0u;
    groove_screen_control();
    assert(pixel(8u, 72u) == 0xF800u);
    /* Advance the event-driven pixel burst without continuous redraw. */
    for (unsigned frame = 0; frame < 4u; ++frame) groove_screen_control();
    save_ppm("build/ui-mute-drum-muted.ppm");
    save_ppm("build/ui-mute-pixel-fx.ppm");
    for (unsigned frame = 0; frame < 12u; ++frame) groove_screen_control();
    assert(pixel(216u, 40u) == 0x0841u);
    save_ppm("build/ui-mute-pixel-fx-expired.ppm");

    /* With the DRUM master muted, the scheduled clip must remain silent. */
    sim_controls.buttons = 1u << 12;
    groove_screen_control();
    sim_controls.buttons = 0u;
    groove_screen_control();
    for (unsigned tick = 0; tick < 100u; ++tick) groove_screen_control();
    memset(audio, 0x7f, sizeof(audio));
    assert(fm1_app_render(audio, FM1_BLOCK_FRAMES) == 0);
    for (unsigned i = 0; i < FM1_BLOCK_WORDS; ++i) assert(audio[i] == 0);

    /* Stop, unmute DRUM, then relaunch with BASS still muted. */
    sim_controls.buttons = 1u << 12;
    groove_screen_control();
    sim_controls.buttons = 0u;
    groove_screen_control();
    for (unsigned tick = 0; tick < 100u; ++tick) groove_screen_control();

    sim_controls.buttons = 1u << 11; /* SEQ -> PART MUTE */
    groove_screen_control();
    sim_controls.buttons = 0u;
    groove_screen_control();
    sim_controls.keys = 1u << 0;
    groove_screen_control();
    sim_controls.keys = 0u;
    groove_screen_control();
    assert(pixel(8u, 72u) == 0xFD20u);
    save_ppm("build/ui-mute-drum-unmuted.ppm");

    sim_controls.buttons = 1u << 8; /* HOME -> MIXER */
    groove_screen_control();
    sim_controls.buttons = 0u;
    groove_screen_control();
    sim_controls.encoders[2] = 8; /* raw encoder 2 is K1: DRUM track level */
    groove_screen_control();
    (void)fm1_app_render(audio, FM1_BLOCK_FRAMES); /* drain bounded parameter queue */
    save_ppm("build/ui-mixer-k1.ppm");

    /* SELECT changes LEVEL -> PAN; K1 hard-pans the DRUM track left. */
    sim_controls.encoders[0] = 1;
    groove_screen_control();
    sim_controls.encoders[2] = -64;
    groove_screen_control();
    (void)fm1_app_render(audio, FM1_BLOCK_FRAMES); /* apply the new pan */
    save_ppm("build/ui-mixer-pan-left.ppm");

    /* GLOBAL must redraw when the live audio-health counters change. */
    sim_controls.buttons = 1u << 7; /* GLO -> GLOBAL */
    groove_screen_control();
    sim_controls.buttons = 0u;
    for (unsigned tick = 0; tick < 30u; ++tick) groove_screen_control();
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
        for (unsigned tick = 0; tick < 30u; ++tick) groove_screen_control();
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
        for (unsigned tick = 0; tick < 30u; ++tick) groove_screen_control();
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
    for (unsigned tick = 0; tick < 30u; ++tick) groove_screen_control();

    /* REC is deliberately honest until MIDI capture/overdub exists. */
    sim_controls.buttons = 1u << 13;
    groove_screen_control();
    sim_controls.buttons = 0u;
    groove_screen_control();
    save_ppm("build/ui-global-rec-not-ready.ppm");

    sim_controls.buttons = 1u << 12; /* PLAY queues the default DRUM clip */
    groove_screen_control();
    sim_controls.buttons = 0u;
    groove_screen_control();
    for (unsigned tick = 0; tick < 100u; ++tick) groove_screen_control();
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
    groove_screen_control();
    sim_controls.buttons = 0u;
    groove_screen_control();
    sim_controls.buttons = 1u << 11;
    groove_screen_control();
    sim_controls.buttons = 0u;
    groove_screen_control();
    sim_controls.keys = 1u << 0; /* mute DRUM */
    groove_screen_control();
    sim_controls.keys = 0u;
    groove_screen_control();
    sim_controls.keys = 1u << 2; /* unmute BASS */
    groove_screen_control();
    sim_controls.keys = 0u;
    groove_screen_control();
    assert(pixel(8u, 72u) == 0xF800u); /* DRUM muted */
    assert(pixel(66u, 72u) == 0x07FFu); /* BASS unmuted */
    sim_controls.buttons = 1u << 12;
    groove_screen_control();
    sim_controls.buttons = 0u;
    for (unsigned tick = 0; tick < 100u; ++tick) groove_screen_control();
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
    groove_screen_control();
    sim_controls.buttons = 0u;
    groove_screen_control();
    sim_controls.buttons = 1u << 11;
    groove_screen_control();
    sim_controls.buttons = 0u;
    groove_screen_control();
    sim_controls.keys = 1u << 2; /* mute BASS */
    groove_screen_control();
    sim_controls.keys = 0u;
    groove_screen_control();
    sim_controls.keys = 1u << 4; /* unmute DX */
    groove_screen_control();
    sim_controls.keys = 0u;
    groove_screen_control();
    assert(pixel(8u, 72u) == 0xF800u);
    assert(pixel(66u, 72u) == 0xF800u);
    assert(pixel(124u, 72u) != 0xF800u);
    sim_controls.buttons = 1u << 12;
    groove_screen_control();
    sim_controls.buttons = 0u;
    for (unsigned tick = 0; tick < 100u; ++tick) groove_screen_control();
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
    groove_screen_control(); /* observe the beat counter from the control task */
    save_ppm("build/ui-play-pixel-pulse.ppm");

    /* Stop DX, keep DRUM/BASS/DX muted and prove the seeded PCM sampler clip
       reaches the stereo target output on its own. */
    sim_controls.buttons = 1u << 12;
    groove_screen_control();
    sim_controls.buttons = 0u;
    groove_screen_control();
    sim_controls.buttons = 1u << 11;
    groove_screen_control();
    sim_controls.buttons = 0u;
    groove_screen_control();
    sim_controls.keys = 1u << 4; /* mute DX */
    groove_screen_control();
    sim_controls.keys = 0u;
    groove_screen_control();
    sim_controls.keys = 1u << 6; /* unmute SAMPLER */
    groove_screen_control();
    sim_controls.keys = 0u;
    groove_screen_control();
    sim_controls.buttons = 1u << 12;
    groove_screen_control();
    sim_controls.buttons = 0u;
    for (unsigned tick = 0; tick < 100u; ++tick) groove_screen_control();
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
    groove_screen_control();
    sim_controls.buttons = 0u;
    groove_screen_control();

    /* The main mixer must carry explicit mute markers for the three silent
       tracks while the SAMPLER remains live. */
    sim_controls.buttons = 1u << 8; /* HOME -> MIXER */
    groove_screen_control();
    sim_controls.buttons = 0u;
    groove_screen_control();
    assert(pixel(50u, 65u) == 0xF800u);  /* DRUM M marker */
    assert(pixel(108u, 65u) == 0xF800u); /* BASS M marker */
    assert(pixel(166u, 65u) == 0xF800u); /* DX M marker */
    save_ppm("build/ui-mixer-muted.ppm");

    /* EDIT is a one-tap route to the BASS sound page. Capture the three
       oscillator/filter/envelope banks and exercise the mode selector. */
    sim_controls.buttons = 1u << 6; /* EDIT */
    groove_screen_control();
    sim_controls.buttons = 0u;
    groove_screen_control();
    save_ppm("build/ui-sound-osc.ppm");
    sim_controls.encoders[0] = 1; /* SELECT -> FILTER bank */
    groove_screen_control();
    sim_controls.encoders[0] = 0;
    groove_screen_control();
    sim_controls.encoders[2] = 12; /* K1 -> cutoff */
    groove_screen_control();
    sim_controls.encoders[2] = 0;
    groove_screen_control();
    save_ppm("build/ui-sound-filter.ppm");
    sim_controls.encoders[0] = -1; /* SELECT -> OSC bank */
    groove_screen_control();
    sim_controls.encoders[0] = 0;
    groove_screen_control();
    sim_controls.encoders[2] = 1; /* K1 -> SUB mode */
    groove_screen_control();
    sim_controls.encoders[2] = 0;
    groove_screen_control();
    save_ppm("build/ui-sound-sub.ppm");
    puts("HATE target UI and fixed-point audio proof tests passed");
    return 0;
}
