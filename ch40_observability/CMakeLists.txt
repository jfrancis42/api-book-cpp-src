cmake_minimum_required(VERSION 3.25)
project(ch40_observability CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Drogon REQUIRED)
find_package(GTest REQUIRED)

add_library(obs_lib STATIC logging_filter.cpp)
target_link_libraries(obs_lib PUBLIC Drogon::Drogon)
target_include_directories(obs_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(server main.cpp)
target_include_directories(server PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(server PRIVATE obs_lib Drogon::Drogon)

enable_testing()
add_executable(tests observability_test.cpp)
target_include_directories(tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(tests PRIVATE GTest::gtest GTest::gtest_main)
add_test(NAME unit_tests COMMAND tests)
