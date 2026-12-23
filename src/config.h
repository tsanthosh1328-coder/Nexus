#pragma once

#define BAUD_RATE 115200

#if defined(ESP32)
  #define NEXUS_BOARD_BANNER "║           v1.0 | ESP32 | Serial CLI         ║"

  #define PIN_UART_TX 17
  #define PIN_UART_RX 16

  #define PIN_I2C_SDA 21
  #define PIN_I2C_SCL 22

  #define PIN_SPI_MOSI 23
  #define PIN_SPI_MISO 19
  #define PIN_SPI_SCK 18
  #define PIN_SPI_CS 5

  #define PIN_DIO_DEFAULT 4
#elif defined(ARDUINO_ARCH_STM32)
  #ifndef IRAM_ATTR
    #define IRAM_ATTR
  #endif
  #define NEXUS_BOARD_BANNER "║         v1.0 | STM32F411 | Serial CLI       ║"

  #define PIN_UART_TX PA9
  #define PIN_UART_RX PA10

  #define PIN_I2C_SDA PB7
  #define PIN_I2C_SCL PB6

  #define PIN_SPI_MOSI PA7
  #define PIN_SPI_MISO PA6
  #define PIN_SPI_SCK PA5
  #define PIN_SPI_CS PA4

  #define PIN_DIO_DEFAULT PC13
#else
  #error "Unsupported board architecture. Supported: ESP32, STM32F411."
#endif
