# Set general compiler options, C++ standard and warning levels
message("KIDDO: mk3 backend selected (RP2350)")

# The PY32F030 firmware uses a different CPU (cortex-m0+) and toolchain, so it is built as a separate CMake project
include(ExternalProject)
ExternalProject_Add(mk4_puya
    SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/puya
    BINARY_DIR ${CMAKE_CURRENT_BINARY_DIR}/puya
    CMAKE_ARGS -DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}
    BUILD_ALWAYS ON
    INSTALL_COMMAND ""
)

file(GLOB_RECURSE SRC 
    "mk3.cpp" 
    "hal_fs.cpp"
    "drivers/*.cpp"
    "${CMAKE_SOURCE_DIR}/sdk/src/*.cpp"
    "capabilities/*.cpp"
    "drivers/screen/*.cpp"
    "usb/*.cpp"
    "sd/*.cpp"
)
add_library(libkiddo STATIC ${SRC})

pico_generate_pio_header(libkiddo ${CMAKE_CURRENT_SOURCE_DIR}/drivers/screen/ST7789_rgb16.pio)
pico_generate_pio_header(libkiddo ${CMAKE_CURRENT_SOURCE_DIR}/drivers/audio/i2s_out16.pio)
pico_generate_pio_header(libkiddo ${CMAKE_CURRENT_SOURCE_DIR}/drivers/audio/i2s_in16.pio)
pico_generate_pio_header(libkiddo ${CMAKE_CURRENT_SOURCE_DIR}/drivers/audio/i2s_mclk.pio)
pico_generate_pio_header(libkiddo ${CMAKE_CURRENT_SOURCE_DIR}/sd/sd_spi.pio)
# JACDAC SWS implementation in pio
pico_generate_pio_header(libkiddo ${CMAKE_CURRENT_SOURCE_DIR}/jacdac/sws_tx.pio)
pico_generate_pio_header(libkiddo ${CMAKE_CURRENT_SOURCE_DIR}/jacdac/sws_rx.pio)

# Sets given project to be used with KidDo SDK. 
#
# This must be called for libraries as well as executables (cartridges). 
function(link_with_libkiddo target_name)
    get_target_property(target_type ${target_name} TYPE)
    target_compile_options(${target_name} PRIVATE "-DPICO_XOSC_STARTUP_DELAY_MULTIPLIER=128")
    target_include_directories(${target_name} PRIVATE "${CMAKE_SOURCE_DIR}/lib/platform/rp2350")
    target_include_directories(${target_name} PRIVATE "${CMAKE_SOURCE_DIR}/sdk/backend/mk3")
    # required for tiny usb library to find the tusb_config.h file
    target_include_directories(${target_name} PRIVATE "${CMAKE_SOURCE_DIR}/sdk/backend/mk3/usb")
    if (target_type STREQUAL "EXECUTABLE")
        pico_add_extra_outputs(${target_name})
        pico_set_linker_script(${target_name} ${CMAKE_SOURCE_DIR}/sdk/backend/mk3/memmap.ld)
        target_link_libraries(${target_name} PRIVATE libkiddo)
        #set_property(TARGET ${target_name} PROPERTY INTERPROCEDURAL_OPTIMIZATION TRUE)
    endif()

    target_link_libraries(${target_name} PRIVATE
        pico_stdlib
        pico_unique_id
        #pico_cyw43_arch_poll
        pico_cyw43_arch_lwip_poll
        pico_lwip_http
        pico_lwip_mbedtls
        pico_mbedtls
        tinyusb_device
        tinyusb_board
        pico_rand
        pico_multicore
        hardware_i2c
        hardware_pio
        hardware_spi
        hardware_dma
        hardware_pwm
        hardware_sync
        hardware_flash
        FatFS
        littlefs
        PNGdec
        PNGenc
        libhelix-mp3
        opus
    )
endfunction()

link_with_libkiddo(libkiddo) 

# swap kiddo's malloc and free implementations for the default ones
pico_wrap_function(libkiddo malloc)
pico_wrap_function(libkiddo calloc)
pico_wrap_function(libkiddo realloc)
pico_wrap_function(libkiddo free)

# The drivers (drivers/ folder) are shared with other runtimes, such as the MakeCode Arcade port, which build them with
# -std=c++11. Compile them once more as C++11 (into an object library that is not linked anywhere), so that newer
# language features in the drivers, or in the headers they include, break the build here.
file(GLOB_RECURSE DRIVERS_SRC "drivers/*.cpp")
add_library(libkiddo_drivers_cxx11 OBJECT ${DRIVERS_SRC})
set_target_properties(libkiddo_drivers_cxx11 PROPERTIES CXX_STANDARD 11 CXX_EXTENSIONS OFF)
target_compile_options(libkiddo_drivers_cxx11 PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-Werror=c++14-extensions -Werror=c++17-extensions -Werror=c++20-extensions>
)
target_include_directories(libkiddo_drivers_cxx11 PRIVATE
    "${CMAKE_SOURCE_DIR}/lib/platform/rp2350"
    "${CMAKE_SOURCE_DIR}/sdk/backend/mk3"
    # the generated PIO headers
    "${CMAKE_CURRENT_BINARY_DIR}"
)
target_link_libraries(libkiddo_drivers_cxx11 PRIVATE
    pico_stdlib
    pico_rand
    hardware_i2c
    hardware_pio
    hardware_spi
    hardware_dma
    hardware_pwm
    hardware_sync
)
# the PIO headers are generated for libkiddo
add_dependencies(libkiddo_drivers_cxx11 libkiddo)
