cmake_minimum_required(VERSION 3.25)
project(ch28_post_put_patch CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Drogon REQUIRED)
find_package(GTest REQUIRED)

add_library(crud_lib STATIC
    todo_store.cpp
    crud_helpers.cpp
    crud_controller.cpp
)
target_link_libraries(crud_lib PUBLIC Drogon::Drogon)
target_include_directories(crud_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(server main.cpp)
target_link_libraries(server PRIVATE crud_lib Drogon::Drogon)

enable_testing()
add_executable(tests crud_helpers_test.cpp)
target_link_libraries(tests PRIVATE crud_lib GTest::gtest GTest::gtest_main)
add_test(NAME unit_tests COMMAND tests)
