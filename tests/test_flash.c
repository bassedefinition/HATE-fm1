#include "fm1_sim.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    hate_fm1_sim s; uint8_t d[4] = {0xA5,0x5A,0x00,0xF0}, out[4]; hate_fm1_sim_init(&s);
    assert(hate_sim_flash_erase(&s, 0) == -1); assert(hate_sim_flash_program(&s, 0x100, d, 4) == -1);
    assert(!hate_sim_flash_program_begin(&s, 0x8000, d, 4)); assert(!s.xip_enabled && s.busy);
    assert(hate_sim_xip_read(&s, 0x8000, out, 4) == -2); assert(!hate_sim_flash_complete(&s));
    assert(!hate_sim_xip_read(&s, 0x8000, out, 4)); assert(!memcmp(d, out, 4));
    assert(hate_sim_flash_program(&s, 0x8000, (uint8_t[]){0xFF}, 1) == -2);
    assert(!hate_sim_flash_erase(&s, 0x8000)); assert(!hate_sim_xip_read(&s, 0x8000, out, 4));
    assert(out[0] == 0xFF && s.erase_count == 1 && s.program_count == 1);
    assert(s.rejected_ops == 3 && s.xip_violations == 1);
    puts("flash: boot protection, NOR semantics, XIP busy-window guard: ok"); return 0;
}
