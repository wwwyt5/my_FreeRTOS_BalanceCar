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
set(CMAKE_PROJECT_NAME phc)

# Include toolchain file
include("cmake/gcc-arm-none-eabi.cmake")

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Enable CMake support for ASM and C languages
enable_language(C ASM)

# Core project settings
project(${CMAKE_PROJECT_NAME})
message("Build type: " ${CMAKE_BUILD_TYPE})

# Create an executable object type
add_executable(${CMAKE_PROJECT_NAME}
        system/diag.c
        system/diag.h
        hardware/tb6612.c
        hardware/tb6612.h
        hardware/Encoder.c
        hardware/Encoder.h
        system/test.c
        system/test.h
        hardware/Serial.c
        hardware/Serial.h
        hardware/BlueSerial.c
        hardware/BlueSerial.h
        system/pid.c
        system/pid.h
        system/app2.c
        system/app2.h
        system/fmt.c
        system/fmt.h
        hardware/Vofa.c
        hardware/Vofa.h
        app/task_Control.c
        app/task_comm.c
        app/task_display.c
        app/task_key.c
        app/task_speed.c
        app/task_remote.c
)
# ★ 不再需要 -u _printf_float：
#   任务里已经全部改成整数定点格式化(Fmt_Fixed)，不再用 snprintf("%f")。
#   newlib-nano 的浮点 printf 会 malloc 且栈开销 ~500B，多任务并发时会踩烂堆。
#   如果以后确实需要 %f，把下面这行恢复，同时务必给调用任务 >=1KB 栈并只在一个任务里调用。
# target_link_options(${PROJECT_NAME} PRIVATE -u _printf_float)

# Add STM32CubeMX generated sources
add_subdirectory(cmake/stm32cubemx)

# Link directories setup
target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined library search paths
)

# Add sources to executable
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user sources here
        system/timer.c
        system/timer.h
        hardware/oled.c
        hardware/oled.h
        hardware/font.c
        hardware/font.h
        hardware/led.c
        hardware/led.h
        hardware/key.c
        hardware/key.h
        hardware/MyI2C.c
        hardware/MyI2C.h
        hardware/MPU6050.c
        hardware/MPU6050.h
        hardware/MPU6050_Reg.h
        hardware/NRF24L01_Define.h
        hardware/NRF24L01.h
        hardware/NRF24L01.c

)

# Add include paths
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined include paths
        hardware
        system
        app
        Core/Inc
)

# Add project symbols (macros)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined symbols
)

# Add linked libraries
target_link_libraries(${CMAKE_PROJECT_NAME}
    stm32cubemx

    # Add user defined libraries
)
