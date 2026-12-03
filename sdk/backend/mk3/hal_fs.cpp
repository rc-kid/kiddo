/** mk3 HAL: storage devices (SD card and the cartridge flash filesystem area).

    Hardware, but not part of the mk3 drivers (see mk3.cpp): the cartridge part relies on the kidDo linker script (memmap.ld) to place the filesystem area in the cartridge flash.
 */

#include <cstring>

#include <platform.h>

#include <hardware/flash.h>

#include <kiddo/hal.h>
#include <kiddo/log.h>
#include <kiddo/error.h>

#include "config.h"
#include "sd/sd.h"

extern "C" {
    extern uint8_t __cartridge_filesystem_start;
    extern uint8_t __cartridge_filesystem_end;
}

namespace kiddo {
namespace hal {
namespace fs {

    bool sdCardDetect() {
        return ! gpio::read(RP_PIN_SD_CD);
    }

    uint32_t sdCapacityBlocks() {
        return internal::sd::sdNumBlocks_;
    }

    void sdReadBlocks(uint32_t blockNum, uint8_t * buffer, uint32_t numBlocks) {
        internal::sd::readBlocks(blockNum, buffer, numBlocks);
    }

    void sdWriteBlocks(uint32_t blockNum, uint8_t const * buffer, uint32_t numBlocks) {
        internal::sd::writeBlocks(blockNum, buffer, numBlocks);
    }

    uint32_t cartridgeCapacityBytes() {
        return &__cartridge_filesystem_end - &__cartridge_filesystem_start;
    }

    uint32_t cartridgeWriteSizeBytes() {
        static_assert(FLASH_PAGE_SIZE == 256, "unexpected flash page size");
        return FLASH_PAGE_SIZE;
    }

    uint32_t cartridgeEraseSizeBytes() {
        static_assert(FLASH_SECTOR_SIZE == 4096, "unexpected flash sector size");
        return FLASH_SECTOR_SIZE;
    }

    void cartridgeRead(uint32_t start, uint8_t * buffer, uint32_t numBytes) {
        // since flash is memory mapped via XIP, all we need to do is aggregate offset properly
        memcpy(buffer, XIP_NOCACHE_NOALLOC_BASE + (&__cartridge_filesystem_start - XIP_BASE) + start, numBytes);
    }

    void cartridgeWrite(uint32_t start, uint8_t const * buffer, uint32_t numBytes) {
        ASSERT(start < cartridgeCapacityBytes());
        ASSERT(numBytes % FLASH_PAGE_SIZE == 0);
        ASSERT(start + numBytes <= cartridgeCapacityBytes());
        uint32_t offset = reinterpret_cast<uint32_t>(& __cartridge_filesystem_start) - XIP_BASE + start;
        LOG(LL_LFS, "flash_range_program(" << offset << ", " << (uint32_t)FLASH_PAGE_SIZE << ") - start " << start << " numBytes " << numBytes);
        while (numBytes > 0) {
            {
                cpu::DisableInterruptsGuard g_;
                flash_range_program(offset, buffer, FLASH_PAGE_SIZE);
            }
            numBytes -= FLASH_PAGE_SIZE;
            offset += FLASH_PAGE_SIZE;
            buffer += FLASH_PAGE_SIZE;
        }
        // flush the cache to ensure that the new data is visible to XIP
        flash_flush_cache();
    }

    void cartridgeErase(uint32_t start) {
        ASSERT(start < cartridgeCapacityBytes());
        ASSERT(start + FLASH_SECTOR_SIZE <= cartridgeCapacityBytes());
        uint32_t offset = reinterpret_cast<uint32_t>(& __cartridge_filesystem_start) - XIP_BASE + start;
        LOG(LL_LFS, "flash_range_erase(" << offset << ", " << (uint32_t)FLASH_SECTOR_SIZE << ") -- start " << start);
        {
            cpu::DisableInterruptsGuard g_;
            flash_range_erase(offset, FLASH_SECTOR_SIZE);
        }
    }

} // namespace kiddo::hal::fs
} // namespace kiddo::hal
} // namespace kiddo
