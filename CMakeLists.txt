# AI-generated (Claude Opus 5.5), December 2026.
cmake_minimum_required(VERSION 3.16)
project(t414sim CXX)

set(CMAKE_CXX_STANDARD 20)            # C++20: two's-complement integers
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)         # strict ISO C++, no compiler extensions

option(SANITIZE "Build with AddressSanitizer (and UBSan where available)" OFF)

if(MSVC)
  # Visual Studio (cl.exe): high warning level, standard-conforming mode,
  # source files read as UTF-8.
  add_compile_options(/W4 /permissive- /utf-8)
  if(SANITIZE)
    add_compile_options(/fsanitize=address /Zi)   # MSVC has ASan but no UBSan
  endif()
else()
  # GCC and Clang (Linux, macOS, MinGW).
  add_compile_options(-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Werror)
  if(SANITIZE)
    add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all -g)
    add_link_options(-fsanitize=address,undefined)
  endif()
endif()

add_library(t414 t414.cpp)
add_executable(tsim main.cpp)
target_link_libraries(tsim t414)

enable_testing()
add_executable(test_t414 test.cpp)
target_link_libraries(test_t414 t414)
add_test(NAME t414 COMMAND test_t414)