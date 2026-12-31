#include "lua_tokenizer.hpp"

#include <algorithm>
#include <cctype>

static bool is_word_character(char character) {
    return std::isalnum(static_cast<unsigned char>(character)) != 0 || character == '_';
}

static bool is_digit(char character) {
    return std::isdigit(static_cast<unsigned char>(character)) != 0;
}

char LuaTokenizer::character_at(std::size_t index) const {
    if (index >= text.size()) {
        return '\0';
    }

    return text[index];
}

LuaToken LuaTokenizer::next() {
    skip_spaces_and_comments();

    LuaToken token;
    token.line = line;

    if (position >= text.size()) {
        return token;
    }

    char first      = character_at(position);
    std::size_t end = position + 1;

    if (is_digit(first) == true || (first == '.' && is_digit(character_at(position + 1)) == true)) {
        token.kind = LuaTokenKind::Number;
        end        = find_number_end();
    } else if (is_word_character(first) == true) {
        token.kind = LuaTokenKind::Word;

        while (is_word_character(character_at(end)) == true) {
            end++;
        }
    } else if (first == '"' || first == '\'') {
        token.kind = LuaTokenKind::String;
        end        = find_quoted_string_end();
    } else if (find_long_bracket_end(position) != position) {
        token.kind = LuaTokenKind::String;
        end        = find_long_bracket_end(position);
    } else {
        token.kind = LuaTokenKind::Symbol;

        for (std::string_view symbol : {"::", "..", "...", "=="}) {
            if (text.substr(position).starts_with(symbol) == true) {
                end = position + symbol.size();
            }
        }
    }

    token.text = text.substr(position, end - position);
    move_to(end);

    return token;
}

void LuaTokenizer::skip_spaces_and_comments() {
    while (position < text.size()) {
        bool is_comment = text.substr(position).starts_with("--") == true;

        if (is_comment == true) {
            std::size_t comment_end = find_long_bracket_end(position + 2);

            if (comment_end == position + 2) { // Not --[[, so it ends with its line
                comment_end = std::min(text.find_first_of("\r\n", position), text.size());
            }

            move_to(comment_end);
            continue;
        }

        if (std::isspace(static_cast<unsigned char>(text[position])) == 0) {
            return;
        }

        move_to(position + 1);
    }
}

std::size_t LuaTokenizer::find_number_end() const {
    bool is_hex     = character_at(position + 1) == 'x' || character_at(position + 1) == 'X';
    std::size_t end = position;

    while (is_word_character(character_at(end)) == true || character_at(end) == '.') {
        char character   = static_cast<char>(std::tolower(static_cast<unsigned char>(character_at(end))));
        char after       = character_at(end + 1);
        bool is_exponent = (is_hex == false && character == 'e') || (is_hex == true && character == 'p');

        end++;

        if (is_exponent == true && (after == '+' || after == '-')) {
            end++;
        }
    }

    return end;
}

std::size_t LuaTokenizer::find_quoted_string_end() const {
    char quote      = character_at(position);
    std::size_t end = position + 1;

    while (end < text.size() && text[end] != quote) {
        if (text[end] == '\\') {
            end++; // The next character is escaped
        }

        end++;
    }

    return std::min(end + 1, text.size());
}

std::size_t LuaTokenizer::find_long_bracket_end(std::size_t start) const {
    if (character_at(start) != '[') {
        return start;
    }

    std::size_t level = 0;

    while (character_at(start + 1 + level) == '=') {
        level++;
    }

    if (character_at(start + 1 + level) != '[') {
        return start;
    }

    for (std::size_t i = start + 2 + level; i < text.size(); i++) {
        std::size_t equal_signs = 0;

        while (text[i] == ']' && character_at(i + 1 + equal_signs) == '=') {
            equal_signs++;
        }

        if (text[i] == ']' && equal_signs == level && character_at(i + 1 + level) == ']') {
            return i + 2 + level;
        }
    }

    return text.size();
}

void LuaTokenizer::move_to(std::size_t new_position) {
    for (; position < new_position; position++) {
        char character         = text[position];
        bool is_new_line       = character == '\n' || character == '\r';
        bool is_second_of_pair = is_new_line == true && first_of_pair != '\0' && first_of_pair != character;

        first_of_pair = '\0';

        if (is_new_line == true && is_second_of_pair == false) {
            first_of_pair = character;
            line++;
        }
    }
}

bool LuaWordReader::next() {
    do {
        previous      = current;
        current       = following;
        after_current = tokenizer;
        following     = tokenizer.next();
        follow_blocks();
        follow_local_names();
    } while (current.kind != LuaTokenKind::Word && current.kind != LuaTokenKind::End);

    return current.kind == LuaTokenKind::Word;
}

void LuaWordReader::follow_blocks() {
    std::string_view text = current.text;

    if (text == "function") {
        in_function_name = true;
        open_blocks += 'f';
    } else if (text == "if" || text == "do" || text == "repeat") {
        open_blocks += 'b';
    } else if (text == "(" || text == "[" || text == "{") {
        in_function_name = false;
        open_blocks += text;
    } else if (open_blocks.empty() == false && (text == "end" || text == "until" || text == ")" || text == "]" || text == "}")) {
        open_blocks.pop_back();
    }
}

void LuaWordReader::follow_local_names() {
    std::string_view text = current.text;
    bool is_a_name        = current.kind == LuaTokenKind::Word && text != "function";
    bool is_an_attribute  = text == "<" || text == ">" || previous.text == "<"; // local x <const>

    is_new_local   = is_a_name == true && (previous.text == "local" || (in_local_names == true && previous.text == ","));
    in_local_names = text == "local" || is_new_local == true || (in_local_names == true && (text == "," || is_an_attribute == true));
}

bool LuaWordReader::is_called_or_indexed() const {
    for (std::string_view keyword : {"and", "break", "do", "else", "elseif", "end", "false", "function", "if", "in", "nil", "not", "or", "repeat",
                                     "return", "then", "true", "until", "while"}) {
        if (current.text == keyword) {
            return false;
        }
    }

    bool is_defined_here = is_local_name() == true || is_label() == true || (in_function_name == true && following.text == "(");

    if (is_defined_here == true) {
        return false;
    }

    return following.kind == LuaTokenKind::String || following.text == "(" || following.text == "{" || following.text == "[" ||
           following.text == "." || following.text == ":";
}

LuaCallReader::LuaCallReader(LuaTokenizer position) : tokenizer(position) {
    next_token    = tokenizer.next();
    only_a_string = next_token.kind == LuaTokenKind::String;
    is_call       = only_a_string == true || next_token.text == "(";

    if (is_call == true && only_a_string == false) {
        next_token     = tokenizer.next();
        call_has_ended = next_token.text == ")";
    }
}

bool LuaCallReader::next_argument(LuaArgumentText& argument_out) {
    if (is_call == false || call_has_ended == true) {
        return false;
    }

    if (only_a_string == true) {
        argument_out                = LuaArgumentText();
        argument_out.text           = next_token.text;
        argument_out.is_quoted_name = true;
        call_has_ended              = true;
        return true;
    }

    argument_out = LuaArgumentText();

    LuaToken first_token = next_token;
    LuaToken last_token;
    std::size_t token_count = 0;
    std::size_t open_count  = 0; // Brackets and blocks opened inside the argument
    std::size_t close_count = 0; // Times that all of them were closed again
    bool has_operator       = false;

    while (next_token.kind != LuaTokenKind::End) {
        std::string_view symbol = next_token.text;

        if (next_token.kind == LuaTokenKind::Symbol) {
            bool argument_has_ended = open_count == 0 && (symbol == "," || symbol == ")");

            if (argument_has_ended == true) {
                break;
            }

            bool is_operator = symbol == ".." || symbol == "==" || std::string_view("+-*/%^#&~|<>=").find(symbol) != std::string_view::npos;
            has_operator     = has_operator == true || (is_operator == true && open_count == 0);

            if (symbol == "(" || symbol == "{" || symbol == "[") { open_count++; }
            if (symbol == ")" || symbol == "}" || symbol == "]") {
                open_count--;
                if (open_count == 0) { close_count++; }
            }

            argument_out.is_constant = argument_out.is_constant == true && symbol != "...";
        }

        if (next_token.kind == LuaTokenKind::Word) {
            bool is_value            = symbol == "true" || symbol == "false" || symbol == "nil";
            argument_out.is_constant = argument_out.is_constant == true && is_value == true;

            bool is_operator = symbol == "and" || symbol == "or" || symbol == "not";
            has_operator     = has_operator == true || (is_operator == true && open_count == 0);

            if (symbol == "function" || symbol == "if" || symbol == "do" || symbol == "repeat") { open_count++; }
            if (symbol == "end" || symbol == "until") { open_count--; }
        }

        last_token = next_token;
        next_token = tokenizer.next();
        token_count++;
    }

    if (token_count == 0) { // Only in a script that Lua does not accept
        call_has_ended = true;
        return false;
    }

    const char* text_end = last_token.text.data() + last_token.text.size();
    bool is_a_table      = first_token.text == "{" && last_token.text == "}";
    bool is_in_brackets  = first_token.text == "(" && last_token.text == ")" && close_count == 1; // (f()) is always one value
    bool ends_in_a_call  = last_token.text == ")" || last_token.text == "..." || last_token.text == "}" ||
                           last_token.kind == LuaTokenKind::String;

    argument_out.text           = std::string_view(first_token.text.data(), static_cast<std::size_t>(text_end - first_token.text.data()));
    argument_out.is_quoted_name = token_count == 1 && first_token.kind == LuaTokenKind::String;
    argument_out.may_be_many    = argument_out.is_constant == false && is_a_table == false && is_in_brackets == false &&
                                  has_operator == false && ends_in_a_call == true;

    call_has_ended = next_token.text != ",";
    next_token     = tokenizer.next(); // Past the comma
    return true;
}
