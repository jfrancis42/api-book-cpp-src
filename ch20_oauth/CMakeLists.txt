cmake_minimum_required(VERSION 3.25)
project(ch20_oauth CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(CURL REQUIRED)
find_package(nlohmann_json REQUIRED)
find_package(GTest REQUIRED)
find_package(Threads REQUIRED)

add_library(oauth20 STATIC oauth.cpp)
target_link_libraries(oauth20 PUBLIC CURL::libcurl nlohmann_json::nlohmann_json Threads::Threads)
target_include_directories(oauth20 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

enable_testing()
add_executable(tests oauth_test.cpp)
target_link_libraries(tests PRIVATE oauth20 GTest::gtest GTest::gtest_main)
add_test(NAME unit_tests COMMAND tests)
