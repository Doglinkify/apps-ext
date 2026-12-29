cmake_minimum_required(VERSION 3.16)
project(swllm_doglinkos LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
option(DOG_LINKOS "Build the standalone DoglinkOS-2nd userspace ELF" ON)

if(DOG_LINKOS)
    include(doglink/target.cmake)
    return()
endif()

# The Linux CLI provides a reference for comparing guest inference output.
find_package(Threads REQUIRED)
add_executable(swllm src/main.cpp)
target_link_libraries(swllm PRIVATE Threads::Threads)

enable_testing()
add_executable(test_gguf tests/test_gguf.cpp)
target_include_directories(test_gguf PRIVATE src)
add_test(NAME test_gguf COMMAND test_gguf)
