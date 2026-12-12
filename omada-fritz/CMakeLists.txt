cmake_minimum_required(VERSION 3.16)

project(omada-fritz
    VERSION 0.1.0
    DESCRIPTION "Omada ECSP agent for FRITZ!Repeater 1200 AX"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Core library
add_library(omada_fritz_core STATIC
    src/avm/wland_ctl.cpp
    src/protocol/frame_codec.cpp
    src/protocol/json.cpp
    src/protocol/ecsp_message.cpp
    src/protocol/ecsp_builders.cpp
    src/transport/socket.cpp
    src/transport/udp_discovery.cpp
    src/transport/tls_client.cpp
    src/application/inform.cpp
    src/avm/default_platform.cpp
    src/avm/avm_inform_provider.cpp
    src/lifecycle/discovery.cpp
    src/lifecycle/adoption.cpp
    src/lifecycle/reconnect.cpp
    src/lifecycle/managed_session.cpp
    src/lifecycle/managed_request_handler.cpp
    src/lifecycle/session.cpp
    src/persistence/session_state_repository.cpp
    src/domain/device_profile.cpp
    src/domain/mac_address.cpp
    src/crypto/hash.cpp
    src/crypto/random.cpp
)

target_include_directories(omada_fritz_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# OpenSSL: ARM Build → statisch aus /tmp/openssl, x86_64 → system dynamisch
if(CMAKE_SYSTEM_PROCESSOR MATCHES "arm" OR CMAKE_SIZEOF_VOID_P EQUAL 4)
    set(OPENSSL_ROOT_DIR "/tmp/openssl")
    target_include_directories(omada_fritz_core PUBLIC
        ${OPENSSL_ROOT_DIR}/include
    )
    target_link_libraries(omada_fritz_core PRIVATE
        ${OPENSSL_ROOT_DIR}/libssl.a
        ${OPENSSL_ROOT_DIR}/libcrypto.a
        -ldl
        -latomic
    )
else()
    find_package(OpenSSL REQUIRED)
    target_include_directories(omada_fritz_core PUBLIC
        ${OPENSSL_INCLUDE_DIR}
    )
    target_link_libraries(omada_fritz_core PRIVATE
        OpenSSL::SSL
        OpenSSL::Crypto
    )
endif()

target_compile_options(omada_fritz_core PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall -Wextra -Wpedantic -Wconversion>
)

# Executable
add_executable(omada-fritz-agent
    src/cli/main.cpp
)

target_link_libraries(omada-fritz-agent PRIVATE omada_fritz_core)

target_compile_options(omada-fritz-agent PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall -Wextra -Wpedantic -Wconversion>
)
