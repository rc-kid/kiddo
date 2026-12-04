/** mk3 HAL: NAU88C22 audio codec driver state (see codec.h).

    Part of the mk3 drivers, see mk3.cpp for the backend architecture and drivers_internal.h for the interface to the runtime.
 */

#include "codec.h"

namespace kiddo {

    int Codec::mclkSm_ = -1;
    uint Codec::mclkOffset_ = 0;

    int Codec::i2sSm_ = -1;
    uint Codec::playbackOffset_ = 0;

    uint Codec::recordOffset_ = 0;

    Codec::Mode Codec::mode_ = Codec::Mode::None;

    uint32_t Codec::sampleRate_ = 0;

} // namespace kiddo
