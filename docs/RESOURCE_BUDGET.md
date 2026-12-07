# FM-1 resource budget — diagnostic snapshot

**Snapshot:** 2026-12-07, target build with peak meters, sampler envelopes, GLOBAL audio health and the shared four-engine Q23 limiter.  
**Status:** linker-map audit PASS; this is a placement and static-size report, not a runtime performance certification.

## Artifact sizes

| Artifact | Size |
|---|---:|
| Raw target application image (`app.bin`) | 315,360 bytes |
| Packaged diagnostic firmware (`fm1.fwsc`) | 356,916 bytes |

The `.fwsc` is produced by the FM-1 target toolchain and package builder. It has not been validated by installing and running it on a physical FM-1.

## RAM0 placement

| Linker output section | Size |
|---|---:|
| `.ram0_data` | 87,040 bytes |
| `.ram0_bss` | 201,768 bytes |
| **Static total** | **288,808 bytes** |
| RAM0 VMA window | 523,776 bytes |
| Window remainder after these two sections | 234,968 bytes |

The remainder is **not** a measurement of free runtime RAM. Stack high-water, allocator behaviour, interrupt nesting and SDK/runtime reservations have not been measured. Do not treat the remainder as an application heap budget. The GLOBAL audio-health sampler also uses a 16-byte local `fm1_audio_stats` snapshot on the control-task stack every 250 ms; this is not included in the static BSS totals.

## Selected fixed allocations

| Subsystem | Static allocation |
|---|---:|
| SAMPLER PCM | 16,384 bytes — four fixed 2,048-frame mono slots |
| UI text tile buffer | 6,720 bytes |
| LIVE runtime state | 12,088 bytes |
| DRUM voice state | 288 bytes |
| DX voice state | 144 bytes |
| BASS engine state | 44 bytes |
| DX note / parameter queues | 128 / 208 bytes |
| BASS event / parameter queues | 128 / 104 bytes |
| SAMPLER trigger and parameter queues | bounded 16-slot SPSC arrays |
| Peak-meter state | four byte-sized engine peak holds; 8 bytes of UI cache/clock |
| Global clock state | 3 bytes — 16-bit BPM and 8-bit swing |
| Clock runtime state | 16 bytes — 32-bit millisecond stamp, 32-bit fractional remainder and 64-bit target tick |
| Audio-health UI state | 15 bytes — peak block percentage, overrun/short counters, sample timestamp and validity flag |
| SAMPLER UI parameters / cache | 32 / 32 bytes — eight byte-sized parameters per slot, including ATTACK and RELEASE |

The sampler's four PCM slots are a deliberate fixed RAM budget. Sample import, persistence and larger sample storage are not yet part of the complete product workflow.

## Audio render code placement

| Renderer | Code size in volatile RAM |
|---|---:|
| `fm1_app_render` | 104 bytes |
| DRUM | 1,594 bytes |
| BASS | 1,406 bytes |
| DX | 712 bytes |
| SAMPLER | 1,406 bytes |

All four target render functions and the app render hook are present in the map and placed in the designated volatile-RAM code region. This proves placement, not that every worst-case block meets the audio deadline.

## Required next measurements

- Capture AUDIO PEAK, OVR and SHORT from GLOBAL on a running FM-1, then measure worst-case cycles per 128-frame stereo block with all four engines active
- Stack high-water under maximum DRUM polyphony, two DX voices, four sampler voices and simultaneous control traffic
- Queue overflow behaviour under sustained MIDI/UI load
- Sustained thermal/clock behaviour and audio stability on the physical FM-1
- Full RAM/flash budget after project persistence, sample import, shared mixer and FX routing are integrated

The CI audit checks known symbols, fixed queue dimensions, selected state sizes and RAM0 containment. A passing audit must never be described as proof of physical hardware operation or measured CPU headroom.
