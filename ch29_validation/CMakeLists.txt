cmake_minimum_required(VERSION 3.25)
project(ch29_validation CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Drogon REQUIRED)
find_package(GTest REQUIRED)

add_library(validation_lib STATIC
    validator.cpp
    validation_error.cpp
)
target_link_libraries(validation_lib PUBLIC Drogon::Drogon)
target_include_directories(validation_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(server main.cpp)
target_link_libraries(server PRIVATE validation_lib Drogon::Drogon)

enable_testing()
add_executable(tests validator_test.cpp)
target_link_libraries(tests PRIVATE validation_lib GTest::gtest GTest::gtest_main)
add_test(NAME unit_tests COMMAND tests)
