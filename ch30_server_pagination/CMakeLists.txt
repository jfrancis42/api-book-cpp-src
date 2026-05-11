cmake_minimum_required(VERSION 3.25)
project(ch30_server_pagination CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Drogon REQUIRED)
find_package(GTest REQUIRED)

add_library(pagination_lib STATIC
    pagination.cpp
    cursor.cpp
)
target_link_libraries(pagination_lib PUBLIC Drogon::Drogon)
target_include_directories(pagination_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(server main.cpp)
target_link_libraries(server PRIVATE pagination_lib Drogon::Drogon)

enable_testing()
add_executable(tests pagination_test.cpp)
target_link_libraries(tests PRIVATE pagination_lib GTest::gtest GTest::gtest_main)
add_test(NAME unit_tests COMMAND tests)
