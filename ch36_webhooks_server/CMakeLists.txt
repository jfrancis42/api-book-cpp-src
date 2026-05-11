cmake_minimum_required(VERSION 3.25)
project(ch36_webhooks_server CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Drogon REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(GTest REQUIRED)

add_executable(server main.cpp)
target_include_directories(server PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(server PRIVATE Drogon::Drogon OpenSSL::Crypto)

enable_testing()
add_executable(tests webhook_test.cpp)
target_include_directories(tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(tests PRIVATE GTest::gtest GTest::gtest_main OpenSSL::Crypto)
add_test(NAME unit_tests COMMAND tests)
