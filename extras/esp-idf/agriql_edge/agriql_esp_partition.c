/* agriql_flash_t over esp_partition_* (any ESP32 chip). Not built or run on a board here. */
#include "agriql_esp.h"
#include "esp_partition.h"
#include "esp_flash_encrypt.h"

static int rd(void *ctx, uint32_t addr, uint8_t *buf, uint32_t len) {
    return esp_partition_read((const esp_partition_t *)ctx, addr, buf, len) == ESP_OK ? 0 : 1;
}
static int pr(void *ctx, uint32_t addr, const uint8_t *data, uint32_t len) {
    return esp_partition_write((const esp_partition_t *)ctx, addr, data, len) == ESP_OK ? 0 : 1;
}
static int er(void *ctx, uint32_t block) {
    const esp_partition_t *p = (const esp_partition_t *)ctx;
    return esp_partition_erase_range(p, block * p->erase_size, p->erase_size) == ESP_OK ? 0 : 1;
}

int agriql_esp_flash(agriql_flash_t *out, const char *label) {
    const esp_partition_t *p = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, label);
    if (p == NULL || out == NULL || p->erase_size == 0) return AGRIQL_E_CONFIG;
    out->ctx = (void *)p;
    out->program_unit = (p->encrypted || esp_flash_encryption_enabled()) ? 16 : 1;
    out->erase_block = p->erase_size;
    out->blocks = p->size / p->erase_size;
    out->read = rd;
    out->program = pr;
    out->erase = er;
    return AGRIQL_OK;
}
