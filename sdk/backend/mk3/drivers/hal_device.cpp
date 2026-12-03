/** mk3 HAL: hardware bring-up and the entry points the runtime calls (see drivers_internal.h).

    Part of the mk3 drivers, see mk3.cpp for the backend architecture.
 */

#include <platform.h>

#include <kiddo/hal.h>
#include <kiddo/log.h>

#include "drivers_internal.h"
#include "i2c.h"

namespace kiddo {
namespace internal {

    // defined in hal_display.cpp and hal_audio.cpp
    namespace display {
        void onDmaDone();
        void resetAfterFatalError();
        extern int32_t dmaChannel;
    }
    namespace audio {
        void onDmaDone(uint32_t channels);
    }

    namespace device {

        void __not_in_flash_func(dmaIrqHandler)(uint32_t channels) {
            if (display::dmaChannel >= 0 && (channels & (1u << display::dmaChannel)))
                display::onDmaDone();
            audio::onDmaDone(channels);
        }

        void onYield() {
            i2c::onYield();
        }

        void stopHardware() {
            // stop audio playback, which is the only async stuff we can have
            hal::audio::stop();
            // reset display driver
            display::resetAfterFatalError();
        }

    } // namespace kiddo::internal::device

} // namespace kiddo::internal
} // namespace kiddo
