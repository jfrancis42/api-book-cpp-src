cmake_minimum_required(VERSION 3.25)
project(ch06_credentials CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(GTest REQUIRED)

add_library(env STATIC env.cpp)
target_include_directories(env PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

enable_testing()
add_executable(tests env_test.cpp)
target_link_libraries(tests PRIVATE env GTest::gtest GTest::gtest_main)
add_test(NAME unit_tests COMMAND tests)
