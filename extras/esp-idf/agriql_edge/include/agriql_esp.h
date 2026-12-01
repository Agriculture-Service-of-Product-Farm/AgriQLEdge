/* agriql_edge on an ESP-IDF data partition. */
#pragma once
#include "agriql_edge.h"
#ifdef __cplusplus
extern "C" {
#endif
/* Fills *out with a driver for the data partition `label` (partitions.csv, e.g.
 * "agriql, data, 0x99, , 256K,"). program_unit is 16 with flash encryption, else 1.
 * Returns AGRIQL_OK or AGRIQL_E_CONFIG if the partition is missing. */
int agriql_esp_flash(agriql_flash_t *out, const char *label);
#ifdef __cplusplus
}
#endif
