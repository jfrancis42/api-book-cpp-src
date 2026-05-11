cmake_minimum_required(VERSION 3.25)
project(ch19_authentication CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(OpenSSL REQUIRED)
find_package(CURL REQUIRED)
find_package(GTest REQUIRED)
find_package(Threads REQUIRED)

add_library(auth19 STATIC auth.cpp)
target_link_libraries(auth19 PUBLIC OpenSSL::SSL OpenSSL::Crypto CURL::libcurl Threads::Threads)
target_include_directories(auth19 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

enable_testing()
add_executable(tests auth_test.cpp)
target_link_libraries(tests PRIVATE auth19 GTest::gtest GTest::gtest_main)
add_test(NAME unit_tests COMMAND tests)
