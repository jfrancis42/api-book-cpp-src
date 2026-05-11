cmake_minimum_required(VERSION 3.25)
project(ch16_coroutines CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(CURL REQUIRED)
find_package(nlohmann_json REQUIRED)
find_package(GTest REQUIRED)
find_package(Threads REQUIRED)

# Standalone Asio is header-only; we just need to find the include directory
# and suppress the BOOST_ASIO macros.
add_library(async_github STATIC async_github.cpp)
target_link_libraries(async_github PUBLIC CURL::libcurl nlohmann_json::nlohmann_json Threads::Threads)
target_include_directories(async_github PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
# ASIO_STANDALONE: use standalone Asio (not Boost.Asio)
# ASIO_NO_DEPRECATED: avoid deprecated interfaces
target_compile_definitions(async_github PUBLIC ASIO_STANDALONE ASIO_NO_DEPRECATED)

enable_testing()
add_executable(tests coroutine_test.cpp)
target_link_libraries(tests PRIVATE async_github GTest::gtest GTest::gtest_main)
target_compile_definitions(tests PRIVATE ASIO_STANDALONE ASIO_NO_DEPRECATED)
add_test(NAME unit_tests COMMAND tests)
