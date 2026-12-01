/*
 * agriql_edge.h - AgriQL sensor log for microcontrollers (C API of crates/agriql-edge).
 *
 * No heap, no RTOS needed. Writes the raw-flash format the AgriQL server reads
 * (SensorStore over FlashVolume), so a gateway can mount a dump of this partition directly.
 *
 * Link the static library built for your core (tools/build_boards.sh):
 *   Cortex-M0/M0+ (STM32F0/G0/L0, SAMD21, RP2040)  thumbv6m-none-eabi
 *   Cortex-M3     (STM32F1/F2/L1, SAM3X Due)         thumbv7m-none-eabi
 *   Cortex-M4F/M7 (STM32F3/F4/F7/G4/L4/H7/WB, nRF52, RA4M1 UNO R4, Portenta H7) thumbv7em-none-eabihf
 *   Cortex-M33    (STM32L5/U5/H5, nRF5340, RP2350)  thumbv8m.main-none-eabihf
 *   ESP32-C3                                        riscv32imc-unknown-none-elf
 *   ESP32-C6/H2, RP2350 RISC-V                      riscv32imac-unknown-none-elf
 *   ESP32/S2/S3 (Xtensa)                            xtensa-*-none-elf (esp toolchain)
 *
 * Thread safety: none. Call from one task, or guard every call with one mutex.
 * Durability: a reading is on flash when agriql_edge_append() wrote a frame (every
 * AGRIQL_EDGE_BATCH readings) or agriql_edge_flush() returned AGRIQL_OK.
 */
#ifndef AGRIQL_EDGE_H
#define AGRIQL_EDGE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define AGRIQL_EDGE_BATCH 16
#define AGRIQL_EDGE_STORAGE_WORDS 112

#define AGRIQL_OK 0
#define AGRIQL_E_FLASH (-1)      /* a driver callback returned non-zero */
#define AGRIQL_E_CONFIG (-2)     /* geometry or slot_blocks unusable */
#define AGRIQL_E_FULL (-3)       /* no free slot: forward and release segments */
#define AGRIQL_E_NO_SEGMENT (-4)
#define AGRIQL_E_ARG (-5)        /* NULL pointer, or the log is not mounted */
#define AGRIQL_E_EMPTY (-6)

/* Quality flags (bits); 0 is a good reading. */
#define AGRIQL_Q_MISSING 1u
#define AGRIQL_Q_OUT_OF_RANGE 2u
#define AGRIQL_Q_LATE 4u
#define AGRIQL_Q_SUSPECT 8u
#define AGRIQL_Q_UNCALIBRATED 16u

/*
 * The flash partition. Addresses passed to the callbacks are relative to the partition start.
 * program() always gets a program-unit-aligned address and a whole number of units that are
 * erased (0xFF). Each callback returns 0 on success, non-zero on failure.
 */
typedef struct agriql_flash {
    void *ctx;
    uint32_t program_unit; /* 1, 4 (ESP32), 8 (STM32L4/G4), 16 (U5), 32 (H7), 256 (RP2040) */
    uint32_t erase_block;  /* sector / page bytes, a power of two >= 256 */
    uint32_t blocks;       /* erase blocks in the partition */
    int (*read)(void *ctx, uint32_t addr, uint8_t *buf, uint32_t len);
    int (*program)(void *ctx, uint32_t addr, const uint8_t *data, uint32_t len);
    int (*erase)(void *ctx, uint32_t block);
} agriql_flash_t;

typedef struct agriql_reading {
    uint32_t sensor;
    uint32_t seq;   /* separates readings with equal timestamps */
    int64_t ts;     /* ms since the Unix epoch, UTC */
    int64_t raw;    /* raw ADC / sensor integer */
    uint8_t quality;
} agriql_reading_t;

typedef struct agriql_edge_stats {
    uint64_t readings;
    uint64_t frames;
    uint64_t programmed_bytes;
    uint32_t erases;
    uint32_t segments_started;
    uint32_t dropped_segments;
    uint32_t failed_programs;
    uint32_t buffered;
    uint64_t recovered_readings;
    uint32_t skipped_blocks;
    uint32_t damaged;
} agriql_edge_stats_t;

/* Opaque log state (~900 bytes). Static or stack storage; never copy a mounted log. */
typedef struct agriql_edge {
    uint64_t words[AGRIQL_EDGE_STORAGE_WORDS];
} agriql_edge_t;

typedef void (*agriql_reading_cb)(void *ctx, const agriql_reading_t *r);

/* sizeof(agriql_edge_t) the library was built with; compare at start-up. */
uint32_t agriql_edge_storage_size(void);

/* slot_blocks: erase blocks per segment slot (>= 2; the first holds the slot header).
 * drop_oldest: non-zero erases the oldest segment when full; zero returns AGRIQL_E_FULL. */
int agriql_edge_mount(agriql_edge_t *e, const agriql_flash_t *flash, uint32_t slot_blocks, int drop_oldest);
int agriql_edge_append(agriql_edge_t *e, uint32_t sensor, int64_t ts, uint32_t seq, int64_t raw, uint8_t quality);

/* Clock anchor: at device tick `tick` (monotonic ms since boot), UTC was `utc_ms` +/-
 * `uncertainty_ms`, learned from `source`. Stamp readings with the tick and log an anchor
 * whenever real time is known; the server turns ticks into UTC with an error bound. */
#define AGRIQL_EDGE_CLOCK_GNSS     1
#define AGRIQL_EDGE_CLOCK_NETWORK  2
#define AGRIQL_EDGE_CLOCK_NTP      3
#define AGRIQL_EDGE_CLOCK_CELLULAR 4
#define AGRIQL_EDGE_CLOCK_RTC      5
#define AGRIQL_EDGE_CLOCK_MANUAL   6
int agriql_edge_anchor(agriql_edge_t *e, uint32_t channel, int64_t tick, int64_t utc_ms, uint32_t uncertainty_ms, uint8_t source);
int agriql_edge_flush(agriql_edge_t *e);
int agriql_edge_buffered(agriql_edge_t *e);
int agriql_edge_seal(agriql_edge_t *e);
/* n_sensors == 0 means all sensors. Returns the number of readings, or a negative error. */
int64_t agriql_edge_scan(agriql_edge_t *e, const uint32_t *sensors, uint32_t n_sensors, int64_t from, int64_t to,
                         agriql_reading_cb cb, void *ctx);
/* Forwarding: oldest segment -> read it -> send -> release it. */
int agriql_edge_oldest_segment(agriql_edge_t *e, uint64_t *out);
int agriql_edge_is_sealed(agriql_edge_t *e, uint64_t seg);
int64_t agriql_edge_read_segment(agriql_edge_t *e, uint64_t seg, agriql_reading_cb cb, void *ctx);
int agriql_edge_release(agriql_edge_t *e, uint64_t seg);
int agriql_edge_stats(agriql_edge_t *e, agriql_edge_stats_t *out);
/* Flushes, then unmounts. On a failed flush the log stays mounted and the error is returned. */
int agriql_edge_unmount(agriql_edge_t *e);

#ifdef __cplusplus
}
#endif

#endif /* AGRIQL_EDGE_H */
