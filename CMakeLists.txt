cmake_minimum_required(VERSION 3.22)
project(MobOptX2 VERSION 0.1.0 LANGUAGES CXX)

# Strict C++17 (no GNU extensions) + export compile_commands.json for clang-tidy
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Single sanitizer switch to avoid accidentally mixing ASan and TSan
set(MOBOPT_SANITIZER "none" CACHE STRING "Sanitizer: none, asan, tsan")
set_property(CACHE MOBOPT_SANITIZER PROPERTY STRINGS "none" "asan" "tsan")

add_library(mobopt_sanitizers INTERFACE)
if(MOBOPT_SANITIZER STREQUAL "asan")
    target_compile_options(mobopt_sanitizers INTERFACE
        -fsanitize=address,undefined -fno-omit-frame-pointer
    )
    target_link_options(mobopt_sanitizers INTERFACE
        -fsanitize=address,undefined
    )
elseif(MOBOPT_SANITIZER STREQUAL "tsan")
    target_compile_options(mobopt_sanitizers INTERFACE
        -fsanitize=thread -fno-omit-frame-pointer
    )
    target_link_options(mobopt_sanitizers INTERFACE
        -fsanitize=thread
    )
elseif(NOT MOBOPT_SANITIZER STREQUAL "none")
    message(FATAL_ERROR "Invalid MOBOPT_SANITIZER='${MOBOPT_SANITIZER}'. Use: none, asan, tsan.")
endif()

# Strict warnings scoped via an INTERFACE target (does not pollute external libs like GTest)
add_library(mobopt_warnings INTERFACE)
target_compile_options(mobopt_warnings INTERFACE
    -Wall -Wextra -Wpedantic -Wconversion -Wshadow
)

# Pure Domain static library: libmobopt_domain.a
add_library(mobopt_domain STATIC
    src/domain/types.cpp
    src/domain/radio_channel.cpp
    src/domain/l3_filter.cpp
    src/domain/event_a3.cpp
    src/domain/rlf_detector.cpp
    src/domain/ho_fsm.cpp
)
target_include_directories(mobopt_domain PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_link_libraries(mobopt_domain
    PRIVATE mobopt_warnings
    PUBLIC  mobopt_sanitizers
)

# Unit tests with GoogleTest
enable_testing()
find_package(GTest REQUIRED)
include(GoogleTest)

add_executable(mobopt_domain_tests
    tests/domain/types_test.cpp
    tests/domain/radio_channel_test.cpp
    tests/domain/l3_filter_test.cpp
    tests/domain/event_a3_test.cpp
    tests/domain/rlf_detector_test.cpp
    tests/domain/ho_fsm_test.cpp
)
target_link_libraries(mobopt_domain_tests
    PRIVATE
        mobopt_domain
        mobopt_warnings
        GTest::gtest_main
)
gtest_discover_tests(mobopt_domain_tests)