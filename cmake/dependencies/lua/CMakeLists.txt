# Lua ships without a CMake build, so this file is copied into its source folder
cmake_minimum_required(VERSION 3.26 FATAL_ERROR)

project(Lua VERSION ${SIM_LUA_VERSION} LANGUAGES C)

include(CMakePackageConfigHelpers)

file(GLOB LUA_SRC "${PROJECT_SOURCE_DIR}/src/*.c")
list(FILTER LUA_SRC EXCLUDE REGEX "/luac?\\.c$") # The command line programs

add_library(lua STATIC ${LUA_SRC})

# Lua seeds its table hashes from the clock, which changes the order of pairs() from run to run.
# It calls luai_makeseed(L), so this makes the seed sizeof(L). MSVC has no -D for macros with arguments
target_compile_definitions(lua PRIVATE luai_makeseed=sizeof)
target_include_directories(lua INTERFACE $<INSTALL_INTERFACE:include/lua>)

install(TARGETS lua EXPORT LuaConfig ARCHIVE DESTINATION lib)
install(FILES src/lua.h src/luaconf.h src/lualib.h src/lauxlib.h src/lua.hpp DESTINATION include/lua)
install(EXPORT LuaConfig NAMESPACE Lua:: DESTINATION lib/cmake/Lua)

write_basic_package_version_file("${PROJECT_BINARY_DIR}/LuaConfigVersion.cmake" COMPATIBILITY ExactVersion)
install(FILES "${PROJECT_BINARY_DIR}/LuaConfigVersion.cmake" DESTINATION lib/cmake/Lua)
