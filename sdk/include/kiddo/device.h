#pragma once

#include <initializer_list>
#include <platform.h>
#include <platform/writer.h>
#include <platform/color_strip.h>
#include <platform/tinydate.h>

/** Version of the IO MCU firmware protocol (the types in this file plus the commands).

    NOTE this number must be bumped for every feature update to the IO MCU firmware that changes the communication protocol between the RP2350 and the IO MCU. This is used by the RP2350 firmware to determine if the IO MCU firmware is compatible with it or not.
 */
#define KIDDO_STATE_VERSION 2

class KidDo;

namespace kiddo {

    /** Raw reading of a 3 axis sensor (accelerometer, gyroscope).
     */
    struct Orientation3D {
        int16_t x;
        int16_t y;
        int16_t z;
    };

    enum class PowerMode {
        Normal,
        Boost,
    }; // kiddo::PowerMode

    enum class Btn {
        Left       = 0, 
        Right      = 1,
        Up         = 2, 
        Down       = 3, 
        A          = 4, 
        B          = 5, 
        Select     = 6, 
        Start      = 7,
        Home       = 8, 
        VolumeUp   = 9, 
        VolumeDown = 10,
    }; // kiddo::Btn

    // Button

    inline void write(Writer & w, Btn const & value) {
        switch (value) {
            case Btn::Left: w << "Left"; break;
            case Btn::Right: w << "Right"; break;
            case Btn::Up: w << "Up"; break;
            case Btn::Down: w << "Down"; break;
            case Btn::A: w << "A"; break;
            case Btn::B: w << "B"; break;
            case Btn::Select: w << "Select"; break;
            case Btn::Start: w << "Start"; break;
            case Btn::Home: w << "Home"; break;
            case Btn::VolumeUp: w << "VolumeUp"; break;
            case Btn::VolumeDown: w << "VolumeDown"; break;
        }
    }

    [[noreturn]] void onFatalError(char const * file, uint32_t line, char const * msg, uint32_t payload);

    /** State of the device. 
     
        Contains information about the power state, button states, interrupts, accelerometer, voltages, etc. It is expected to be read every tick so tailored to preserve necessary information and often changing values. 

        The state is plain data that is produced by the IO MCU (or emulated by the fantasy backend) and transferred to the SDK, hence all setters are public.
     */
    class DeviceState {
    public:
        enum class State : uint8_t {
            Off = 0,
            OffDC = 1,
            Wake = 2,
            Alarm = 3,
            PowerDown = 4,
            On = 7,
        };

        /** Returns the power state of the device.
         */
        State state() const { return static_cast<State>(device_ & STATE_MASK); }

        bool debugMode() const { return (device_ & DEBUG_MODE_MASK) != 0; }
        bool alarmInterrupt() const { return (device_ & ALARM_INTERRUPT_MASK) != 0; }
        bool dcPower() const { return (device_ & DC_POWER_MASK) != 0; }
        bool charging() const { return (device_ & CHARGING_MASK) != 0; }

        /** Returns the current voltage in 100mV units (i.e. volts * 10). 

            The available range is 2.45V (250) to 5V (500). Anything higher than 5V will still read as 5V and anything below 2.45V will read as 0V. This is fine as the range is only used to determine li-ion batter levels (3.00V - 4.30V), or USB power plugged in (5.00V).
         */
        uint32_t vcc() const { 
            if (vcc_ == 0)
                return 0;
            else
                return 245 + vcc_;
        }

        bool button(Btn b) const { return (buttons_ & (1 << static_cast<uint32_t>(b))) != 0; }

        void setState(State s) { device_ = (device_ & ~STATE_MASK) | static_cast<uint8_t>(s); }

        void setDebugMode(bool enabled) {
            if (enabled)
                device_ |= DEBUG_MODE_MASK;
            else
                device_ &= ~DEBUG_MODE_MASK;
        }

        void setAlarmInterrupt(bool enabled) {
            if (enabled)
                device_ |= ALARM_INTERRUPT_MASK;
            else
                device_ &= ~ALARM_INTERRUPT_MASK;
        }

        void setDcPower(bool enabled) {
            if (enabled)
                device_ |= DC_POWER_MASK;
            else
                device_ &= ~DC_POWER_MASK;
        }

        void setCharging(bool enabled) {
            if (enabled)
                device_ |= CHARGING_MASK;
            else
                device_ &= ~CHARGING_MASK;
        }

        /** Sets the value of given button. Returns true if the state changed, false otherwise.
         */
        bool setButton(Btn b, bool pressed) {
            uint32_t btnId = static_cast<uint32_t>(b);
            if (button(b) == pressed)
                return false;
            pressed ? (buttons_ |= (1 << btnId)) : (buttons_ &= ~(1 << btnId));
            return true;
        }

        void setVcc(uint32_t value) {
            if (value <= 245)
                vcc_ = 0;
            else if (value >= 500)
                vcc_ = 255;
            else
                vcc_ = value - 245;
        }

    private:
        static constexpr uint8_t STATE_MASK           = 0x07;
        static constexpr uint8_t DEBUG_MODE_MASK      = 0x08;
        static constexpr uint8_t ALARM_INTERRUPT_MASK = 0x10;
        static constexpr uint8_t DC_POWER_MASK        = 0x20;
        static constexpr uint8_t CHARGING_MASK        = 0x40;

        uint8_t device_ = 0;
        uint8_t vcc_ = 0;

        // button state (button indices correspond to the Btn enum values)
        uint16_t buttons_ = 0;
        // accelerometer readings 8bit precision
        uint8_t accelX_ = 0;
        uint8_t accelY_ = 0;
        uint8_t accelZ_ = 0;

    } __attribute__((packed)); // kiddo::DeviceState

    static_assert(sizeof(DeviceState) == 7, "DeviceState is part of the IO MCU protocol, changing its size requires bumping KIDDO_STATE_VERSION");

    /** Extension of device state with less frequently required/updated information. 
     */
    class ExtendedState : public DeviceState {
    public:
        uint32_t const version = KIDDO_STATE_VERSION;

        TinyDateTime time;

        uint32_t uptime() const { return uptime_; }

        int16_t temp() const { return temp_; }

        void setUptime(uint32_t value) { uptime_ = value; }

        void setTemp(int16_t value) { temp_ = value; }

    private:
        uint32_t uptime_ = 0;
        int16_t temp_ = 0;

    } __attribute__((packed)); // kiddo::ExtendedState 

    /** Transferrable state is the full device state held in the IO MCU RAM that can be transferred as a continuous block of data.
     
        This also includes the communication buffers.
     */
    class TransferrableState : public ExtendedState {
    public:
        bool debugUart = true;
        uint16_t bufferUsed = 0;
        uint8_t buffer[256];
    } __attribute__((packed)); // kiddo::TransferrableState

    /** Size of the transferrable state without the communication buffer, i.e. the part of the state that is read by the SDK in one go.
     */
    constexpr uint32_t TS_SIZE = sizeof(TransferrableState) - sizeof(TransferrableState::bufferUsed) - sizeof(TransferrableState::buffer);


    /** Neopixel RGB Effect 
     
        Different effect kinds are provided. Each can be customized with effect speed and duration (i.e. how long, the effect should be rendered). Certain effects can also have their own custom settings, such as the effect color specification.

        Speed has the same meaning for all effect kinds: it is the maximum amount by which the color may change in a single frame. For Solid this is the step of each channel towards the target color (so it also controls the fade from the previous color), for Breathe the step of the brightness, for Flash the step of the decay, and for Rainbow the step of the hue. Speed is currently unitless (raw 0..255 value change per frame), smaller speeds will later be used for sub-frame changes.
     */
    class RGBEffect {
    public:
    
        enum class Kind : uint8_t {
            Solid,
            Breathe,
            Flash,
            Rainbow,
        };

        /** Defaukt constructor, identical to Off.
         */
        RGBEffect(): RGBEffect(Kind::Solid, 255, 0, 0, 0, 0) {}

        /** Turns the LED off. 
         
            This is identical to solid effect with black color.
         */
        static RGBEffect Off(uint8_t speed = 255) {
            return RGBEffect{Kind::Solid, speed, 0, 0, 0, 0};
        }

        /** Displays specified color, fading from the current color at the effect's speed. 
         */
        static RGBEffect Solid(platform::Color color) {
            return RGBEffect{Kind::Solid, 8, 0, color.r, color.g, color.b};
        }

        /** Shows a breathing effect where the specified color gradually brightens and dims, changing the brightness by at most speed every frame. 
         */
        static RGBEffect Breathe(platform::Color color) {
            return RGBEffect{Kind::Breathe, 8, 0, color.r, color.g, color.b};
        }

        /** Flashes the specified color: it is turned on instantly and then decays towards black, changing the brightness by at most speed every frame.
         */
        static RGBEffect Flash(platform::Color color) {
            return RGBEffect{Kind::Flash, 8, 0, color.r, color.g, color.b};
        }

        /** Shows a rainbow effect that cycles through the color wheel starting at given hue, advancing the hue by speed every frame. The rainbow colors are displayed at the given brightness.
         */
        static RGBEffect Rainbow(uint8_t hue, uint8_t speed, uint8_t brightness, uint8_t duration) {
            return RGBEffect{Kind::Rainbow, speed, duration, hue, brightness, 0};
        }

        /** Sets the speed of the effect, i.e. the maximum change of the color per frame (see the class description).
          */
        RGBEffect & withSpeed(uint8_t value) & { speed_ = value; return *this; }
        RGBEffect && withSpeed(uint8_t value) && { speed_ = value; return std::move(*this); }

        RGBEffect & withDuration(uint8_t value) & { duration_ = value; return *this; }
        RGBEffect && withDuration(uint8_t value) && { duration_ = value; return std::move(*this); }


        /** Type of the effect. 
         */
        Kind kind() const { return kind_; }

        /** Maximum change of the color per frame (unitless).
         */
        uint8_t speed() const { return speed_; }

        /** Duration of the effect in milliseconds. 
         */
        uint32_t duration() const { return duration_ * 10; }

        platform::Color color() const { 
            ASSERT(kind_ != Kind::Rainbow);
            return platform::Color::RGB(data_[0], data_[1], data_[2]); 
        }

        uint8_t hue() const { 
            ASSERT(kind_ == Kind::Rainbow);
            return data_[0]; 
        }

        uint8_t brightness() const { 
            ASSERT(kind_ == Kind::Rainbow);
            return data_[1]; 
        }

        friend void write(Writer & w, RGBEffect const & e) {
            switch (e.kind_) {
                case Kind::Solid:
                    w << "solid: ";
                    break;
                case Kind::Breathe:
                    w << "breathe: ";
                    break;
                case Kind::Flash:
                    w << "flash: ";
                    break;
                case Kind::Rainbow:
                    w << "rainbow: hue: " << e.data_[0] << ", brightness: " << e.data_[1];
                    break;
            }
            if (e.kind_ != Kind::Rainbow)
                w << hex(e.data_[0], false) << hex(e.data_[1], false) << hex(e.data_[2], false);
            w << ", speed: " << e.speed_ << ", duration: " << e.duration_;
        }

    private:

        RGBEffect(Kind kind, uint8_t speed, uint8_t duration, uint8_t a, uint8_t b, uint8_t c):
            kind_{kind}, duration_{duration}, speed_{speed}, data_{a, b, c} {}

        Kind kind_ = Kind::Solid;

        uint8_t duration_ = 0;

        uint8_t speed_ = 0;

        // either rgb color, or rainbow settings (hue, brightness)
        uint8_t data_[3] = {0, 0, 0};

    } __attribute__((packed)); // class RGBEffect

    /** Rumbler effect. 
     */
    class RumblerEffect {
    public:
        class Step {
        public:
            uint8_t strength() const { return raw_ & 0x03; }
            uint8_t duration() const { return (raw_ >> 2) & 0x3f; }
            
            Step() = default;

            Step(uint8_t strength, uint8_t duration): raw_{static_cast<uint8_t>((strength & 0x03) | ((duration & 0x3f) << 2))} {}

            friend void write(Writer & w, RumblerEffect::Step const & s) {
                w << "[" << s.strength() << ", " << s.duration() << "]";
            }

        private:
            uint8_t raw_ = 0;
        } __attribute__((packed)); 

        RumblerEffect() = default;

        RumblerEffect(std::initializer_list<Step> steps) {
            ASSERT(steps.size() <= MaxSteps);
            unsigned i = 0;
            for (auto const & s : steps) {
                steps_[i++] = s;
            }
        }

        static RumblerEffect Off() {
            return RumblerEffect{};
        }

        /** Maximum number of steps in the effect. A step with zero duration terminates the effect early.
         */
        static constexpr unsigned MaxSteps = 8;

        Step step(unsigned i) const { return steps_[i]; }

        /** Effect is active if its first step has nonzero duration (a step of zero strength is a pause).
         */
        bool active() const { return steps_[0].duration() != 0; }

        friend void write(Writer & w, RumblerEffect const & e) {
            w << "RumblerEffect: ";
            for (unsigned i = 0; i < MaxSteps; ++i) {
                if (e.steps_[i].duration() == 0)
                    break;
                w << e.steps_[i];
            }
        }

    private:

        Step steps_[MaxSteps];

    } __attribute__((packed)); // class RumblerEffect

} // namespace kiddo