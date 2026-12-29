find_package(Threads REQUIRED)
add_executable(swllm src/main.cpp)
target_link_libraries(swllm PRIVATE Threads::Threads)

enable_testing()
add_executable(test_gguf tests/test_gguf.cpp)
target_include_directories(test_gguf PRIVATE src)
add_test(NAME test_gguf COMMAND test_gguf)

if(DOG_LINKOS)
    if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    message(FATAL_ERROR "DOG_LINKOS requires x86-64 GCC and GNU libstdc++ headers")
endif()
enable_language(C ASM)
set(DOGLINK_MODEL_PATH "/res/model.gguf" CACHE STRING "Model path in the guest")
set(DOGLINK_PROMPT "Hello from DoglinkOS" CACHE STRING "Default generation prompt")
add_executable(swllm-doglink
    doglink/start.S doglink/main.cpp doglink/stdio.cpp doglink/cxx_support.cpp
    doglink/memory.c doglink/math_compat.c)
target_include_directories(swllm-doglink PRIVATE src)
target_compile_definitions(swllm-doglink PRIVATE DLOS_FREESTANDING=1
    "SWLLM_DLOS_MODEL_PATH=\"${DOGLINK_MODEL_PATH}\""
    "SWLLM_DLOS_PROMPT=\"${DOGLINK_PROMPT}\"")
target_compile_options(swllm-doglink PRIVATE
    -O3 -march=x86-64 -mno-red-zone -fno-pie -fno-stack-protector
    -fno-unwind-tables -fno-asynchronous-unwind-tables -ffunction-sections -fdata-sections
    "$<$<COMPILE_LANGUAGE:C>:-ffreestanding;-fno-builtin>"
    "$<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions;-fno-rtti;-fno-threadsafe-statics;-fno-use-cxa-atexit>")
target_link_options(swllm-doglink PRIVATE
    -nostdlib -static -no-pie -Wl,--gc-sections,--build-id=none,-e,_start)
target_link_libraries(swllm-doglink PRIVATE stdc++ gcc)
