#ifndef LUA_TOKENIZER_HPP
#define LUA_TOKENIZER_HPP

// Splits a script's text into words, numbers, strings and symbols, skipping comments, so
// LuaScript can find the commands it sends before the sim runs. It is only used on text
// Lua has already accepted, so it never has to handle a syntax error.

#include <cstddef>
#include <string_view>

enum class LuaTokenKind {
    End,
    Word,   // A name or a keyword
    Number,
    String, // With its quotes
    Symbol
};

struct LuaToken {
    LuaTokenKind kind = LuaTokenKind::End;
    std::string_view text;
    std::size_t line = 0;
};

class LuaTokenizer {
public:
    explicit LuaTokenizer(std::string_view script_text) : text(script_text) {}

    LuaToken next();

private:
    char character_at(std::size_t index) const; // '\0' past the end
    void skip_spaces_and_comments();
    std::size_t find_number_end() const;
    std::size_t find_quoted_string_end() const;
    std::size_t find_long_bracket_end(std::size_t start) const; // `start` when no [[ or [==[ is there
    void move_to(std::size_t new_position);

    std::string_view text;
    std::size_t position = 0;
    std::size_t line     = 1;
};

// One argument of a call, as it is written in the script
struct LuaArgumentText {
    std::string_view text;
    bool is_quoted_name = false; // Only a string
    bool is_constant    = true;  // Has no names in it, so its value is known before the script runs
    bool may_be_many    = false; // Ends in a function call or `...`, which can give any number of values
};

// Reads the arguments of a call one at a time. `position` is right after the function's name
class LuaCallReader {
public:
    explicit LuaCallReader(LuaTokenizer position);

    bool is_a_call() const { return is_call; }
    bool next_argument(LuaArgumentText& argument_out);

private:
    LuaTokenizer tokenizer;
    LuaToken next_token;
    bool is_call        = false;
    bool only_a_string  = false; // Written without parentheses, e.g. cmd "gyro.reset"
    bool call_has_ended = false;
};

#endif
