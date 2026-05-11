cmake_minimum_required(VERSION 3.25)
project(ch22_complete_client CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(CURL REQUIRED)
find_package(nlohmann_json REQUIRED)
find_package(GTest REQUIRED)
find_package(Threads REQUIRED)

add_library(github22 STATIC
    github_client.cpp
    connection_pool.cpp
    http_cache.cpp
    retry.cpp
    rate_limit.cpp
    test_server.cpp
)
target_link_libraries(github22 PUBLIC
    CURL::libcurl
    nlohmann_json::nlohmann_json
    Threads::Threads
)
target_include_directories(github22 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

enable_testing()
add_executable(tests client_test.cpp)
target_link_libraries(tests PRIVATE github22 GTest::gtest GTest::gtest_main)
add_test(NAME unit_tests COMMAND tests)
