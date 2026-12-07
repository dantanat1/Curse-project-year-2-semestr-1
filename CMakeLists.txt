cmake_minimum_required(VERSION 3.20)
project(RayScene LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

add_library(ray_model
    src/geometry.cpp
    src/scene.cpp
)
target_include_directories(ray_model PUBLIC src)

if(WIN32)
    add_executable(RayScene WIN32 src/main.cpp)
    set_target_properties(RayScene PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_SOURCE_DIR}")
    target_link_libraries(RayScene PRIVATE ray_model user32 gdi32)
    target_compile_definitions(RayScene PRIVATE UNICODE _UNICODE)
    if(MSVC)
        target_compile_options(RayScene PRIVATE /utf-8 /W4)
        target_compile_options(ray_model PRIVATE /utf-8 /W4)
    endif()
endif()

enable_testing()
add_executable(ray_tests tests/ray_tests.cpp)
target_link_libraries(ray_tests PRIVATE ray_model)
add_test(NAME ray_tests COMMAND ray_tests)
