#ifndef LUA_ARGUMENTS_HPP
#define LUA_ARGUMENTS_HPP

// Turns the values a script sends with a command into CommandArguments. Lua does not keep a
// list's numbers next to each other in memory, so they are copied into buffers that are sized
// once for the largest command of the run.
//
//   Lua                     CommandValue
//   1.5                     1x1
//   true                    1x1 bool
//   { 1, 2, 3 }             3x1, for a vector or a quat
//   { { 1, 2 }, { 3, 4 } }  2x2, one inner list per row

#include <cstddef>
#include <memory>
#include <string>

#include "../commands/command_registry.hpp"

struct lua_State;

class LuaArguments {
public:
    explicit LuaArguments(const CommandRegistry& registry);

    void clear();
    std::string add(lua_State* L, int stack_index); // Empty, or what is wrong with the value
    const CommandValue& last_value() const { return values[value_count - 1]; }
    CommandArguments sent() const { return {{values.get(), value_count}}; }

private:
    std::string add_list(lua_State* L, int stack_index, CommandValue& value);
    std::string add_row(lua_State* L, int stack_index, std::size_t length, CommandValue& value);
    std::string add_number(lua_State* L, int stack_index, CommandValue& value);

    std::unique_ptr<CommandValue[]> values;
    std::size_t value_count    = 0;
    std::size_t value_capacity = 0;

    std::unique_ptr<double[]> numbers;
    std::size_t number_count    = 0;
    std::size_t number_capacity = 0;
};

#endif
