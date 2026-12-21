cmake_minimum_required(VERSION 3.16)
project(RubikSolver VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# --- core library ----------------------------------------------------------------------------
add_library(rubik STATIC src/cubie.cpp src/coord.cpp src/solver.cpp src/c_api.cpp)
target_include_directories(rubik PUBLIC include)
if(MSVC)
  target_compile_options(rubik PRIVATE /W4)
else()
  target_compile_options(rubik PRIVATE -Wall -Wextra)
endif()

# --- command line tool -----------------------------------------------------------------------
add_executable(rubik_cli src/main.cpp)
set_target_properties(rubik_cli PROPERTIES OUTPUT_NAME rubik)
target_link_libraries(rubik_cli PRIVATE rubik)

# --- tests (run: ctest --output-on-failure) --------------------------------------------------
include(CTest)
if(BUILD_TESTING)
  add_executable(rubik_tests tests/test_main.cpp)
  target_link_libraries(rubik_tests PRIVATE rubik)
  add_test(NAME rubik_tests COMMAND rubik_tests)
endif()
