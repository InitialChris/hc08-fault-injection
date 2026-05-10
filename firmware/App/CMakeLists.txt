cmake_minimum_required(VERSION 3.22)

project(ApplicationCore C CXX)

# Create the static library
add_library(app_core STATIC)

# Check if ACTIVE_APP is passed by the preset
if(NOT DEFINED ACTIVE_APP)
    message(FATAL_ERROR "ACTIVE_APP variable is not defined. Please select a valid preset.")
endif()

# Define the dynamic path to the selected application directory
set(APP_SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/${ACTIVE_APP})

# Verify that the folder actually exists to avoid obscure compilation errors
if(NOT IS_DIRECTORY ${APP_SOURCE_DIR})
    message(FATAL_ERROR "Target application directory '${APP_SOURCE_DIR}' does not exist.")
endif()

message(STATUS "Selected applet: ${ACTIVE_APP}")

# Include common directories
target_include_directories(app_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/common
        ${CMAKE_CURRENT_SOURCE_DIR}/common/log
        ${CMAKE_CURRENT_SOURCE_DIR}/common/mon08
        ${CMAKE_CURRENT_SOURCE_DIR}/config
)

# Add common sources
target_sources(app_core
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/common/log/log.c
        ${CMAKE_CURRENT_SOURCE_DIR}/common/mon08/mon08.c
        ${CMAKE_CURRENT_SOURCE_DIR}/common/mon08/mon08_glitcher.c
)

# Dynamically include the app directory and its source file
target_include_directories(app_core PUBLIC ${APP_SOURCE_DIR})
target_sources(app_core PRIVATE ${APP_SOURCE_DIR}/app.c)

# Optionally create a dynamic preprocessor macro (e.g., -DENABLE_Dumper)
target_compile_definitions(app_core PUBLIC ENABLE_${ACTIVE_APP})

# Link the STM32CubeMX target to inherit all HAL definitions
target_link_libraries(app_core PRIVATE stm32cubemx)


# Enforce standard C versions
set_target_properties(app_core PROPERTIES
    C_STANDARD 11
    C_STANDARD_REQUIRED ON
)