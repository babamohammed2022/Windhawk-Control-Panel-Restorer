#include "json_lite.h"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <sstream>

namespace cpl::json {

Value Value::make_null() { return Value{}; }

Value Value::make_bool(bool b) {
    Value v;
    v.type = Type::Bool;
    v.bool_val = b;
    return v;
}

Value Value::make_int(int64_t n) {
    Value v;
    v.type = Type::Number;
    v.int_val = n;
    v.num_val = static_cast<double>(n);
    v.is_int = true;
    return v;
}

Value Value::make_string(std::string s) {
    Value v;
    v.type = Type::String;
    v.str_val = std::move(s);
    return v;
}

Value Value::make_array() {
    Value v;
    v.type = Type::Array;
    return v;
}

Value Value::make_object() {
    Value v;
    v.type = Type::Object;
    return v;
}

const Value* Value::get(const std::string& key) const {
    if (type != Type::Object) return nullptr;
    for (const auto& kv : obj_val) {
        if (kv.first == key) return &kv.second;
    }
    return nullptr;
}

Value* Value::get_mut(const std::string& key) {
    if (type != Type::Object) return nullptr;
    for (auto& kv : obj_val) {
        if (kv.first == key) return &kv.second;
    }
    return nullptr;
}

void Value::set(const std::string& key, Value v) {
    if (type != Type::Object) {
        type = Type::Object;
        obj_val.clear();
    }
    for (auto& kv : obj_val) {
        if (kv.first == key) {
            kv.second = std::move(v);
            return;
        }
    }
    obj_val.emplace_back(key, std::move(v));
}

std::string Value::as_string(const std::string& def) const {
    return type == Type::String ? str_val : def;
}

bool Value::as_bool(bool def) const {
    return type == Type::Bool ? bool_val : def;
}

int64_t Value::as_int(int64_t def) const {
    if (type != Type::Number) return def;
    if (is_int) return int_val;
    return static_cast<int64_t>(num_val);
}

std::string escape_string(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 4);
    out.push_back('"');
    for (unsigned char c : s) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned>(c));
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
                break;
        }
    }
    out.push_back('"');
    return out;
}

std::string Value::dump(bool pretty, int indent) const {
    auto pad = [](int n) { return std::string(static_cast<size_t>(n), ' '); };
    switch (type) {
        case Type::Null:
            return "null";
        case Type::Bool:
            return bool_val ? "true" : "false";
        case Type::Number:
            if (is_int) {
                return std::to_string(int_val);
            } else {
                char buf[64];
                std::snprintf(buf, sizeof(buf), "%.15g", num_val);
                return buf;
            }
        case Type::String:
            return escape_string(str_val);
        case Type::Array: {
            if (arr_val.empty()) return "[]";
            std::string out = "[";
            for (size_t i = 0; i < arr_val.size(); ++i) {
                if (i > 0) out += ",";
                if (pretty) out += "\n" + pad(indent + 2);
                out += arr_val[i].dump(pretty, indent + 2);
            }
            if (pretty) out += "\n" + pad(indent);
            out += "]";
            return out;
        }
        case Type::Object: {
            if (obj_val.empty()) return "{}";
            std::string out = "{";
            for (size_t i = 0; i < obj_val.size(); ++i) {
                if (i > 0) out += ",";
                if (pretty) out += "\n" + pad(indent + 2);
                out += escape_string(obj_val[i].first);
                out += pretty ? ": " : ":";
                out += obj_val[i].second.dump(pretty, indent + 2);
            }
            if (pretty) out += "\n" + pad(indent);
            out += "}";
            return out;
        }
    }
    return "null";
}

namespace {

constexpr int kMaxDepth = 128;

void append_utf8(std::string& out, uint32_t cp) {
    if (cp <= 0x7F) {
        out.push_back(static_cast<char>(cp));
    } else if (cp <= 0x7FF) {
        out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp <= 0xFFFF) {
        out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp <= 0x10FFFF) {
        out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
        out += "\xEF\xBF\xBD";
    }
}

class Parser {
public:
    explicit Parser(const std::string& s) : s_(s) {
        // Strip optional UTF-8 BOM
        if (s_.size() >= 3 &&
            static_cast<unsigned char>(s_[0]) == 0xEF &&
            static_cast<unsigned char>(s_[1]) == 0xBB &&
            static_cast<unsigned char>(s_[2]) == 0xBF) {
            pos_ = 3;
        }
    }

    ParseResult run() {
        skip_ws();
        Value v;
        if (!parse_value(v, 0)) {
            return {false, Value::make_null(), err_, pos_};
        }
        skip_ws();
        if (pos_ != s_.size()) {
            return {false, Value::make_null(), "Unexpected trailing characters", pos_};
        }
        return {true, std::move(v), "", 0};
    }

private:
    const std::string& s_;
    size_t pos_ = 0;
    std::string err_;

    bool fail(const std::string& msg) {
        if (err_.empty()) err_ = msg;
        return false;
    }

    void skip_ws() {
        while (pos_ < s_.size()) {
            char c = s_[pos_];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                ++pos_;
            } else {
                break;
            }
        }
    }

    bool parse_value(Value& out, int depth) {
        if (depth > kMaxDepth) return fail("Maximum JSON nesting depth exceeded");
        skip_ws();
        if (pos_ >= s_.size()) return fail("Unexpected end of input");
        char c = s_[pos_];
        if (c == '{') return parse_object(out, depth + 1);
        if (c == '[') return parse_array(out, depth + 1);
        if (c == '"') {
            std::string str;
            if (!parse_string(str)) return false;
            out = Value::make_string(std::move(str));
            return true;
        }
        if (c == 't') return parse_literal("true", Value::make_bool(true), out);
        if (c == 'f') return parse_literal("false", Value::make_bool(false), out);
        if (c == 'n') return parse_literal("null", Value::make_null(), out);
        if (c == '-' || (c >= '0' && c <= '9')) return parse_number(out);
        return fail(std::string("Unexpected character '") + c + "'");
    }

    bool parse_literal(const char* lit, Value val, Value& out) {
        size_t i = 0;
        while (lit[i] != '\0') {
            if (pos_ + i >= s_.size() || s_[pos_ + i] != lit[i]) {
                return fail(std::string("Expected ") + lit);
            }
            ++i;
        }
        pos_ += i;
        out = std::move(val);
        return true;
    }

    bool parse_hex4(uint32_t& out) {
        if (pos_ + 4 > s_.size()) return fail("Incomplete \\uXXXX escape");
        out = 0;
        for (int i = 0; i < 4; ++i) {
            char c = s_[pos_++];
            out <<= 4;
            if (c >= '0' && c <= '9') out |= static_cast<uint32_t>(c - '0');
            else if (c >= 'a' && c <= 'f') out |= static_cast<uint32_t>(10 + c - 'a');
            else if (c >= 'A' && c <= 'F') out |= static_cast<uint32_t>(10 + c - 'A');
            else return fail("Invalid hex digit in \\uXXXX escape");
        }
        return true;
    }

    bool parse_string(std::string& out) {
        if (pos_ >= s_.size() || s_[pos_] != '"') return fail("Expected '\"'");
        ++pos_;
        out.clear();
        while (pos_ < s_.size()) {
            unsigned char c = static_cast<unsigned char>(s_[pos_++]);
            if (c == '"') return true;
            if (c < 0x20) return fail("Unescaped control character in string");
            if (c == '\\') {
                if (pos_ >= s_.size()) return fail("Unterminated escape sequence");
                char e = s_[pos_++];
                switch (e) {
                    case '"':  out.push_back('"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/':  out.push_back('/'); break;
                    case 'b':  out.push_back('\b'); break;
                    case 'f':  out.push_back('\f'); break;
                    case 'n':  out.push_back('\n'); break;
                    case 'r':  out.push_back('\r'); break;
                    case 't':  out.push_back('\t'); break;
                    case 'u': {
                        uint32_t u1 = 0;
                        if (!parse_hex4(u1)) return false;
                        if (u1 >= 0xD800 && u1 <= 0xDBFF) {
                            if (pos_ + 2 <= s_.size() && s_[pos_] == '\\' && s_[pos_ + 1] == 'u') {
                                pos_ += 2;
                                uint32_t u2 = 0;
                                if (!parse_hex4(u2)) return false;
                                if (u2 >= 0xDC00 && u2 <= 0xDFFF) {
                                    uint32_t cp = 0x10000 + (((u1 - 0xD800) << 10) | (u2 - 0xDC00));
                                    append_utf8(out, cp);
                                } else {
                                    return fail("Invalid low surrogate in \\u escape");
                                }
                            } else {
                                return fail("Missing low surrogate in \\u escape");
                            }
                        } else if (u1 >= 0xDC00 && u1 <= 0xDFFF) {
                            return fail("Unpaired low surrogate in \\u escape");
                        } else {
                            append_utf8(out, u1);
                        }
                        break;
                    }
                    default:
                        return fail("Invalid escape sequence");
                }
            } else {
                out.push_back(static_cast<char>(c));
            }
        }
        return fail("Unterminated string");
    }

    bool parse_number(Value& out) {
        size_t start = pos_;
        if (s_[pos_] == '-') ++pos_;
        if (pos_ >= s_.size()) return fail("Invalid number");
        if (s_[pos_] == '0') {
            ++pos_;
            if (pos_ < s_.size() && s_[pos_] >= '0' && s_[pos_] <= '9') {
                return fail("Leading zeros not allowed in JSON numbers");
            }
        } else if (s_[pos_] >= '1' && s_[pos_] <= '9') {
            while (pos_ < s_.size() && s_[pos_] >= '0' && s_[pos_] <= '9') ++pos_;
        } else {
            return fail("Expected digit in number");
        }
        bool is_float = false;
        if (pos_ < s_.size() && s_[pos_] == '.') {
            is_float = true;
            ++pos_;
            if (pos_ >= s_.size() || s_[pos_] < '0' || s_[pos_] > '9') {
                return fail("Expected fractional digit");
            }
            while (pos_ < s_.size() && s_[pos_] >= '0' && s_[pos_] <= '9') ++pos_;
        }
        if (pos_ < s_.size() && (s_[pos_] == 'e' || s_[pos_] == 'E')) {
            is_float = true;
            ++pos_;
            if (pos_ < s_.size() && (s_[pos_] == '+' || s_[pos_] == '-')) ++pos_;
            if (pos_ >= s_.size() || s_[pos_] < '0' || s_[pos_] > '9') {
                return fail("Expected exponent digit");
            }
            while (pos_ < s_.size() && s_[pos_] >= '0' && s_[pos_] <= '9') ++pos_;
        }
        std::string token = s_.substr(start, pos_ - start);
        out = Value{};
        out.type = Type::Number;
        if (!is_float) {
            char* endp = nullptr;
            errno = 0;
            long long iv = std::strtoll(token.c_str(), &endp, 10);
            if (errno == 0 && endp == token.c_str() + token.size()) {
                out.is_int = true;
                out.int_val = static_cast<int64_t>(iv);
                out.num_val = static_cast<double>(iv);
                return true;
            }
        }
        char* endp = nullptr;
        errno = 0;
        double dv = std::strtod(token.c_str(), &endp);
        if (endp != token.c_str() + token.size() || !std::isfinite(dv)) {
            return fail("Numeric overflow or invalid float");
        }
        out.is_int = false;
        out.num_val = dv;
        return true;
    }

    bool parse_array(Value& out, int depth) {
        ++pos_; // '['
        out = Value::make_array();
        skip_ws();
        if (pos_ < s_.size() && s_[pos_] == ']') {
            ++pos_;
            return true;
        }
        while (pos_ < s_.size()) {
            Value elem;
            if (!parse_value(elem, depth)) return false;
            out.arr_val.push_back(std::move(elem));
            skip_ws();
            if (pos_ >= s_.size()) return fail("Unterminated array");
            if (s_[pos_] == ']') {
                ++pos_;
                return true;
            }
            if (s_[pos_] != ',') return fail("Expected ',' or ']' in array");
            ++pos_;
        }
        return fail("Unterminated array");
    }

    bool parse_object(Value& out, int depth) {
        ++pos_; // '{'
        out = Value::make_object();
        skip_ws();
        if (pos_ < s_.size() && s_[pos_] == '}') {
            ++pos_;
            return true;
        }
        while (pos_ < s_.size()) {
            skip_ws();
            std::string key;
            if (!parse_string(key)) return false;
            skip_ws();
            if (pos_ >= s_.size() || s_[pos_] != ':') return fail("Expected ':' after object key");
            ++pos_;
            Value val;
            if (!parse_value(val, depth)) return false;
            out.set(key, std::move(val));
            skip_ws();
            if (pos_ >= s_.size()) return fail("Unterminated object");
            if (s_[pos_] == '}') {
                ++pos_;
                return true;
            }
            if (s_[pos_] != ',') return fail("Expected ',' or '}' in object");
            ++pos_;
        }
        return fail("Unterminated object");
    }
};

} // namespace

ParseResult parse(const std::string& input) {
    return Parser(input).run();
}

ParseResult parse_envelope_stdout(const std::string& stdout_utf8) {
    // Fast path: whole stdout is a single JSON object.
    auto direct = parse(stdout_utf8);
    if (direct.ok && direct.value.is_object()) {
        return direct;
    }
    // Scan trailing non-empty lines (e.g., if a wrapper emitted a notice before the JSON envelope).
    std::vector<std::string> lines;
    std::istringstream iss(stdout_utf8);
    std::string line;
    while (std::getline(iss, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t')) {
            line.pop_back();
        }
        size_t first = line.find_first_not_of(" \t");
        if (first != std::string::npos) {
            lines.push_back(line.substr(first));
        }
    }
    for (auto it = lines.rbegin(); it != lines.rend(); ++it) {
        if (!it->empty() && (*it)[0] == '{') {
            auto res = parse(*it);
            if (res.ok && res.value.is_object()) {
                return res;
            }
        }
    }
    return direct;
}

} // namespace cpl::json
