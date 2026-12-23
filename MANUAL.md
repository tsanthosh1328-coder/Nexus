# Nexus Manual

Full command reference for every mode and submode currently in Nexus.

---

## CLI Basics

Nexus uses a layered prompt that reflects where you are:

```
nexus>              global — no mode active
nexus/dio>          inside a mode
nexus/i2c>          inside a mode
nexus/spi/flash>    inside a chip shell
```

**Global commands** — available everywhere:

| Command       | Description                          |
|----------------|---------------------------------------|
| `mode <name>`  | Switch to a mode (`dio`, `i2c`, `uart`, `spi`, `adc`, `logic`, `sys`) |
| `help`         | Show help for the current context     |
| `exit`         | Go back one level (shell → mode → global) |
| `hiz`          | Tri-state all active bus pins (and last PWM pin) to safe `INPUT` |

Most interactive prompts inside a submode also accept `exit`, `cancel`, or `abort` to back out without completing the action.

---

## DIO Mode

Digital I/O tools — interact with GPIO pins without writing any code.

| Submode    | Description                                  |
|------------|-----------------------------------------------|
| `read`     | Read HIGH/LOW state of a pin                 |
| `set`      | Drive a pin HIGH or LOW                       |
| `config`   | Set pin mode — INPUT or OUTPUT                |
| `pwm`      | Generate a PWM signal on a pin                |
| `scan`     | Read all valid GPIO pins and print their state |
| `sniff`    | Monitor a pin continuously for state changes  |
| `toggle`   | Toggle a pin at a fixed interval              |
| `pulse`    | Send a single timed HIGH pulse                |
| `measure`  | Measure frequency on a pin                    |
| `pullup`   | Enable the internal pull-up resistor          |
| `pulldown` | Enable the internal pull-down resistor        |
| `reset`    | Return a pin to its default state             |
| `hiz`      | Tri-state all active bus pins (and last PWM pin) to `INPUT` |
| `pins`     | Print the ESP32 DevKit GPIO reference table   |

**Pin safety:** restricted pins trigger a warning and a `y/n` confirmation before proceeding:
- **ESP32**: GPIO 6–11 (flash), GPIO 0 (boot), GPIO 1/3 (UART), and input-only GPIO 34–39 (blocked for output/PWM/pulls). Invalid pin numbers are rejected automatically.
- **STM32F411**: pins are entered by name (`PA0`–`PA15`, `PB0`–`PB15`, `PC13`–`PC15`); `PA11`/`PA12` (USB CDC), `PA13`/`PA14` (SWD), and `PC14`/`PC15` (LSE crystal) trigger a warning.

`sniff`, `toggle`, and `measure` run continuously and stop on any keypress.

---

## I2C Mode

Tools for scanning, reading, and debugging I2C devices and buses.

| Submode    | Description                                       |
|------------|----------------------------------------------------|
| `scan`     | Sweep the bus and list responding device addresses |
| `probe`    | Ping a single 7-bit I2C address (`ACK`/`NACK`)     |
| `config`   | Set SDA/SCL pins and clock speed                   |
| `save`     | Persist the current pin/speed config to flash      |
| `read`     | Read N bytes from a register at a device address   |
| `write`    | Write a byte to a register at a device address      |
| `raw`      | Raw write/read without assuming a register address |
| `dump`     | Read and print all registers (0x00–0xFF) of a device |
| `monitor`  | Poll a register and print only when its value changes |
| `recover`  | Toggle SCL to free a bus stuck with SDA held low    |
| `sniff`    | Passively monitor traffic between two other devices on the bus |
| `eeprom`   | Enter 24Cxx I2C EEPROM shell (`nexus/i2c/eeprom>`) |

**I2C EEPROM shell (`eeprom`)**: `addr`, `read` (1–256 bytes, 16-bit address), `write` (hex bytes with `y/n` confirm), `dump` (256-byte hex + ASCII grid), `exit`.

`config` applies settings for the current session only — use `save` to persist them across reboots.

`monitor` and `sniff` run continuously and stop on any keypress.

---

## UART Mode

Tools for talking to, bridging, and probing UART devices.

| Submode   | Description                                          |
|-----------|--------------------------------------------------------|
| `config`  | Set TX/RX pins, baud rate, parity, and stop bits       |
| `save`    | Persist the current UART config to flash               |
| `scan`    | Test common baud rates and report which produce readable data |
| `bridge`  | Bidirectional passthrough between USB serial and UART2 |
| `read`    | Read incoming bytes and print a hex + ASCII dump        |
| `write`   | Send text or raw hex bytes out on UART                  |
| `ping`    | Send a single byte and check for any response           |

`config` applies settings for the current session only — use `save` to persist them across reboots.

`bridge` relays everything you type directly to the connected device. Type `~exit` followed by Enter to leave bridge mode.

---

## SPI Mode

Tools for configuring, transferring data on, and observing an SPI bus.

| Submode    | Description                                          |
|------------|------------------------------------------------------|
| `config`   | Set MOSI, MISO, SCK, CS pins, and clock speed        |
| `mode`     | Set SPI mode (`0`–`3` CPOL/CPHA) and bit order (`MSB`/`LSB`) |
| `save`     | Persist the current SPI config (incl. mode/order) to flash |
| `transfer` | Full-duplex hex transfer — prints both TX and RX bytes |
| `read`     | Read 1–256 bytes using a configurable dummy byte (hex + ASCII) |
| `write`    | Write hex bytes out on SPI                           |
| `sniff`    | Passively monitor traffic on the SPI bus             |
| `flash`    | Enter SPI NOR flash shell (`nexus/spi/flash>`)       |

**SPI NOR flash shell (`flash`)**: `id` (JEDEC `0x9F`), `status` (`SR1`/`SR2`), `read` (1–256 bytes, 24-bit address), `write` (page-boundary-safe hex writes with `y/n` confirm), `erase` (4 KB sector `0x20` with `y/n` confirm), `exit`.

`config` and `mode` apply for the current session only — use `save` to persist them across reboots.

`sniff` runs continuously and stops on any keypress.

---

## ADC Mode

Analog voltage probing for quick rail/sensor checks.

| Submode   | Description                                            |
|-----------|--------------------------------------------------------|
| `read`    | Read raw value and voltage (`mV` / `V`) from an ADC pin |
| `monitor` | Stream readings continuously with `min`/`max`/`avg` summary on stop |
| `scan`    | Read all ADC-capable pins on the current board         |

`monitor` runs continuously and stops on any keypress.

---

## LOGIC Mode

Lightweight triggered digital capture (1–4 channels, up to 1024 samples, 100 Hz – 100 kHz).

| Submode   | Description                                            |
|-----------|--------------------------------------------------------|
| `config`  | Set channels, sample count, sample rate, trigger (`NONE`/`RISING`/`FALLING`/`HIGH`/`LOW`), and timeout |
| `status`  | Show current capture configuration and last sample count |
| `capture` | Wait for trigger (any key aborts) and capture samples  |
| `stats`   | Per-channel duty %, rising/falling edges, ~freq (Hz), and min HIGH/LOW pulse width |
| `dump`    | Print compact ASCII waveform (`#` / `_`) per channel   |
| `csv`     | Export capture as `time_us,CH0,...` CSV (sigrok/PulseView friendly) |

---

## SYS Mode

System diagnostics and configuration management.

| Submode        | Description                                            |
|----------------|--------------------------------------------------------|
| `info`         | Show chip, CPU clock, free heap (ESP32), flash size, and uptime |
| `pins`         | Print the active UART, I2C, and SPI pin/settings summary |
| `config reset` | Wipe saved UART/I2C/SPI configs from flash (NVS/EEPROM) |
| `wipe`         | Alias for `config reset`                               |
| `reset`        | Reboot the board (with `y/n` confirmation)             |

---

## Notes on Persistence

Any mode with `config` + `save` follows the same pattern: `config` changes apply immediately but only for the current session, while `save` writes the configuration to flash (NVS `Preferences` on ESP32, flash-backed `EEPROM` emulation on STM32F411) so it's restored automatically the next time Nexus boots. Saved configs are validated on boot before use.

---

## Hardware

Default pin assignments, set in `src/config.h`:

| Bus  | ESP32 DevKit                            | STM32F411CEU6 (Black Pill)             |
|------|-----------------------------------------|----------------------------------------|
| UART | TX = 17, RX = 16                        | TX = PA9, RX = PA10 (`USART1`)         |
| I2C  | SDA = 21, SCL = 22                      | SDA = PB7, SCL = PB6 (`I2C1`)          |
| SPI  | MOSI = 23, MISO = 19, SCK = 18, CS = 5  | MOSI = PA7, MISO = PA6, SCK = PA5, CS = PA4 (`SPI1`) |
| DIO  | Default test pin = 4                    | Default test pin = PC13 (onboard LED)  |

On **STM32F411**, peripheral pins must match supported alternate-function mappings:
- **UART**: `PA9/PA10`, `PB6/PB7`, `PA2/PA3`, `PA11/PA12`
- **I2C1**: `SDA` = `PB7` or `PB9`, `SCL` = `PB6` or `PB8`
- **SPI1**: `MOSI` = `PA7` or `PB5`, `MISO` = `PA6` or `PB4`, `SCK` = `PA5` or `PB3` (any distinct `CS`)

All of the above can be changed at runtime with each mode's `config` submode.
