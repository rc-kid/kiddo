#pragma once

/** Internal API of the mk3 drivers.

    The interface between the drivers (this folder) and the runtime (mk3.cpp, or the equivalent file of another runtime): what the runtime calls in the drivers, and in what order. See the comment at the top of mk3.cpp for the backend architecture and the reasons for the split.
 */

#include <cstdint>

namespace kiddo {
namespace internal {

    namespace display {
        /** Resets the display and claims the PIO state machine and DMA channel used for the display updates.
         */
        void initialize();

        /** Readjusts the PIO speed after system clock change.
         */
        void adjustSpeed();
    } // namespace kiddo::internal::display

    namespace io {
        /** Reads the full state from the IO MCU (verifying the protocol version) and initializes the I2C peripherals. Requires the I2C driver to be initialized (i2c::initialize()).
         */
        void initialize();
    } // namespace kiddo::internal::io

    namespace audio {
        /** Claims the DMA channels used for audio and powers the codec up. Requires the I2C driver to be initialized.
         */
        void initialize();
    } // namespace kiddo::internal::audio

    namespace device {

        /** DMA IRQ handler for the drivers.

            The drivers route their DMA channels to the DMA IRQ lines given by the KIDDO_*_DMA_IRQ_INDEX settings (drivers_config.h), but do not own those interrupts. The runtime installs a handler on every distinct line used, reads and clears the pending channels of that line and passes them here as a bitmask (bit n = channel n). Channel numbers are global, so the same function serves all lines. Channels not used by the drivers are ignored. Called in IRQ context.
         */
        void dmaIrqHandler(uint32_t channels);

        /** Background processing of the drivers, must be called from the runtime's onYield() implementation.
         */
        void onYield();

        /** Stops all asynchronous hardware activity (audio playback, display DMA) and resets the display so that it can be used for error reporting. Called by the runtime's fatalError() implementation, possibly in IRQ context.
         */
        void stopHardware();

    } // namespace kiddo::internal::device

} // namespace kiddo::internal
} // namespace kiddo
