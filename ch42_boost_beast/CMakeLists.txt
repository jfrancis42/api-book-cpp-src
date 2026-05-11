cmake_minimum_required(VERSION 3.25)
project(ch42_boost_beast CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Boost REQUIRED COMPONENTS headers)
find_package(OpenSSL REQUIRED)
find_package(GTest REQUIRED)
find_package(Threads REQUIRED)

add_library(beast_lib STATIC beast_get.cpp proxy.cpp)
target_link_libraries(beast_lib PUBLIC Boost::headers OpenSSL::SSL OpenSSL::Crypto Threads::Threads)
target_include_directories(beast_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(server main.cpp)
target_link_libraries(server PRIVATE beast_lib)

enable_testing()
add_executable(tests beast_test.cpp)
target_include_directories(tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(tests PRIVATE beast_lib GTest::gtest GTest::gtest_main)
add_test(NAME unit_tests COMMAND tests)
