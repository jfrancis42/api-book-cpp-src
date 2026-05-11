cmake_minimum_required(VERSION 3.25)
project(ch21_webhooks CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(OpenSSL REQUIRED)
find_package(nlohmann_json REQUIRED)
find_package(GTest REQUIRED)
find_package(Threads REQUIRED)

add_library(webhooks21 STATIC webhook_handler.cpp signature.cpp)
target_link_libraries(webhooks21 PUBLIC OpenSSL::SSL OpenSSL::Crypto nlohmann_json::nlohmann_json Threads::Threads)
target_include_directories(webhooks21 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

enable_testing()
add_executable(tests webhook_test.cpp)
target_link_libraries(tests PRIVATE webhooks21 GTest::gtest GTest::gtest_main)
add_test(NAME unit_tests COMMAND tests)
