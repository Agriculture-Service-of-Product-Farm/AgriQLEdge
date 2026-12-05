# Using AgriQLEdge without Arduino

The precompiled cores in `../src/<cpu>/libagriql_edge.a` and the header `../src/agriql_edge.h`
are plain C. Link the core for your CPU and float ABI:

| CPU | Core |
|---|---|
| Cortex-M0/M0+ (RP2040, SAMD21, STM32G0/L0) | `src/cortex-m0plus` |
| Cortex-M3 | `src/cortex-m3` |
| Cortex-M4/M4F, any float ABI | `src/cortex-m4` |
| Cortex-M7, any float ABI | `src/cortex-m7` |
| Cortex-M33, any float ABI (RP2350 Arm, STM32U5, nRF5340) | `src/cortex-m33` |
| ESP32, ESP32-S2, ESP32-S3 (Xtensa) | `src/esp32`, `src/esp32s2`, `src/esp32s3` |
| ESP32-C3, ESP32-C2 | `src/esp32c3`, `src/esp32c2` |
| ESP32-C5, C6, C61, H2, RP2350 RISC-V | `src/esp32c5`, `src/esp32c6`, `src/esp32c61`, `src/esp32h2`, `src/rv32imac` |
| ESP32-P4 (single-float ABI, ilp32f) | `src/esp32p4` |
| AVR ATmega2560 / ATmega1280 (Arduino Mega), ATmega4809 (Nano Every); link with avr-gcc | `src/atmega2560`, `src/atmega1280`, `src/atmega4809` |

The Cortex-M4/M7/M33 cores in those folders pass no floats across the API and are marked
float-ABI compatible, so they link with soft, softfp and hard float firmware. The
`<fpu>-hard` subfolders hold hard-float builds that older Arduino builders select by name.

Drivers here:

- `esp-idf/agriql_edge`: an ESP-IDF component. Copy it into your project's `components/`.
  `agriql_esp_flash(&flash, "agriql")` returns a driver for the data partition `agriql`.
- `pico/agriql_pico_flash.c`: Pico SDK, the top 256 KiB of the QSPI flash.
- `zephyr/agriql_zephyr_flash.c`: the `agriql_partition` fixed partition.

These drivers follow each SDK's documented flash API. They are not compiled in this
repository's CI; the Arduino examples are.
