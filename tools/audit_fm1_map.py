#!/usr/bin/env python3
"""Audit the FM-1 map for all four target engines, audio code, UI state and queues."""

from __future__ import annotations

import argparse
from pathlib import Path
import sys

RAM0_BEGIN = 0x1C00000
RAM0_END = 0x1C7FE00


def parse_row(line: str):
    fields = line.split()
    if len(fields) < 5:
        return None
    try:
        vma = int(fields[0], 16)
        lma = int(fields[1], 16)
        size = int(fields[2], 16)
        align = int(fields[3], 10)
    except ValueError:
        return None
    return vma, lma, size, align, " ".join(fields[4:])


def require(condition: bool, message: str) -> None:
    if not condition:
        raise ValueError(message)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("map_file", type=Path)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()

    try:
        lines = args.map_file.read_text(errors="strict").splitlines()
        rows = [row for line in lines if (row := parse_row(line)) is not None]

        def section(object_suffix: str, section_name: str):
            marker = f"{object_suffix}:({section_name})"
            matches = [row for row in rows if marker in row[4]]
            require(len(matches) == 1,
                    f"expected one map entry for {marker}, found {len(matches)}")
            return matches[0]

        def symbol(name: str):
            matches = [row for row in rows if row[4] == name]
            require(len(matches) == 1,
                    f"expected one map symbol named {name}, found {len(matches)}")
            return matches[0]

        def section_containing(object_suffix: str, section_prefix: str, sym):
            address = sym[0]
            matches = [
                row for row in rows
                if object_suffix in row[4] and ":(" in row[4] and
                section_prefix in row[4] and row[0] <= address < row[0] + row[2]
            ]
            require(len(matches) == 1,
                    f"expected one {section_prefix} section containing {sym[4]}, found {len(matches)}")
            return matches[0]

        def in_ram(name: str, row) -> None:
            address, _, size, _, _ = row
            require(RAM0_BEGIN <= address < RAM0_END,
                    f"{name} VMA 0x{address:08x} is outside RAM0")
            require(size == 0 or address + size <= RAM0_END,
                    f"{name} extends beyond RAM0")

        def within(name: str, sym, sec) -> None:
            address, _, size, _, _ = sym
            start, _, section_size, _, _ = sec
            require(start <= address and address + size <= start + section_size,
                    f"{name} is not fully contained in its expected RAM section")

        ram0_data = next((row for row in rows if row[4] == ".ram0_data"), None)
        ram0_bss = next((row for row in rows if row[4] == ".ram0_bss"), None)
        require(ram0_data is not None and ram0_bss is not None,
                "expected RAM0 data and BSS output sections")
        require(ram0_data[0] == RAM0_BEGIN and
                ram0_bss[0] == ram0_data[0] + ram0_data[2],
                "RAM0 data/BSS sections are not contiguous from RAM0 base")
        ram0_static = ram0_data[2] + ram0_bss[2]
        ram0_window = RAM0_END - RAM0_BEGIN
        require(ram0_static <= ram0_window,
                "RAM0 static sections exceed the linker VMA window")

        app_code = section("hate_target.c.o", ".volatile_ram_code")
        dsp_code = section("hate_target_dsp.c.o", ".volatile_ram_code")
        dsp_table = section("hate_target_dsp.c.o", ".volatile_ram.fm1")
        bass_code = section("hate_target_bass.c.o", ".volatile_ram_code")
        bass_table = section("hate_target_bass.c.o", ".volatile_ram.fm1")
        dx_code = section("hate_target_dx.c.o", ".volatile_ram_code")
        dx_data = section("hate_target_dx.c.o", ".volatile_ram.fm1")
        sampler_code = section("hate_target_sampler.c.o", ".volatile_ram_code")
        sampler_data = section("hate_target_sampler.c.o", ".volatile_ram.fm1")
        sampler_render = symbol("hate_target_sampler_render")
        sampler_sine = symbol("sampler_sine")
        sampler_pitch_ratio = symbol("sampler_pitch_ratio_q16")
        sampler_ram = symbol("sampler_sample_ram")
        sampler_lengths = symbol("sampler_sample_length")
        sampler_preview_min = symbol("sampler_preview_min")
        sampler_preview_max = symbol("sampler_preview_max")
        sampler_voices = symbol("sampler_voices")
        sampler_trigger_slots = symbol("sampler_trigger_slot")
        sampler_trigger_velocity = symbol("sampler_trigger_velocity")
        sampler_trigger_head = symbol("sampler_trigger_head")
        sampler_trigger_tail = symbol("sampler_trigger_tail")
        sampler_param_slots = symbol("sampler_param_slot")
        sampler_param_levels = symbol("sampler_param_level")
        sampler_param_pans = symbol("sampler_param_pan")
        sampler_param_pitch = symbol("sampler_param_pitch")
        sampler_param_start = symbol("sampler_param_start")
        sampler_param_end = symbol("sampler_param_end")
        sampler_param_mode = symbol("sampler_param_mode")
        sampler_param_attack = symbol("sampler_param_attack")
        sampler_param_release = symbol("sampler_param_release")
        sampler_slot_start = symbol("sampler_slot_start")
        sampler_slot_end = symbol("sampler_slot_end")
        sampler_slot_mode = symbol("sampler_slot_mode")
        sampler_slot_attack = symbol("sampler_slot_attack")
        sampler_slot_release = symbol("sampler_slot_release")
        sampler_param_head = symbol("sampler_param_head")
        sampler_param_tail = symbol("sampler_param_tail")
        sampler_muted = symbol("sampler_muted")
        sampler_render_active = symbol("sampler_render_active")
        sampler_loading = symbol("sampler_loading")
        sampler_peak = symbol("sampler_peak_level")
        sampler_ui_params = symbol("g_sampler_params")
        sampler_ui_cache = symbol("g_sampler_param_cache")
        sampler_ui_sections = [
            section_containing("hate_target.c.o", ".bss", item)
            for item in (sampler_ui_params, sampler_ui_cache)
        ]
        sampler_gain = symbol("sampler_slot_gain_q15")
        sampler_pan_l = symbol("sampler_slot_pan_l_q15")
        sampler_pan_r = symbol("sampler_slot_pan_r_q15")
        sampler_step = symbol("sampler_slot_step_q16")
        sampler_next = symbol("sampler_next_voice")
        sampler_bss_symbols = (
            sampler_ram, sampler_lengths, sampler_preview_min, sampler_preview_max, sampler_voices,
            sampler_trigger_slots, sampler_trigger_velocity,
            sampler_trigger_head, sampler_trigger_tail,
            sampler_param_slots, sampler_param_levels, sampler_param_pans,
            sampler_param_pitch, sampler_param_start, sampler_param_end,
            sampler_param_mode, sampler_param_attack, sampler_param_release,
            sampler_slot_start, sampler_slot_end, sampler_slot_mode,
            sampler_slot_attack, sampler_slot_release, sampler_param_head, sampler_param_tail,
            sampler_muted, sampler_render_active, sampler_loading, sampler_peak,
            sampler_gain, sampler_pan_l, sampler_pan_r,
            sampler_step, sampler_next,
        )
        sampler_bss_sections = [
            section_containing("hate_target_sampler.c.o", ".bss", item)
            for item in sampler_bss_symbols
        ]
        app_render = symbol("fm1_app_render")
        dsp_render = symbol("hate_target_dsp_render")
        bass_render = symbol("hate_target_bass_render")
        bass_pitch = symbol("hate_target_pitch_increment")
        bass_state = symbol("bass")
        bass_event_queue = symbol("event_queue")
        bass_event_head, bass_event_tail = symbol("event_head"), symbol("event_tail")
        bass_param_queue = symbol("param_queue")
        bass_param_head, bass_param_tail = symbol("bass_param_head"), symbol("bass_param_tail")
        bass_muted = symbol("bass_muted")
        bass_peak = symbol("bass_peak_level")
        bass_muted_section = section_containing("hate_target_bass.c.o", ".bss", bass_muted)
        bass_peak_section = section_containing("hate_target_bass.c.o", ".bss", bass_peak)
        bass_gate_active = symbol("g_bass_gate_active")
        bass_gate_tick = symbol("g_bass_gate_off_tick")
        bass_params_valid = symbol("g_bass_params_valid")
        bass_ui_params = symbol("g_bass_params_ui")
        bass_ui_cache = symbol("g_bass_params_cache")
        text_buffer = symbol("text_pixels")
        text_buffer_section = section_containing("hate_target.c.o", ".bss", text_buffer)
        meter_drawn = symbol("g_meter_drawn")
        meter_last_ms = symbol("g_meter_last_ms")
        tempo_bpm = symbol("g_tempo_bpm")
        global_swing = symbol("g_global_swing")
        tempo_bpm_section = section_containing("hate_target.c.o", ".data", tempo_bpm)
        global_swing_section = section_containing("hate_target.c.o", ".data", global_swing)
        clock_last_ms = symbol("g_clock_last_ms")
        clock_remainder = symbol("g_clock_remainder")
        target_tick = symbol("g_target_tick")
        clock_runtime_sections = [
            section_containing("hate_target.c.o", ".bss", item)
            for item in (clock_last_ms, clock_remainder, target_tick)
        ]
        audio_peak_percent = symbol("g_audio_peak_percent")
        audio_overruns = symbol("g_audio_overruns")
        audio_short_intervals = symbol("g_audio_short_intervals")
        audio_stats_last_ms = symbol("g_audio_stats_last_ms")
        audio_stats_valid = symbol("g_audio_stats_valid")
        audio_health_symbols = (
            audio_peak_percent, audio_overruns, audio_short_intervals,
            audio_stats_last_ms, audio_stats_valid,
        )
        audio_health_sections = [
            section_containing("hate_target.c.o", ".bss", item)
            for item in audio_health_symbols
        ]
        target_bass_ui_sections = [
            section_containing("hate_target.c.o", ".bss", item)
            for item in (bass_gate_active, bass_gate_tick, bass_params_valid,
                         bass_ui_params, bass_ui_cache, meter_drawn, meter_last_ms)
        ]
        dx_render = symbol("hate_target_dx_render")
        dx_sine = symbol("dx_sine_table")
        dx_mod_mask = symbol("dx_mod_mask")
        dx_voices = symbol("dx_voices")
        dx_events = symbol("dx_events")
        dx_param_events = symbol("dx_param_events")
        dx_params = symbol("dx_params")
        dx_event_head, dx_event_tail = symbol("dx_event_head"), symbol("dx_event_tail")
        dx_param_head, dx_param_tail = symbol("dx_param_head"), symbol("dx_param_tail")
        dx_muted = symbol("dx_muted")
        dx_peak = symbol("dx_peak_level")
        dx_clamp = symbol("dx_clamp_increment")
        dx_derive = symbol("dx_derive_params")
        dx_allocate = symbol("dx_allocate_voice")
        dx_start = symbol("dx_start_note")
        dx_apply = symbol("dx_apply_queues")
        dx_bss_sections = [
            section_containing("hate_target_dx.c.o", ".bss", item)
            for item in (dx_voices, dx_events, dx_param_events, dx_params,
                         dx_event_head, dx_event_tail, dx_param_head,
                         dx_param_tail, dx_muted, dx_peak)
        ]
        wavetable = symbol("kick_sine")
        voices = symbol("voices")
        bass_state_section = section_containing("hate_target_bass.c.o", ".bss", bass_state)
        bass_event_section = section_containing("hate_target_bass.c.o", ".bss", bass_event_queue)
        bass_event_head_section = section_containing("hate_target_bass.c.o", ".bss", bass_event_head)
        bass_event_tail_section = section_containing("hate_target_bass.c.o", ".bss", bass_event_tail)
        bass_param_section = section_containing("hate_target_bass.c.o", ".bss", bass_param_queue)
        bass_param_head_section = section_containing("hate_target_bass.c.o", ".bss", bass_param_head)
        bass_param_tail_section = section_containing("hate_target_bass.c.o", ".bss", bass_param_tail)
        live_state = symbol("g_live")
        live_section = section("hate_target.c.o", ".bss.g_live")

        trigger_names = ("trigger_queue_voice", "trigger_queue_velocity", "trigger_queue_flags")
        trigger_symbols = [symbol(name) for name in trigger_names]
        trigger_sections = [
            section_containing("hate_target_dsp.c.o", ".bss", item)
            for item in trigger_symbols
        ]
        trigger_head, trigger_tail = symbol("trigger_head"), symbol("trigger_tail")
        trigger_index_sections = [
            section_containing("hate_target_dsp.c.o", ".bss", trigger_head),
            section_containing("hate_target_dsp.c.o", ".bss", trigger_tail),
        ]

        param_names = (
            "param_queue_target", "param_queue_gain", "param_queue_pan_l",
            "param_queue_pan_r", "param_queue_tone",
        )
        param_symbols = [symbol(name) for name in param_names]
        param_sections = [
            section_containing("hate_target_dsp.c.o", ".bss", item)
            for item in param_symbols
        ]
        param_head, param_tail = symbol("param_head"), symbol("param_tail")
        param_index_sections = [
            section_containing("hate_target_dsp.c.o", ".bss", param_head),
            section_containing("hate_target_dsp.c.o", ".bss", param_tail),
        ]

        audio_state_names = (
            "voice_gain_q15", "voice_pan_l_q15", "voice_pan_r_q15",
            "voice_tone_q15", "master_gain_q15", "master_pan_l_q15",
            "master_pan_r_q15", "master_tone_q15", "master_filter_l",
            "master_filter_r", "kick_count", "mute_mask_low", "mute_mask_high",
            "trigger_sequence", "drum_peak_level",
        )
        audio_state = [symbol(name) for name in audio_state_names]
        audio_state_sections = [
            section_containing("hate_target_dsp.c.o", ".bss", item)
            for item in audio_state
        ]

        for name, row in (
            ("FM-1 app render code", app_code),
            ("target DRUM render code", dsp_code),
            ("target DRUM lookup tables", dsp_table),
            ("target BASS render code", bass_code),
            ("target BASS pitch table", bass_table),
            ("target DX render code", dx_code),
            ("target DX tables", dx_data),
            ("target SAMPLER render code", sampler_code),
            ("target SAMPLER sine table", sampler_data),
            ("target SAMPLER render", sampler_render),
            ("SAMPLER sine table", sampler_sine),
            ("SAMPLER sample RAM", sampler_ram),
            ("SAMPLER sample lengths", sampler_lengths),
            ("SAMPLER waveform preview min", sampler_preview_min),
            ("SAMPLER waveform preview max", sampler_preview_max),
            ("SAMPLER voices", sampler_voices),
            ("SAMPLER pitch ratio table", sampler_pitch_ratio),
            ("SAMPLER trigger queue", sampler_trigger_slots),
            ("SAMPLER parameter queue", sampler_param_slots),
            ("SAMPLER mute state", sampler_muted),
            ("SAMPLER peak state", sampler_peak),
            ("SAMPLER UI parameters", sampler_ui_params),
            ("SAMPLER UI parameter cache", sampler_ui_cache),
            ("FM-1 app render", app_render),
            ("target DRUM render", dsp_render),
            ("target BASS render", bass_render),
            ("BASS pitch table", bass_pitch),
            ("BASS state", bass_state),
            ("BASS event queue", bass_event_queue),
            ("BASS parameter queue", bass_param_queue),
            ("BASS event head", bass_event_head),
            ("BASS event tail", bass_event_tail),
            ("BASS parameter head", bass_param_head),
            ("BASS parameter tail", bass_param_tail),
            ("BASS mute state", bass_muted),
            ("BASS mute section", bass_muted_section),
            ("BASS peak state", bass_peak),
            ("BASS peak section", bass_peak_section),
            ("BASS gate active", bass_gate_active),
            ("BASS gate tick", bass_gate_tick),
            ("BASS params valid", bass_params_valid),
            ("BASS UI params", bass_ui_params),
            ("BASS UI cache", bass_ui_cache),
            ("DX render", dx_render),
            ("DX sine table", dx_sine),
            ("DX algorithm modulation masks", dx_mod_mask),
            ("DX voices", dx_voices),
            ("DX note queue", dx_events),
            ("DX parameter queue", dx_param_events),
            ("DX parameters", dx_params),
            ("DX event head", dx_event_head),
            ("DX event tail", dx_event_tail),
            ("DX parameter head", dx_param_head),
            ("DX parameter tail", dx_param_tail),
            ("DX mute state", dx_muted),
            ("DX peak state", dx_peak),
            ("DX dispatch helpers", dx_clamp),
            ("DX parameter derivation", dx_derive),
            ("DX voice allocator", dx_allocate),
            ("DX note start", dx_start),
            ("DX queue drain", dx_apply),
            ("UI text tile buffer", text_buffer),
            ("UI text tile buffer section", text_buffer_section),
            ("UI peak meter cache", meter_drawn),
            ("UI peak meter clock", meter_last_ms),
            ("Global tempo state", tempo_bpm),
            ("Global swing state", global_swing),
            ("Clock last-ms state", clock_last_ms),
            ("Clock fractional remainder", clock_remainder),
            ("Target tick accumulator", target_tick),
            ("Audio peak percent", audio_peak_percent),
            ("Audio overrun counter", audio_overruns),
            ("Audio short-interval counter", audio_short_intervals),
            ("Audio stats timestamp", audio_stats_last_ms),
            ("Audio stats valid flag", audio_stats_valid),
            ("DRUM sine table", wavetable),
            ("DRUM voice states", voices),
            ("LIVE runtime state", live_state),
            ("trigger queue head", trigger_head),
            ("trigger queue tail", trigger_tail),
            ("parameter queue head", param_head),
            ("parameter queue tail", param_tail),
        ):
            in_ram(name, row)

        for name, sym, sec in zip(trigger_names, trigger_symbols, trigger_sections):
            in_ram(name, sym)
            in_ram(name + " section", sec)
            within(name, sym, sec)
        for name, sym, sec in zip(param_names, param_symbols, param_sections):
            in_ram(name, sym)
            in_ram(name + " section", sec)
            within(name, sym, sec)
        for name, sym, sec in zip(audio_state_names, audio_state, audio_state_sections):
            in_ram(name, sym)
            in_ram(name + " section", sec)
            within(name, sym, sec)
        for name, sym, sec in (
            ("trigger_head", trigger_head, trigger_index_sections[0]),
            ("trigger_tail", trigger_tail, trigger_index_sections[1]),
            ("param_head", param_head, param_index_sections[0]),
            ("param_tail", param_tail, param_index_sections[1]),
        ):
            within(name, sym, sec)

        voices_section = section_containing("hate_target_dsp.c.o", ".bss", voices)
        live_section_start = live_section[0]
        within("fm1_app_render", app_render, app_code)
        within("hate_target_dsp_render", dsp_render, dsp_code)
        within("hate_target_bass_render", bass_render, bass_code)
        within("BASS pitch table", bass_pitch, bass_table)
        within("DX render", dx_render, dx_code)
        within("DX sine table", dx_sine, dx_data)
        within("DX modulation masks", dx_mod_mask, dx_data)
        within("SAMPLER render", sampler_render, sampler_code)
        within("SAMPLER sine table", sampler_sine, sampler_data)
        within("SAMPLER pitch ratio table", sampler_pitch_ratio, sampler_data)
        for name, sym, sec in zip(
            ("SAMPLER sample RAM", "SAMPLER sample lengths", "SAMPLER preview min",
             "SAMPLER preview max", "SAMPLER voices",
             "SAMPLER trigger slots", "SAMPLER trigger velocities",
             "SAMPLER trigger head", "SAMPLER trigger tail",
             "SAMPLER parameter slots", "SAMPLER parameter levels",
             "SAMPLER parameter pans", "SAMPLER parameter pitch",
             "SAMPLER parameter start", "SAMPLER parameter end",
             "SAMPLER parameter mode", "SAMPLER parameter attack", "SAMPLER parameter release",
             "SAMPLER slot start", "SAMPLER slot end", "SAMPLER slot mode",
             "SAMPLER slot attack", "SAMPLER slot release", "SAMPLER parameter head", "SAMPLER parameter tail",
             "SAMPLER mute", "SAMPLER render active", "SAMPLER loading", "SAMPLER peak state", "SAMPLER slot gain", "SAMPLER slot pan L",
             "SAMPLER slot pan R", "SAMPLER slot step", "SAMPLER voice index"),
            sampler_bss_symbols, sampler_bss_sections,
        ):
            in_ram(name, sym)
            in_ram(name + " section", sec)
            within(name, sym, sec)
        for name, sym, sec in zip(
            ("DX voices", "DX note queue", "DX parameter queue", "DX parameters",
             "DX event head", "DX event tail", "DX parameter head",
             "DX parameter tail", "DX mute state", "DX peak state"),
            (dx_voices, dx_events, dx_param_events, dx_params, dx_event_head,
             dx_event_tail, dx_param_head, dx_param_tail, dx_muted, dx_peak),
            dx_bss_sections,
        ):
            within(name, sym, sec)
        for name, sym in (("DX clamp", dx_clamp), ("DX derive", dx_derive),
                          ("DX allocate", dx_allocate), ("DX note start", dx_start),
                          ("DX queue drain", dx_apply)):
            within(name, sym, dx_code)
        within("BASS state", bass_state, bass_state_section)
        within("BASS event queue", bass_event_queue, bass_event_section)
        within("BASS event head", bass_event_head, bass_event_head_section)
        within("BASS event tail", bass_event_tail, bass_event_tail_section)
        within("BASS parameter queue", bass_param_queue, bass_param_section)
        within("BASS parameter head", bass_param_head, bass_param_head_section)
        within("BASS parameter tail", bass_param_tail, bass_param_tail_section)
        within("BASS mute state", bass_muted, bass_muted_section)
        within("BASS peak state", bass_peak, bass_peak_section)
        within("SAMPLER UI parameters", sampler_ui_params, sampler_ui_sections[0])
        within("SAMPLER UI parameter cache", sampler_ui_cache, sampler_ui_sections[1])
        within("Global tempo state", tempo_bpm, tempo_bpm_section)
        within("Global swing state", global_swing, global_swing_section)
        for name, sym, sec in zip(
            ("Clock last-ms state", "Clock fractional remainder", "Target tick accumulator"),
            (clock_last_ms, clock_remainder, target_tick),
            clock_runtime_sections,
        ):
            within(name, sym, sec)
        for name, sym, sec in zip(
            ("Audio peak percent", "Audio overrun counter", "Audio short-interval counter",
             "Audio stats timestamp", "Audio stats valid flag"),
            audio_health_symbols,
            audio_health_sections,
        ):
            within(name, sym, sec)
        for name, sym, sec in zip(
            ("BASS gate active", "BASS gate tick", "BASS params valid",
             "BASS UI params", "BASS UI cache", "UI peak meter cache",
             "UI peak meter clock"),
            (bass_gate_active, bass_gate_tick, bass_params_valid,
             bass_ui_params, bass_ui_cache, meter_drawn, meter_last_ms),
            target_bass_ui_sections,
        ):
            within(name, sym, sec)
        within("UI text tile buffer", text_buffer, text_buffer_section)
        within("DRUM sine table", wavetable, dsp_table)
        within("DRUM voices", voices, voices_section)
        within("LIVE runtime state", live_state, live_section)
        require(live_state[2] <= 16384,
                f"LIVE runtime state unexpectedly large: {live_state[2]} bytes")
        require(app_render[2] <= 256,
                f"FM-1 app mixer/limiter hook unexpectedly large: {app_render[2]} bytes")
        require(dsp_render[2] <= 4096,
                f"target DRUM render routine unexpectedly large: {dsp_render[2]} bytes")
        require(bass_render[2] <= 4096,
                f"target BASS render routine unexpectedly large: {bass_render[2]} bytes")
        require(dx_sine[2] == 512 and dx_mod_mask[2] == 48,
                "DX sine/modulation tables have unexpected sizes")
        require(dx_events[2] == 128 and dx_param_events[2] == 208 and
                dx_params[2] == 26,
                "DX fixed-capacity queues/parameter state have unexpected sizes")
        require(dx_voices[2] <= 256,
                f"DX voice state unexpectedly large: {dx_voices[2]} bytes")
        require(dx_event_head[2] == 1 and dx_event_tail[2] == 1 and
                dx_param_head[2] == 1 and dx_param_tail[2] == 1 and
                dx_muted[2] == 1 and dx_peak[2] == 1,
                "DX queue indices and mute state must be byte-sized")
        require(dx_render[2] <= 4096,
                f"target DX render routine unexpectedly large: {dx_render[2]} bytes")
        require(sampler_render[2] <= 4096,
                f"target SAMPLER render routine unexpectedly large: {sampler_render[2]} bytes")
        require(sampler_sine[2] == 128,
                f"expected 128-byte SAMPLER sine table, found {sampler_sine[2]} bytes")
        require(sampler_pitch_ratio[2] == 49 * 4,
                f"expected 196-byte SAMPLER pitch ratio table, found {sampler_pitch_ratio[2]} bytes")
        require(sampler_ram[2] == 4 * 2048 * 2,
                f"expected 16384-byte fixed SAMPLER PCM RAM, found {sampler_ram[2]} bytes")
        require(sampler_lengths[2] == 8 and sampler_preview_min[2] == 440 and
                sampler_preview_max[2] == 440 and sampler_voices[2] <= 128,
                "SAMPLER length/voice state has unexpected size")
        require(sampler_ui_params[2] == 32 and sampler_ui_cache[2] == 32,
                "SAMPLER UI must retain eight byte-sized parameters per slot")
        require(sampler_trigger_slots[2] == 16 and sampler_trigger_velocity[2] == 16 and
                sampler_param_slots[2] == 16 and sampler_param_levels[2] == 16 and
                sampler_param_pans[2] == 16 and sampler_param_pitch[2] == 16 and
                sampler_param_start[2] == 16 and sampler_param_end[2] == 16 and
                sampler_param_mode[2] == 16 and sampler_param_attack[2] == 16 and
                sampler_param_release[2] == 16 and sampler_slot_start[2] == 4 and
                sampler_slot_end[2] == 4 and sampler_slot_mode[2] == 4 and
                sampler_slot_attack[2] == 4 and sampler_slot_release[2] == 4,
                "SAMPLER SPSC queue arrays must remain fixed 16-slot buffers")
        require(sampler_trigger_head[2] == 1 and sampler_trigger_tail[2] == 1 and
                sampler_param_head[2] == 1 and sampler_param_tail[2] == 1 and
                sampler_muted[2] == 1 and sampler_render_active[2] == 1 and
                sampler_loading[2] == 1 and sampler_peak[2] == 1 and
                sampler_next[2] == 1,
                "SAMPLER queue indices, mute and voice index must remain byte-sized")
        require(bass_pitch[2] == 512,
                f"expected 512-byte BASS pitch table, found {bass_pitch[2]} bytes")
        require(bass_state[2] <= 128,
                f"target BASS state unexpectedly large: {bass_state[2]} bytes")
        require(bass_event_queue[2] == 128,
                f"expected 32 x 4-byte BASS event queue, found {bass_event_queue[2]} bytes")
        require(bass_param_queue[2] == 104,
                f"expected 8 x 13-byte BASS parameter queue, found {bass_param_queue[2]} bytes")
        require(bass_event_head[2] == 1 and bass_event_tail[2] == 1 and
                bass_param_head[2] == 1 and bass_param_tail[2] == 1,
                "BASS queue indices must remain byte-sized")
        require(bass_muted[2] == 1 and bass_peak[2] == 1,
                "BASS mute and peak states must remain byte-sized")
        require(meter_drawn[2] == 4 and meter_last_ms[2] == 4,
                "UI peak meter cache/clock has unexpected size")
        require(tempo_bpm[2] == 2 and global_swing[2] == 1,
                "GLOBAL tempo/swing state has unexpected size")
        require(clock_last_ms[2] == 4 and clock_remainder[2] == 4 and
                target_tick[2] == 8,
                "target clock accumulator state has unexpected size")
        require(tuple(item[2] for item in audio_health_symbols) == (2, 4, 4, 4, 1),
                "audio runtime health state has unexpected size")
        require(bass_gate_active[2] == 4 and bass_params_valid[2] == 4 and
                bass_gate_tick[2] == 8,
                "BASS gate/control state has unexpected size")
        require(bass_ui_params[2] == 13 and bass_ui_cache[2] == 13,
                "BASS sound-page parameter state must remain 13 bytes each")
        require(text_buffer[2] == 240 * 14 * 2,
                f"expected 6720-byte bounded UI text tile buffer, found {text_buffer[2]} bytes")
        require(wavetable[2] == 128,
                f"expected 128-byte Q15 sine table, found {wavetable[2]} bytes")
        require(dsp_table[2] >= 320,
                f"expected at least 320 bytes of volatile-RAM DRUM tables, found {dsp_table[2]} bytes")
        require(voices[2] <= 512,
                f"target DRUM voice state unexpectedly large: {voices[2]} bytes")
        require([item[2] for item in trigger_symbols] == [32, 32, 32],
                "SPSC trigger queue arrays must each contain 32 bytes")
        require(trigger_head[2] == 1 and trigger_tail[2] == 1,
                "SPSC trigger queue indices must remain byte-sized")
        require([item[2] for item in param_symbols] == [32, 64, 64, 64, 64],
                "parameter queue must remain a bounded 32-slot structure")
        require(param_head[2] == 1 and param_tail[2] == 1,
                "parameter queue indices must remain byte-sized")
        require(audio_state[0][2] == 24 and audio_state[1][2] == 24 and
                audio_state[2][2] == 24 and audio_state[3][2] == 24,
                "per-voice mixer state has unexpected size")
        require(audio_state[4][2] == 2 and audio_state[5][2] == 2 and
                audio_state[6][2] == 2 and audio_state[7][2] == 2 and
                audio_state[8][2] == 4 and audio_state[9][2] == 4,
                "master mixer state has unexpected size")
        require(audio_state[10][2] == 1 and audio_state[11][2] == 1 and
                audio_state[12][2] == 1 and audio_state[13][2] == 4,
                "DRUM mute/sequence state has unexpected size")
        require(live_section_start == live_state[0],
                "LIVE runtime state does not begin at its expected section")

        report = [
            "HATE FM-1 target DRUM+BASS+DX+SAMPLER map audit: PASS",
            f"fm1_app_render: 0x{app_render[0]:08x}, {app_render[2]} bytes, .volatile_ram_code",
            f"hate_target_dsp_render: 0x{dsp_render[0]:08x}, {dsp_render[2]} bytes, .volatile_ram_code",
            f"hate_target_bass_render: 0x{bass_render[0]:08x}, {bass_render[2]} bytes, .volatile_ram_code",
            f"Shared MIDI pitch table: 0x{bass_pitch[0]:08x}, {bass_pitch[2]} bytes, .volatile_ram.fm1",
            f"DX render: 0x{dx_render[0]:08x}, {dx_render[2]} bytes, .volatile_ram_code",
            f"SAMPLER render: 0x{sampler_render[0]:08x}, {sampler_render[2]} bytes, .volatile_ram_code",
            f"SAMPLER PCM RAM: {sampler_ram[2]} bytes, four fixed 2048-frame slots, RAM BSS",
            f"SAMPLER sine table: {sampler_sine[2]} bytes, .volatile_ram.fm1",
            f"SAMPLER pitch ratio table: {sampler_pitch_ratio[2]} bytes, .volatile_ram.fm1",
            f"SAMPLER voices and queues: {sampler_voices[2]} bytes voice state, bounded 16-slot SPSC queues",
            f"DX tables: sine {dx_sine[2]} bytes, modulation masks {dx_mod_mask[2]} bytes",
            f"DX voices: {dx_voices[2]} bytes, note/parameter queues: {dx_events[2]}/{dx_param_events[2]} bytes",
            f"BASS state: 0x{bass_state[0]:08x}, {bass_state[2]} bytes, RAM BSS",
            f"BASS mute state: 0x{bass_muted[0]:08x}, {bass_muted[2]} byte, RAM BSS",
            f"BASS gate/control/UI state: {bass_gate_active[2] + bass_gate_tick[2] + bass_params_valid[2] + bass_ui_params[2] + bass_ui_cache[2]} bytes, RAM BSS",
            f"UI text tile buffer: 0x{text_buffer[0]:08x}, {text_buffer[2]} bytes, RAM BSS",
            f"BASS event/parameter queues: {bass_event_queue[2]}/{bass_param_queue[2]} bytes, RAM BSS",
            f"DRUM lookup tables: 0x{dsp_table[0]:08x}, {dsp_table[2]} bytes, .volatile_ram.fm1",
            f"DRUM sine table: 0x{wavetable[0]:08x}, {wavetable[2]} bytes",
            f"DRUM voice states: 0x{voices[0]:08x}, {voices[2]} bytes, RAM BSS",
            "SPSC trigger queue: 32 entries x 3 byte arrays, indices 1 byte each",
            "Parameter queue: 32 slots, bounded arrays and byte-sized indices",
            f"Voice mixer state: {sum(item[2] for item in audio_state[:4])} bytes",
            f"Master/mute state: {sum(item[2] for item in audio_state[4:13])} bytes",
            f"LIVE runtime state: 0x{live_state[0]:08x}, {live_state[2]} bytes, RAM BSS",
            f"UI peak meters: four byte-sized engine peak holds, UI cache {meter_drawn[2]} bytes",
            f"GLOBAL tempo/swing state: {tempo_bpm[2] + global_swing[2]} bytes (16-bit BPM, 8-bit swing)",
            f"Clock runtime state: {clock_last_ms[2] + clock_remainder[2] + target_tick[2]} bytes (millis, fraction, 64-bit tick)",
            f"Audio health state: {sum(item[2] for item in audio_health_symbols)} bytes (peak %, overruns, short intervals, timestamp, valid)",
            f"SAMPLER UI params/cache: {sampler_ui_params[2]}/{sampler_ui_cache[2]} bytes (8 values per slot)",
            f"RAM0 static sections: data {ram0_data[2]} + BSS {ram0_bss[2]} = {ram0_static} / {ram0_window} bytes",
            f"RAM0 window remainder: {ram0_window - ram0_static} bytes (not a runtime free-RAM measurement)",
            f"RAM0 VMA window: 0x{RAM0_BEGIN:08x}..0x{RAM0_END:08x}",
            "Note: section placement is verified; runtime timing and physical hardware behaviour are not.",
        ]
        output = "\n".join(report) + "\n"
        print(output, end="")
        if args.output:
            args.output.write_text(output)
    except (OSError, UnicodeError, ValueError) as error:
        print(f"target map audit: FAIL: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
