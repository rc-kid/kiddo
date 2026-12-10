/** mk3 HAL: IO MCU communication (device state, time, storage, rumbler, RGB) and the I2C peripherals.

    Part of the mk3 drivers, see mk3.cpp for the backend architecture and drivers_internal.h for the interface to the runtime.
 */

#include <platform.h>

#include <hardware/flash.h>
#include <pico/unique_id.h>

#include <platform/peripherals/lsm6dsv.h>
#include <platform/peripherals/ltr390uv.h>

#include <kiddo/hal.h>
#include <kiddo/log.h>
#include <kiddo/error.h>

#include "drivers_config.h"
#include "drivers_internal.h"
#include "i2c.h"
#include "mcu_commands.h"

namespace kiddo {
namespace internal {
namespace io {

    DeviceState state;

    // accelerometer
    LSM6DSV accel;
    LSM6DSV::Orientation3D accelState;
    volatile uint32_t pedometerCount;

    LTR390UV light;

    void initialize() {
        // read the full state first
        TransferrableState ts;
        int n = i2c_read_blocking(i2c0, KIDDO_MCU_I2C_ADDRESS, (uint8_t *) & ts, TS_SIZE, false);
        if (n != TS_SIZE)
            FATAL_ERROR("AVR READ", n);
        if (ts.version != KIDDO_STATE_VERSION)
            FATAL_ERROR("AVR VERSION", ts.version);
        // the data received is correct, initialize own structures
        state = ts;
        LOG(LL_INFO, "AVR version:    " << ts.version);
        LOG(LL_INFO, "Device uptime:  " << ts.uptime());
        LOG(LL_INFO, "AVR temp:       " << ts.temp());
        // determine the flash chip id
        hal::device::ID id = hal::device::identify();
        LOG(LL_INFO, "Device id:      " << id.deviceId);
        LOG(LL_INFO, "Cartridge id:   " << id.cartridgeId);
        LOG(LL_INFO, "Firmware id:    " << id.firmwareId);

        // initialize I2C devices
        LOG(LL_INFO, "Detecting I2C devices...");
        LOG(LL_INFO, "  AVR (0x43):        " << (::i2c::isPresent(KIDDO_MCU_I2C_ADDRESS) ? "ok" : "not found"));
        LOG(LL_INFO, "  LSM6DSV (0x6a):    " << (::i2c::isPresent(0x6a) ? "ok" : "not found"));
        LOG(LL_INFO, "  NAU88C22YG (0x1a): " << (::i2c::isPresent(KIDDO_AUDIO_CODEC_I2C_ADDRESS) ? "ok" : "not found"));
        LOG(LL_INFO, "  LTR390UV (0x53):   " << (::i2c::isPresent(0x53) ? "ok" : "not found"));

        // initialize the accelerometer. This is more complex as we only want to initialize the accelerometer when not initialized already as the initialization also resets the pedometer count
        if (accel.isAccelerometerEnabled()) {
            LOG(LL_INFO, "Accelerometer already enabled, skipping initialization");
            if (! accel.isPedometerEnabled())
                LOG(LL_ERROR, "Pedometer not enabled");
        } else if (! accel.initialize()) {
            LOG(LL_ERROR, "Failed to initialize LSM6DSV accelerometer");
        } else {
            LOG(LL_INFO, "LSM6DSV accelerometer initialized");
            accel.enableAccelerometer(true);
            accel.enablePedometer(true);
        }
        pedometerCount = accel.readStepCount();
        accelState = accel.readAccelerometerRaw();
        // fix the X axis orientation
        accelState.x *= -1;
    }

    void updateAvrStatus(int32_t numBytes) {
        if (numBytes != sizeof(DeviceState)) {
            LOG(LL_ERROR, "Corrupted AVR state: " << numBytes);
            return;
        }
        i2c::getTransactionResponse(reinterpret_cast<uint8_t*>(&state), sizeof(DeviceState));
    }

    void updateAccelStatus(int32_t numBytes) {
        if (numBytes != sizeof(LSM6DSV::Orientation3D)) {
            LOG(LL_ERROR, "Corrupted accel state: " << numBytes);
            return;
        }
        i2c::getTransactionResponse(reinterpret_cast<uint8_t*>(&accelState), sizeof(LSM6DSV::Orientation3D));
        // fix the X axis orientation
        accelState.x *= -1;
    }

} // namespace kiddo::internal::io
} // namespace kiddo::internal

namespace hal {

    namespace device {

        ID identify() {
            ID result;
            // determine device id
            {
                pico_get_unique_board_id(reinterpret_cast<pico_unique_board_id_t*>(& result.deviceId));
            }
            // determine the cartridge id - this is complicated because different flash manufacturers use different sized ids apparently, so we do this in two steps - first identify the chip's vendor, then read the id accordingly.
            {
                constexpr uint32_t BUFFER_SIZE = 1 + 4 + 16;
                uint8_t tx[BUFFER_SIZE] = {0x9f}; // JEDEC ID Command
                uint8_t rx[BUFFER_SIZE];
                flash_do_cmd(tx, rx, 4);
                switch (rx[0]) {
                    case 0xba: { // Zetta (128bit ID)
                        tx[0] = 0x4b;
                        flash_do_cmd(tx, rx, BUFFER_SIZE);
                        uint64_t a = 0, b = 0;
                        for (uint32_t i = 0; i < 8; ++i) {
                            a = (a << 8) + rx[5+i];
                            b = (b << 8) + rx[5 + 8 + i];
                        }
                        result.cartridgeId = a + b;
                        break;
                    }
                    case 0xef: // WinBond (64bit ID)
                    default:
                        flash_get_unique_id(reinterpret_cast<uint8_t*>(& result.cartridgeId));
                        break;
                }
            }
            // TODO determine the firmware id of the cartridge
            return result;
        }

        void setDebugMode(bool value) {
            i2c::sendAvrCommand(cmd::SetDebugMode{value});
            if (value == false)
                i2c::sendAvrCommand(cmd::SetUartDebug{false});
            internal::io::state.setDebugMode(value);
        }

        void acknowledgePowerDown() {
            i2c::sendAvrCommand(cmd::PowerOffAck());
        }

        /** Sends the immediate power off to AVR every 50ms waiting in between. This is to ensure that if the command is lost, it will be re-issued.
         */
        void powerOff() {
            while (true) {
                i2c::sendAvrCommand(cmd::PowerOff{});
                hal::device::delayMs(50);
            }
        }

        void sleep() {
            UNIMPLEMENTED;
        }

        void scheduleWakeup(uint32_t /* timeoutSeconds */, uint32_t /* payload */) {
            UNIMPLEMENTED;
        }

        void onTick() {
            onYield();
            // FIXME add stuff for checking hardware events in the latest state?

            // enqueue avr, accel and light sensor status updates
            i2c::transmitAsync(KIDDO_MCU_I2C_ADDRESS, nullptr, 0, sizeof(DeviceState), internal::io::updateAvrStatus);
            // accel
            uint8_t cmd = LSM6DSV::REG_OUTX_L_A;
            i2c::transmitAsync(LSM6DSV::I2C_ADDRESS, & cmd, 1, sizeof(LSM6DSV::Orientation3D), internal::io::updateAccelStatus);
            // light
            // FIXME
        }

    } // namespace kiddo::hal::device

    namespace time {

        uint64_t uptimeUs() {
            return time_us_64();
        }

        TinyDateTime now() {
            TransferrableState ts;
            int32_t n = i2c::transmitSync(KIDDO_MCU_I2C_ADDRESS, nullptr, 0, reinterpret_cast<uint8_t *>(& ts), TS_SIZE);
            if (n != TS_SIZE)
                FATAL_ERROR("AVR READ", n);
            if (ts.version != KIDDO_STATE_VERSION)
                FATAL_ERROR("AVR VERSION", ts.version);
            return ts.time;
        }

        void setTime(TinyDateTime dt) {
            i2c::sendAvrCommand(cmd::SetTime{dt});
        }

    } // namespace kiddo::hal::time

    namespace io {

        DeviceState state() {
            return internal::io::state;
        }

        Orientation3D accelerometerState() {
            using namespace internal::io;
            return Orientation3D{accelState.x, accelState.y, accelState.z};
        }

        Orientation3D gyroscopeState() {
            UNREACHABLE;
        }

    } // namespace kiddo::hal::io

    namespace storage {

        /** Saves the provided bytes to AVR memory.

            The buffer is chunked into multiple write message bytes
         */
        void save(uint16_t start, uint8_t const * buffer, uint32_t numBytes) {
            while (numBytes > 0) {
                uint32_t tx = numBytes < 12 ? numBytes : 12;
                i2c::sendAvrCommand(cmd::WriteStorage{start, buffer, tx});
                numBytes -= tx;
                start += tx;
                buffer += tx;
            }
        }

        /** Reads the AVR storage in one read. We use the write command write followed by I2C restart read.
         */
        void load(uint16_t start, uint8_t * buffer, uint32_t numBytes) {
            // take over the bus, set the read address first, then wait enough time for the command to finish and then perform the actual read
            i2c::enqueueSync([start, buffer, numBytes](){
                cmd::ReadStorage cmd{start};
                i2c_write_blocking(i2c0, KIDDO_MCU_I2C_ADDRESS, reinterpret_cast<uint8_t const *>(& cmd), sizeof(cmd), false);
                hal::device::delayMs(5);
                i2c_read_blocking(i2c0, KIDDO_MCU_I2C_ADDRESS, buffer, numBytes, false);
            });
        }
    } // namespace kiddo::hal::storage

    namespace rumbler {
        void setEffect(RumblerEffect const & effect) {
            i2c::sendAvrCommand(cmd::SetRumblerEffect{effect});
        }
    } // namespace kiddo::hal::rumbler

    namespace rgb {

        void setEffect(Btn index, RGBEffect const & effect) {
            switch (index) {
                case Btn::Up:
                case Btn::Down:
                case Btn::Left:
                case Btn::Right:
                    i2c::sendAvrCommand(cmd::SetRGBEffect{0, effect});
                    i2c::sendAvrCommand(cmd::SetRGBEffect{1, effect});
                    i2c::sendAvrCommand(cmd::SetRGBEffect{2, effect});
                    i2c::sendAvrCommand(cmd::SetRGBEffect{3, effect});
                    break;
                case Btn::Select:
                    i2c::sendAvrCommand(cmd::SetRGBEffect{4, effect});
                    break;
                case Btn::Start:
                    i2c::sendAvrCommand(cmd::SetRGBEffect{5, effect});
                    break;
                case Btn::A:
                    i2c::sendAvrCommand(cmd::SetRGBEffect{7, effect});
                    break;
                case Btn::B:
                    i2c::sendAvrCommand(cmd::SetRGBEffect{6, effect});
                    break;
                default:
                    LOG(LL_WARN, "Unknown RGB index: " << static_cast<uint32_t>(index));
                    break;
            }
        }

        void setEffect(uint8_t index, RGBEffect const & effect) {
            i2c::sendAvrCommand(cmd::SetRGBEffect{index, effect});
        }

        void setEffectAll(RGBEffect const & effect) {
            i2c::sendAvrCommand(cmd::SetRGBEffectAll{effect});
        }
    } // namespace kiddo::hal::rgb

} // namespace kiddo::hal
} // namespace kiddo
