cmake_minimum_required(VERSION 3.16)
project(ABCUCourseAdvisor VERSION 2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

option(ABCU_SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer (GCC/Clang)" OFF)

# Everything except main() lives in a library so the tests link the real code.
add_library(abcu_core STATIC
  src/Course.cpp
  src/CsvParser.cpp
  src/Validator.cpp
  src/InMemoryCourseRepository.cpp
  src/CatalogService.cpp
  src/Menu.cpp)
target_include_directories(abcu_core PUBLIC include)

add_executable(abcu_advisor src/main.cpp)
target_link_libraries(abcu_advisor PRIVATE abcu_core)

enable_testing()
add_executable(abcu_tests
  tests/test_main.cpp
  tests/test_course_and_text.cpp
  tests/test_csv_parser.cpp
  tests/test_validator.cpp
  tests/test_red_black_tree.cpp
  tests/test_hash_map.cpp
  tests/test_partition_sort.cpp
  tests/test_repository.cpp
  tests/test_service.cpp
  tests/test_menu.cpp)
target_link_libraries(abcu_tests PRIVATE abcu_core)
add_test(NAME abcu_tests COMMAND abcu_tests)

add_executable(abcu_bench benchmarks/partition_bench.cpp)
target_link_libraries(abcu_bench PRIVATE abcu_core)

foreach(target abcu_core abcu_advisor abcu_tests abcu_bench)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /permissive-)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
    if(ABCU_SANITIZE)
      target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
      target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()
  endif()
endforeach()
