// ESP32 / S2 / S3 / C3 / C6 / H2 (Arduino-ESP32 core): logs to a raw data partition named
// "agriql". Add it to a custom partitions.csv, e.g.
//   agriql, data, 0x99, , 256K,
// Flash encryption on: set program_unit to 16.
#include <AgriQLEdge.h>
#include "esp_partition.h"

AgriQLEdge logbook;
const esp_partition_t *part;

int rd(void *, uint32_t a, uint8_t *b, uint32_t n) { return esp_partition_read(part, a, b, n); }
int pr(void *, uint32_t a, const uint8_t *d, uint32_t n) { return esp_partition_write(part, a, d, n); }
int er(void *, uint32_t blk) { return esp_partition_erase_range(part, blk * 4096u, 4096u); }

void setup() {
  Serial.begin(115200);
  part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "agriql");
  if (!part) {
    Serial.println("no 'agriql' partition in partitions.csv");
    return;
  }
  agriql_flash_t f = {nullptr, 1, 4096, (uint32_t)(part->size / 4096), rd, pr, er};
  Serial.printf("mount: %d\n", logbook.begin(f, 4, true));
  agriql_edge_stats_t st;
  if (logbook.stats(st) == AGRIQL_OK) Serial.printf("recovered %llu readings\n", (unsigned long long)st.recovered_readings);
}

void loop() {
  if (!part) return delay(1000);
  logbook.record(1, (int64_t)millis(), analogRead(A0));
  if (logbook.buffered() == 0) Serial.println("frame written");
  delay(500);
}
