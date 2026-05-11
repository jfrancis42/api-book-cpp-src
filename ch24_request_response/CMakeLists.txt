cmake_minimum_required(VERSION 3.25)
project(ch24_request_response CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Drogon REQUIRED)
find_package(GTest REQUIRED)

add_library(todos_lib STATIC
    todo_store.cpp
    todo_controller.cpp
    response_helpers.cpp
)
target_link_libraries(todos_lib PUBLIC Drogon::Drogon)
target_include_directories(todos_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(server main.cpp)
target_link_libraries(server PRIVATE todos_lib Drogon::Drogon)

enable_testing()
add_executable(tests
    todo_store_test.cpp
    response_helpers_test.cpp
)
target_link_libraries(tests PRIVATE todos_lib GTest::gtest GTest::gtest_main)
add_test(NAME unit_tests COMMAND tests)
