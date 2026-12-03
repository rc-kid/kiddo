#pragma once

/** mk3 backend configuration.

    Split into three parts: the driver settings (drivers/drivers_config.h, pins, I2C, display, DMA), the IO MCU firmware settings (mcu_config.h) and the kidDo runtime settings below. This file includes all of them, so code including config.h (the runtime, the SD card driver, the IO MCU firmware) sees everything, while the drivers themselves only include drivers_config.h.
 */

#include "drivers/drivers_config.h"
#include "mcu_config.h"

// RP2350 Runtime Settings

/** Enables logging to serial port. available on the debug header.
 */
#define KIDDO_LOG_TO_SERIAL 0

/** Serial speed for debugging (both RP2350 and the IO MCU debug serial output).
 */
#define KIDDO_RP_SERIAL_SPEED 115200

/** SD Card Confguration
 */
#define KIDDO_SD_SPI_INIT_SPEED 200000
//#define KIDDO_SD_SPI_SPEED 12000000
#define KIDDO_SD_SPI_SPEED 10000000
#define KIDDO_SD_PIO pio0
