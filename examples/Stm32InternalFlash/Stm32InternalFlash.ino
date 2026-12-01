// STM32duino, STM32L4 (Nucleo-L476RG / L432KC): the last 64 KiB of internal flash, 2 KiB pages,
// 8-byte (double-word) programming. Keep the sketch below 0x080F0000 (the IDE reports the size).
// Other families: F4 has 128 KiB sectors (erase_block 131072, byte programming with
// FLASH_TYPEPROGRAM_BYTE); G0/G4/WB are like L4; H7 programs 32-byte flash words.
// Written against the STM32Cube HAL, not compiled or run on a board here.
#include <AgriQLEdge.h>

static const uint32_t BASE = 0x080F0000;  // bank 2, pages 224..255 on a 1 MiB L476
static const uint32_t PAGE = 2048;
AgriQLEdge logbook;

int rd(void *, uint32_t a, uint8_t *b, uint32_t n) {
  memcpy(b, (const void *)(BASE + a), n);
  return 0;
}
int pr(void *, uint32_t a, const uint8_t *d, uint32_t n) {
  HAL_FLASH_Unlock();
  __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_ALL_ERRORS);
  int rc = 0;
  for (uint32_t i = 0; i < n && rc == 0; i += 8) {
    uint64_t dw;
    memcpy(&dw, d + i, 8);
    rc = HAL_FLASH_Program(FLASH_TYPEPROGRAM_DOUBLEWORD, BASE + a + i, dw) == HAL_OK ? 0 : 1;
  }
  HAL_FLASH_Lock();
  return rc;
}
int er(void *, uint32_t blk) {
  FLASH_EraseInitTypeDef e = {};
  uint32_t page = (BASE - 0x08080000) / PAGE + blk;
  e.TypeErase = FLASH_TYPEERASE_PAGES;
  e.Banks = FLASH_BANK_2;
  e.Page = page;
  e.NbPages = 1;
  uint32_t bad = 0;
  HAL_FLASH_Unlock();
  __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_ALL_ERRORS);
  int rc = HAL_FLASHEx_Erase(&e, &bad) == HAL_OK ? 0 : 1;
  HAL_FLASH_Lock();
  return rc;
}

void setup() {
  Serial.begin(115200);
  agriql_flash_t f = {nullptr, 8, PAGE, 32, rd, pr, er};
  Serial.print("mount: ");
  Serial.println(logbook.begin(f, 4, true));
}

void loop() {
  logbook.record(2, (int64_t)millis(), analogRead(A0));
  delay(1000);
}
