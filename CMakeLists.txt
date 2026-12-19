cmake_minimum_required(VERSION 3.10)
project(CacheSimulator CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

if(MSVC)
  add_compile_options(/W4)
else()
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_library(cachesim_core STATIC
  src/MainMemory.cpp
  src/ReplacementAlgorithm.cpp
  src/Cache.cpp
  src/MemorySystem.cpp)
target_include_directories(cachesim_core PUBLIC include)

add_executable(cachesim src/main.cpp)
target_link_libraries(cachesim PRIVATE cachesim_core)

enable_testing()
add_executable(cache_tests tests/test_cache.cpp)
target_link_libraries(cache_tests PRIVATE cachesim_core)
add_test(NAME cache_tests COMMAND cache_tests)
