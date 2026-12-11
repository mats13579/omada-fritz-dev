cmake_minimum_required(VERSION 3.16)

project(omada-fritz
    VERSION 0.1.0
    DESCRIPTION "Omada ECSP agent for FRITZ!Repeater 1200 AX"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Find json-c (required for ECSP JSON)
find_package(PkgConfig REQUIRED)
pkg_check_modules(JSON_C REQUIRED json-c)

# Core library
add_library(omada_fritz_core STATIC
    src/avm/wland_ctl.cpp
    src/protocol/frame_codec.cpp
    src/protocol/json.cpp
    src/protocol/ecsp_message.cpp
    src/protocol/ecsp_builders.cpp
    src/transport/socket.cpp
    src/transport/udp_discovery.cpp
    src/lifecycle/discovery.cpp
    src/domain/device_profile.cpp
    src/domain/mac_address.cpp
)

target_include_directories(omada_fritz_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_options(omada_fritz_core PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall -Wextra -Wpedantic -Wconversion>
)

target_link_libraries(omada_fritz_core PUBLIC
    ${JSON_C_LINK_LIBRARIES}
)

# Executable
add_executable(omada-fritz-agent
    src/cli/main.cpp
)

target_link_libraries(omada-fritz-agent PRIVATE omada_fritz_core)

target_compile_options(omada-fritz-agent PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall -Wextra -Wpedantic -Wconversion>
)
