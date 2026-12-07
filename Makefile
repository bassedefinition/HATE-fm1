CC ?= cc
CFLAGS ?= -O2 -g -std=c11 -Wall -Wextra -Wpedantic -Werror
SANFLAGS ?= -fsanitize=address,undefined -fno-omit-frame-pointer
BUILD := build
CORE := src/hate_core.c src/hate_rhythm.c src/hate_ui.c src/hate_clips.c src/hate_drum.c src/hate_bass.c src/hate_pattern.c src/hate_live.c src/hate_audio.c host/fm1_sim.c
.PHONY: all test twin ui-sim clean
all: test
$(BUILD):
	mkdir -p $(BUILD)
$(BUILD)/test_core: tests/test_core.c src/hate_core.c src/hate_core.h | $(BUILD)
	$(CC) $(CFLAGS) $(SANFLAGS) -Isrc -o $@ tests/test_core.c src/hate_core.c
$(BUILD)/test_rhythm: tests/test_rhythm.c src/hate_rhythm.c src/hate_rhythm.h src/hate_core.c src/hate_core.h | $(BUILD)
	$(CC) $(CFLAGS) $(SANFLAGS) -Isrc -o $@ tests/test_rhythm.c src/hate_rhythm.c src/hate_core.c
$(BUILD)/test_flash: tests/test_flash.c host/fm1_sim.c host/fm1_sim.h | $(BUILD)
	$(CC) $(CFLAGS) $(SANFLAGS) -Ihost -o $@ tests/test_flash.c host/fm1_sim.c
$(BUILD)/test_ui: tests/test_ui.c src/hate_ui.c src/hate_ui.h | $(BUILD)
	$(CC) $(CFLAGS) $(SANFLAGS) -Isrc -o $@ tests/test_ui.c src/hate_ui.c
$(BUILD)/test_clips: tests/test_clips.c src/hate_clips.c src/hate_clips.h | $(BUILD)
	$(CC) $(CFLAGS) $(SANFLAGS) -Isrc -o $@ tests/test_clips.c src/hate_clips.c
$(BUILD)/test_live: tests/test_live.c src/hate_ui.c src/hate_ui.h src/hate_clips.c src/hate_clips.h | $(BUILD)
	$(CC) $(CFLAGS) $(SANFLAGS) -Isrc -o $@ tests/test_live.c src/hate_ui.c src/hate_clips.c
$(BUILD)/test_drum: tests/test_drum.c src/hate_drum.c src/hate_drum.h | $(BUILD)
	$(CC) $(CFLAGS) $(SANFLAGS) -Isrc -o $@ tests/test_drum.c src/hate_drum.c
$(BUILD)/test_bass: tests/test_bass.c src/hate_bass.c src/hate_bass.h | $(BUILD)
	$(CC) $(CFLAGS) $(SANFLAGS) -Isrc -o $@ tests/test_bass.c src/hate_bass.c -lm
$(BUILD)/test_pattern: tests/test_pattern.c src/hate_pattern.c src/hate_pattern.h src/hate_core.c src/hate_core.h | $(BUILD)
	$(CC) $(CFLAGS) $(SANFLAGS) -Isrc -o $@ tests/test_pattern.c src/hate_pattern.c src/hate_core.c
$(BUILD)/test_live_runtime: tests/test_live_runtime.c src/hate_live.c src/hate_live.h src/hate_clips.c src/hate_clips.h src/hate_pattern.c src/hate_pattern.h src/hate_core.c src/hate_core.h | $(BUILD)
	$(CC) $(CFLAGS) $(SANFLAGS) -Isrc -o $@ tests/test_live_runtime.c src/hate_live.c src/hate_clips.c src/hate_pattern.c src/hate_core.c
$(BUILD)/test_target_bass: tests/test_target_bass.c src/hate_target_bass.c src/hate_target_bass.h host/fm1-stub/fm1.h | $(BUILD)
	$(CC) $(CFLAGS) $(SANFLAGS) -Ihost/fm1-stub -Isrc -o $@ tests/test_target_bass.c src/hate_target_bass.c
$(BUILD)/test_target_dx: tests/test_target_dx.c src/hate_target_dx.c src/hate_target_dx.h src/hate_target_bass.c src/hate_target_bass.h host/fm1-stub/fm1.h | $(BUILD)
	$(CC) $(CFLAGS) $(SANFLAGS) -Ihost/fm1-stub -Isrc -o $@ tests/test_target_dx.c src/hate_target_dx.c src/hate_target_bass.c
$(BUILD)/test_target_sampler: tests/test_target_sampler.c src/hate_target_sampler.c src/hate_target_sampler.h host/fm1-stub/fm1.h | $(BUILD)
	$(CC) $(CFLAGS) $(SANFLAGS) -Ihost/fm1-stub -Isrc -o $@ tests/test_target_sampler.c src/hate_target_sampler.c
$(BUILD)/test_target_dsp: tests/test_target_dsp.c src/hate_target_dsp.c src/hate_target_dsp.h host/fm1-stub/fm1.h | $(BUILD)
	$(CC) $(CFLAGS) $(SANFLAGS) -Ihost/fm1-stub -Isrc -o $@ tests/test_target_dsp.c src/hate_target_dsp.c
$(BUILD)/test_audio: tests/test_audio.c src/hate_audio.c src/hate_audio.h src/hate_bass.c src/hate_bass.h src/hate_drum.c src/hate_drum.h src/hate_live.c src/hate_live.h src/hate_clips.c src/hate_clips.h src/hate_pattern.c src/hate_pattern.h src/hate_core.c src/hate_core.h | $(BUILD)
	$(CC) $(CFLAGS) $(SANFLAGS) -Isrc -o $@ tests/test_audio.c src/hate_audio.c src/hate_bass.c src/hate_drum.c src/hate_live.c src/hate_clips.c src/hate_pattern.c src/hate_core.c -lm
$(BUILD)/ui_sim: host/ui_sim.c src/hate_target.c src/hate_target_dsp.c src/hate_target_bass.c src/hate_target_dx.c src/hate_target_dx.h src/hate_target_sampler.c src/hate_target_sampler.h src/hate_ui.c src/hate_ui.h src/hate_live.c src/hate_live.h src/hate_clips.c src/hate_clips.h src/hate_pattern.c src/hate_pattern.h src/hate_core.c src/hate_core.h host/fm1-stub/fm1.h host/fm1-stub/fm1_app.h host/fm1-stub/fm1_block.h src/hate_target_dsp.c src/hate_target_dsp.h src/hate_target_bass.c src/hate_target_bass.h | $(BUILD)
	$(CC) $(CFLAGS) $(SANFLAGS) -Ihost/fm1-stub -Isrc -o $@ host/ui_sim.c src/hate_target.c src/hate_target_dsp.c src/hate_target_bass.c src/hate_target_dx.c src/hate_target_sampler.c src/hate_ui.c src/hate_live.c src/hate_clips.c src/hate_pattern.c src/hate_core.c
$(BUILD)/twin: host/twin.c $(CORE) src/hate_core.h src/hate_rhythm.h src/hate_ui.h src/hate_clips.h src/hate_drum.h src/hate_bass.h src/hate_pattern.h src/hate_live.h src/hate_audio.h host/fm1_sim.h | $(BUILD)
	$(CC) $(CFLAGS) $(SANFLAGS) -Isrc -Ihost -o $@ host/twin.c $(CORE) -lm
test: $(BUILD)/test_core $(BUILD)/test_rhythm $(BUILD)/test_flash $(BUILD)/test_ui $(BUILD)/test_clips $(BUILD)/test_live $(BUILD)/test_drum $(BUILD)/test_bass $(BUILD)/test_pattern $(BUILD)/test_live_runtime $(BUILD)/test_audio $(BUILD)/test_target_dsp $(BUILD)/test_target_bass $(BUILD)/test_target_dx $(BUILD)/test_target_sampler $(BUILD)/ui_sim
	ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 ./$(BUILD)/test_core
	ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 ./$(BUILD)/test_rhythm
	ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 ./$(BUILD)/test_flash
	ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 ./$(BUILD)/test_ui
	ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 ./$(BUILD)/test_clips
	ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 ./$(BUILD)/test_live
	ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 ./$(BUILD)/test_drum
	ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 ./$(BUILD)/test_bass
	ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 ./$(BUILD)/test_pattern
	ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 ./$(BUILD)/test_live_runtime
	ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 ./$(BUILD)/test_audio
	ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 ./$(BUILD)/test_target_dsp
	ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 ./$(BUILD)/test_target_bass
	ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 ./$(BUILD)/test_target_dx
	ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 ./$(BUILD)/test_target_sampler
	ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 ./$(BUILD)/ui_sim
	@echo "ALL TESTS PASSED"

ui-sim: $(BUILD)/ui_sim
	./$(BUILD)/ui_sim

twin: $(BUILD)/twin
	ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 sh host/twin.sh
clean:
	rm -rf $(BUILD)
