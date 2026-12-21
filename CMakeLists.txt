cmake_minimum_required(VERSION 3.16)
project(simex_kv VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(simex_kv src/main.cpp)
target_include_directories(simex_kv PRIVATE include)
if(WIN32)
  target_link_libraries(simex_kv PRIVATE ws2_32)
endif()

enable_testing()
add_executable(test_kv tests/test_kv.cpp)
target_include_directories(test_kv PRIVATE include)
add_test(NAME test_kv COMMAND test_kv)

add_executable(bench_kv benchmarks/bench_kv.cpp)
target_include_directories(bench_kv PRIVATE include)
