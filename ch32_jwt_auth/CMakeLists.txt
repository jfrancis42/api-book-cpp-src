cmake_minimum_required(VERSION 3.25)
project(ch32_jwt_auth CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Drogon REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(GTest REQUIRED)

add_library(jwt_lib STATIC
    base64url.cpp
    jwt.cpp
    jwt_filter.cpp
)
target_link_libraries(jwt_lib PUBLIC Drogon::Drogon OpenSSL::Crypto)
target_include_directories(jwt_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(server main.cpp)
target_link_libraries(server PRIVATE jwt_lib Drogon::Drogon OpenSSL::Crypto)

enable_testing()
add_executable(tests jwt_test.cpp)
target_link_libraries(tests PRIVATE jwt_lib GTest::gtest GTest::gtest_main)
add_test(NAME unit_tests COMMAND tests)
