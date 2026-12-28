cmake_minimum_required(VERSION 3.26 FATAL_ERROR) # HDF5 2.3 needs 3.26

project(MyCode LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED True)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON) # compile_commands.json, which editors read for the exact flags

option(BUILD_TESTING "Build the unit tests" ON)

# The presets reset these on every configure, so -DSIM_OPTIMIZATION=-O1 lasts one run. The debug preset sets -O0
set(SIM_OPTIMIZATION "-O2" CACHE STRING "Optimization flag for the sim code")
set_property(CACHE SIM_OPTIMIZATION PROPERTY STRINGS -O0 -Og -O1 -O2 -O3)
option(SIM_WARNINGS_AS_ERRORS "Treat warnings in the sim code as errors" ON)

# Reuses earlier compile results when ccache is installed
find_program(CCACHE_PROGRAM ccache)
if(CCACHE_PROGRAM)
  set(CMAKE_C_COMPILER_LAUNCHER   ${CCACHE_PROGRAM})
  set(CMAKE_CXX_COMPILER_LAUNCHER ${CCACHE_PROGRAM})
endif()

include(cmake/find_dependencies.cmake)

add_compile_definitions(PROJECT_SOURCE_DIR="${PROJECT_SOURCE_DIR}")

# Flags for our own code. Third party headers come in as system headers, so they are not checked
add_library(sim_compile_options INTERFACE)
target_compile_options(sim_compile_options INTERFACE
    -Wall                   # Common warnings
    -Wextra                 # Extra useful warnings
    -pedantic               # Enforce strict ISO C++ compliance
    -Wshadow                # Warn about variable shadowing
    -Wformat=2              # More thorough printf/scanf format checks
    -fno-omit-frame-pointer # Better debug info and profiling
    -g                      # Debug symbols
    ${SIM_OPTIMIZATION}
    $<$<BOOL:${SIM_WARNINGS_AS_ERRORS}>:-Werror>
)

# The framework and the projects are each compiled once, then linked by both MyCode and the unit tests
file(GLOB_RECURSE FRAMEWORK_SRC CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/sim_framework/*.cpp")
add_library(sim_framework STATIC ${FRAMEWORK_SRC})
target_include_directories(sim_framework PUBLIC ${PROJECT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/sim_framework)
target_link_libraries(sim_framework
  PUBLIC  hdf5_cpp-static yaml-cpp::yaml-cpp
  PRIVATE sim_compile_options Lua::lua)

file(GLOB_RECURSE PROJECT_SRC CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/projects/*.cpp")
add_library(sim_projects STATIC ${PROJECT_SRC})
target_link_libraries(sim_projects PUBLIC sim_framework PRIVATE sim_compile_options)

add_executable(${PROJECT_NAME} main.cpp)
target_link_libraries(${PROJECT_NAME} PRIVATE sim_projects sim_compile_options)

if(BUILD_TESTING)
  enable_testing()
  add_subdirectory(tests)
endif()
