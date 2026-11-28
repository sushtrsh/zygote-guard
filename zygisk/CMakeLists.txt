cmake_minimum_required(VERSION 3.22)
project(zygoteguard C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_VISIBILITY_PRESET hidden)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

add_library(zygoteguard SHARED src/main.c)

target_compile_options(zygoteguard PRIVATE
    -Wall -Wextra -Werror=implicit-function-declaration
    -Os -fno-stack-protector -fno-unwind-tables -fno-asynchronous-unwind-tables)

# Linker options
target_link_options(zygoteguard PRIVATE
    -Wl,--exclude-libs,ALL -Wl,--build-id=none -Wl,-z,max-page-size=16384 -Wl,--gc-sections -s)

target_link_libraries(zygoteguard PRIVATE log)
