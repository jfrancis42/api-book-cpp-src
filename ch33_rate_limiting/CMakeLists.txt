cmake_minimum_required(VERSION 3.25)
project(ch33_rate_limiting CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Drogon REQUIRED)
find_package(GTest REQUIRED)

add_library(filter_lib STATIC rate_limit_filter.cpp)
target_link_libraries(filter_lib PUBLIC Drogon::Drogon)
target_include_directories(filter_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(server main.cpp)
target_link_libraries(server PRIVATE filter_lib Drogon::Drogon)

enable_testing()
add_executable(tests rate_limit_test.cpp)
target_include_directories(tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(tests PRIVATE GTest::gtest GTest::gtest_main Drogon::Drogon)
add_test(NAME unit_tests COMMAND tests)
