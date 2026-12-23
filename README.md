```
╔═════════════════════════════════════════════╗
║  ███╗   ██╗███████╗██╗  ██╗██╗   ██╗███████╗║
║  ████╗  ██║██╔════╝╚██╗██╔╝██║   ██║██╔════╝║
║  ██╔██╗ ██║█████╗   ╚███╔╝ ██║   ██║███████╗║
║  ██║╚██╗██║██╔══╝   ██╔██╗ ██║   ██║╚════██║║
║  ██║ ╚████║███████╗██╔╝ ██╗╚██████╔╝███████║║
║  ╚═╝  ╚═══╝╚══════╝╚═╝  ╚═╝ ╚═════╝ ╚══════╝║
║           v1.0 | ESP32 | Serial CLI         ║
╚═════════════════════════════════════════════╝
```

![PlatformIO](https://img.shields.io/badge/PlatformIO-ESP32-orange?logo=platformio&logoColor=white)
![Framework](https://img.shields.io/badge/Framework-Arduino-teal?logo=arduino&logoColor=white)
![C++](https://img.shields.io/badge/Language-C%2B%2B-blue?logo=cplusplus&logoColor=white)
![License](https://img.shields.io/badge/License-MIT-blue)
![GitHub](https://img.shields.io/badge/GitHub-tsanthosh1328--coder-181717?logo=github&logoColor=white)

A serial-controlled hardware analysis toolkit for **ESP32** and **STM32F411CEU6 (Black Pill)**.  
Plug in, open a serial monitor, and start exploring hardware — no sketches, no flashing, no setup.

Nexus eliminates the write-flash-test loop for hardware exploration. Instead of writing a throwaway sketch every time you want to probe a sensor or debug a protocol, you type a command into a serial monitor and get an instant result.

---

## Modes

| Mode | Submodes |
|------|----------|
| **DIO**   | read, set, config, pwm, scan, sniff, toggle, pulse, measure, pullup, pulldown, reset, hiz, pins |
| **I2C**   | scan, probe, config, save, read, write, raw, dump, monitor, recover, sniff, **eeprom** shell |
| **UART**  | config, save, scan, bridge, read, write, ping |
| **SPI**   | config, mode, save, transfer, read, write, sniff, **flash** shell |
| **ADC**   | read, monitor, scan |
| **LOGIC** | config, status, capture, stats, dump, csv |
| **SYS**   | info, pins, config reset, wipe, reset |

Full command reference: see [MANUAL.md](MANUAL.md)

---

## Requirements

- ESP32 DevKit (WROOM-32) **or** STM32F411CEU6 (Black Pill V2.0)
- PlatformIO
  - `esp32dev`: pinned `pioarduino/platform-espressif32` `55.03.39` / Arduino-ESP32 `3.3.9`
  - `blackpill_f411ce`: `ststm32` / `arduinoststm32` (USB CDC enabled so hardware UARTs stay free)
- Serial monitor (115200 baud)

## Highlights

- **Multi-board HAL**: Shared CLI and modes across ESP32 and STM32F411 via `PlatformHal` (NVS on ESP32, flash EEPROM emulation on STM32; LEDC vs. `analogWriteFrequency` PWM; AF pin validation on STM32)
- **Cross-mode pin safety**: Shared pin validation across DIO, I2C, SPI, and UART (warns on restricted pins, blocks input-only GPIOs for outputs/pulls, rejects duplicate pins, and validates saved configs on boot)
- **Buffered passive sniffing**: 256-event ring buffers with IRAM-safe direct GPIO register reads (`GPIO_IN_REG` on ESP32, `digitalReadFast()` on STM32) and dropped-event reporting for both I2C and SPI
- **Bus correctness**: I2C repeated-START register reads, short-read reporting, strict hex validation on UART writes, and clean `~exit` escape buffering in UART bridge mode

## Flash

```bash
git clone https://github.com/tsanthosh1328-coder/Nexus.git
cd Nexus

# ESP32 DevKit
pio run -e esp32dev --target upload

# STM32F411CEU6 Black Pill
pio run -e blackpill_f411ce --target upload
```

---

## Built With

- [PlatformIO](https://platformio.org/)
- [ESP32 Arduino Framework](https://github.com/espressif/arduino-esp32)

---

## License

MIT — see [LICENSE](LICENSE) for details.

## Author

Santhosh — EE Student, IIT Bombay  
[github.com/tsanthosh1328-coder](https://github.com/tsanthosh1328-coder)
