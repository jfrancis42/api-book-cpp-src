cmake_minimum_required(VERSION 3.25)
project(ch10_rate_limits CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(CURL REQUIRED)
find_package(nlohmann_json REQUIRED)
find_package(GTest REQUIRED)

add_library(ratelimit10 STATIC github.cpp)
target_link_libraries(ratelimit10 PUBLIC CURL::libcurl nlohmann_json::nlohmann_json)
target_include_directories(ratelimit10 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

enable_testing()
add_executable(tests rate_limit_test.cpp)
target_link_libraries(tests PRIVATE ratelimit10 GTest::gtest GTest::gtest_main)
add_test(NAME unit_tests COMMAND tests)
