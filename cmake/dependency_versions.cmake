# Pinned third party libraries. Each archive is checked against its SHA256 before it is built,
# so every machine and the dev container build the same libraries from the same bytes

set(SIM_HDF5_VERSION      2.3.0)
set(SIM_HDF5_URL          https://github.com/HDFGroup/hdf5/releases/download/2.3.0/hdf5-2.3.0.tar.gz)
set(SIM_HDF5_SHA256       cd462ef0578927ae75f9e010a806b0dd28f19152db2abf6919cb94f9d5b9b8b0)

set(SIM_YAML_CPP_VERSION  0.9.0)
set(SIM_YAML_CPP_URL      https://github.com/jbeder/yaml-cpp/releases/download/yaml-cpp-0.9.0/yaml-cpp-yaml-cpp-0.9.0.tar.gz)
set(SIM_YAML_CPP_SHA256   298593d9c440fd9034b8b193d96318b76d49bc97c6ceadb7b0836edf0b6d7539)

set(SIM_LUA_VERSION       5.4.9)
set(SIM_LUA_URL           https://www.lua.org/ftp/lua-5.4.9.tar.gz)
set(SIM_LUA_SHA256        2335b6c582a52654f94612bf10d2f4672805d05329aa6568b1d8cd9e5c6fb8e6)

set(SIM_GTEST_VERSION     1.18.0)
set(SIM_GTEST_URL         https://github.com/google/googletest/releases/download/v1.18.0/googletest-1.18.0.tar.gz)
set(SIM_GTEST_SHA256      6e3191c1455468b3fc35a417fb565c1c5071aee1b7e7f85e30cf48a98d37d8b5)

# Header only, used by the math unit tests
set(SIM_EIGEN_VERSION     5.0.1)
set(SIM_EIGEN_URL         https://gitlab.com/libeigen/eigen/-/archive/5.0.1/eigen-5.0.1.tar.gz)
set(SIM_EIGEN_SHA256      e9c326dc8c05cd1e044c71f30f1b2e34a6161a3b6ecf445d56b53ff1669e3dec)
