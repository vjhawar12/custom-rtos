# Specify the minimum CMake version required
cmake_minimum_required(VERSION 3.15)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Define the project name and language
project(CustomRTOS LANGUAGES CXX)

set(MAIN_CLOCK_FREQ "" CACHE STRING "Main clock frequency (Required)")
set(STACK_POOL_SIZE "16000" CACHE STRING "Size of the static array for all the task stacks (Optional, default 16000)")

if(NOT MAIN_CLOCK_FREQ)
    message(FATAL_ERROR "MAIN_CLOCK_FREQUENCY must be set to the clock frequency of the MCU. Pass -DMAIN_CLOCK_FREQ=<value> to cmake.")
endif()

# Enforce the C++17 standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Create an executable target from the source file
add_library(custom_rtos STATIC
src/scheduler.cpp
src/tcb.cpp
)

target_include_directories(custom_rtos PRIVATE 
include
)


target_compile_definitions(custom_rtos PRIVATE
    MAIN_CLOCK_FREQ=${MAIN_CLOCK_FREQ}
    STACK_POOL_SIZE=${STACK_POOL_SIZE}
)
