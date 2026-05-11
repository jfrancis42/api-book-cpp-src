cmake_minimum_required(VERSION 3.25)
project(ch18_xml CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(CURL REQUIRED)
find_package(pugixml REQUIRED)
find_package(GTest REQUIRED)
find_package(Threads REQUIRED)

add_library(xml18 STATIC atom.cpp github_feed.cpp)
target_link_libraries(xml18 PUBLIC CURL::libcurl pugixml::pugixml Threads::Threads)
target_include_directories(xml18 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

enable_testing()
add_executable(tests xml_test.cpp)
target_link_libraries(tests PRIVATE xml18 GTest::gtest GTest::gtest_main)
add_test(NAME unit_tests COMMAND tests)
