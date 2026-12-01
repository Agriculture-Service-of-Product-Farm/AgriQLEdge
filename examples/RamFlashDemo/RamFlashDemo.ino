// Runs on any supported board: logs a soil-moisture ADC pin into a RAM-backed "flash"
// (lost at reset) and prints hourly averages. Swap the driver for real flash (see the other
// examples) to make it persistent.
#include <AgriQLEdge.h>

AgriQLRamFlash<1024, 8> ram;  // 8 KiB of RAM: 4 segments of 2 erase blocks
AgriQLEdge logbook;
const uint32_t SOIL = 7;

struct Avg { int64_t n, sum; };
void add(void *ctx, const agriql_reading_t *r) {
  Avg *a = static_cast<Avg *>(ctx);
  a->n++;
  a->sum += r->raw;
}

void setup() {
  Serial.begin(115200);
  agriql_flash_t f = ram.driver();
  int rc = logbook.begin(f, 2, true);
  Serial.print("mount: ");
  Serial.println(rc);
}

void loop() {
  int64_t now = (int64_t)millis();
  logbook.record(SOIL, now, analogRead(A0));
  static uint32_t last = 0;
  if (millis() - last > 10000) {
    last = millis();
    Avg a = {0, 0};
    uint32_t only[1] = {SOIL};
    logbook.scan(only, 1, now - 3600000LL, now, add, &a);
    Serial.print("readings in the last hour: ");
    Serial.print((long)a.n);
    Serial.print("  mean raw: ");
    Serial.println(a.n ? (long)(a.sum / a.n) : 0L);
  }
  delay(1000);
}
