#pragma once

#include <kiddo/device.h>
#include <platform/tinydate.h>
#include "drivers_config.h"

namespace kiddo {
namespace cmd {
    #define COMMAND(MSG_ID, NAME, ...)                               \
        PACKED(class NAME  {                                         \
        public:                                                      \
            static uint8_t constexpr ID = MSG_ID;                    \
            uint8_t const id = MSG_ID;                               \
            static NAME const & fromBuffer(uint8_t const * buffer) { \
                return * reinterpret_cast<NAME const *>(buffer);     \
            }                                                        \
            __VA_ARGS__                                              \
        });                                                          \
        static_assert(sizeof(NAME) <= 131, "command too large");

    #include "mcu_commands.inc"

    inline uint8_t getCommandSize(uint8_t id) {
    #define COMMAND(MSG_ID, NAME, ...)                               \
            case MSG_ID:                                             \
                return sizeof(NAME);                                 \

        switch (id) {
        #include "mcu_commands.inc"
            default:
                return 0;
        }
    }

} // namespace kiddo::cmd
} // namespace kiddo