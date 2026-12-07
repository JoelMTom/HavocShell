cmake_minimum_required(VERSION 3.16)

project(HavocShell VERSION 1.0.0 LANGUAGES C)

# C standard
set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

# Default build type
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

# Generate compile_commands.json
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Binary output directory
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY
    "${CMAKE_BINARY_DIR}/bin/$<CONFIG>"
)

# Source files
add_executable(HavocShell
  src/HavocShell.c
)

# Include directories
target_include_directories(HavocShell PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

# POSIX support
target_compile_definitions(HavocShell PRIVATE
    _POSIX_C_SOURCE=200809L
)

# Compiler options
target_compile_options(HavocShell PRIVATE
    -Wall
    -Wextra
    -Wpedantic

    $<$<CONFIG:Debug>:-g>
    $<$<CONFIG:Debug>:-O0>

    $<$<CONFIG:Release>:-O3>
)

# Custom run target
add_custom_target(run
    COMMAND $<TARGET_FILE:HavocShell>
    DEPENDS HavocShell
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
    USES_TERMINAL
)
