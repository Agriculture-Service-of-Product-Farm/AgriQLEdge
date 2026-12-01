/* agriql_flash_t for Raspberry Pi Pico / Pico W / Pico 2 (RP2040, RP2350) with the Pico SDK.
 * Uses the top AGRIQL_PICO_BYTES of the on-board QSPI flash. Programs are whole 256-byte
 * pages and erases 4 KiB sectors, as the SDK requires; interrupts are off while flash is busy
 * (code must not execute from flash then). With both cores running, call
 * multicore_lockout_victim_init() on core 1 and define AGRIQL_PICO_MULTICORE.
 * Link: thumbv6m-none-eabi (RP2040) or thumbv8m.main-none-eabi (RP2350 Arm: the Pico SDK uses
 * -mfloat-abi=softfp, so the soft-float build) static library.
 * Not built or run on a board here. */
#include "agriql_edge.h"
#include <string.h>
#include "hardware/flash.h"
#include "hardware/sync.h"
#ifdef AGRIQL_PICO_MULTICORE
#include "pico/multicore.h"
#endif

#ifndef AGRIQL_PICO_BYTES
#define AGRIQL_PICO_BYTES (256u * 1024u)
#endif
#define AGRIQL_PICO_OFFSET (PICO_FLASH_SIZE_BYTES - AGRIQL_PICO_BYTES)

static int rd(void *ctx, uint32_t addr, uint8_t *buf, uint32_t len) {
    (void)ctx;
    memcpy(buf, (const void *)(XIP_BASE + AGRIQL_PICO_OFFSET + addr), len);
    return 0;
}
static int pr(void *ctx, uint32_t addr, const uint8_t *data, uint32_t len) {
    (void)ctx;
#ifdef AGRIQL_PICO_MULTICORE
    multicore_lockout_start_blocking();
#endif
    uint32_t irq = save_and_disable_interrupts();
    flash_range_program(AGRIQL_PICO_OFFSET + addr, data, len);
    restore_interrupts(irq);
#ifdef AGRIQL_PICO_MULTICORE
    multicore_lockout_end_blocking();
#endif
    return 0;
}
static int er(void *ctx, uint32_t block) {
    (void)ctx;
#ifdef AGRIQL_PICO_MULTICORE
    multicore_lockout_start_blocking();
#endif
    uint32_t irq = save_and_disable_interrupts();
    flash_range_erase(AGRIQL_PICO_OFFSET + block * FLASH_SECTOR_SIZE, FLASH_SECTOR_SIZE);
    restore_interrupts(irq);
#ifdef AGRIQL_PICO_MULTICORE
    multicore_lockout_end_blocking();
#endif
    return 0;
}

agriql_flash_t agriql_pico_flash(void) {
    agriql_flash_t f = {0, FLASH_PAGE_SIZE, FLASH_SECTOR_SIZE, AGRIQL_PICO_BYTES / FLASH_SECTOR_SIZE, rd, pr, er};
    return f;
}
