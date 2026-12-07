cmake_minimum_required(VERSION 3.16)
project(esc)

# Set C language standard
set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)

# compile_commands.json for clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Automatically collect all .c files from core/src and platform/host (and platform/common/src)
file(GLOB CORE_SOURCES core/src/*.c)
file(GLOB COMMUTATION_SOURCES commutation/src/*.c)
file(GLOB FEEDBACK_SOURCES feedback/src/*.c)
file(GLOB HAL_HOST_SOURCES hal/host/src/*.c)
file(GLOB HAL_COMMON_SOURCES hal/common/src/*.c)
file(GLOB UTILS_SOURCES utils/src/*.c)

# Add PC-side entry points
set(SOURCES
    ${CORE_SOURCES}
    ${COMMUTATION_SOURCES}
    ${FEEDBACK_SOURCES}
    ${HAL_HOST_SOURCES}
    ${HAL_COMMON_SOURCES}
    ${UTILS_SOURCES}
)

add_executable(esc ${SOURCES})

# Include dirs for headers
target_include_directories(esc PRIVATE
    core/inc
    commutation/inc
    feedback/inc
    hal/host/inc
    hal/common/inc
    utils/inc
)

# Host unit tests
enable_testing()

add_executable(test_trapezoidal
    tests/test_trapezoidal.c
    commutation/src/trapezoidal.c
)

# Quote includes only, so hal/common/inc/time.h can't shadow <time.h>
target_compile_options(test_trapezoidal PRIVATE
    -Wall
    -Wextra
    -iquote${CMAKE_SOURCE_DIR}/commutation/inc
    -iquote${CMAKE_SOURCE_DIR}/core/inc
    -iquote${CMAKE_SOURCE_DIR}/hal/common/inc
)

add_test(NAME trapezoidal COMMAND test_trapezoidal)
