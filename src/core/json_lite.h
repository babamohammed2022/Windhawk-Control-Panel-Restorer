#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace cpl::json {

enum class Type {
    Null,
    Bool,
    Number,
    String,
    Array,
    Object
};

struct Value {
    Type type = Type::Null;
    bool bool_val = false;
    double num_val = 0.0;
    int64_t int_val = 0;
    bool is_int = false;
    std::string str_val;
    std::vector<Value> arr_val;
    std::vector<std::pair<std::string, Value>> obj_val; // preserves key order

    static Value make_null();
    static Value make_bool(bool b);
    static Value make_int(int64_t n);
    static Value make_string(std::string s);
    static Value make_array();
    static Value make_object();

    bool is_null() const { return type == Type::Null; }
    bool is_bool() const { return type == Type::Bool; }
    bool is_number() const { return type == Type::Number; }
    bool is_string() const { return type == Type::String; }
    bool is_array() const { return type == Type::Array; }
    bool is_object() const { return type == Type::Object; }

    const Value* get(const std::string& key) const;
    Value* get_mut(const std::string& key);
    void set(const std::string& key, Value v);

    std::string as_string(const std::string& def = "") const;
    bool as_bool(bool def = false) const;
    int64_t as_int(int64_t def = 0) const;

    std::string dump(bool pretty = false, int indent = 0) const;
};

struct ParseResult {
    bool ok = false;
    Value value;
    std::string error;
    size_t error_offset = 0;
};

ParseResult parse(const std::string& input);

// Extract the last complete JSON object line if stdout contains stray lines.
ParseResult parse_envelope_stdout(const std::string& stdout_utf8);

std::string escape_string(const std::string& s);

} // namespace cpl::json
