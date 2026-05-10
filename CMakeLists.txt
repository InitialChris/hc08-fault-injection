cmake_minimum_required(VERSION 3.22)

# Ensure a board is selected via presets
if(NOT DEFINED ACTIVE_BOARD_NAME)
    message(FATAL_ERROR "ACTIVE_BOARD_NAME is not defined. Please use a valid preset.")
endif()

# Define dynamic paths
set(ACTIVE_BOARD_DIR "${CMAKE_CURRENT_SOURCE_DIR}/firmware/${ACTIVE_BOARD_NAME}")

# Extract project name dynamically from the CubeMX generated CMakeLists.txt
file(READ "${ACTIVE_BOARD_DIR}/CMakeLists.txt" BOARD_CMAKE_CONTENT)
if(BOARD_CMAKE_CONTENT MATCHES "set\\(CMAKE_PROJECT_NAME ([^\\)]+)\\)")
    set(EXTRACTED_PROJECT_NAME ${CMAKE_MATCH_1})
elseif(BOARD_CMAKE_CONTENT MATCHES "project\\(([^ ]+)")
    set(EXTRACTED_PROJECT_NAME ${CMAKE_MATCH_1})
else()
    message(FATAL_ERROR "Cannot extract project name from CMakeLists.txt.")
endif()

message(STATUS "Building project ${EXTRACTED_PROJECT_NAME} for board ${ACTIVE_BOARD_NAME}")

# Hack to fix ST's toolchain linker script path issue
set(CMAKE_SOURCE_DIR "${ACTIVE_BOARD_DIR}")
project(${EXTRACTED_PROJECT_NAME} C CXX ASM)
set(CMAKE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")

# Centralize outputs
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Include directories and subprojects
link_directories(${ACTIVE_BOARD_DIR})
add_subdirectory(${ACTIVE_BOARD_DIR})
add_subdirectory(firmware/App)

# Link the core application to the ST generated target
target_link_libraries(${EXTRACTED_PROJECT_NAME} app_core)