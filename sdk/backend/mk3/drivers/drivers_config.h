#pragma once

/** Configuration of the mk3 drivers (RP2350 side): pins, I2C, display and DMA settings.

    Part of the drivers folder, see mk3.cpp for the backend architecture. Included by config.h, so the rest of the backend and the IO MCU firmware see these definitions too.
 */

/** When set to 1, the display driver clears the screen on reset. Otherwise it draws the kidDo logo, which makes the display driver depend on the SDK's PNG decoder and assets (not available outside of the kidDo SDK).
 */
#define KIDDO_SPLASHSCREEN_OFF 1

/** Speed of the communication with ST7789 display when in PIO mode (for fast display data transfers). Defaults to 15MHz which is just within the display datasheet's capabilities.
 */
#define KIDDO_ST7789_SPEED 15000000
#define KIDDO_ST7789_PIO pio0

/** DMA IRQ lines (0..3) to which the drivers route their DMA channels, one setting per DMA user. The runtime owns the IRQs and must install a handler on every distinct line used here, see internal::device::dmaIrqHandler() in drivers_internal.h. Several users may share a line.

    A runtime may set them on the compiler command line, to keep the drivers off the lines it uses itself (e.g. CODAL from MakeCode Arcade dispatches DMA_IRQ_0 and DMA_IRQ_1 on its own).
 */
#ifndef KIDDO_DISPLAY_DMA_IRQ_INDEX
#define KIDDO_DISPLAY_DMA_IRQ_INDEX 0
#endif
#ifndef KIDDO_AUDIO_DMA_IRQ_INDEX
#define KIDDO_AUDIO_DMA_IRQ_INDEX 0
#endif

/** I2C speed for the RP2350 master driver (the IO MCU slave is configured for the same speed).
 */
#define KIDDO_I2C_SPEED 400000

/** Ring buffer size for the I2C transactions buffer, so that they can be queried quicker than we can send them for a short while.
 */
#define KIDDO_I2C_ASYNC_SLOTS 16

/** If async I2C transaction is aborted (such as NACK from slave), the driver will retry this much times.
 */
#define KIDDO_I2C_RETRIES 10

/** Backoff time for I2C async retries in microseconds. The backoff algorithm is linear, i.e. the backoff is number of attempts failed times this number.
 */
#define KIDDO_I2C_BACKOFF_US 500

/** Maximum size of an asynchronous I2C message (RP2350 I2C HW limitation).
 */
#define KIDDO_I2C_MAX_ASYNC_MSG_SIZE 16

/** I2C addresses of the IO MCU.
 */
#define KIDDO_MCU_I2C_ADDRESS 0x43

/** I2C address of the audio codec.
 */
#define KIDDO_AUDIO_CODEC_I2C_ADDRESS 0x1a

/** RP2350 Pinout

    NOTE: RP_TX, CARTRIDGE_AUDIO and SD_CD still have their mkIII values. In mkIV (see HARDWARE.md) RP_TX is at 10 (UART1_TX via F11), PWM_BACKLIGHT is at 2 (PWM1) and SD_CD is at 9.
 */
#define RP_PIN_I2C_SDA 0
#define RP_PIN_I2C_SCL 1
#define RP_PIN_RP_TX 2 // mkIV: 10
#define RP_PIN_HEADSET_DETECT 3
#define RP_PIN_I2S_MCLK 4
#define RP_PIN_I2S_DAC 5
#define RP_PIN_I2S_ADC 6
#define RP_PIN_I2S_BCLK 7
#define RP_PIN_I2S_LRCK 8
#define RP_PIN_CARTRIDGE_AUDIO 9 // mkIV: not present
#define RP_PIN_SD_CD 10 // mkIV: 9
#define RP_PIN_DISP_RDX 11
#define RP_PIN_GPIO_12 12
#define RP_PIN_GPIO_13 13
#define RP_PIN_GPIO_14 14
#define RP_PIN_GPIO_15 15
#define RP_PIN_GPIO_16 16
#define RP_PIN_GPIO_17 17
#define RP_PIN_GPIO_18 18
#define RP_PIN_GPIO_19 19
#define RP_PIN_DISP_DB15 20
#define RP_PIN_DISP_DB14 21
#define RP_PIN_DISP_DB13 22
#define RP_PIN_DISP_DB12 23
#define RP_PIN_DISP_DB11 24
#define RP_PIN_DISP_DB10 25
#define RP_PIN_DISP_DB9 26
#define RP_PIN_DISP_DB8 27
#define RP_PIN_DISP_DB7 28
#define RP_PIN_DISP_DB6 29
#define RP_PIN_DISP_DB5 30
#define RP_PIN_DISP_DB4 31
#define RP_PIN_DISP_DB3 32
#define RP_PIN_DISP_DB2 33
#define RP_PIN_DISP_DB1 34
#define RP_PIN_DISP_DB0 35
#define RP_PIN_DISP_WRX 36
#define RP_PIN_DISP_DCX 37
#define RP_PIN_DISP_CSX 38
#define RP_PIN_DISP_TE 39
#define RP_PIN_SD_SCK 40
#define RP_PIN_SD_TX 41
#define RP_PIN_SD_RX 42
#define RP_PIN_SD_SDIO_1 43
#define RP_PIN_SD_SDIO_2 44
#define RP_PIN_SD_CSN 45
#define RP_PIN_GPIO_46 46
#define RP_PIN_GPIO_47 47
