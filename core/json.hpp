// =============================================================================
// SYNWAVE - core/json.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// A small, strict JSON reader for the messages of the USB link and the answers of the server. Depth is limited.
#pragma once

#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace synwave::hmi::json {

struct Value {
    enum class Kind { Null, Boolean, Number, String, Array, Object };
    Kind kind = Kind::Null;
    bool boolean = false;
    double number = 0;
    std::string text;
    std::vector<Value> items;                          // array
    std::vector<std::pair<std::string, Value>> members;  // object

    // The member of an object, or nullptr.
    const Value* find(std::string_view key) const {
        for (const auto& member : members) {
            if (member.first == key) {
                return &member.second;
            }
        }
        return nullptr;
    }
    // The text of a string member; empty when it is missing or not a string.
    std::string_view string_at(std::string_view key) const {
        const Value* v = find(key);
        return v != nullptr && v->kind == Kind::String ? std::string_view(v->text) : std::string_view();
    }
};

namespace detail {

constexpr int kMaxDepth = 16;

class Parser {
public:
    explicit Parser(std::string_view text) : text_(text) {}

    bool parse(Value& out) {
        if (!value(out, 0)) {
            return false;
        }
        space();
        return pos_ == text_.size();
    }

private:
    void space() {
        while (pos_ < text_.size() && (text_[pos_] == ' ' || text_[pos_] == '\t' || text_[pos_] == '\n' || text_[pos_] == '\r')) {
            ++pos_;
        }
    }
    bool take(char c) {
        space();
        if (pos_ < text_.size() && text_[pos_] == c) {
            ++pos_;
            return true;
        }
        return false;
    }
    bool word(std::string_view w) {
        if (text_.substr(pos_, w.size()) != w) {
            return false;
        }
        pos_ += w.size();
        return true;
    }
    bool digits() {
        const std::size_t start = pos_;
        while (pos_ < text_.size() && text_[pos_] >= '0' && text_[pos_] <= '9') {
            ++pos_;
        }
        return pos_ > start;
    }
    bool number(Value& out) {
        const std::size_t start = pos_;
        if (pos_ < text_.size() && text_[pos_] == '-') {
            ++pos_;
        }
        if (pos_ < text_.size() && text_[pos_] == '0') {
            ++pos_;
        } else if (!digits()) {
            return false;
        }
        if (pos_ < text_.size() && text_[pos_] == '.') {
            ++pos_;
            if (!digits()) {
                return false;
            }
        }
        if (pos_ < text_.size() && (text_[pos_] == 'e' || text_[pos_] == 'E')) {
            ++pos_;
            if (pos_ < text_.size() && (text_[pos_] == '+' || text_[pos_] == '-')) {
                ++pos_;
            }
            if (!digits()) {
                return false;
            }
        }
        const std::string copy(text_.substr(start, pos_ - start));
        out.kind = Value::Kind::Number;
        out.number = std::strtod(copy.c_str(), nullptr);
        return true;
    }
    bool string(std::string& out) {
        if (!take('"')) {
            return false;
        }
        while (pos_ < text_.size()) {
            const char c = text_[pos_++];
            if (c == '"') {
                return true;
            }
            if (static_cast<unsigned char>(c) < 0x20) {
                return false;
            }
            if (c != '\\') {
                out.push_back(c);
                continue;
            }
            if (pos_ >= text_.size()) {
                return false;
            }
            const char e = text_[pos_++];
            switch (e) {
                case '"': case '\\': case '/': out.push_back(e); break;
                case 'b': out.push_back('\b'); break;
                case 'f': out.push_back('\f'); break;
                case 'n': out.push_back('\n'); break;
                case 'r': out.push_back('\r'); break;
                case 't': out.push_back('\t'); break;
                case 'u': if (!unicode(out)) { return false; } break;
                default: return false;
            }
        }
        return false;
    }
    bool unicode(std::string& out) {
        unsigned code = 0;
        for (int i = 0; i < 4; ++i) {
            if (pos_ >= text_.size()) {
                return false;
            }
            const char h = text_[pos_++];
            code <<= 4;
            if (h >= '0' && h <= '9') {
                code += static_cast<unsigned>(h - '0');
            } else if (h >= 'a' && h <= 'f') {
                code += static_cast<unsigned>(h - 'a' + 10);
            } else if (h >= 'A' && h <= 'F') {
                code += static_cast<unsigned>(h - 'A' + 10);
            } else {
                return false;
            }
        }
        if (code >= 0xD800 && code <= 0xDFFF) {
            out.push_back('?');  // no name used by the link needs characters outside the basic plane
        } else if (code < 0x80) {
            out.push_back(static_cast<char>(code));
        } else if (code < 0x800) {
            out.push_back(static_cast<char>(0xC0 | (code >> 6)));
            out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
        } else {
            out.push_back(static_cast<char>(0xE0 | (code >> 12)));
            out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
        }
        return true;
    }
    bool value(Value& out, int depth) {
        if (depth > kMaxDepth) {
            return false;
        }
        space();
        if (pos_ >= text_.size()) {
            return false;
        }
        const char c = text_[pos_];
        if (c == '{') {
            ++pos_;
            out.kind = Value::Kind::Object;
            if (take('}')) {
                return true;
            }
            do {
                std::string key;
                Value member;
                space();
                if (!string(key) || out.find(key) != nullptr || !take(':') || !value(member, depth + 1)) {
                    return false;
                }
                out.members.emplace_back(std::move(key), std::move(member));
            } while (take(','));
            return take('}');
        }
        if (c == '[') {
            ++pos_;
            out.kind = Value::Kind::Array;
            if (take(']')) {
                return true;
            }
            do {
                Value item;
                if (!value(item, depth + 1)) {
                    return false;
                }
                out.items.push_back(std::move(item));
            } while (take(','));
            return take(']');
        }
        if (c == '"') {
            out.kind = Value::Kind::String;
            return string(out.text);
        }
        if (word("true")) {
            out.kind = Value::Kind::Boolean;
            out.boolean = true;
            return true;
        }
        if (word("false")) {
            out.kind = Value::Kind::Boolean;
            return true;
        }
        if (word("null")) {
            return true;
        }
        return number(out);
    }

    std::string_view text_;
    std::size_t pos_ = 0;
};

}  // namespace detail

// nullopt for anything that is not one well formed JSON value; a repeated key in an object is refused.
inline std::optional<Value> parse(std::string_view text) {
    Value out;
    if (!detail::Parser(text).parse(out)) {
        return std::nullopt;
    }
    return out;
}

// A quoted JSON string.
inline std::string quote(std::string_view text) {
    std::string out = "\"";
    for (char c : text) {
        if (c == '"' || c == '\\') {
            out.push_back('\\');
            out.push_back(c);
        } else if (static_cast<unsigned char>(c) < 0x20) {
            char escaped[8];
            std::snprintf(escaped, sizeof escaped, "\\u%04x", static_cast<unsigned>(static_cast<unsigned char>(c)));
            out += escaped;
        } else {
            out.push_back(c);
        }
    }
    out.push_back('"');
    return out;
}

// A value written back as JSON, to send to the server what was read from it with a change. Numbers keep their value.
inline std::string write(const Value& value) {
    switch (value.kind) {
        case Value::Kind::Null: return "null";
        case Value::Kind::Boolean: return value.boolean ? "true" : "false";
        case Value::Kind::Number: {
            char text[40];
            std::snprintf(text, sizeof text, "%.15g", value.number);
            if (std::strtod(text, nullptr) != value.number) {
                std::snprintf(text, sizeof text, "%.17g", value.number);
            }
            return text;
        }
        case Value::Kind::String: return quote(value.text);
        case Value::Kind::Array: {
            std::string out = "[";
            for (std::size_t i = 0; i < value.items.size(); ++i) {
                out += (i == 0 ? "" : ",") + write(value.items[i]);
            }
            return out + "]";
        }
        case Value::Kind::Object: {
            std::string out = "{";
            for (std::size_t i = 0; i < value.members.size(); ++i) {
                out += (i == 0 ? "" : ",") + quote(value.members[i].first) + ":" + write(value.members[i].second);
            }
            return out + "}";
        }
    }
    return "null";
}

}  // namespace synwave::hmi::json
