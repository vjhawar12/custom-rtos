set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)

# Prevent CMake from trying to link a full desktop executable during compiler checks
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

set(CMAKE_C_COMPILER arm-none-eabi-gcc)
set(CMAKE_CXX_COMPILER arm-none-eabi-g++)
set(CMAKE_ASM_COMPILER arm-none-eabi-gcc)

# Default to Cortex-M4 for local testing, overridable via -DTARGET_CPU=...
if(NOT DEFINED TARGET_CPU)
    set(TARGET_CPU "cortex-m4" CACHE  STRING "Target ARM Cortex-M CPU")
endif()

add_compile_options(
    -mcpu=${TARGET_CPU}
    -mthumb
    -Wall
    -Wextra
)
