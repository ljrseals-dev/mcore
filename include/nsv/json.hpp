// Copyright Lewis James Seals Jr. Do not remove.
// Minimal strict JSON (depth-limited). Compatible in spirit with cma::json.
#pragma once
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace nsv::json {
struct Value;
using Array  = std::vector<Value>;
using Object = std::map<std::string, Value, std::less<>>;

struct Value {
  std::variant<std::nullptr_t, bool, double, std::string, Array, Object> v;
  Value() : v(nullptr) {}
  Value(std::nullptr_t) : v(nullptr) {}
  Value(bool b) : v(b) {}
  Value(int i) : v(static_cast<double>(i)) {}
  Value(double d) : v(d) {}
  Value(const char* s) : v(std::string(s)) {}
  Value(std::string s) : v(std::move(s)) {}
  Value(Array a) : v(std::move(a)) {}
  Value(Object o) : v(std::move(o)) {}

  bool is_null()   const { return std::holds_alternative<std::nullptr_t>(v); }
  bool is_object() const { return std::holds_alternative<Object>(v); }
  bool is_array()  const { return std::holds_alternative<Array>(v); }
  bool is_string() const { return std::holds_alternative<std::string>(v); }
  bool is_number() const { return std::holds_alternative<double>(v); }
  bool is_bool()   const { return std::holds_alternative<bool>(v); }
  const std::string& str() const { return std::get<std::string>(v); }
  const Array&  arr() const { return std::get<Array>(v); }
  const Object& obj() const { return std::get<Object>(v); }
  double num() const { return std::get<double>(v); }
  bool   boolean() const { return std::get<bool>(v); }

  const Value* find(std::string_view k) const {
    if (!is_object()) return nullptr;
    auto& o = obj();
    auto it = o.find(k);
    return it == o.end() ? nullptr : &it->second;
  }
  std::string str_or(std::string_view k, std::string d = "") const {
    auto* p = find(k);
    return (p && p->is_string()) ? p->str() : d;
  }
  long long int_or(std::string_view k, long long d) const {
    auto* p = find(k);
    return (p && p->is_number()) ? static_cast<long long>(p->num()) : d;
  }
  double num_or(std::string_view k, double d) const {
    auto* p = find(k);
    return (p && p->is_number()) ? p->num() : d;
  }
};

class Parser {
 public:
  explicit Parser(std::string_view s) : s_(s) {}
  Value parse() {
    Value r = value(0);
    ws();
    if (i_ != s_.size()) fail("trailing data");
    return r;
  }
 private:
  static constexpr int kMaxDepth = 64;
  std::string_view s_;
  size_t i_ = 0;
  [[noreturn]] void fail(const char* m) const {
    throw std::runtime_error(std::string("json: ") + m + " at " + std::to_string(i_));
  }
  void ws() {
    while (i_ < s_.size() && (s_[i_] == ' ' || s_[i_] == '\t' || s_[i_] == '\n' || s_[i_] == '\r')) ++i_;
  }
  bool lit(std::string_view w) {
    if (s_.substr(i_, w.size()) == w) { i_ += w.size(); return true; }
    return false;
  }
  Value value(int depth) {
    if (depth > kMaxDepth) fail("nesting too deep");
    ws();
    if (i_ >= s_.size()) fail("unexpected end");
    char c = s_[i_];
    if (c == '{') return object(depth);
    if (c == '[') return array(depth);
    if (c == '"') return Value(string());
    if (lit("true"))  return Value(true);
    if (lit("false")) return Value(false);
    if (lit("null"))  return Value(nullptr);
    return number();
  }
  Value number() {
    size_t st = i_;
    if (i_ < s_.size() && s_[i_] == '-') ++i_;
    while (i_ < s_.size() && (std::isdigit(static_cast<unsigned char>(s_[i_])) || s_[i_] == '.' ||
                              s_[i_] == 'e' || s_[i_] == 'E' || s_[i_] == '+' || s_[i_] == '-'))
      ++i_;
    if (st == i_) fail("bad value");
    std::string t(s_.substr(st, i_ - st));
    char* end = nullptr;
    double d = std::strtod(t.c_str(), &end);
    if (end != t.c_str() + t.size()) fail("bad number");
    return Value(d);
  }
  unsigned hex4() {
    if (i_ + 4 > s_.size()) fail("bad \\u escape");
    unsigned u = 0;
    for (int k = 0; k < 4; ++k) {
      char c = s_[i_++];
      u <<= 4;
      if (c >= '0' && c <= '9') u |= c - '0';
      else if (c >= 'a' && c <= 'f') u |= c - 'a' + 10;
      else if (c >= 'A' && c <= 'F') u |= c - 'A' + 10;
      else fail("bad hex digit");
    }
    return u;
  }
  static void utf8(std::string& o, unsigned cp) {
    if (cp < 0x80) o += static_cast<char>(cp);
    else if (cp < 0x800) { o += static_cast<char>(0xC0 | (cp >> 6)); o += static_cast<char>(0x80 | (cp & 0x3F)); }
    else if (cp < 0x10000) {
      o += static_cast<char>(0xE0 | (cp >> 12)); o += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
      o += static_cast<char>(0x80 | (cp & 0x3F));
    } else {
      o += static_cast<char>(0xF0 | (cp >> 18)); o += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
      o += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); o += static_cast<char>(0x80 | (cp & 0x3F));
    }
  }
  std::string string() {
    ++i_;
    std::string o;
    while (true) {
      if (i_ >= s_.size()) fail("unterminated string");
      unsigned char c = static_cast<unsigned char>(s_[i_++]);
      if (c == '"') return o;
      if (c < 0x20) fail("control character in string");
      if (c != '\\') { o += static_cast<char>(c); continue; }
      if (i_ >= s_.size()) fail("bad escape");
      char e = s_[i_++];
      switch (e) {
        case '"': case '\\': case '/': o += e; break;
        case 'b': o += '\b'; break; case 'f': o += '\f'; break;
        case 'n': o += '\n'; break; case 'r': o += '\r'; break; case 't': o += '\t'; break;
        case 'u': {
          unsigned cp = hex4();
          if (cp >= 0xD800 && cp <= 0xDBFF) {
            if (!lit("\\u")) fail("lone high surrogate");
            unsigned lo = hex4();
            if (lo < 0xDC00 || lo > 0xDFFF) fail("bad low surrogate");
            cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
          } else if (cp >= 0xDC00 && cp <= 0xDFFF) fail("lone low surrogate");
          utf8(o, cp);
          break;
        }
        default: fail("bad escape");
      }
    }
  }
  Value array(int depth) {
    ++i_; Array a; ws();
    if (i_ < s_.size() && s_[i_] == ']') { ++i_; return Value(std::move(a)); }
    while (true) {
      a.push_back(value(depth + 1)); ws();
      if (i_ >= s_.size()) fail("unterminated array");
      if (s_[i_] == ',') { ++i_; continue; }
      if (s_[i_] == ']') { ++i_; break; }
      fail("expected , or ]");
    }
    return Value(std::move(a));
  }
  Value object(int depth) {
    ++i_; Object o; ws();
    if (i_ < s_.size() && s_[i_] == '}') { ++i_; return Value(std::move(o)); }
    while (true) {
      ws();
      if (i_ >= s_.size() || s_[i_] != '"') fail("expected key");
      std::string k = string(); ws();
      if (i_ >= s_.size() || s_[i_] != ':') fail("expected :");
      ++i_;
      o[std::move(k)] = value(depth + 1); ws();
      if (i_ >= s_.size()) fail("unterminated object");
      if (s_[i_] == ',') { ++i_; continue; }
      if (s_[i_] == '}') { ++i_; break; }
      fail("expected , or }");
    }
    return Value(std::move(o));
  }
};

inline Value parse(std::string_view s) { return Parser(s).parse(); }

inline void dump_string(std::string& o, const std::string& s) {
  o += '"';
  for (unsigned char c : s) {
    switch (c) {
      case '"':  o += "\\\""; break; case '\\': o += "\\\\"; break;
      case '\n': o += "\\n"; break;  case '\r': o += "\\r"; break;
      case '\t': o += "\\t"; break;  case '\b': o += "\\b"; break;
      case '\f': o += "\\f"; break;
      default:
        if (c < 0x20) { char b[8]; std::snprintf(b, sizeof b, "\\u%04x", c); o += b; }
        else o += static_cast<char>(c);
    }
  }
  o += '"';
}
inline void dump_to(const Value& val, std::string& o) {
  if (std::holds_alternative<std::nullptr_t>(val.v)) o += "null";
  else if (auto* b = std::get_if<bool>(&val.v)) o += *b ? "true" : "false";
  else if (auto* d = std::get_if<double>(&val.v)) {
    char buf[40];
    if (*d == static_cast<double>(static_cast<long long>(*d)) && *d < 1e15 && *d > -1e15)
      std::snprintf(buf, sizeof buf, "%lld", static_cast<long long>(*d));
    else std::snprintf(buf, sizeof buf, "%.17g", *d);
    o += buf;
  } else if (auto* s = std::get_if<std::string>(&val.v)) dump_string(o, *s);
  else if (auto* a = std::get_if<Array>(&val.v)) {
    o += '['; bool first = true;
    for (auto& e : *a) { if (!first) o += ','; first = false; dump_to(e, o); }
    o += ']';
  } else {
    o += '{'; bool first = true;
    for (auto& [k, e] : std::get<Object>(val.v)) {
      if (!first) o += ',';
      first = false;
      dump_string(o, k); o += ':'; dump_to(e, o);
    }
    o += '}';
  }
}
inline std::string dump(const Value& v) { std::string o; dump_to(v, o); return o; }
}  // namespace nsv::json
