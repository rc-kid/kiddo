/** mk3 HAL: audio (NAU88C22 codec over I2S PIO + two ping-pong DMA channels).

    Part of the mk3 drivers, see mk3.cpp for the backend architecture and drivers_internal.h for the interface to the runtime.
 */

#include <platform.h>

#include <hardware/dma.h>

#include <kiddo/hal.h>
#include <kiddo/log.h>
#include <kiddo/error.h>

#include "drivers_config.h"
#include "drivers_internal.h"
#include "audio/codec.h"

namespace kiddo {
namespace internal {
namespace audio {

    hal::audio::Callback callback;

    struct DMA {
        int32_t channel = -1;
        int16_t * buffer = nullptr;
        uint32_t stereoSamples = 0;

        void stop() {
            dma_channel_abort(channel);
            buffer = nullptr;
            stereoSamples = 0;
        }

        void update() {
            if (Codec::isPlaybackI2S()) {
                callback(buffer, stereoSamples);
                if (buffer == nullptr) {
                    hal::audio::stop();
                } else {
                    dma_channel_set_read_addr(channel, buffer, false);
                    dma_channel_set_trans_count(channel, stereoSamples, false);
                }
            } else {
                ASSERT(Codec::isRecordingI2S());
                callback(buffer, stereoSamples);
                dma_channel_set_write_addr(channel, buffer, false);
                dma_channel_set_trans_count(channel, stereoSamples, false);
            }
        }

        void configurePlayback(DMA & other) {
            auto dmaConf = dma_channel_get_default_config(channel);
            channel_config_set_transfer_data_size(& dmaConf, DMA_SIZE_32); // transfer 32 bits (16 per channel, 2 channels)
            channel_config_set_read_increment(& dmaConf, true);  // increment on read
            channel_config_set_write_increment(& dmaConf, false);  // do not increment on write
            channel_config_set_dreq(&dmaConf, Codec::i2sTxDReq()); // DMA is driven by the I2S playback pio
            channel_config_set_chain_to(& dmaConf, other.channel); // chain to the other channel
            dma_channel_configure(channel, & dmaConf, Codec::i2sTxFifo(), buffer, stereoSamples, false); // the buffer consists of stereo samples, (32bits)
            // route the DMA channel to the audio DMA IRQ line
            dma_irqn_set_channel_enabled(KIDDO_AUDIO_DMA_IRQ_INDEX, channel, true);
        }

        void configureRecord(DMA & other) {
            // FIXME this is weird and should be checked before recording will be tested (!)
            auto dmaConf = dma_channel_get_default_config(channel);
            channel_config_set_transfer_data_size(& dmaConf, DMA_SIZE_32); // transfer 32 bits (16 per channel, 2 channels)
            channel_config_set_read_increment(& dmaConf, false);  // do not increment on read
            channel_config_set_write_increment(& dmaConf, true);  // increment on write
            channel_config_set_dreq(&dmaConf, Codec::i2sRxDReq()); // DMA is driven by the I2S record pio
            channel_config_set_chain_to(& dmaConf, other.channel); // chain to the other channel
            dma_channel_configure(channel, & dmaConf, buffer, Codec::i2sRxFifo(), stereoSamples, false); // the buffer consists of stereo samples, (32bits), i.e. buffer size / 2
            // route the DMA channel to the audio DMA IRQ line
            dma_irqn_set_channel_enabled(KIDDO_AUDIO_DMA_IRQ_INDEX, channel, true);
        }

    };

    DMA dma0;
    DMA dma1;

    void initialize() {
        LOG(LL_INFO, "Initializing audio codec");
        dma0.channel = dma_claim_unused_channel(true);
        dma1.channel = dma_claim_unused_channel(true);
        LOG(LL_INFO, "  audio dma0: " << static_cast<uint32_t>(dma0.channel));
        LOG(LL_INFO, "  audio dma1: " << static_cast<uint32_t>(dma1.channel));
        // initialize the codec firmaware
        Codec::initialize();
        Codec::reset();
        Codec::powerUp();
        // initialize headphones pin as input, no pullups
        gpio::setAsInput(RP_PIN_HEADSET_DETECT);
    }

    /** Called from the DMA IRQ handler (see dmaIrqHandler()) with the pending DMA channels.
     */
    void __not_in_flash_func(onDmaDone)(uint32_t channels) {
        if (dma0.channel >= 0 && (channels & (1u << dma0.channel)))
            dma0.update();
        if (dma1.channel >= 0 && (channels & (1u << dma1.channel)))
            dma1.update();
    }

} // namespace kiddo::internal::audio
} // namespace kiddo::internal

namespace hal {
namespace audio {

    void setMuteSpeaker(bool value) {
        if (value)
            Codec::enableHeadphonesOnly();
        else
            Codec::enableHeadphonesAndSpeaker();
    }

    void setVolumeHeadphones(uint8_t value) {
        if (value > 15)
            value = 15;
        Codec::setVolumeHeadphones((value << 2) | (value & 3));
    }

    void setVolumeSpeaker(uint8_t value) {
        if (value > 15)
            value = 15;
        Codec::setVolumeSpeaker((value << 2) | (value & 3));
    }

    void play(uint32_t sampleRate, Callback cb) {
        using namespace internal::audio;
        stop();
        callback = std::move(cb);
        // refill the buffers
        callback(dma0.buffer, dma0.stereoSamples);
        callback(dma1.buffer, dma1.stereoSamples);
        // configure the DMA
        dma0.configurePlayback(dma1);
        dma1.configurePlayback(dma0);
        // start the playback on the codec
        Codec::playbackI2S(sampleRate);
        // and start the first DMA
        dma_channel_start(dma0.channel);
    }

    void recordMic(uint32_t sampleRate, Callback cb) {
        using namespace internal::audio;
        stop();
        callback = std::move(cb);
        // get buffers from the callback (those are empty now)
        callback(dma0.buffer, dma0.stereoSamples);
        callback(dma1.buffer, dma1.stereoSamples);
        // configure the DMA
        dma0.configureRecord(dma1);
        dma1.configureRecord(dma0);
        // enable the first DMA
        dma_channel_start(dma0.channel);
        // instruct the codec to start the playback at given sample rate
        Codec::recordMic(sampleRate);
    }

    void recordLineIn(uint32_t sampleRate, Callback cb) {
        using namespace internal::audio;
        stop();
        callback = std::move(cb);
        // get buffers from the callback (those are empty now)
        callback(dma0.buffer, dma0.stereoSamples);
        callback(dma1.buffer, dma1.stereoSamples);
        // configure the DMA
        dma0.configureRecord(dma1);
        dma1.configureRecord(dma0);
        // enable the audio path from cartridge to the codec line-in
        UNIMPLEMENTED;
        // enable the first DMA
        dma_channel_start(dma0.channel);
        // instruct the codec to start the playback at given sample rate
        Codec::recordLineIn(sampleRate);
    }

    void pause() {
        Codec::pause();
    }

    void resume() {
        Codec::resume();
    }

    void stop() {
        Codec::stop();
        internal::audio::dma0.stop();
        internal::audio::dma1.stop();
    }

    bool isPlaying() {
        return Codec::isPlaybackI2S();
    }

    bool isRecording() {
        return Codec::isRecordingI2S();
    }

    bool isPaused() {
        return Codec::isPaused();
    }

    bool headphonesConnected() {
        return gpio::read(RP_PIN_HEADSET_DETECT) == true;
    }

} // namespace kiddo::hal::audio
} // namespace kiddo::hal
} // namespace kiddo
