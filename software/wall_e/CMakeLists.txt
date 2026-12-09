cmake_minimum_required(VERSION 3.22)

#
# This file is generated only once,
# and is not re-generated if converter is called multiple times.
#
# User is free to modify the file as much as necessary
#

# Setup compiler settings
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)


# Define the build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif()

# Set the project name
set(CMAKE_PROJECT_NAME wall_e)

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Core project settings
project(${CMAKE_PROJECT_NAME})
message("Build type: " ${CMAKE_BUILD_TYPE})

# Enable CMake support for ASM and C languages
enable_language(C ASM)

# Create an executable object type
add_executable(${CMAKE_PROJECT_NAME})

# Add STM32CubeMX generated sources
add_subdirectory(cmake/stm32cubemx)

# Link directories setup
target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined library search paths
)

# Add sources to executable
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    # Pilotes des composants (independants de FreeRTOS)
    Drivers/drv_vl53l0x/Src/vl53l0x.c
    Drivers/drv_apds9960/Src/apds9960.c
    Drivers/drv_drv8833/Src/drv8833.c
    Drivers/drv_bq25896/Src/bq25896.c
    Drivers/drv_bq27220/Src/bq27220.c
    Drivers/drv_neopixel/Src/neopixel.c
    # Couche carte (BSP) : seule couche qui connait la HAL et les broches
    bsp/Src/bsp.c
    bsp/Src/bsp_uart.c
    bsp/Src/bsp_i2c.c
    bsp/Src/bsp_tof.c
    bsp/Src/bsp_color.c
    bsp/Src/bsp_power.c
    # Shell des TD
    shell/Src/shell.c
    # Application : objet actif, timers, machine a etats, asservissement, shell
    app/Src/app.c
    app/Src/app_timers.c
    app/Src/strategy.c
    app/Src/motion.c
    app/Src/app_shell.c
)

# Add include paths
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    Drivers/drv_vl53l0x/Inc
    Drivers/drv_apds9960/Inc
    Drivers/drv_drv8833/Inc
    Drivers/drv_bq25896/Inc
    Drivers/drv_bq27220/Inc
    Drivers/drv_neopixel/Inc
    bsp/Inc
    shell/Inc
    app/Inc
)

# Add project symbols (macros)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined symbols
)

# Remove wrong libob.a library dependency when using cpp files
list(REMOVE_ITEM CMAKE_C_IMPLICIT_LINK_LIBRARIES ob)

# Add linked libraries
target_link_libraries(${CMAKE_PROJECT_NAME}
    stm32cubemx

    m
)

# Activation des flottants dans printf (newlib-nano)
target_link_options(${CMAKE_PROJECT_NAME} PRIVATE
    -u _printf_float
)
