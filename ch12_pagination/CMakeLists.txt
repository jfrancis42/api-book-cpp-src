cmake_minimum_required(VERSION 3.25)
project(ch12_pagination CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(nlohmann_json REQUIRED)
find_package(GTest REQUIRED)

add_library(pagination12 STATIC pagination.cpp)
target_link_libraries(pagination12 PUBLIC nlohmann_json::nlohmann_json)
target_include_directories(pagination12 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

enable_testing()
add_executable(tests pagination_test.cpp)
target_link_libraries(tests PRIVATE pagination12 GTest::gtest GTest::gtest_main)
add_test(NAME unit_tests COMMAND tests)
