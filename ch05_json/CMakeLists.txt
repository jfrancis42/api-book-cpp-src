cmake_minimum_required(VERSION 3.25)
project(ch05_json CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(CURL REQUIRED)
find_package(nlohmann_json REQUIRED)
find_package(GTest REQUIRED)

add_library(github STATIC github.cpp)
target_link_libraries(github PUBLIC CURL::libcurl nlohmann_json::nlohmann_json)
target_include_directories(github PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(demo main.cpp)
target_link_libraries(demo PRIVATE github)

enable_testing()
add_executable(tests json_test.cpp)
target_link_libraries(tests PRIVATE github GTest::gtest GTest::gtest_main)
add_test(NAME unit_tests COMMAND tests)
