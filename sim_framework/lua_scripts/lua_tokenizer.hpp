#ifndef LUA_TOKENIZER_HPP
#define LUA_TOKENIZER_HPP

// Splits a script's text into words, numbers, strings and symbols, skipping comments, so
// LuaScript can find the commands it sends before the sim runs. It is only used on text
// Lua has already accepted, so it never has to handle a syntax error.

#include <cstddef>
#include <string>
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
    char first_of_pair   = '\0'; // Lua counts \r\n and \n\r as one new line
};

// Goes through the words of a script one at a time, and knows what each one is used for
class LuaWordReader {
public:
    explicit LuaWordReader(std::string_view script_text) : tokenizer(script_text), following(tokenizer.next()) {}

    bool next(); // False when there are no more words

    const LuaToken& word() const { return current; }
    const LuaToken& token_before() const { return previous; }
    const LuaToken& token_after() const { return following; }
    const LuaTokenizer& text_after() const { return after_current; }

    bool is_field() const { return previous.text == "." || previous.text == ":"; }                    // radio.cmd
    bool is_table_key() const { return following.text == "=" && open_blocks.ends_with('{') == true; } // { cmd = 1 }
    bool is_label() const { return (previous.text == "::" && following.text == "::") || previous.text == "goto"; }
    bool is_local_name() const { return is_new_local; }                                               // local a, cmd
    bool is_in_function() const { return open_blocks.find('f') != std::string::npos; }
    bool is_in_block() const { return open_blocks.find_first_of("fb") != std::string::npos; }
    bool is_called_or_indexed() const;

private:
    void follow_blocks();
    void follow_local_names();

    LuaTokenizer tokenizer;
    LuaTokenizer after_current = tokenizer;
    LuaToken previous;
    LuaToken current;
    LuaToken following;
    std::string open_blocks;       // One of ( [ { for a bracket, f for a function, b for a loop or an if
    bool in_function_name = false; // Between `function` and its parameters
    bool in_local_names   = false; // In the names after `local`
    bool is_new_local     = false;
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
