# Builds the pinned third party libraries as static libraries and installs them into
# CMAKE_INSTALL_PREFIX. The main build runs this once on its first configure (into .deps/),
# and the Dockerfile runs it while the image is built (into /opt/deps)
cmake_minimum_required(VERSION 3.26 FATAL_ERROR) # HDF5 2.3 needs 3.26

project(sim_dependencies LANGUAGES C CXX)

include(ExternalProject)
include(${CMAKE_CURRENT_LIST_DIR}/../dependency_versions.cmake)

set(SIM_DEPS_DOWNLOAD_DIR "${CMAKE_CURRENT_LIST_DIR}/../../.deps/downloads" CACHE PATH "Where the source archives are downloaded")

set(common_args
    -DCMAKE_INSTALL_PREFIX=${CMAKE_INSTALL_PREFIX}
    -DCMAKE_BUILD_TYPE=Release
    -DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}
    -DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}
    -DBUILD_SHARED_LIBS=OFF
    -DBUILD_TESTING=OFF
)

ExternalProject_Add(hdf5
    URL                        ${SIM_HDF5_URL}
    URL_HASH                   SHA256=${SIM_HDF5_SHA256}
    DOWNLOAD_DIR               ${SIM_DEPS_DOWNLOAD_DIR}
    DOWNLOAD_EXTRACT_TIMESTAMP ON
    CMAKE_ARGS                 ${common_args}
                               -DBUILD_STATIC_LIBS=ON
                               -DHDF5_BUILD_CPP_LIB=ON
                               -DHDF5_BUILD_HL_LIB=OFF
                               -DHDF5_BUILD_TOOLS=OFF
                               -DHDF5_BUILD_UTILS=OFF
                               -DHDF5_BUILD_EXAMPLES=OFF
                               -DHDF5_BUILD_FORTRAN=OFF
                               -DHDF5_BUILD_JAVA=OFF
                               -DHDF5_ENABLE_ZLIB_SUPPORT=OFF
                               -DHDF5_ENABLE_SZIP_SUPPORT=OFF
                               -DHDF5_ENABLE_THREADSAFE=OFF
)

ExternalProject_Add(yaml-cpp
    URL                        ${SIM_YAML_CPP_URL}
    URL_HASH                   SHA256=${SIM_YAML_CPP_SHA256}
    DOWNLOAD_DIR               ${SIM_DEPS_DOWNLOAD_DIR}
    DOWNLOAD_EXTRACT_TIMESTAMP ON
    CMAKE_ARGS                 ${common_args}
                               -DYAML_BUILD_SHARED_LIBS=OFF
                               -DYAML_CPP_BUILD_TESTS=OFF
                               -DYAML_CPP_BUILD_TOOLS=OFF
                               -DYAML_CPP_BUILD_CONTRIB=OFF
)

ExternalProject_Add(lua
    URL                        ${SIM_LUA_URL}
    URL_HASH                   SHA256=${SIM_LUA_SHA256}
    DOWNLOAD_DIR               ${SIM_DEPS_DOWNLOAD_DIR}
    DOWNLOAD_EXTRACT_TIMESTAMP ON
    PATCH_COMMAND              ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_LIST_DIR}/lua/CMakeLists.txt <SOURCE_DIR>/CMakeLists.txt
    CMAKE_ARGS                 ${common_args}
                               -DSIM_LUA_VERSION=${SIM_LUA_VERSION}
)

ExternalProject_Add(googletest
    URL                        ${SIM_GTEST_URL}
    URL_HASH                   SHA256=${SIM_GTEST_SHA256}
    DOWNLOAD_DIR               ${SIM_DEPS_DOWNLOAD_DIR}
    DOWNLOAD_EXTRACT_TIMESTAMP ON
    CMAKE_ARGS                 ${common_args}
                               -DBUILD_GMOCK=ON
                               -DINSTALL_GTEST=ON
)

ExternalProject_Add(eigen
    URL                        ${SIM_EIGEN_URL}
    URL_HASH                   SHA256=${SIM_EIGEN_SHA256}
    DOWNLOAD_DIR               ${SIM_DEPS_DOWNLOAD_DIR}
    DOWNLOAD_EXTRACT_TIMESTAMP ON
    CMAKE_ARGS                 ${common_args}
                               -DEIGEN_BUILD_DOC=OFF
                               -DEIGEN_BUILD_TESTING=OFF
                               -DEIGEN_BUILD_PKGCONFIG=OFF
                               -DEIGEN_BUILD_BLAS=OFF
                               -DEIGEN_BUILD_LAPACK=OFF
                               -DEIGEN_BUILD_DEMOS=OFF
)
