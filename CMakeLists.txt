cmake_minimum_required(VERSION 3.12)
project(Nova LANGUAGES C CXX)

set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wno-strict-prototypes -fpermissive")
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)

set(CMAKE_CXX_FLAGS_DEBUG "-g")
set(CMAKE_CXX_FLAGS_RELEASE "-O3")

add_subdirectory(Flux)
add_subdirectory(Nova)
add_subdirectory(Rune)

add_library(miniaudio miniaudio/miniaudio.c)
target_include_directories(miniaudio PUBLIC miniaudio/)

option(DOOM_USE_SINGLE_HEADER "Use single header instead of doom source" OFF)
add_definitions(
    -DDOOM_IMPLEMENT_PRINT
    -DDOOM_IMPLEMENT_MALLOC
    -DDOOM_IMPLEMENT_FILE_IO
    -DDOOM_IMPLEMENT_SOCKETS
    -DDOOM_IMPLEMENT_GETTIME
    -DDOOM_IMPLEMENT_EXIT
    -DDOOM_IMPLEMENT_GETENV
)

file(GLOB doom_src_files PureDOOM/src/DOOM/*.*)
list(APPEND doom_includes PUBLIC PureDOOM/src/)

add_executable(Dune ${doom_src_files} main.cpp)

target_link_libraries(Dune PUBLIC Rune Nova miniaudio)
target_include_directories(Dune PUBLIC PureDOOM/src TinySoundFont/)
