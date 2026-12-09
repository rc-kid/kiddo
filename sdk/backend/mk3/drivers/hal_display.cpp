/** mk3 HAL: display (ST7789 via 16bit parallel PIO + DMA).

    Part of the mk3 drivers, see mk3.cpp for the backend architecture and drivers_internal.h for the interface to the runtime.
 */

#include <platform.h>

#include <hardware/dma.h>

#include <kiddo/hal.h>
#include <kiddo/log.h>
#include <kiddo/error.h>

#include "drivers_config.h"
#include "drivers_internal.h"
#include "i2c.h"
#include "mcu_commands.h"
#include "screen/ST7789.h"
#include "ST7789_rgb16.pio.h"

namespace kiddo {
namespace internal {
namespace display {

    hal::display::Callback cb;
    int32_t sm;
    int32_t pioOffset;
    volatile uint32_t pixelsToWrite = 0;

    int32_t dmaChannel = -1;
    uint16_t * buffer = nullptr;
    uint32_t bufferSize = 0;
    uint16_t * backBuffer = nullptr;
    uint32_t backBufferSize = 0;

    /** Waits for any ongoing display update to finish (with 1 second timeout).
     */
    void waitUpdateDone() {
        uint64_t timeout = hal::time::uptimeUs() + 1000000;
        while (hal::display::updateActive()) {
            ASSERT(hal::time::uptimeUs() < timeout);
            hal::device::onYield();
        }
    }

    void enterCommandMode() {
        if (pixelsToWrite > 0) {
            ASSERT(pio_sm_is_enabled(KIDDO_ST7789_PIO, sm));
            // drop any ongoing transfer, this is fine as mostly
            {
                cpu::DisableInterruptsGuard g_;
                dma_irqn_set_channel_enabled(KIDDO_DISPLAY_DMA_IRQ_INDEX, dmaChannel, false);
            }
            dma_channel_abort(dmaChannel);
            // reset update counters & buffers
            pixelsToWrite = 0;
            buffer = nullptr;
            bufferSize = 0;
            backBuffer = nullptr;
            backBufferSize = 0;
        }
        pio_sm_set_enabled(KIDDO_ST7789_PIO, sm, false);
        // initialize bitbanging driver and exit the RAMWR command
        ST7789::initializePinsBitBang();
        ST7789::leaveUpdateMode();
    }

    void enterUpdateMode() {
        ASSERT(! pio_sm_is_enabled(KIDDO_ST7789_PIO, sm));
        // start the RAMWR command in bitbank mode
        ST7789::enterUpdateMode();
        // configure the DMA channel, but do not start it yet
        auto dmaConf = dma_channel_get_default_config(dmaChannel);
        channel_config_set_transfer_data_size(&dmaConf, DMA_SIZE_16); // transfer 16 bits at a time (single pixel)
        channel_config_set_read_increment(&dmaConf, true); // increment the read address (pixel buffer) after each transfer
        channel_config_set_write_increment(&dmaConf, false); // do not increment the write address (PIO FIFO)
        channel_config_set_dreq(&dmaConf, pio_get_dreq(KIDDO_ST7789_PIO, sm, true));
        dma_channel_configure(dmaChannel, & dmaConf, &KIDDO_ST7789_PIO->txf[sm], nullptr, 0, false);
        dma_irqn_set_channel_enabled(KIDDO_DISPLAY_DMA_IRQ_INDEX, dmaChannel, true);
        // initialize the PIO program
        ST7789_rgb16_program_init(KIDDO_ST7789_PIO, sm, pioOffset, RP_PIN_DISP_WRX, RP_PIN_DISP_DB15);
        // and start the pio, which will put it immediately into a stall mode on tx
        pio_sm_set_enabled(KIDDO_ST7789_PIO, sm, true);
    }

    void initialize() {
        LOG(LL_INFO, "display::initialize");
        // reset the physical display
        ST7789::reset();
        pio_set_gpio_base(KIDDO_ST7789_PIO, 16);
        sm = pio_claim_unused_sm(KIDDO_ST7789_PIO, true);
        pioOffset = pio_add_program(KIDDO_ST7789_PIO, & ST7789_rgb16_program);
        dmaChannel = dma_claim_unused_channel(true);
        LOG(LL_INFO, "sm: " << sm);
        LOG(LL_INFO, "offset: " << pioOffset);
        LOG(LL_INFO, "dma: " << dmaChannel);
        // enter update mode for full screen 320x240 col-first (native)
        enterUpdateMode();
    }

    void adjustSpeed() {
        pio_sm_set_clock_speed(KIDDO_ST7789_PIO, sm, KIDDO_ST7789_SPEED * 4);
    }

    /** Called from the DMA IRQ handler (see dmaIrqHandler()) when the display DMA channel finishes a buffer.
     */
    void __not_in_flash_func(onDmaDone)() {
        pixelsToWrite -= bufferSize;
        if (pixelsToWrite <= 0) {
            buffer = nullptr;
            bufferSize = 0;
            backBuffer = nullptr;
            backBufferSize = 0;
        } else {
            std::swap(buffer, backBuffer);
            std::swap(bufferSize, backBufferSize);
            ASSERT(buffer != nullptr);
            dma_channel_set_read_addr(dmaChannel, buffer, false);
            dma_channel_set_transfer_count(dmaChannel, bufferSize, true);
            if (pixelsToWrite > bufferSize)
                cb(backBuffer, backBufferSize);
        }
    }

    /** Logs the display driver state and resets the display so that it can be used for error reporting (see stopHardware()).
     */
    void resetAfterFatalError() {
        LOG(LL_ERROR, pixelsToWrite);
        LOG(LL_ERROR, dma_channel_is_busy(dmaChannel));
        LOG(LL_ERROR, pio_sm_is_stalled(KIDDO_ST7789_PIO, sm));
        LOG(LL_ERROR, buffer << " - " << bufferSize);
        LOG(LL_ERROR, backBuffer << " - " << backBufferSize);
        enterCommandMode();
        // from the fatal error handler: no yielding
        ST7789::reset(false);
        enterUpdateMode();
    }

} // namespace kiddo::internal::display
} // namespace kiddo::internal

namespace hal {
namespace display {

    void enable(int32_t x, int32_t y, int32_t width, int32_t height, RefreshDirection direction) {
        LOG(LL_INFO, "Display reset " << x << "," << y << " " << width << "x" << height);
        internal::display::waitUpdateDone();
        // cancel any ongoing DMA update
        internal::display::enterCommandMode();
        // leave the update mode so that we can send commands
        ST7789::setRefreshDirection(direction);
        ST7789::setUpdateRegion(ST7789::Region{x, y, width, height});
        // and enter the update mode again
        internal::display::enterUpdateMode();
    }

    void disable() {
        // FIXME
        UNIMPLEMENTED;
    }

    void setBrightness(uint8_t value) {
        // mkIII: backlight is driven by the IO MCU (mkIV: RP2350 PWM)
        i2c::sendAvrCommand(cmd::SetBrightness{value});
    }

    bool vSync() {
        // vSync is active when the TE pin is high
        return gpio_get(RP_PIN_DISP_TE) == 1;
    }

    void update(Callback callback) {
        using namespace internal::display;
        waitUpdateDone();
        ASSERT(! updateActive());
        ASSERT(buffer == nullptr);
        ASSERT(backBuffer == nullptr);
        cb = callback;
        pixelsToWrite = ST7789::updateRegion().w * ST7789::updateRegion().h;
        cb(buffer, bufferSize);
        if (pixelsToWrite > bufferSize)
            cb(backBuffer, backBufferSize);
        dma_channel_set_read_addr(dmaChannel, buffer, false);
        dma_channel_set_transfer_count(dmaChannel, bufferSize, true);
    }

    void update(uint16_t const * buffer, uint32_t bufferSize) {
        using namespace internal::display;
        waitUpdateDone();
        ASSERT(! updateActive());
        ASSERT(internal::display::buffer == nullptr);
        ASSERT(internal::display::backBuffer == nullptr);
        cb = nullptr;
        internal::display::buffer = const_cast<uint16_t *>(buffer);
        internal::display::bufferSize = bufferSize;
        pixelsToWrite = bufferSize;
        dma_channel_set_read_addr(dmaChannel, buffer, false);
        dma_channel_set_transfer_count(dmaChannel, bufferSize, true);
    }

    void update(uint16_t const * buffer1, uint32_t bufferSize1, uint16_t const * buffer2, uint32_t bufferSize2) {
        using namespace internal::display;
        waitUpdateDone();
        ASSERT(! updateActive());
        ASSERT(buffer == nullptr);
        ASSERT(backBuffer == nullptr);
        cb = nullptr;
        internal::display::buffer = const_cast<uint16_t *>(buffer1);
        internal::display::bufferSize = bufferSize1;
        internal::display::backBuffer = const_cast<uint16_t *>(buffer2);
        internal::display::backBufferSize = bufferSize2;
        pixelsToWrite = bufferSize1 + bufferSize2;
        dma_channel_set_read_addr(dmaChannel, internal::display::buffer, false);
        dma_channel_set_transfer_count(dmaChannel, internal::display::bufferSize, true);
    }

    bool updateActive() {
        using namespace internal::display;
        return pixelsToWrite > 0;
    }

} // namespace kiddo::hal::display
} // namespace kiddo::hal
} // namespace kiddo
