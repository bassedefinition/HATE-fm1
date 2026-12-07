# Device safety gates

- No flashing during bootstrap.
- Identify the exact FM-1 hardware revision and verify the flash map before device-specific code.
- Confirm a complete known-good firmware/data backup and tested recovery path before any device write.
- Keep bootloader/boot sectors immutable unless a separately reviewed plan is approved.
- Do not execute code from XIP flash or read XIP while flash is unavailable.
- Never erase/program flash from the audio callback.
- Measure worst-case CPU, RAM, stack, audio deadline margin, and final image size before device trials.
- Host tests and PC twin reduce risk; they do not prove hardware safety.
