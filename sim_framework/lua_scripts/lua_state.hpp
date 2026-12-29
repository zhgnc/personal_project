#ifndef LUA_STATE_HPP
#define LUA_STATE_HPP

// Creates a single independent Lua interpreter for each script in each sim run

#include <memory>
#include <new>

#include <lua.hpp>

struct LuaStateCloser {
    void operator()(lua_State* state) const { lua_close(state); }
};

inline std::unique_ptr<lua_State, LuaStateCloser> make_lua_state() {
    std::unique_ptr<lua_State, LuaStateCloser> state(luaL_newstate());

    if (state == nullptr) {
        throw std::bad_alloc();
    }

    return state;
}

#endif
