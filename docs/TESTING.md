# Host test environment

HATE's test discipline is based on independent unit tests, host simulation, target compilation and linker-map checks. No external firmware implementation is used.

1. `make test`: portable core and simulated flash under ASan/UBSan.
2. `make twin`: named deterministic host scenarios for boot-sector protection, NOR semantics, XIP busy-window access, scheduler capacity, LIVE UI routing (one-tap destinations, clip matrix, part mutes and mixer controls), quantized clip/scene launch, and deterministic sample-free DRUM voice rendering/choke behaviour.
3. Future work: integrated four-track audio blocks/deadlines, hardware button/encoder edge translation, MIDI, timed flash operations, reset/power-cut injection, persistence round-trips, fuzzing of external formats, full UI scenario capture, and FM-1 DSP profiling.

All tests are deterministic and fail with a non-zero exit code. Host simulation is not proof of safe operation on a physical FM-1.
