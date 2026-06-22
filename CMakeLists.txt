cmake_minimum_required(VERSION 3.14)
project(OrderBookEngine CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Strict warnings
add_compile_options(-Wall -Wextra -Wpedantic)

# Main library (shared between demo and tests)
add_library(orderbook_lib STATIC
    src/orderbook.cpp
)
target_include_directories(orderbook_lib PUBLIC src)

# Demo executable
add_executable(orderbook_demo
    src/main.cpp
)
target_link_libraries(orderbook_demo PRIVATE orderbook_lib)

# Unit tests (optional — requires Catch2)
option(BUILD_TESTS "Build unit tests" OFF)
if(BUILD_TESTS)
    find_package(Catch2 3 REQUIRED)
    add_executable(orderbook_tests
        tests/test_fifo.cpp
        tests/test_prorata.cpp
        tests/test_stop_orders.cpp
    )
    target_link_libraries(orderbook_tests PRIVATE orderbook_lib Catch2::Catch2WithMain)
    include(CTest)
    include(Catch)
    catch_discover_tests(orderbook_tests)
endif()
