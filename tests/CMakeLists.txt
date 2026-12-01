# H4ND's mapper and link tests, without JUCE:
#   cmake -S tests -B build-tests && cmake --build build-tests && build-tests/mapper_tests test/fixture.txt
cmake_minimum_required(VERSION 3.22)
project(H4NDTests LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_executable(mapper_tests mapper_tests.cpp)
if(NOT MSVC)
    target_compile_options(mapper_tests PRIVATE -Wall -Wextra -O1)
    if(H4ND_ASAN)
        target_compile_options(mapper_tests PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(mapper_tests PRIVATE -fsanitize=address,undefined)
    endif()
endif()
