cmake_minimum_required(VERSION 3.25)
project(ch23_drogon_intro CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Drogon REQUIRED)
find_package(GTest REQUIRED)

# Health controller library (tested without running the server)
add_library(health_ctrl STATIC health_controller.cpp)
target_link_libraries(health_ctrl PUBLIC Drogon::Drogon)
target_include_directories(health_ctrl PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

# Server binary
add_executable(server main.cpp)
target_link_libraries(server PRIVATE health_ctrl Drogon::Drogon)

# Unit tests
enable_testing()
add_executable(tests health_controller_test.cpp)
target_link_libraries(tests PRIVATE health_ctrl GTest::gtest GTest::gtest_main)
add_test(NAME unit_tests COMMAND tests)
