cmake_minimum_required(VERSION 3.16)
project(vector_simulator LANGUAGES CXX)

add_library(vector_simulator src/simulator.cpp src/workloads.cpp)
target_include_directories(vector_simulator PUBLIC include)
target_compile_features(vector_simulator PUBLIC cxx_std_17)
if(MSVC)
  target_compile_options(vector_simulator PRIVATE /W4 /permissive-)
else()
  target_compile_options(vector_simulator PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(vector_tests tests/tests.cpp)
target_include_directories(vector_tests PRIVATE src)
target_link_libraries(vector_tests PRIVATE vector_simulator)

add_executable(vector_bench src/benchmark.cpp)
target_link_libraries(vector_bench PRIVATE vector_simulator)

enable_testing()
add_test(NAME vector_tests COMMAND vector_tests)
