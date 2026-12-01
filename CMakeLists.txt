cmake_minimum_required(VERSION 3.20)
project (vmtrace CXX ASM_NASM)
set(CMAKE_CXX_STANDARD 14)

set(CMAKE_ASM_NASM_OBJECT_FORMAT elf64)
set(CMAKE_ASM_LINK_EXECUTABLE "ld <CMAKE_ASM_NASM_LINK_FLAGS> <LINK_FLAGS> <OBJECTS> -o <TARGET> <LINK_LIBRARIES>")

add_executable(vmtrace main.cpp)
target_compile_options(vmtrace PRIVATE -Wall -Wextra)

add_executable(short-loop short-loop.asm)
