cmake_minimum_required(VERSION 3.25)
project(ch43_production CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Drogon REQUIRED)
find_package(GTest REQUIRED)

add_library(prod_lib STATIC security_headers_filter.cpp)
target_link_libraries(prod_lib PUBLIC Drogon::Drogon)
target_include_directories(prod_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(server main.cpp)
target_link_libraries(server PRIVATE prod_lib Drogon::Drogon)

enable_testing()
add_executable(tests production_test.cpp)
target_include_directories(tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(tests PRIVATE prod_lib GTest::gtest GTest::gtest_main Drogon::Drogon)
add_test(NAME unit_tests COMMAND tests)
