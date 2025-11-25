cmake_minimum_required(VERSION 3.20)
project(OSD_HW1_SmartPointers LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(smart_pointers INTERFACE)
target_include_directories(smart_pointers INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

add_executable(demo main.cpp)
target_link_libraries(demo PRIVATE smart_pointers)

add_executable(tests tests.cpp)
target_link_libraries(tests PRIVATE smart_pointers)
