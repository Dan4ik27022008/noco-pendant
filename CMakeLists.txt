set(PICO_BOARD pico2 CACHE STRING "Board type")
cmake_minimum_required(VERSION 3.27)

set(ENV{PICO_SDK_PATH} "${CMAKE_CURRENT_SOURCE_DIR}/pico-sdk")

# Pull in Raspberry Pi Pico SDK (must be before project)
include(pico_sdk_import.cmake)

project(main C CXX ASM)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Power options
# -------------
# USB serial: keeps printf output and the "stty -F /dev/ttyACM0 1200"
# reset-to-BOOTSEL shortcut from the README working, at the cost of the USB
# controller and its clock running all the time. Turn it OFF for the "Air"
# build (no USB port) or once you no longer need it:
#   cmake -DPENDANT_USB_STDIO=OFF ..
# (Without it, enter BOOTSEL mode by holding BOOT while resetting.)
option(PENDANT_USB_STDIO "Enable USB serial stdio (printf + 1200-baud reset)" ON)

# System clock. The SDK default is 150 MHz; nothing here needs that much: the
# heaviest Face (fluid) needs roughly 60-70 M cycles/s at the main loop's
# frame rate, so 96 MHz leaves headroom while cutting dynamic power by about
# a third. Set through the SDK's own clock defines (rather than a later
# set_sys_clock_khz() call) so that runtime_init_clocks() -- which the SDK
# also runs to restore the clocks after waking from dormant sleep -- brings
# back exactly this configuration. The PIO divider (WS2812, 96 MHz / 8 MHz =
# 12) and the I2C divider are computed from these clocks at init.
# 12 MHz XOSC * 64 = 768 MHz VCO / 4 / 2 = 96 MHz.
set(PENDANT_SYS_CLK_HZ 96000000 CACHE STRING "System clock in Hz (must match the PLL settings below)")
set(PENDANT_PLL_SYS_VCO_FREQ_HZ 768000000 CACHE STRING "PLL_SYS VCO frequency in Hz")
set(PENDANT_PLL_SYS_POSTDIV1 4 CACHE STRING "PLL_SYS post divider 1")
set(PENDANT_PLL_SYS_POSTDIV2 2 CACHE STRING "PLL_SYS post divider 2")
add_compile_definitions(
    SYS_CLK_HZ=${PENDANT_SYS_CLK_HZ}
    PLL_SYS_VCO_FREQ_HZ=${PENDANT_PLL_SYS_VCO_FREQ_HZ}
    PLL_SYS_POSTDIV1=${PENDANT_PLL_SYS_POSTDIV1}
    PLL_SYS_POSTDIV2=${PENDANT_PLL_SYS_POSTDIV2}
)

# Initialise the Raspberry Pi Pico SDK
pico_sdk_init()

# Add executable. Default name is the project name, version 0.1

add_executable(main)

pico_generate_pio_header(main ${CMAKE_CURRENT_LIST_DIR}/lib/WS2812/WS2812.pio
                        OUTPUT_DIR ${CMAKE_CURRENT_LIST_DIR}/lib/WS2812)

target_sources(main PRIVATE
    main.cpp
)

# Add compilation subdirectory
add_subdirectory(./lib/Config)
add_subdirectory(./lib/QMI8658)
add_subdirectory(./lib/WS2812)
add_subdirectory(./faces/base)
add_subdirectory(./faces/fluid)
add_subdirectory(./faces/minecraft)
add_subdirectory(./faces/flappy)
add_subdirectory(./faces/snake)
add_subdirectory(./faces/heart)
add_subdirectory(./faces/life)
add_subdirectory(./faces/cat)
add_subdirectory("./faces/claude crab")

# Faces added later; each directory builds a library of the same name as
# its entry in PENDANT_EXTRA_FACE_LIBS below.
set(PENDANT_EXTRA_FACE_DIRS
    hourglass lavalamp fortune dice coin moodring
    fire aurora kaleidoscope
    aquarium yinyang skull
    snowfall xmastree winterart fireworks
)
set(PENDANT_EXTRA_FACE_LIBS
    Hourglass LavaLamp Fortune Dice Coin MoodRing
    Fire Aurora Kaleidoscope
    Aquarium YinYang Skull
    Snowfall ChristmasTree WinterArt Fireworks
)
foreach(dir ${PENDANT_EXTRA_FACE_DIRS})
    add_subdirectory(./faces/${dir})
    include_directories(./faces/${dir})
endforeach()

# Add header file directory
include_directories(./lib/Config)
include_directories(./lib/QMI8658)
include_directories(./lib/WS2812)
include_directories(./faces/base)
include_directories(./faces/fluid)
include_directories(./faces/minecraft)
include_directories(./faces/flappy)
include_directories(./faces/snake)
include_directories(./faces/heart)
include_directories(./faces/life)
include_directories(./faces/cat)
include_directories("./faces/claude crab")

target_link_libraries(main PRIVATE
    Config
    QMI8658
    WS2812
    Face
    Fluid
    Minecraft
    Flappy
    Snake
    Heart
    Life
    Cat
    Crab
    ${PENDANT_EXTRA_FACE_LIBS}
    pico_stdlib
    pico_low_power
    hardware_pio
    hardware_gpio
    hardware_dma
    hardware_vreg
)

# Nothing is wired to the UART pins, so UART stdio only costs power.
if (PENDANT_USB_STDIO)
    pico_enable_stdio_usb(main 1)
else()
    pico_enable_stdio_usb(main 0)
endif()
pico_enable_stdio_uart(main 0)

pico_add_extra_outputs(main)

# add url via pico_set_program_url

