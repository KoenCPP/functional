cmake_minimum_required(VERSION 3.20)
project(functional LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(functional main.cpp function.hpp)

if(MSVC)
    target_compile_options(functional PRIVATE /W4 /permissive-)
else()
    target_compile_options(functional PRIVATE -Wall -Wextra)
endif()
