
cmake_minimum_required(VERSION 3.16)

project(DetectionLogicTests LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

enable_testing()

find_package(GTest REQUIRED)

add_executable(detection_logic_test
    detection_logic_test.cpp
    detection_logic.cpp
)

target_include_directories(detection_logic_test
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(detection_logic_test
    PRIVATE GTest::gtest_main
)

include(GoogleTest)
gtest_discover_tests(detection_logic_test)

