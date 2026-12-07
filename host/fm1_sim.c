#include "fm1_sim.h"
#include <string.h>
void hate_fm1_sim_init(hate_fm1_sim *s) { if (s) { memset(s, 0, sizeof(*s)); memset(s->flash, 0xFF, sizeof(s->flash)); s->xip_enabled = 1; } }
int hate_sim_flash_erase_begin(hate_fm1_sim *s, uint32_t a)
{
    if (!s || a < HATE_SIM_BOOT_SIZE || a >= HATE_SIM_FLASH_SIZE || a % HATE_SIM_SECTOR || s->busy) { if (s) s->rejected_ops++; return -1; }
    s->busy = 1; s->xip_enabled = 0; memset(s->flash + a, 0xFF, HATE_SIM_SECTOR); s->erase_count++; return 0;
}
int hate_sim_flash_complete(hate_fm1_sim *s) { if (!s || !s->busy) return -1; s->busy = 0; s->xip_enabled = 1; return 0; }
int hate_sim_flash_erase(hate_fm1_sim *s, uint32_t a) { int r = hate_sim_flash_erase_begin(s, a); return r ? r : hate_sim_flash_complete(s); }
int hate_sim_flash_program_begin(hate_fm1_sim *s, uint32_t a, const uint8_t *d, size_t n)
{
    if (!s || !d || !n || a < HATE_SIM_BOOT_SIZE || a >= HATE_SIM_FLASH_SIZE || n > HATE_SIM_FLASH_SIZE - a || s->busy) { if (s) s->rejected_ops++; return -1; }
    for (size_t i = 0; i < n; ++i) if ((s->flash[a + i] & d[i]) != d[i]) { s->rejected_ops++; return -2; }
    s->busy = 1; s->xip_enabled = 0; for (size_t i = 0; i < n; ++i) s->flash[a + i] &= d[i]; s->program_count++; return 0;
}
int hate_sim_flash_program(hate_fm1_sim *s, uint32_t a, const uint8_t *d, size_t n) { int r = hate_sim_flash_program_begin(s, a, d, n); return r ? r : hate_sim_flash_complete(s); }
int hate_sim_xip_read(hate_fm1_sim *s, uint32_t a, uint8_t *out, size_t n)
{
    if (!s || !out || a >= HATE_SIM_FLASH_SIZE || n > HATE_SIM_FLASH_SIZE - a) return -1;
    if (!s->xip_enabled || s->busy) { s->xip_violations++; return -2; }
    memcpy(out, s->flash + a, n); return 0;
}
