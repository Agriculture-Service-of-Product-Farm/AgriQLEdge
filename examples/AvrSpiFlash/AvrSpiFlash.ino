// AgriQLEdge on an AVR board (Mega 2560, Mega 1280, Nano Every, UNO WiFi Rev2) logging to a
// W25Qxx SPI NOR flash chip (W25Q16/32/64/128, or any chip with the same commands).
//
// Wiring. The W25Q is a 3.3 V part: on the 5 V Mega and Nano Every use a module with a level
// shifter, or a 74LVC125 between the board and the chip.
//   Mega 2560:  MOSI 51, MISO 50, SCK 52, CS 53
//   Nano Every: MOSI D11, MISO D12, SCK D13, CS D10
//   Flash VCC 3.3 V, GND, /WP and /HOLD to 3.3 V.
//
// The log uses the first FLASH_BLOCKS * 4 KB of the chip (1 MB here).
#include <SPI.h>
#include <AgriQLEdge.h>

#if defined(__AVR_ATmega2560__) || defined(__AVR_ATmega1280__)
const uint8_t FLASH_CS = 53;
#else
const uint8_t FLASH_CS = 10;
#endif
const uint32_t FLASH_BLOCKS = 256;   // 256 x 4 KB sectors = 1 MB
const SPISettings FLASH_SPI(8000000, MSBFIRST, SPI_MODE0);

AgriQLEdge logbook;

// --- W25Qxx driver: read, program (page by page) and 4 KB sector erase ----------------------

static void select() { SPI.beginTransaction(FLASH_SPI); digitalWrite(FLASH_CS, LOW); }
static void deselect() { digitalWrite(FLASH_CS, HIGH); SPI.endTransaction(); }

static void sendAddress(uint32_t a) {
  SPI.transfer((uint8_t)(a >> 16));
  SPI.transfer((uint8_t)(a >> 8));
  SPI.transfer((uint8_t)a);
}

// Waits for the busy bit to clear. A sector erase takes up to ~400 ms; give up after 2 s.
static bool waitReady() {
  unsigned long start = millis();
  select();
  SPI.transfer(0x05);                       // read status register 1
  while (SPI.transfer(0) & 0x01) {
    if (millis() - start > 2000) { deselect(); return false; }
  }
  deselect();
  return true;
}

static void writeEnable() { select(); SPI.transfer(0x06); deselect(); }

int flashRead(void *, uint32_t addr, uint8_t *buf, uint32_t len) {
  if (!waitReady()) return 1;
  select();
  SPI.transfer(0x03);
  sendAddress(addr);
  for (uint32_t i = 0; i < len; i++) buf[i] = SPI.transfer(0);
  deselect();
  return 0;
}

int flashProgram(void *, uint32_t addr, const uint8_t *data, uint32_t len) {
  while (len > 0) {
    // A page program must not cross a 256-byte page boundary.
    uint32_t room = 256 - (addr & 0xFF);
    uint32_t n = len < room ? len : room;
    if (!waitReady()) return 2;
    writeEnable();
    select();
    SPI.transfer(0x02);
    sendAddress(addr);
    for (uint32_t i = 0; i < n; i++) SPI.transfer(data[i]);
    deselect();
    addr += n;
    data += n;
    len -= n;
  }
  return waitReady() ? 0 : 2;
}

int flashErase(void *, uint32_t block) {
  if (!waitReady()) return 3;
  writeEnable();
  select();
  SPI.transfer(0x20);                       // 4 KB sector erase
  sendAddress(block * 4096UL);
  deselect();
  return waitReady() ? 0 : 3;
}

// JEDEC ID: manufacturer 0xEF for Winbond. 0x00 or 0xFF means no chip answered.
static uint8_t jedecManufacturer() {
  select();
  SPI.transfer(0x9F);
  uint8_t m = SPI.transfer(0);
  SPI.transfer(0);
  SPI.transfer(0);
  deselect();
  return m;
}

// --- Sketch ---------------------------------------------------------------------------------

bool ready = false;

void setup() {
  Serial.begin(115200);
  pinMode(FLASH_CS, OUTPUT);
  digitalWrite(FLASH_CS, HIGH);
  SPI.begin();

  uint8_t maker = jedecManufacturer();
  if (maker == 0x00 || maker == 0xFF) {
    Serial.println(F("No SPI flash chip answered: check wiring and the 3.3 V supply."));
    return;
  }

  // ctx, program unit (NOR: 1 byte), erase block, blocks, callbacks
  agriql_flash_t flash = {nullptr, 1, 4096, FLASH_BLOCKS, flashRead, flashProgram, flashErase};
  int rc = logbook.begin(flash, 16, true);  // 16 sectors (64 KB) per segment, drop oldest when full
  Serial.print(F("mount: "));
  Serial.println(rc);
  ready = (rc == AGRIQL_OK);

  agriql_edge_stats_t st;
  if (ready && logbook.stats(st) == AGRIQL_OK) {
    Serial.print(F("readings recovered after reset: "));
    Serial.println((unsigned long)st.recovered_readings);
  }
}

void loop() {
  if (!ready) return;
  // Sensor 1: a soil moisture probe on A0. The raw ADC value is stored; the server converts it.
  logbook.record(1, (int64_t)millis(), analogRead(A0));
  if (logbook.buffered() == 0) Serial.println(F("frame written to flash"));
  delay(1000);
}
