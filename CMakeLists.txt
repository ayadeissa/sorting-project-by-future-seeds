cmake_minimum_required(VERSION 3.16)
project(SortingInPractice LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# -O2 and -O3 experiments: configure two build folders with
#   -DCMAKE_BUILD_TYPE=O2   or   -DCMAKE_BUILD_TYPE=O3
set(CMAKE_CXX_FLAGS_O2 "-O2 -DNDEBUG")
set(CMAKE_CXX_FLAGS_O3 "-O3 -DNDEBUG")
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE O2)
endif()

add_library(std_sort algorithms/std_sort/std_sort.cpp)
target_include_directories(std_sort PUBLIC algorithms/std_sort)

add_executable(generate_data datasets/generate_data.cpp)

add_executable(correctness_tests tests/correctness_tests.cpp)
target_link_libraries(correctness_tests PRIVATE std_sort)

enable_testing()
add_test(NAME correctness COMMAND correctness_tests)

# Members 1, 2, 3 and 5: add your targets below.
