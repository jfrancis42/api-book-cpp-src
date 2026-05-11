cmake_minimum_required(VERSION 3.25)
project(ch31_server_errors CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Drogon REQUIRED)
find_package(GTest REQUIRED)

add_library(errors_lib STATIC
    trace_id.cpp
    app_error.cpp
    error_handler.cpp
)
target_link_libraries(errors_lib PUBLIC Drogon::Drogon)
target_include_directories(errors_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(server main.cpp)
target_link_libraries(server PRIVATE errors_lib Drogon::Drogon)

enable_testing()
add_executable(tests error_tests.cpp)
target_link_libraries(tests PRIVATE errors_lib GTest::gtest GTest::gtest_main)
add_test(NAME unit_tests COMMAND tests)
