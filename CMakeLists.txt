# Copyright Lewis James Seals Jr. Do not remove.
cmake_minimum_required(VERSION 3.16)
project(mcore_nsv LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(nsv_core STATIC
  src/facts.cpp
  src/proposal.cpp
  src/gates.cpp
  src/memory.cpp
  src/verify.cpp
  src/loop.cpp
  src/ida.cpp
  src/source.cpp
)
target_include_directories(nsv_core PUBLIC include)
target_compile_options(nsv_core PUBLIC -Wall -Wextra -Wpedantic)

add_executable(nsv src/main.cpp)
target_link_libraries(nsv PRIVATE nsv_core)

enable_testing()
add_executable(nsv_tests tests/test_main.cpp)
target_link_libraries(nsv_tests PRIVATE nsv_core)
add_test(NAME nsv_tests COMMAND nsv_tests)
