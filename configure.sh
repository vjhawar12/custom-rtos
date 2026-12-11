#!/bin/bash

rm -rf build/
cmake -B build -DCMAKE_TOOLCHAIN_FILE=cmake/arm-none-eabi-gcc.cmake -DTARGET_CPU=cortex-m0plus -DMAIN_CLOCK_FREQ=5000000
