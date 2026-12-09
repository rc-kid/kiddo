#include <hardware/dma.h>

#include "ST7789.h"
#include "ST7789_rgb16.pio.h"

#include <kiddo/hal.h>

#include "../drivers_config.h"

#if (KIDDO_SPLASHSCREEN_OFF != 1)
#include <kiddo/graphics/png.h>
#include <assets/images.h>
#endif

namespace kiddo {

    hal::display::RefreshDirection ST7789::refreshDir_ = hal::display::RefreshDirection::ColumnFirst;
    ST7789::Region ST7789::updateRegion_ = ST7789::fullScreen();

    void ST7789::reset(bool canYield) {
        auto waitMs = canYield ? hal::device::delayMs : busy_wait_ms;

        gpio_init(RP_PIN_DISP_TE);
        gpio_set_dir(RP_PIN_DISP_TE, GPIO_IN);
        gpio_init(RP_PIN_DISP_DCX);
        gpio_set_dir(RP_PIN_DISP_DCX, GPIO_OUT);
        gpio_init(RP_PIN_DISP_CSX);
        gpio_set_dir(RP_PIN_DISP_CSX, GPIO_OUT);
        gpio_put(RP_PIN_DISP_CSX, true);

        initializePinsBitBang();

        // TODO check the init sequence
        // the reset is also called from the fatal error handler, which happens inside an IRQ: busy waits there (canYield false)
        sendCommand(SWRESET);
        waitMs(150);
        sendCommand(VSCSAD, (uint8_t)0);
        setRefreshDirection(hal::display::RefreshDirection::ColumnFirst);
        sendCommand(TEON, TE_VSYNC);
        sendCommand(SLPOUT);
        waitMs(150);
        sendCommand(DISPON);
        waitMs(150);
        //sendCommand(MADCTL, (uint8_t)(MADCTL_MV));
        //sendCommand(MADCTL, (uint8_t)(MADCTL_MY | MADCTL_MV ));
        //sendCommand(MADCTL, 0_u8);
        //setRefreshDirection(ST7789::DisplayMode::Native);
        sendCommand(INVON);
        updateRegion_ = fullScreen();
        setUpdateRegion(updateRegion_);
        // and now do the png file
        // now clear the entire display black
#if (KIDDO_SPLASHSCREEN_OFF == 1)
        clear(0x0000);
#else
        setRefreshDirection(hal::display::RefreshDirection::RowFirst);
        setUpdateRegion(updateRegion_);
        beginCommand(RAMWR);
        gpio_put(RP_PIN_DISP_DCX, true);
        PNG png = PNG::fromBuffer(assets::logo16);
        png.decodeRGB([&](uint16_t * line, int /* lineNum */, int lineWidth){
            for (int i = 0; i < lineWidth; ++i)
                sendWord(line[i]);
        });
        gpio_put(RP_PIN_DISP_DCX, false);
        end();
        setRefreshDirection(hal::display::RefreshDirection::ColumnFirst);
        setUpdateRegion(updateRegion_);
#endif
    }

    void ST7789::setRefreshDirection(hal::display::RefreshDirection dir) {
        refreshDir_ = dir;
        switch (dir) {
            case hal::display::RefreshDirection::ColumnFirst:
                sendCommand(COLMOD, COLMOD_565);
                sendCommand(MADCTL, 0_u8);
                break;
            case hal::display::RefreshDirection::RowFirst:
                 sendCommand(COLMOD, COLMOD_565);
                sendCommand(MADCTL, static_cast<uint8_t>(MADCTL_MY | MADCTL_MV));
                break;
            default:
                UNREACHABLE;
        }
    }

    void ST7789::clear(uint16_t color) {
        setRefreshDirection(hal::display::RefreshDirection::ColumnFirst);
        setUpdateRegion(fullScreen());
        beginCommand(RAMWR);
        gpio_put(RP_PIN_DISP_DCX, true);
        for (size_t i = 0, e = hal::display::WIDTH * hal::display::HEIGHT; i < e; ++i)
            sendWord(color);

        gpio_put(RP_PIN_DISP_DCX, false);
        end();
    }

    void ST7789::setUpdateRegion(Region rect) {
        updateRegion_ = rect;
        switch (refreshDir_) {
            case hal::display::RefreshDirection::ColumnFirst: {
                int32_t offset = 320 - rect.right();
                setColumnRange(rect.top(), rect.bottom() - 1);
                setRowRange(rect.left() + offset, rect.right() + offset - 1);
                break;
            }
            case hal::display::RefreshDirection::RowFirst: {
                setRowRange(rect.top(), rect.bottom() - 1);
                setColumnRange(rect.left(), rect.right() - 1);
                break;
            }
            default:
                UNREACHABLE;
        }
    }

    void ST7789::initializePinsBitBang() {
        constexpr uint64_t outputPinsMask = 0xffff_u64 << RP_PIN_DISP_DB15; // DB0..DB15 are consecutive
        // TODO change this to masked operation 
        // TODO verify why this is needed?
        gpio_init(RP_PIN_DISP_DB0);
        gpio_init(RP_PIN_DISP_DB1);
        gpio_init(RP_PIN_DISP_DB2);
        gpio_init(RP_PIN_DISP_DB3);
        gpio_init(RP_PIN_DISP_DB4);
        gpio_init(RP_PIN_DISP_DB5);
        gpio_init(RP_PIN_DISP_DB6);
        gpio_init(RP_PIN_DISP_DB7);
        gpio_init(RP_PIN_DISP_DB8);
        gpio_init(RP_PIN_DISP_DB9);
        gpio_init(RP_PIN_DISP_DB10);
        gpio_init(RP_PIN_DISP_DB11);
        gpio_init(RP_PIN_DISP_DB12);
        gpio_init(RP_PIN_DISP_DB13);
        gpio_init(RP_PIN_DISP_DB14);
        gpio_init(RP_PIN_DISP_DB15);
        gpio_set_dir_masked64(outputPinsMask, 0xffffffffffffffffll); // set all pins to output
        gpio_put_masked64(outputPinsMask, 0);
        gpio_set_function_masked64(outputPinsMask, GPIO_FUNC_SIO);

        gpio_init(RP_PIN_DISP_WRX);
        gpio_set_dir(RP_PIN_DISP_WRX, GPIO_OUT);
        gpio_put(RP_PIN_DISP_WRX, true);

        gpio_init(RP_PIN_DISP_RDX);
        gpio_set_dir(RP_PIN_DISP_RDX, GPIO_OUT);
        gpio_put(RP_PIN_DISP_RDX, true);

    }

} // namespace kiddo