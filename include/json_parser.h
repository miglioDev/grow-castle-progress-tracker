#ifndef JSON_PARSER_H
#define JSON_PARSER_H

// minimal strict json reader, numbers keep their original text.

#include <cctype>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace gcpt_json {

enum class JsonType {
    Null,
    Boolean,
    Number,
    String,
    Array,
    Object
};

struct JsonValue {
    JsonType type = JsonType::Null;
    bool boolean = false;
    std::string text;
    std::vector<JsonValue> array;
    std::map<std::string, JsonValue> object;
};

inline void append_utf8(std::string &output, unsigned int codepoint)
{
    if (codepoint <= 0x7f) {
        output.push_back(static_cast<char>(codepoint));
    } else if (codepoint <= 0x7ff) {
        output.push_back(static_cast<char>(0xc0 | (codepoint >> 6)));
        output.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
    } else if (codepoint <= 0xffff) {
        output.push_back(static_cast<char>(0xe0 | (codepoint >> 12)));
        output.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f)));
        output.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
    } else {
        output.push_back(static_cast<char>(0xf0 | (codepoint >> 18)));
        output.push_back(static_cast<char>(0x80 | ((codepoint >> 12) & 0x3f)));
        output.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f)));
        output.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
    }
}

class JsonParser {
public:
    explicit JsonParser(const std::string &input) : input_(input) {}

    bool parse(JsonValue &value, std::string &error)
    {
        skip_whitespace();
        if (!parse_value(value, 0, error)) {
            return false;
        }
        skip_whitespace();
        if (position_ != input_.size()) {
            error = "Unexpected characters after the JSON value.";
            return false;
        }
        return true;
    }

private:
    bool parse_value(JsonValue &value, int depth, std::string &error)
    {
        if (depth > 64 || position_ >= input_.size()) {
            error = "JSON is incomplete or nested too deeply.";
            return false;
        }
        const char current = input_[position_];
        if (current == '{') {
            return parse_object(value, depth, error);
        }
        if (current == '[') {
            return parse_array(value, depth, error);
        }
        if (current == '"') {
            value.type = JsonType::String;
            return parse_string(value.text, error);
        }
        if (current == 't' && consume_literal("true")) {
            value.type = JsonType::Boolean;
            value.boolean = true;
            return true;
        }
        if (current == 'f' && consume_literal("false")) {
            value.type = JsonType::Boolean;
            value.boolean = false;
            return true;
        }
        if (current == 'n' && consume_literal("null")) {
            value.type = JsonType::Null;
            return true;
        }
        return parse_number(value, error);
    }

    bool parse_object(JsonValue &value, int depth, std::string &error)
    {
        value.type = JsonType::Object;
        ++position_;
        skip_whitespace();
        if (consume('}')) {
            return true;
        }
        for (;;) {
            skip_whitespace();
            std::string key;
            if (!parse_string(key, error)) {
                error = "An object key is not a valid JSON string.";
                return false;
            }
            skip_whitespace();
            if (!consume(':')) {
                error = "An object key is missing its value.";
                return false;
            }
            skip_whitespace();
            JsonValue child;
            if (!parse_value(child, depth + 1, error)) {
                return false;
            }
            if (!value.object.emplace(key, std::move(child)).second) {
                error = "The JSON object contains a duplicate key.";
                return false;
            }
            skip_whitespace();
            if (consume('}')) {
                return true;
            }
            if (!consume(',')) {
                error = "The JSON object is not properly terminated.";
                return false;
            }
        }
    }

    bool parse_array(JsonValue &value, int depth, std::string &error)
    {
        value.type = JsonType::Array;
        ++position_;
        skip_whitespace();
        if (consume(']')) {
            return true;
        }
        for (;;) {
            skip_whitespace();
            JsonValue child;
            if (!parse_value(child, depth + 1, error)) {
                return false;
            }
            value.array.push_back(std::move(child));
            skip_whitespace();
            if (consume(']')) {
                return true;
            }
            if (!consume(',')) {
                error = "The JSON array is not properly terminated.";
                return false;
            }
        }
    }

    bool parse_string(std::string &output, std::string &error)
    {
        if (!consume('"')) {
            error = "Expected a JSON string.";
            return false;
        }
        output.clear();
        while (position_ < input_.size()) {
            const unsigned char current = static_cast<unsigned char>(input_[position_++]);
            if (current == '"') {
                return true;
            }
            if (current < 0x20) {
                error = "A JSON string contains an unescaped control character.";
                return false;
            }
            if (current != '\\') {
                output.push_back(static_cast<char>(current));
                continue;
            }
            if (position_ >= input_.size()) {
                error = "A JSON string ends with an incomplete escape.";
                return false;
            }
            const char escape = input_[position_++];
            switch (escape) {
            case '"': output.push_back('"'); break;
            case '\\': output.push_back('\\'); break;
            case '/': output.push_back('/'); break;
            case 'b': output.push_back('\b'); break;
            case 'f': output.push_back('\f'); break;
            case 'n': output.push_back('\n'); break;
            case 'r': output.push_back('\r'); break;
            case 't': output.push_back('\t'); break;
            case 'u': {
                unsigned int codepoint = 0;
                if (!parse_hex_quad(codepoint)) {
                    error = "A JSON string contains an invalid Unicode escape.";
                    return false;
                }
                if (codepoint >= 0xd800 && codepoint <= 0xdbff) {
                    if (position_ + 2 > input_.size()
                        || input_[position_] != '\\' || input_[position_ + 1] != 'u') {
                        error = "A JSON string contains an incomplete surrogate pair.";
                        return false;
                    }
                    position_ += 2;
                    unsigned int low = 0;
                    if (!parse_hex_quad(low) || low < 0xdc00 || low > 0xdfff) {
                        error = "A JSON string contains an invalid surrogate pair.";
                        return false;
                    }
                    codepoint = 0x10000 + ((codepoint - 0xd800) << 10) + (low - 0xdc00);
                } else if (codepoint >= 0xdc00 && codepoint <= 0xdfff) {
                    error = "A JSON string contains an unpaired low surrogate.";
                    return false;
                }
                append_utf8(output, codepoint);
                break;
            }
            default:
                error = "A JSON string contains an invalid escape.";
                return false;
            }
        }
        error = "A JSON string is not terminated.";
        return false;
    }

    bool parse_hex_quad(unsigned int &value)
    {
        if (position_ + 4 > input_.size()) {
            return false;
        }
        value = 0;
        for (int index = 0; index < 4; ++index) {
            const char digit = input_[position_++];
            value <<= 4;
            if (digit >= '0' && digit <= '9') {
                value |= static_cast<unsigned int>(digit - '0');
            } else if (digit >= 'a' && digit <= 'f') {
                value |= static_cast<unsigned int>(digit - 'a' + 10);
            } else if (digit >= 'A' && digit <= 'F') {
                value |= static_cast<unsigned int>(digit - 'A' + 10);
            } else {
                return false;
            }
        }
        return true;
    }

    bool parse_number(JsonValue &value, std::string &error)
    {
        const size_t start = position_;
        if (position_ < input_.size() && input_[position_] == '-') {
            ++position_;
        }
        if (position_ >= input_.size()) {
            error = "A JSON number is incomplete.";
            return false;
        }
        if (input_[position_] == '0') {
            ++position_;
            if (position_ < input_.size() && std::isdigit(static_cast<unsigned char>(input_[position_]))) {
                error = "A JSON number has a leading zero.";
                return false;
            }
        } else if (input_[position_] >= '1' && input_[position_] <= '9') {
            while (position_ < input_.size()
                && std::isdigit(static_cast<unsigned char>(input_[position_]))) {
                ++position_;
            }
        } else {
            error = "Expected a JSON value.";
            return false;
        }
        if (position_ < input_.size() && input_[position_] == '.') {
            ++position_;
            const size_t fraction_start = position_;
            while (position_ < input_.size()
                && std::isdigit(static_cast<unsigned char>(input_[position_]))) {
                ++position_;
            }
            if (fraction_start == position_) {
                error = "A JSON number has an incomplete fraction.";
                return false;
            }
        }
        if (position_ < input_.size() && (input_[position_] == 'e' || input_[position_] == 'E')) {
            ++position_;
            if (position_ < input_.size() && (input_[position_] == '+' || input_[position_] == '-')) {
                ++position_;
            }
            const size_t exponent_start = position_;
            while (position_ < input_.size()
                && std::isdigit(static_cast<unsigned char>(input_[position_]))) {
                ++position_;
            }
            if (exponent_start == position_) {
                error = "A JSON number has an incomplete exponent.";
                return false;
            }
        }
        value.type = JsonType::Number;
        value.text = input_.substr(start, position_ - start);
        return true;
    }

    bool consume_literal(const char *literal)
    {
        const size_t length = std::strlen(literal);
        if (input_.compare(position_, length, literal) != 0) {
            return false;
        }
        position_ += length;
        return true;
    }

    bool consume(char expected)
    {
        if (position_ < input_.size() && input_[position_] == expected) {
            ++position_;
            return true;
        }
        return false;
    }

    void skip_whitespace()
    {
        while (position_ < input_.size()
            && (input_[position_] == ' ' || input_[position_] == '\t'
                || input_[position_] == '\r' || input_[position_] == '\n')) {
            ++position_;
        }
    }

    const std::string &input_;
    size_t position_ = 0;
};

}

#endif
