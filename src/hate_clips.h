#ifndef HATE_CLIPS_H
#define HATE_CLIPS_H

#include <stdint.h>

#define HATE_CLIP_TRACKS 4u
#define HATE_CLIP_SLOTS 4u
#define HATE_CLIP_NONE 0xFFu

typedef struct {
    uint8_t active_slot;
    uint8_t queued_slot;
    uint8_t queued_valid;
    uint64_t queued_tick;
} hate_clip_track_state;

typedef struct {
    hate_clip_track_state track[HATE_CLIP_TRACKS];
    uint8_t available_mask[HATE_CLIP_TRACKS];
    uint64_t quantize_ticks;
    uint64_t now_tick;
} hate_clips;

/* Fixed-capacity clip launcher model. No allocation, I/O or audio rendering. */
int hate_clips_init(hate_clips *clips, uint64_t quantize_ticks);
int hate_clips_set_available(hate_clips *clips, uint8_t track, uint8_t slot,
                             int available);
/* Requests launch at the next quantization boundary; a later request replaces that track's queued target. */
int hate_clips_request_slot(hate_clips *clips, uint8_t track, uint8_t slot,
                            uint64_t now_tick);
/* Queues every available clip in the scene at one shared boundary; empty scene cells leave their track unchanged. */
int hate_clips_request_scene(hate_clips *clips, uint8_t slot, uint64_t now_tick);
int hate_clips_request_stop(hate_clips *clips, uint8_t track, uint64_t now_tick);
int hate_clips_request_stop_all(hate_clips *clips, uint64_t now_tick);
/* Applies due launches/stops. Returns number of tracks changed, or -1 on backwards time. */
int hate_clips_advance(hate_clips *clips, uint64_t target_tick);

#endif
