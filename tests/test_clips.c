#include "hate_clips.h"
#include <assert.h>
#include <stdio.h>

static void test_quantized_launch_and_queued_state(void)
{
    hate_clips c;
    assert(hate_clips_init(&c, 384u) == 0);
    assert(hate_clips_set_available(&c, 1u, 2u, 1) == 0);
    assert(hate_clips_request_slot(&c, 1u, 2u, 96u) == 0);
    assert(c.track[1].queued_valid == 1u);
    assert(c.track[1].queued_slot == 2u);
    assert(c.track[1].queued_tick == 384u);
    assert(c.track[1].active_slot == HATE_CLIP_NONE);
    assert(hate_clips_advance(&c, 383u) == 0);
    assert(c.track[1].active_slot == HATE_CLIP_NONE);
    assert(hate_clips_advance(&c, 384u) == 1);
    assert(c.track[1].active_slot == 2u);
    assert(c.track[1].queued_valid == 0u);
}

static void test_last_request_wins_before_boundary(void)
{
    hate_clips c;
    assert(hate_clips_init(&c, 96u) == 0);
    assert(hate_clips_set_available(&c, 0u, 0u, 1) == 0);
    assert(hate_clips_set_available(&c, 0u, 3u, 1) == 0);
    assert(hate_clips_request_slot(&c, 0u, 0u, 12u) == 0);
    assert(hate_clips_request_slot(&c, 0u, 3u, 70u) == 0);
    assert(c.track[0].queued_slot == 3u);
    assert(c.track[0].queued_tick == 96u);
    assert(hate_clips_advance(&c, 96u) == 1);
    assert(c.track[0].active_slot == 3u);
}

static void test_scene_launch_is_synchronized_and_skips_empty_cells(void)
{
    hate_clips c;
    assert(hate_clips_init(&c, 192u) == 0);
    assert(hate_clips_set_available(&c, 0u, 1u, 1) == 0);
    assert(hate_clips_set_available(&c, 2u, 1u, 1) == 0);
    assert(hate_clips_set_available(&c, 3u, 1u, 1) == 0);
    assert(hate_clips_request_scene(&c, 1u, 200u) == 3);
    assert(c.track[0].queued_tick == 384u);
    assert(c.track[2].queued_tick == 384u);
    assert(c.track[3].queued_tick == 384u);
    assert(c.track[1].queued_valid == 0u);
    assert(hate_clips_advance(&c, 384u) == 3);
    assert(c.track[0].active_slot == 1u);
    assert(c.track[2].active_slot == 1u);
    assert(c.track[3].active_slot == 1u);
    assert(c.track[1].active_slot == HATE_CLIP_NONE);
}

static void test_quantized_stop_and_validation(void)
{
    hate_clips c;
    assert(hate_clips_init(&c, 100u) == 0);
    assert(hate_clips_set_available(&c, 2u, 0u, 1) == 0);
    assert(hate_clips_request_slot(&c, 2u, 0u, 0u) == 0);
    assert(hate_clips_advance(&c, 100u) == 1);
    assert(c.track[2].active_slot == 0u);
    assert(hate_clips_request_stop(&c, 2u, 101u) == 0);
    assert(c.track[2].queued_valid == 1u);
    assert(c.track[2].queued_slot == HATE_CLIP_NONE);
    assert(hate_clips_advance(&c, 200u) == 1);
    assert(c.track[2].active_slot == HATE_CLIP_NONE);
    assert(hate_clips_request_slot(&c, 9u, 0u, 0u) == -1);
    assert(hate_clips_request_scene(&c, 9u, 0u) == -1);
    assert(hate_clips_advance(&c, 199u) == -1);
    assert(hate_clips_init(&c, 0u) == -1);
}

int main(void)
{
    test_quantized_launch_and_queued_state();
    test_last_request_wins_before_boundary();
    test_scene_launch_is_synchronized_and_skips_empty_cells();
    test_quantized_stop_and_validation();
    puts("HATE clip launcher tests passed");
    return 0;
}
