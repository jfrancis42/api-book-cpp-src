cmake_minimum_required(VERSION 3.25)
project(ch09_errors CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(CURL REQUIRED)
find_package(nlohmann_json REQUIRED)
find_package(GTest REQUIRED)

add_library(errors09 STATIC github.cpp)
target_link_libraries(errors09 PUBLIC CURL::libcurl nlohmann_json::nlohmann_json)
target_include_directories(errors09 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

enable_testing()
add_executable(tests errors_test.cpp)
target_link_libraries(tests PRIVATE errors09 GTest::gtest GTest::gtest_main)
add_test(NAME unit_tests COMMAND tests)
