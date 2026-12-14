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

# --- IPS4o (Member 3) ---
# The library is a git submodule pinned to one commit (see algorithms/ips4o/README.md).
# After cloning, fetch it with: git submodule update --init
if(NOT EXISTS ${CMAKE_SOURCE_DIR}/algorithms/ips4o/third_party/ips4o/include/ips4o.hpp)
  message(FATAL_ERROR "IPS4o submodule is missing. Run: git submodule update --init")
endif()

find_package(Threads REQUIRED)

add_library(ips4o algorithms/ips4o/ips4o_wrapper.cpp)
target_include_directories(ips4o PUBLIC algorithms/ips4o)
target_include_directories(ips4o PRIVATE algorithms/ips4o/third_party/ips4o/include)
# -pthread also defines _REENTRANT, which enables the parallel IPS4o code.
target_compile_options(ips4o PRIVATE -pthread -mcx16)
target_link_libraries(ips4o PUBLIC Threads::Threads tbb atomic)

target_link_libraries(correctness_tests PRIVATE ips4o)

# --- Member 1: Radix Sort ---
add_library(radix_sort algorithms/radix/radix_sort.cpp)
target_include_directories(radix_sort PUBLIC algorithms/radix)

add_executable(radix_tests tests/radix_tests.cpp)
target_link_libraries(radix_tests PRIVATE radix_sort)
add_test(NAME radix_correctness COMMAND radix_tests)
target_link_libraries(correctness_tests PRIVATE radix_sort)

# --- Member 2: pdqsort ---
add_library(pdqsort algorithms/pdqsort/pdqsort_wrapper.cpp)
target_include_directories(pdqsort PUBLIC algorithms/pdqsort)
target_include_directories(pdqsort PRIVATE algorithms/pdqsort/third_party/pdqsort)

add_executable(pdqsort_tests tests/pdqsort_tests.cpp)
target_link_libraries(pdqsort_tests PRIVATE pdqsort)
add_test(NAME pdqsort_correctness COMMAND pdqsort_tests)
target_link_libraries(correctness_tests PRIVATE pdqsort)

# --- Member 5: Benchmark harness ---
# Records the build settings inside the executable, so every result file says how it was built.
execute_process(COMMAND git rev-parse --short HEAD
                WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
                OUTPUT_VARIABLE BENCH_GIT_COMMIT
                OUTPUT_STRIP_TRAILING_WHITESPACE
                ERROR_QUIET)
if(NOT BENCH_GIT_COMMIT)
  set(BENCH_GIT_COMMIT "unknown")
endif()

add_executable(benchmark benchmarks/benchmark.cpp)
target_include_directories(benchmark PRIVATE benchmarks)
target_link_libraries(benchmark PRIVATE std_sort radix_sort pdqsort ips4o)
target_compile_definitions(benchmark PRIVATE
  BENCH_OPT_LEVEL="${CMAKE_BUILD_TYPE}"
  BENCH_CXX_FLAGS="${CMAKE_CXX_FLAGS_${CMAKE_BUILD_TYPE}}"
  BENCH_GIT_COMMIT="${BENCH_GIT_COMMIT}")
