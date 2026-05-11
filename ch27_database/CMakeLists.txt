cmake_minimum_required(VERSION 3.25)
project(ch27_database CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Drogon REQUIRED)
find_package(GTest REQUIRED)

add_library(db_lib STATIC
    todo_sql.cpp
    todo_repository.cpp
)
target_link_libraries(db_lib PUBLIC Drogon::Drogon)
target_include_directories(db_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(server main.cpp)
target_link_libraries(server PRIVATE db_lib Drogon::Drogon)

enable_testing()
add_executable(tests
    todo_sql_test.cpp
    todo_repository_test.cpp
)
target_link_libraries(tests PRIVATE db_lib GTest::gtest GTest::gtest_main)
add_test(NAME unit_tests COMMAND tests)
