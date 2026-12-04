# AgriQLEdge

Power-cut-safe sensor log for microcontrollers. It writes soil, water and weather readings to raw
flash in the format the [AgriQL](https://agriculture-service-of-product-farm.github.io/AgriQL/)
server reads, so a gateway can import the partition as it is.

- Append-only. A frame of readings is checksummed, and no byte of flash is programmed twice.
- Survives power loss: a torn write is detected and skipped when the log is mounted again.
- Rotates erases across the partition (wear levelling) and can drop the oldest segment when full.
- Forwards whole segments to a gateway (LoRaWAN, NB-IoT, Wi-Fi, serial), then releases them.
- Clock anchors: stamp readings with `millis()` and record GNSS/NTP/RTC time when you have it. The
  server turns ticks into UTC with an error bound.
- About 14 KB of flash and 664 bytes of RAM. No heap, no RTOS, no other libraries.

Full guide: <https://agriculture-service-of-product-farm.github.io/AgriQL/embedded/>

## Install

**Arduino IDE 2:** Library Manager, search for `AgriQLEdge`, Install.
Until the Library Manager listing appears: download the ZIP of the latest
[release](https://github.com/Agriculture-Service-of-Product-Farm/AgriQLEdge/releases), then
Sketch > Include Library > Add .ZIP Library.

**arduino-cli:**

```sh
arduino-cli lib install AgriQLEdge
# or, before the listing appears:
arduino-cli config set library.enable_unsafe_install true
arduino-cli lib install --git-url https://github.com/Agriculture-Service-of-Product-Farm/AgriQLEdge.git
```

**PlatformIO** (`platformio.ini`):

```ini
lib_deps = https://github.com/Agriculture-Service-of-Product-Farm/AgriQLEdge.git
```

## Boards

The library ships a precompiled core for each CPU family; the Arduino builder picks the right one.

| CPU | Boards | Compiled and linked with |
|---|---|---|
| Cortex-M0+ | Arduino Zero, MKR family, Nano 33 IoT, Nano RP2040 Connect, Raspberry Pi Pico (RP2040) | `arduino:samd`, `arduino:mbed_nano`, `rp2040:rp2040` |
| Cortex-M4F | UNO R4 Minima / WiFi, Nano 33 BLE, STM32F4/L4/G4 | `arduino:renesas_uno`, `arduino:mbed_nano` |
| Cortex-M33 | Raspberry Pi Pico 2 (RP2350, Arm) | `rp2040:rp2040` |
| RISC-V | ESP32-C3, ESP32-C5, ESP32-C6, ESP32-H2, ESP32-P4, Pico 2 in RISC-V mode | `esp32:esp32`, `rp2040:rp2040` |
| Cortex-M3 / M7 | Arduino Due, Portenta H7, GIGA R1, Teensy 4 | precompiled and linked into a test firmware, not compiled with their Arduino cores |
| AVR (from 3.10.2) | Arduino Mega 2560, Mega 1280, Nano Every, UNO WiFi Rev2 | precompiled; the log needs an external SPI NOR chip (see `examples/AvrSpiFlash`) |

The Cortex-M4/M7/M33 cores pass no floats across the API, so the same core links with soft,
softfp and hard-float firmware.

Not supported: **small AVR** (UNO R3, Nano classic, Pro Mini: the core needs about 36 KB of
flash and the ATmega328P has 32 KB; the build stops with a clear message, and a UNO R3 can still
read sensors and pass them over serial to a supported board), and **Xtensa** ESP32, ESP32-S2 and ESP32-S3 (not
precompiled yet; the build stops with a message that says so. Use an ESP32-C3, C5, C6, H2 or P4).

## Use

```cpp
#include <AgriQLEdge.h>

AgriQLRamFlash<1024, 8> ram;   // 8 KiB of RAM: try it on any 32-bit board; swap for real flash
AgriQLEdge logbook;

void setup() {
  agriql_flash_t flash = ram.driver();
  logbook.begin(flash, 2, true);              // 2 erase blocks per segment, drop oldest when full
}

void loop() {
  logbook.record(7, (int64_t)millis(), analogRead(A0));   // sensor 7 = soil moisture
  delay(1000);
}
```

A board needs three flash functions: `read`, `program` and `erase`. The examples have them for:

| Example | Storage |
|---|---|
| `RamFlashDemo` | RAM with NOR rules (any 32-bit board, lost at reset; too big for AVR RAM) |
| `Esp32Partition` | an ESP32 data partition named `agriql` |
| `Stm32InternalFlash` | STM32L4 internal flash (STM32duino) |
| `AvrSpiFlash` | a W25Qxx SPI NOR chip on an Arduino Mega or Nano Every |

Call `flush()` before deep sleep: after it returns `AGRIQL_OK` every reading is on flash.

## Read the data on a server

Copy the partition (or the SPI flash chip) to the gateway and open it with the AgriQL server; it
reads the same format. See the [guide](https://agriculture-service-of-product-farm.github.io/AgriQL/embedded/).

## License

Apache-2.0. Copyright 2026 Sbruice Singh, Agricultural Service of Product Farm (ASPF).
