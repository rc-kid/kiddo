#include <kiddo/kiddo.h>
#include <kiddo/hal.h>
#include <kiddo/graphics/color.h>

using namespace kiddo;


static constexpr size_t FB_SIZE = 320 * 240;

int main() {
    initialize();
    hal::display::enable(0, 0, 320, 240, hal::display::RefreshDirection::ColumnFirst);
    uint16_t fb[FB_SIZE];
    auto updateCallback = [&](uint16_t * & buffer, uint32_t & bufferSize) {
        if (buffer == nullptr) {
            buffer = fb;
            bufferSize = FB_SIZE;
        } else {
            buffer = nullptr;
            bufferSize = 0;
        }
    };
    uint32_t x = 0;
    while (true) {
        LOG(LL_INFO, "Tick " << (x++));
        memset16(fb, Color::RGB(255, 0, 0).toRGB565(), FB_SIZE);
        //displayWaitVSync();
        hal::display::update(updateCallback);
        while (hal::display::updateActive())
            yield();

        memset16(fb, Color::RGB(0, 255, 0).toRGB565(), FB_SIZE);
        //displayWaitVSync();
        hal::display::update(updateCallback);
        while (hal::display::updateActive())
            yield();

        memset16(fb, Color::RGB(0, 0, 255).toRGB565(), FB_SIZE);
        //displayWaitVSync();
        hal::display::update(updateCallback);
        while (hal::display::updateActive())
            yield();

        memset16(fb, Color::RGB(0, 0, 0).toRGB565(), FB_SIZE);
        //displayWaitVSync();
        hal::display::update(updateCallback);
        while (hal::display::updateActive())
            yield();

    }
}