/** mk3 HAL: async I2C driver state (see i2c.h).

    Part of the mk3 drivers, see mk3.cpp for the backend architecture and drivers_internal.h for the interface to the runtime.
 */

#include "i2c.h"

namespace kiddo {

    i2c::Transaction i2c::ring_[KIDDO_I2C_ASYNC_SLOTS];
    volatile uint32_t i2c::wi_ = 0;
    volatile uint32_t i2c::ri_ = 0;
    volatile uint32_t i2c::attempts_ = 0;
    TimePoint i2c::retrigger_;

} // namespace kiddo
