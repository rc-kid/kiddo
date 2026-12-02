#pragma once

// Device Configuration

/** Duration of a long press of the home button. Long press when powered off turns the device on, while long press in powered on mode turns the device off.
 */
#define KIDDO_HOME_BUTTON_LONG_PRESS_MS 2000

/** Battery voltage (V x 100) under which the device will power off when running from the battery.
 */
#define KIDDO_POWER_ON_THRESHOLD 310

/** Rumbler effect played by the IO MCU when the device powers on.
 */
#define KIDDO_RUMBLER_EFFECT_POWER_ON RumblerEffect{RumblerEffect::Step{2, 5}}

/** RGB brightness and speed for the notification effects displayed by the IO MCU on its own (charging, critical battery, etc.).
 */
#define KIDDO_RGB_BRIGHTNESS 32
#define KIDDO_RGB_NOTIFICATION_SPEED 1

#define KIDDO_SPLASHSCREEN_OFF 1

// RP2350 Settings

/** Enables logging to serial port. available on the debug header.
 */
#define KIDDO_LOG_TO_SERIAL 0

/** Serial speed for debugging (both RP2350 and the IO MCU debug serial output).
 */
#define KIDDO_RP_SERIAL_SPEED 115200

/** Speed of the communication with ST7789 display when in PIO mode (for fast display data transfers). Defaults to 15MHz which is just within the display datasheet's capabilities.
 */
#define KIDDO_ST7789_SPEED 15000000
#define KIDDO_ST7789_PIO pio0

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

/** SD Card Confguration
 */
#define KIDDO_SD_SPI_INIT_SPEED 200000
//#define KIDDO_SD_SPI_SPEED 12000000
#define KIDDO_SD_SPI_SPEED 10000000
#define KIDDO_SD_PIO pio0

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

// Puya Settings (PY32F030)

/** Clock speed for the Puya MCU
 */
#define PUYA_CLOCKSPEED cpu::ClockSpeed::MHz6

#define PUYA_SYSTEM_TICK_HZ 200

#define PUYA_RUMBLER_PWM_FREQUENCY 20000

/** PUYA watchdog timeout (HW). Must be longer then 1s because the watchdog works even in sleep mode, where we wake up every 1s.
 */
#define KIDDO_PUYA_WATCHDOG_TIMEOUT_MS 1500

/** Number of button reads for debounce (all buttons), i.e. changes in button state are ignored (delayed if permanent) for this many reads after accepted change. Each button group is read at roughly 66Hz on both the Puya and the AVR.
 */
#define KIDDO_BUTTON_DEBOUNCE_TICKS 4

/** Device state watchdog. If the device state is not read by the RP2350 for this long while in the On state, the IO MCU powers the device off immediately (unless in debug mode).
 */
#define KIDDO_RP2350_WATCHDOG_TIMEOUT_MS 1000

/** Device alarm state timeout. If the device spends more than this time in the Alarm state, it will be immediately powered down. 
 */
#define KIDDO_ALARM_TIMEOUT_MS 60000

/** Powerdown state timeout. When device enters the power down state, it has a short window to acknowledge this, after which the power down timeout is extended to the POWERDOWN_EXTENDED_TIMEOUT_MS, during which the device must power down. Without the acknowledge the device will immediately enter power off state after this interval to preserve snapiness of the controls in case the Rp2350 firmware is stuck.
 */
#define KIDDO_POWERDOWN_TIMEOUT_MS 300

/** Extended timeout for the powerdown state. This is the number of milliseconds the firmware has to actually turn itself off properly *after* it acknowledges the power down request. 
 */
#define KIDDO_POWERDOWN_EXTENDED_TIMEOUT_MS 10000

/** Number of RGB LEDs in the chain and the frame rate at which the RGB effects are rendered. The frame rate defines the meaning of RGBEffect speed (change per frame).
 */
#define KIDDO_NUM_RGB_LEDS 8
#define KIDDO_RGB_TICKS_PER_SECOND 66

/** RGB LED indices in the chain for the buttons (the dpad has 4 LEDs). 
 */
#define RGB_LED_DPAD_TOP_LEFT 1
#define RGB_LED_DPAD_TOP_RIGHT 0
#define RGB_LED_DPAD_BOTTOM_LEFT 2
#define RGB_LED_DPAD_BOTTOM_RIGHT 3
#define RGB_LED_BTN_A 7
#define RGB_LED_BTN_B 6
#define RGB_LED_BTN_SELECT 4
#define RGB_LED_BTN_START 5

/** PUYA pinout
 */
#define PUYA_PIN_LED_A           gpio::PF0
#define PUYA_PIN_IOVDD_EN        gpio::PF1
//#define PUYA_PIN_RST           gpio::PF2  // reserved
#define PUYA_PIN_TX              gpio::PF3
// #define PUYA_PIN_BOOT0        gpio::PF4  // reserved

#define PUYA_PIN_LED_K           gpio::PA0  // ADC channel 0
#define PUYA_PIN_BTN_2           gpio::PA1
#define PUYA_PIN_BTN_1           gpio::PA2
#define PUYA_PIN_QSPI_SS         gpio::PA3
#define PUYA_PIN_RGB             gpio::PA4  // SPI2 MOSI
#define PUYA_PIN_BTN_DPAD        gpio::PA5
#define PUYA_PIN_VUSB_SENSE      gpio::PA6  // digital (EXTI line 6), 150k/200k divider from VUSB; also ADC channel 6
#define PUYA_PIN_BTN_ABXY        gpio::PA7
#define PUYA_PIN_BTN_4           gpio::PA8
//#define PUYA_PIN_OSC32_OUT     gpio::PA9  // reserved
//#define PUYA_PIN_OSC32_IN      gpio::PA10 // reserved
#define PUYA_PIN_PWM_RUMBLER     gpio::PA11 // Timer 1 CH 4
#define PUYA_PIN_BTN_3           gpio::PA12
//#define PUYA_PIN_SWDIO         gpio::PA13 // reserved
//#define PUYA_PIN_SWCLK         gpio::PA14 // reserved
#define PUYA_PIN_SPI_CS          gpio::PA15 // SPI1 NSS

#define PUYA_PIN_VBATT_SENSE     gpio::PB0  // ADC channel 8, 150k/200k divider from VBATT (battery side of the power path)
#define PUYA_PIN_CHARGING        gpio::PB1  // TP4054 CHRG (open drain), 10k/15k divider from VUSB
#define PUYA_PIN_BTN_CTRL        gpio::PB2
#define PUYA_PIN_SPI_SCK         gpio::PB3  // SPI1 SCK
#define PUYA_PIN_SPI_MISO        gpio::PB4  // SPI1 MISO
#define PUYA_PIN_SPI_MOSI        gpio::PB5  // SPI1 MOSI
#define PUYA_PIN_I2C_SCL         gpio::PB6  // I2C SCL
#define PUYA_PIN_I2C_SDA         gpio::PB7  // I2C SDA
#define PUYA_PIN_ACCEL_INT       gpio::PB8

// Legacy mkIII AVR Settings (ATTiny3217)

/** Default brightess. This is also the brightness that will be set by debug mode. (mkIII only, in mkIV the backlight is controlled by the RP2350)
 */
#define KIDDO_DEFAULT_BRIGHTNESS 128

/** Frames per long press of the home button (at 60 fps). The home button long press is automatically detected by the AVR and will either turn the device on when powered off, or will force it to shutdown mode if powered on.
 */
#define KIDDO_HOME_BUTTON_LONG_PRESS_FPS 120

/** Timeout for the RP2350 to acknowledge the power interrupt request.
 */
#define KIDDO_POWEROFF_ACK_TIMEOUT_TICKS 30

#define KIDDO_POWEROFF_TIMEOUT_TICKS (10 * 60 * 3)

/** When set to 1, the AVR_INT pin is used for serial debugging.
 */
#define KIDDO_AVR_IS_SERIAL_TX 0

/** Serial speed for AVR debugging (when KIDDO_AVR_IS_SERIAL_TX is 1).
 */
#define KIDDO_AVR_SERIAL_SPEED 115200

/** Voltage above which USB power is detected. While reading the VUSB presence directly would be more precise, using this threshold is valid too and saves us one pin. This is based on the typical Li-Ion battery voltage cutoff at 4.2 volts, so anything above that must be the 5V from USB.
 */
#define KIDDO_VUSB_THRESHOLD 460

/** Maximum battery voltage reported in the device state (V x 100). The mkIII AVR measures VCC after the power path, so anything above this is USB power, which is reported via the dcPower flag instead.
 */
#define KIDDO_VBATT_MAX 430

/** AVR pinout
 */
#define AVR_PIN_UART_TX         gpio::A1
#define AVR_PIN_VCC_SENSE       gpio::A2
#define AVR_PIN_PWM_RUMBLER     gpio::A3
#define AVR_PIN_5V_EN           gpio::A4
#define AVR_PIN_CHARGING        gpio::A5
#define AVR_PIN_BTN_1           gpio::A6
#define AVR_PIN_BTN_3           gpio::A7
#define AVR_PIN_I2C_SCL         gpio::B0
#define AVR_PIN_I2C_SDA         gpio::B1
#define AVR_PIN_ACCEL_INT       gpio::B4
#define AVR_PIN_BTN_CTRL        gpio::B5
#define AVR_PIN_BTN_ABXY        gpio::B6
#define AVR_PIN_BTN_2           gpio::B7
#define AVR_PIN_PWM_BACKLIGHT   gpio::C0
#define AVR_PIN_IOVDD_EN        gpio::C1
#define AVR_PIN_BTN_4           gpio::C2
#define AVR_PIN_RGB             gpio::C3
#define AVR_PIN_BTN_DPAD        gpio::C4
#define AVR_PIN_QSPI_SS         gpio::C5
