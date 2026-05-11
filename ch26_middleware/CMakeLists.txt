cmake_minimum_required(VERSION 3.25)
project(ch26_middleware CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Drogon REQUIRED)
find_package(GTest REQUIRED)

add_library(filters_lib STATIC
    logging_filter.cpp
    cors_filter.cpp
    auth_filter.cpp
    filter_testable.cpp
)
target_link_libraries(filters_lib PUBLIC Drogon::Drogon)
target_include_directories(filters_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(server main.cpp)
target_link_libraries(server PRIVATE filters_lib Drogon::Drogon)

enable_testing()
add_executable(tests filter_test.cpp)
target_link_libraries(tests PRIVATE filters_lib GTest::gtest GTest::gtest_main)
add_test(NAME unit_tests COMMAND tests)
