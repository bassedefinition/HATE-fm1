#ifndef HATE_HOST_FM1_H
#define HATE_HOST_FM1_H
#include <stddef.h>
#include <stdint.h>
#define FM1_SCREEN_WIDTH 240u
#define FM1_SCREEN_HEIGHT 240u
#define FM1_AUDIO_CODE
struct fm1_controls {
    uint32_t keys;
    uint32_t buttons;
    int16_t encoders[7];
    uint16_t knob;
    uint16_t battery;
};
struct fm1_audio_stats {
    uint32_t blocks, short_intervals, overruns, peak_ticks;
};
void fm1_audio_stats_read(struct fm1_audio_stats *stats);
void fm1_controls_init(void);
uint32_t fm1_millis(void);
void fm1_screen_init(void);
int fm1_controls_read(struct fm1_controls *out);
void fm1_screen_fill(unsigned x, unsigned y, unsigned w, unsigned h, uint16_t colour);
int fm1_screen_blit(unsigned x, unsigned y, unsigned w, unsigned h,
                    const uint16_t *pixels, size_t count);
#endif
