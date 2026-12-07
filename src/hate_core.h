#ifndef HATE_CORE_H
#define HATE_CORE_H
#include <stddef.h>
#include <stdint.h>
#define HATE_TRACK_COUNT 4u
#define HATE_EVENT_CAPACITY 512u
typedef enum { HATE_DRUM = 0, HATE_BASS, HATE_DX, HATE_SAMPLER } hate_track;
typedef enum { HATE_NOTE_ON = 1, HATE_NOTE_OFF = 2, HATE_TRIGGER = 3 } hate_event_kind;
typedef enum { HATE_EVENT_ACCENT = 1u, HATE_EVENT_SLIDE = 2u } hate_event_flag;
typedef struct { uint64_t tick; uint8_t track, kind, note, velocity, flags; uint16_t gate_ticks; } hate_event;
typedef struct { hate_event events[HATE_EVENT_CAPACITY]; size_t count; uint64_t now; uint32_t rejected, overflowed; } hate_scheduler;
typedef void (*hate_event_fn)(void *user, const hate_event *event);
void hate_scheduler_init(hate_scheduler *scheduler);
int hate_schedule(hate_scheduler *scheduler, const hate_event *event);
/* Atomic batch insertion: either every event is queued, or none are. */
int hate_schedule_batch(hate_scheduler *scheduler, const hate_event *events, size_t count);
/* Remove queued events for one track at or after a tick. */
int hate_scheduler_cancel_track_from(hate_scheduler *scheduler, uint8_t track, uint64_t from_tick);
int hate_advance(hate_scheduler *scheduler, uint64_t target_tick, hate_event_fn callback, void *user);
#endif
