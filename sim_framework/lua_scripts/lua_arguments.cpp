#include "lua_arguments.hpp"

#include <algorithm>
#include <span>

#include <lua.hpp>

LuaArguments::LuaArguments(const CommandRegistry& registry) {
    for (std::size_t i = 0; i < registry.command_count(); i++) {
        std::span<const CommandArgumentType> argument_types = registry.command_at(i).argument_types;
        std::size_t number_count_of_command                 = 0;

        for (const CommandArgumentType& type : argument_types) {
            number_count_of_command += type.rows * type.columns;
        }

        value_capacity  = std::max(value_capacity, argument_types.size());
        number_capacity = std::max(number_capacity, number_count_of_command);
    }

    values  = std::make_unique<CommandValue[]>(value_capacity);
    numbers = std::make_unique<double[]>(number_capacity);
}

void LuaArguments::clear() {
    value_count  = 0;
    number_count = 0;
}

std::string LuaArguments::add(lua_State* L, int stack_index) {
    if (value_count >= value_capacity) {
        return "is one more than any command takes";
    }

    CommandValue value;
    std::size_t first_number = number_count;
    std::string problem;

    if (lua_type(L, stack_index) == LUA_TTABLE) {
        problem = add_list(L, lua_absindex(L, stack_index), value);
    } else {
        value.is_bool = lua_type(L, stack_index) == LUA_TBOOLEAN;
        problem       = add_number(L, stack_index, value);
    }

    if (problem.empty() == false) {
        return problem;
    }

    // Fewer than rows * columns only when the value is bigger than any command takes,
    // and the registry refuses that by its shape
    value.numbers = {numbers.get() + first_number, number_count - first_number};

    values[value_count] = value;
    value_count++;

    return "";
}

std::string LuaArguments::add_list(lua_State* L, int stack_index, CommandValue& value) {
    value.rows = lua_rawlen(L, stack_index);

    if (value.rows == 0) {
        return "is an empty list";
    }

    lua_rawgeti(L, stack_index, 1);
    bool is_matrix = lua_type(L, -1) == LUA_TTABLE;

    if (is_matrix == true) {
        value.columns = lua_rawlen(L, -1);
        lua_rawgeti(L, -1, 1);
        value.is_bool = lua_type(L, -1) == LUA_TBOOLEAN;
        lua_pop(L, 1);
    } else {
        value.is_bool = lua_type(L, -1) == LUA_TBOOLEAN;
    }

    lua_pop(L, 1);

    if (is_matrix == false) {
        return add_row(L, stack_index, value.rows, value);
    }

    for (std::size_t row = 1; row <= value.rows; row++) {
        lua_rawgeti(L, stack_index, static_cast<lua_Integer>(row));

        bool row_fits       = lua_type(L, -1) == LUA_TTABLE && lua_rawlen(L, -1) == value.columns && value.columns > 0;
        std::string problem = "is a matrix whose rows are not all lists of the same length";

        if (row_fits == true) {
            problem = add_row(L, lua_absindex(L, -1), value.columns, value);
        }

        lua_pop(L, 1);

        if (problem.empty() == false) {
            return problem;
        }
    }

    return "";
}

std::string LuaArguments::add_row(lua_State* L, int stack_index, std::size_t length, CommandValue& value) {
    for (std::size_t i = 1; i <= length; i++) {
        lua_rawgeti(L, stack_index, static_cast<lua_Integer>(i));
        std::string problem = add_number(L, -1, value);
        lua_pop(L, 1);

        if (problem.empty() == false) {
            return "is a list, and its value " + std::to_string(i) + " " + problem;
        }
    }

    return "";
}

std::string LuaArguments::add_number(lua_State* L, int stack_index, CommandValue& value) {
    int expected_type = LUA_TNUMBER;

    if (value.is_bool == true) {
        expected_type = LUA_TBOOLEAN;
    }

    if (lua_type(L, stack_index) != expected_type) {
        return std::string("is a ") + luaL_typename(L, stack_index) + ", not a " + lua_typename(L, expected_type);
    }

    double number = lua_tonumber(L, stack_index);

    if (value.is_bool == true) {
        number = lua_toboolean(L, stack_index);
    }

    if (number_count < number_capacity) {
        numbers[number_count] = number;
        number_count++;
    }

    return "";
}
