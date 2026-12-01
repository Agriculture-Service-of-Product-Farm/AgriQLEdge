/* agriql_flash_t over a Zephyr fixed partition (any board with a flash driver: nRF52/53/91,
 * STM32, ESP32, RP2040, NXP, SAM). Device tree:
 *     &flash0 { partitions { agriql_partition: partition@f0000 { label = "agriql";
 *               reg = <0xf0000 0x10000>; }; }; };
 * prj.conf: CONFIG_FLASH=y CONFIG_FLASH_MAP=y CONFIG_FLASH_PAGE_LAYOUT=y
 * Not built or run on a board here. */
#include "agriql_edge.h"
#include <zephyr/storage/flash_map.h>
#include <zephyr/drivers/flash.h>

static const struct flash_area *fa;

static int rd(void *ctx, uint32_t addr, uint8_t *buf, uint32_t len) { (void)ctx; return flash_area_read(fa, addr, buf, len); }
static int pr(void *ctx, uint32_t addr, const uint8_t *d, uint32_t len) { (void)ctx; return flash_area_write(fa, addr, d, len); }
static int er(void *ctx, uint32_t block) {
    uint32_t eb = (uint32_t)(uintptr_t)ctx;
    return flash_area_erase(fa, block * eb, eb);
}

/* Fills *out for the `agriql_partition` node. Returns AGRIQL_OK or AGRIQL_E_CONFIG. */
int agriql_zephyr_flash(agriql_flash_t *out) {
    if (flash_area_open(FIXED_PARTITION_ID(agriql_partition), &fa) != 0) return AGRIQL_E_CONFIG;
    const struct device *dev = flash_area_get_device(fa);
    struct flash_pages_info info;
    if (dev == NULL || flash_get_page_info_by_offs(dev, fa->fa_off, &info) != 0) return AGRIQL_E_CONFIG;
    uint32_t eb = (uint32_t)info.size;
    uint32_t unit = (uint32_t)flash_get_write_block_size(dev);
    /* Many SPI NOR / nRF parts have 1- or 4-byte write blocks and 4 KiB pages. */
    out->ctx = (void *)(uintptr_t)eb;
    out->program_unit = unit;
    out->erase_block = eb;
    out->blocks = (uint32_t)(fa->fa_size / eb);
    out->read = rd;
    out->program = pr;
    out->erase = er;
    return AGRIQL_OK;
}
