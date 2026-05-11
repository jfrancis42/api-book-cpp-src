cmake_minimum_required(VERSION 3.25)
project(ch13_http_caching CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(CURL REQUIRED)
find_package(nlohmann_json REQUIRED)
find_package(GTest REQUIRED)

add_library(caching13 STATIC cache.cpp github.cpp)
target_link_libraries(caching13 PUBLIC CURL::libcurl nlohmann_json::nlohmann_json)
target_include_directories(caching13 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

enable_testing()
add_executable(tests cache_test.cpp)
target_link_libraries(tests PRIVATE caching13 GTest::gtest GTest::gtest_main)
add_test(NAME unit_tests COMMAND tests)
