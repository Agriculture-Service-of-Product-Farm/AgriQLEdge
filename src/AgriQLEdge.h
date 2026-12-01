// AgriQLEdge for Arduino: a thin C++ wrapper over agriql_edge.h (the precompiled Rust core).
// The precompiled libagriql_edge.a for your board's core is in src/<mcu>/ (filled by
// tools/build_boards.sh mcu). AVR boards (UNO R3, Mega, Nano classic) are not supported: 2-8 KiB
// of RAM is too little for a frame buffer plus a flash driver, and they have no
// self-programmable data flash.
#pragma once
#include <stdint.h>

// Fail at compile time, with a clear message, on boards that have no precompiled core
// (instead of an "undefined reference to agriql_edge_mount" at link time).
#if defined(ARDUINO_ARCH_AVR) || defined(__AVR__)
#error "AgriQLEdge does not support AVR boards (UNO R3, Mega, Nano classic): 2-8 KiB of RAM and no self-programmable data flash. Use a 32-bit board: UNO R4, Nano 33 BLE/IoT, MKR, Zero, Pico/Pico 2, ESP32-C3/C6/H2, STM32."
#endif
#if defined(ARDUINO_ARCH_ESP32) && defined(__XTENSA__)
#error "AgriQLEdge is not precompiled for the Xtensa ESP32, ESP32-S2 and ESP32-S3 yet (they need Espressif's Rust toolchain). Use a RISC-V ESP32: ESP32-C3, C5, C6, H2 or P4."
#endif

#include "agriql_edge.h"

class AgriQLEdge {
 public:
  // slotBlocks: erase blocks per segment (>= 2). dropOldest: keep logging when full by erasing
  // the oldest segment (otherwise record() returns AGRIQL_E_FULL until you forward + release).
  int begin(const agriql_flash_t &flash, uint32_t slotBlocks = 4, bool dropOldest = true) {
    if (agriql_edge_storage_size() != sizeof(log_)) return AGRIQL_E_CONFIG;  // header/library mismatch
    return agriql_edge_mount(&log_, &flash, slotBlocks, dropOldest ? 1 : 0);
  }

  // Buffers one reading; every AGRIQL_EDGE_BATCH readings a frame is written to flash.
  int record(uint32_t sensor, int64_t tsMs, int64_t raw, uint8_t quality = 0, uint32_t seq = 0) {
    return agriql_edge_append(&log_, sensor, tsMs, seq, raw, quality);
  }

  // Clock anchor: at device tick `tickMs` (e.g. millis()), UTC was `utcMs` +/- `uncertaintyMs`,
  // learned from `source` (AGRIQL_EDGE_CLOCK_GNSS, _NTP, _NETWORK, _CELLULAR, _RTC, _MANUAL).
  // Stamp readings with the tick; the server turns ticks into UTC with an error bound.
  int anchor(uint32_t channel, int64_t tickMs, int64_t utcMs, uint32_t uncertaintyMs, uint8_t source) {
    return agriql_edge_anchor(&log_, channel, tickMs, utcMs, uncertaintyMs, source);
  }

  // Writes buffered readings now (e.g. before deep sleep). After AGRIQL_OK they survive power loss.
  int flush() { return agriql_edge_flush(&log_); }
  int buffered() { return agriql_edge_buffered(&log_); }

  // Readings of `sensors` (count 0 = all) with from <= ts <= to; returns how many, or < 0.
  int64_t scan(const uint32_t *sensors, uint32_t count, int64_t from, int64_t to, agriql_reading_cb cb, void *ctx) {
    return agriql_edge_scan(&log_, sensors, count, from, to, cb, ctx);
  }

  // Forwarding to a gateway: oldestSealed() -> readSegment() -> send -> release().
  // Returns false when there is no complete segment to forward.
  bool oldestSealed(uint64_t &seg) {
    return agriql_edge_oldest_segment(&log_, &seg) == AGRIQL_OK && agriql_edge_is_sealed(&log_, seg) == 1;
  }
  int64_t readSegment(uint64_t seg, agriql_reading_cb cb, void *ctx) { return agriql_edge_read_segment(&log_, seg, cb, ctx); }
  int release(uint64_t seg) { return agriql_edge_release(&log_, seg); }
  int seal() { return agriql_edge_seal(&log_); }

  int stats(agriql_edge_stats_t &out) { return agriql_edge_stats(&log_, &out); }
  int end() { return agriql_edge_unmount(&log_); }

 private:
  agriql_edge_t log_;
};

// A flash driver over RAM with NOR rules, for trying the library on any board (lost at reset).
template <uint32_t EraseBlock, uint32_t Blocks, uint32_t ProgramUnit = 8>
class AgriQLRamFlash {
 public:
  AgriQLRamFlash() {
    for (uint32_t i = 0; i < sizeof(mem_); i++) mem_[i] = 0xFF;
  }
  agriql_flash_t driver() {
    agriql_flash_t f = {this, ProgramUnit, EraseBlock, Blocks, &read, &program, &erase};
    return f;
  }

 private:
  static int read(void *ctx, uint32_t addr, uint8_t *buf, uint32_t len) {
    AgriQLRamFlash *s = static_cast<AgriQLRamFlash *>(ctx);
    if (addr + len > sizeof(s->mem_)) return 1;
    for (uint32_t i = 0; i < len; i++) buf[i] = s->mem_[addr + i];
    return 0;
  }
  static int program(void *ctx, uint32_t addr, const uint8_t *data, uint32_t len) {
    AgriQLRamFlash *s = static_cast<AgriQLRamFlash *>(ctx);
    if (addr % ProgramUnit || len % ProgramUnit || addr + len > sizeof(s->mem_)) return 2;
    for (uint32_t i = 0; i < len; i++)
      if (s->mem_[addr + i] != 0xFF) return 3;
    for (uint32_t i = 0; i < len; i++) s->mem_[addr + i] = data[i];
    return 0;
  }
  static int erase(void *ctx, uint32_t block) {
    AgriQLRamFlash *s = static_cast<AgriQLRamFlash *>(ctx);
    if (block >= Blocks) return 4;
    for (uint32_t i = 0; i < EraseBlock; i++) s->mem_[block * EraseBlock + i] = 0xFF;
    return 0;
  }
  uint8_t mem_[EraseBlock * Blocks];
};
