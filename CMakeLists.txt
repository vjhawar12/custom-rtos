# Specify the minimum CMake version required
cmake_minimum_required(VERSION 3.15)

# Define the project name and language
project(HelloWorld LANGUAGES CXX)

# Enforce the C++17 standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Create an executable target from the source file
add_executable(custom_rtos
src/main.cpp
src/scheduler.cpp
src/tcb.cpp
)

target_include_directories(custom_rtos PRIVATE 
include
)
