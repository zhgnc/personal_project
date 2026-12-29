# Finds the pinned third party libraries. A machine that does not have them yet builds them from
# cmake/dependencies into SIM_DEPS_PREFIX on its first configure, which takes a few minutes once
include(${CMAKE_CURRENT_LIST_DIR}/dependency_versions.cmake)

# The dev container sets the SIM_DEPS_PREFIX environment variable to where its image has them
if(DEFINED ENV{SIM_DEPS_PREFIX})
    set(default_deps_prefix "$ENV{SIM_DEPS_PREFIX}")
else()
    set(default_deps_prefix "${PROJECT_SOURCE_DIR}/.deps/install")
endif()
set(SIM_DEPS_PREFIX "${default_deps_prefix}" CACHE PATH "Where the pinned third party libraries are installed")
list(PREPEND CMAKE_PREFIX_PATH "${SIM_DEPS_PREFIX}")

macro(sim_find_dependencies mode)
    find_package(hdf5     ${SIM_HDF5_VERSION}     EXACT CONFIG ${mode} COMPONENTS static C CXX)
    find_package(yaml-cpp ${SIM_YAML_CPP_VERSION} EXACT CONFIG ${mode})
    find_package(Lua      ${SIM_LUA_VERSION}      EXACT CONFIG ${mode})
    find_package(GTest    ${SIM_GTEST_VERSION}    EXACT CONFIG ${mode})
    find_package(Eigen3   ${SIM_EIGEN_VERSION}    EXACT CONFIG ${mode})
endmacro()

sim_find_dependencies(QUIET)

if(NOT (hdf5_FOUND AND yaml-cpp_FOUND AND Lua_FOUND AND GTest_FOUND AND Eigen3_FOUND))
    message(STATUS "Building the pinned third party libraries into ${SIM_DEPS_PREFIX} (first configure only, a few minutes)")

    # Beside the installed libraries, so Windows and the container never use each other's build
    cmake_path(GET SIM_DEPS_PREFIX PARENT_PATH deps_folder)
    set(deps_build_dir "${deps_folder}/build")
    cmake_host_system_information(RESULT core_count QUERY NUMBER_OF_LOGICAL_CORES)

    execute_process(
        COMMAND ${CMAKE_COMMAND} -S ${CMAKE_CURRENT_LIST_DIR}/dependencies -B ${deps_build_dir} -G ${CMAKE_GENERATOR}
                -DCMAKE_INSTALL_PREFIX=${SIM_DEPS_PREFIX}
                -DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}
                -DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}
        RESULT_VARIABLE configure_result)
    if(NOT configure_result EQUAL 0)
        message(FATAL_ERROR "Configuring the third party libraries failed (see the output above)")
    endif()

    execute_process(
        COMMAND ${CMAKE_COMMAND} --build ${deps_build_dir} --parallel ${core_count}
        RESULT_VARIABLE build_result)
    if(NOT build_result EQUAL 0)
        message(FATAL_ERROR "Building the third party libraries failed (see the output above)")
    endif()

    sim_find_dependencies(REQUIRED)
endif()
