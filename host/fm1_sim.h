#ifndef HATE_FM1_SIM_H
#define HATE_FM1_SIM_H
#include <stddef.h>
#include <stdint.h>
#define HATE_SIM_FLASH_SIZE (1024u * 1024u)
#define HATE_SIM_BOOT_SIZE 0x4000u
#define HATE_SIM_SECTOR 4096u
typedef struct { uint8_t flash[HATE_SIM_FLASH_SIZE]; uint8_t xip_enabled, busy; uint32_t erase_count, program_count, rejected_ops, xip_violations; } hate_fm1_sim;
void hate_fm1_sim_init(hate_fm1_sim *sim);
int hate_sim_flash_erase_begin(hate_fm1_sim *sim, uint32_t address);
int hate_sim_flash_program_begin(hate_fm1_sim *sim, uint32_t address, const uint8_t *data, size_t length);
int hate_sim_flash_complete(hate_fm1_sim *sim);
int hate_sim_flash_erase(hate_fm1_sim *sim, uint32_t address);
int hate_sim_flash_program(hate_fm1_sim *sim, uint32_t address, const uint8_t *data, size_t length);
int hate_sim_xip_read(hate_fm1_sim *sim, uint32_t address, uint8_t *out, size_t length);
#endif
