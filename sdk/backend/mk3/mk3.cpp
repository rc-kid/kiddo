
#ifndef KIDDO_BACKEND_MK3
#error "You are building fantasy (RayLib) backend without the indicator macro"
#endif

#ifdef PICO_RP2350A
#error "Invalid build settings, Rpi Pico SDK must be set to RP2350B"
#endif

/** mk3 backend architecture

    The mk3 backend implements the HAL (kiddo/hal.h) for the real device. Its code is split into two parts, the drivers and the runtime, so that the drivers can be reused by runtimes other than the kidDo SDK. The first such runtime is the MakeCode Arcade port (CODAL), which copies the entire drivers/ folder verbatim and replaces only this file with its own. Any change to the hardware is then done once, in drivers/, and the other runtimes pick it up by re-copying the folder.

    Drivers (the drivers/ folder, shared, must not depend on the rest of the SDK):

        drivers_internal.h  the interface between the drivers and the runtime (start there)
        hal_display.cpp     ST7789 display: PIO + DMA updates, brightness (hal::display)
        hal_audio.cpp       NAU88C22 codec: I2S PIO + two ping-pong DMA channels (hal::audio)
        hal_io.cpp          IO MCU: device state polling, power off & power down ack, time, storage, rumbler, RGB, accelerometer (hal::io, hal::time, hal::storage, hal::rumbler, hal::rgb and parts of hal::device)
        hal_device.cpp      entry points the runtime calls: DMA IRQ dispatch, background processing, stopping the hardware on fatal error
        i2c.h               async I2C driver (IO MCU, codec, sensors)
        mcu_commands.h/inc  the commands understood by the IO MCU (also used by the mkIII AVR firmware)
        drivers_config.h    pins, I2C addresses & speeds, display and DMA settings
        audio/, screen/     the codec and display drivers and their PIO programs

      Files in drivers/ include only each other, hal.h (and what it includes), log.h, error.h, the platform library and the Pico SDK. In particular not config.h, kiddo.h, apps, UI, filesystem or memory. Waiting is done by calling hal::device::onYield() directly. Differences between hardware revisions (e.g. the mkIII backlight is an IO MCU command, the mkIV backlight is RP2350 PWM) live inside drivers/, behind the unchanged hal.h functions.

    Runtime part (this file, kidDo SDK only):

        Brings the device up as a kidDo console and implements the runtime specific HAL functions: device::initialize() (USB stack, debug output, hardware init order, splash screen, SD card & filesystem), setPowerMode() (clocks), onYield() (USB + the drivers' background processing), fatalError(), debugWrite() & debugRead(), and the memory namespace (heap bounds, malloc wrappers). Another runtime implements these functions its own way, e.g. on top of CODAL's heap, USB stack and scheduler.

    The rest of the backend folder is kidDo only as well: hal_fs.cpp (SD card and cartridge flash) is hardware, but relies on the kidDo linker script (memmap.ld) and the SD card driver (sd/), so it is not shared. usb/, capabilities/ and jacdac/ belong to the kidDo SDK. avr/ and puya/ are the IO MCU firmwares.

    Configuration: config.h includes drivers/drivers_config.h (driver settings) and mcu_config.h (IO MCU firmware settings) and adds the runtime settings (debug serial, SD card). Everything except the drivers includes config.h.

    Resource ownership: the runtime owns everything global to the chip, i.e. the heap, the USB stack, the clocks and the interrupt handlers. The drivers claim their own resources (PIO state machines, DMA channels) when initialized, and enable and disable the DMA IRQ for their own channels as part of their logic (e.g. the display masks its channel before aborting a transfer). They do not install the DMA IRQ handlers: each DMA user has its own IRQ line setting (KIDDO_*_DMA_IRQ_INDEX in drivers_config.h), and the runtime installs the handler on every line in use (the kidDo runtime requires them to share one), passing the pending channels to internal::device::dmaIrqHandler().
 */

#include <platform.h>

#include <pico/time.h>
#include <pico/rand.h>
#include <bsp/board.h>

#include <hardware/uart.h>
#include <hardware/clocks.h>

#include <kiddo/hal.h>
#include <kiddo/kiddo.h>
#include <kiddo/error.h>
#include <kiddo/memory.h>

#include <kiddo/apps/splashscreen.h>

#include "drivers/drivers_internal.h"
#include "drivers/i2c.h"
#include "tusb_config.h"
#include "tusb.h"
#include "sd/sd.h"
#include "drivers/audio/codec.h"

/** The kidDo runtime services all DMA users in the drivers from a single DMA IRQ line. Another runtime may route them differently.
 */
static_assert(KIDDO_AUDIO_DMA_IRQ_INDEX == KIDDO_DISPLAY_DMA_IRQ_INDEX, "all DMA users in the drivers must share the DMA IRQ line");
constexpr uint DMA_IRQ_INDEX = KIDDO_DISPLAY_DMA_IRQ_INDEX;

namespace kiddo::fs {
    void initializeFilesystem();
}

namespace kiddo::internal {

    namespace device {
        // set to true once we have debugging cpability (otherwise if there were debugging prints in static initializations, they crash the device)
        volatile bool debugReady = false;

        PowerMode powerMode = PowerMode::Normal;

    }

    /** DMA IRQ handler. The DMA IRQs used by the drivers are owned by the runtime, which passes the pending channels to the drivers.
     */
    void __not_in_flash_func(irqDMADone)() {
        unsigned irqs = dma_hw->irq_ctrl[DMA_IRQ_INDEX].ints;
        dma_hw->irq_ctrl[DMA_IRQ_INDEX].ints = irqs;
        device::dmaIrqHandler(irqs);
    }

    void initializeDrivers() {
        LOG(LL_INFO, "Initializing drivers");

        internal::audio::initialize();

        // initialize the SD card, if present and the filesystem module
        internal::sd::initialize();
        internal::sd::initializeCard();
        kiddo::fs::initializeFilesystem();
    }

} // namespace kiddo::internal

extern "C" {

    extern uint8_t __bss_end__;
    extern uint8_t __StackTop;

    // implement not really working entropy function to silence the linker warning
    /*
    int _getentropy([[maybe_unused]] void *buffer, [[maybe_unused]] size_t length) {
        errno = ENOSYS;
        return -1;
    } 
        */   

    void *__wrap_malloc(size_t numBytes) {
        cpu::DisableInterruptsGuard g_;
        void * result = kiddo::Heap::alloc(numBytes);
        return result;
    }

    void __wrap_free(void * ptr) { 
        cpu::DisableInterruptsGuard g_;
        if (kiddo::Heap::contains(ptr))
            kiddo::Heap::free(ptr); 
    }

    void *__wrap_calloc(size_t numElements, size_t elementSize) {
        size_t numBytes = numElements * elementSize;
        void * result = __wrap_malloc(numBytes);
        memset(result, 0, numBytes);
        return result;
    }

}

namespace kiddo::hal {

    namespace device {

        void initialize() {
            // first initailize the board and USB stack / debugging for some basic output capability
            board_init();
            tud_init(BOARD_TUD_RHPORT);
#if (KIDDO_LOG_TO_SERIAL == 1)
            // initialize only TX out on GPIO2
            uart_init(uart0, KIDDO_RP_SERIAL_SPEED);
            gpio_set_function(RP_PIN_RP_TX, GPIO_FUNC_UART_AUX);
#endif
            internal::device::debugReady = true;

            // install the DMA IRQ handler (all DMA users in the drivers share the line)
            irq_set_exclusive_handler(dma_get_irq_num(DMA_IRQ_INDEX), internal::irqDMADone);
            irq_set_enabled(dma_get_irq_num(DMA_IRQ_INDEX), true);

            // enable the screen
            internal::display::initialize();
            // enable the async I2C driver
            i2c::initialize();
            // initalize the IO module (talk to the AVR)
            internal::io::initialize();

            App::run<SplashScreen>(internal::initializeDrivers);

            // reset the background now that we have initialized the card, etc
            ui::RootWidget::releaseResources();
            App::refreshStyle();
            LOG(LL_INFO, "Init done");
        }

        void setPowerMode(PowerMode mode) {
            if (internal::device::powerMode == mode)
                return;
            // make sure all peripherals that are speed dependent are not actively used
            kiddo::display::waitUpdateDone();
            // switch the clock speed
            switch (mode) {
                case PowerMode::Normal:
                    if (! set_sys_clock_khz(150000, true))
                        return;
                    break;
                case PowerMode::Boost:
                    if (! set_sys_clock_khz(250000, true))
                        return;
                    break;
                default:
                    UNREACHABLE;
            }
            // set mode
            internal::device::powerMode = mode;
            // readjust clock rate for HW systems that require it
            Codec::adjustSpeed();
            internal::display::adjustSpeed();
            internal::sd::adjustSpeed();
        }

        void onYield() {
            tight_loop_contents();
            tud_task();
            internal::device::onYield();
        }

        void fatalError(char const * file, uint32_t line, char const * msg, uint32_t payload) {
            LOG(LL_ERROR, "FATAL: " << file << ":" << line);
            LOG(LL_ERROR, msg << "(payload " << payload << ")");
            // stop audio & reset the display (fatal error is simple on fantasy console as we do not have to worry about weird hardware states)
            internal::device::stopHardware();
            // and call the SDKs default handler
            onFatalError(file, line, msg, payload);
        }

        Writer debugWrite() {
            return Writer{[](char x) {
                if (internal::device::debugReady == false)
                    return;
#if (KIDDO_LOG_TO_SERIAL == 1)
                if (x == '\n')
                    uart_putc(uart0, '\r');
                uart_putc(uart0, x);
#else
                if (x == '\n') {
                    tud_cdc_write("\r\n", 2);
                    tud_cdc_write_flush();
                } else {
                    tud_cdc_write(& x, 1);
                }
#endif
            }};
        }

        uint8_t debugRead() {
            char cmd_ = ' ';
#if (KIDDO_LOG_TO_SERIAL == 1)
            cmd_ = uart_getc(uart0);
#else 
            while (tud_cdc_read(& cmd_, 1) != 1) { yield(); };
#endif
            return static_cast<uint8_t>(cmd_);
        }

    } // namespace kiddo::hal::device

    namespace memory {

        uint8_t * heapStart() {
            return & __bss_end__;
        }

        uint8_t * heapEnd() {
            return & __StackTop;
        }

        bool isImmutableDataPtr(void const * ptr) {
            uint32_t addr = reinterpret_cast<uint32_t>(ptr);
            return ((addr >= 0x10000000) && (addr < 0x20000000)) || (ptr == nullptr);
        }

    } // namespace kiddo::hal::memory

} // namespace kiddo::hal
