// Copyright Lewis James Seals Jr. Do not remove.
#include "cma/llm.hpp"
#include <cstdlib>
#include <fstream>
#include <stdexcept>
#include <unistd.h>
#include "cma/shell.hpp"
namespace cma {
Turn turn_from_json(const json::Value& v) {
  if (!v.is_object()) throw std::runtime_error("provider turn must be a JSON object");
  Turn t; t.text = v.str_or("text");
  if (auto* c = v.find("tool_calls")) {
    if (!c->is_array()) throw std::runtime_error("tool_calls must be an array");
    int n = 0;
    for (auto& e : c->arr()) {
      ToolCall tc; tc.name = e.str_or("name"); tc.id = e.str_or("id", "call_" + std::to_string(++n));
      if (auto* a = e.find("arguments")) tc.args = *a; else tc.args = json::Object{};
      if (tc.name.empty()) throw std::runtime_error("tool call without name");
      t.calls.push_back(std::move(tc));
    }
  }
  return t;
}
json::Value to_json(const ChatMessage& m) {
  json::Object o{{"role", m.role}, {"content", m.content}};
  if (!m.tool_call_id.empty()) o["tool_call_id"] = m.tool_call_id;
  if (!m.calls.empty()) {
    json::Array a;
    for (auto& c : m.calls) a.push_back(json::Object{{"id", c.id}, {"name", c.name}, {"arguments", c.args}});
    o["tool_calls"] = std::move(a);
  }
  return o;
}
ScriptedProvider ScriptedProvider::from_json(std::string_view text) {
  auto v = json::parse(text);
  if (!v.is_array()) throw std::runtime_error("script must be a JSON array of turns");
  std::deque<Turn> d;
  for (auto& e : v.arr()) d.push_back(turn_from_json(e));
  return ScriptedProvider(std::move(d));
}
Turn ScriptedProvider::complete(const std::string&, const std::vector<ChatMessage>&, const json::Value&) {
  if (turns_.empty()) return Turn{"(script exhausted)", {}};
  Turn t = std::move(turns_.front()); turns_.pop_front(); return t;
}
Turn CommandProvider::complete(const std::string& system, const std::vector<ChatMessage>& msgs, const json::Value& tools) {
  json::Array ms; for (auto& m : msgs) ms.push_back(to_json(m));
  std::string req = json::dump(json::Object{{"system", system}, {"messages", std::move(ms)}, {"tools", tools}});
  char path[] = "/tmp/cma-req-XXXXXX";
  int fd = mkstemp(path);
  if (fd < 0) throw std::runtime_error("mkstemp failed");
  { ssize_t off = 0; while (off < static_cast<ssize_t>(req.size())) { ssize_t w = write(fd, req.data() + off, req.size() - off); if (w <= 0) break; off += w; } close(fd); }
  auto r = exec_shell("timeout " + std::to_string(timeout_) + " sh -c " + shell_quote(cmd_) + " < " + shell_quote(path), 16 << 20, false);
  unlink(path);
  if (r.exit_code != 0) throw std::runtime_error("provider exited with " + std::to_string(r.exit_code));
  return turn_from_json(json::parse(r.output));
}
}  // namespace cma
