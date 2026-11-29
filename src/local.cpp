// Copyright Lewis James Seals Jr. Do not remove.
#include "cma/local.hpp"
#include <cstdlib>
#include <stdexcept>
namespace cma {
LocalProvider::Config LocalProvider::config_from_env() {
  Config c;
  if (const char* b = std::getenv("CMA_LOCAL_BASE")) c.base_url = b;
  if (const char* m = std::getenv("CMA_LOCAL_MODEL")) c.model = m;
  if (const char* k = std::getenv("CMA_LOCAL_KEY")) c.api_key = k;
  if (const char* t = std::getenv("CMA_MAX_TOKENS")) c.max_tokens = std::max(1, std::atoi(t));
  return c;
}
json::Value LocalProvider::build_payload(const Config& cfg, const std::string& system, const std::vector<ChatMessage>& msgs, const json::Value& tools) {
  using json::Array; using json::Object;
  Array ms; ms.push_back(Object{{"role", "system"}, {"content", system}});
  for (auto& m : msgs) {
    if (m.role == "tool") ms.push_back(Object{{"role", "tool"}, {"tool_call_id", m.tool_call_id}, {"content", m.content}});
    else if (m.role == "assistant") {
      Object o{{"role", "assistant"}, {"content", m.content}};
      if (!m.calls.empty()) {
        Array tc;
        for (auto& c : m.calls) tc.push_back(Object{{"id", c.id}, {"type", "function"}, {"function", Object{{"name", c.name}, {"arguments", json::dump(c.args)}}}});
        o["tool_calls"] = std::move(tc);
      }
      ms.push_back(std::move(o));
    } else ms.push_back(Object{{"role", "user"}, {"content", m.content}});
  }
  Object p{{"model", cfg.model}, {"max_tokens", cfg.max_tokens}, {"messages", std::move(ms)}, {"stream", false}};
  if (tools.is_array() && !tools.arr().empty()) {
    Array ts;
    for (auto& t : tools.arr())
      ts.push_back(Object{{"type", "function"}, {"function", Object{{"name", t.str_or("name")}, {"description", t.str_or("description")}, {"parameters", *t.find("input_schema")}}}});
    p["tools"] = std::move(ts);
  }
  return p;
}
Turn LocalProvider::parse_response(const json::Value& v) {
  auto* ch = v.find("choices");
  if (!ch || !ch->is_array() || ch->arr().empty()) throw std::runtime_error("response has no choices");
  auto* msg = ch->arr()[0].find("message");
  if (!msg) throw std::runtime_error("response has no message");
  Turn t; t.text = msg->str_or("content");
  if (auto* tcs = msg->find("tool_calls"); tcs && tcs->is_array()) {
    int n = 0;
    for (auto& c : tcs->arr()) {
      auto* fn = c.find("function"); if (!fn) continue;
      ToolCall tc; tc.id = c.str_or("id", "call_" + std::to_string(++n)); tc.name = fn->str_or("name");
      if (tc.name.empty()) throw std::runtime_error("tool call without name");
      auto* a = fn->find("arguments");
      if (a && a->is_string()) { try { tc.args = json::parse(a->str().empty() ? "{}" : a->str()); } catch (const std::exception&) { tc.args = json::Value(); } }   // malformed args => non-object => tool reports an error, agent retries
      else if (a) tc.args = *a; else tc.args = json::Object{};
      t.calls.push_back(std::move(tc));
    }
  }
  return t;
}
Turn LocalProvider::complete(const std::string& system, const std::vector<ChatMessage>& msgs, const json::Value& tools) {
  Headers h{{"content-type", "application/json"}};
  if (!cfg_.api_key.empty()) h.push_back({"authorization", "Bearer " + cfg_.api_key});
  HttpResponse r;
  try { r = http_post(cfg_.base_url + "/v1/chat/completions", h, json::dump(build_payload(cfg_, system, msgs, tools)), cfg_.timeout_s); }
  catch (const std::exception& e) {
    throw std::runtime_error(std::string(e.what()) + "\nIs a local model server running at " + cfg_.base_url + "? e.g. llama-server -m <coder-model>.gguf --jinja -c 16384   (or Ollama; set CMA_LOCAL_BASE)");
  }
  if (r.status != 200) throw std::runtime_error("local server error HTTP " + std::to_string(r.status) + ": " + r.body.substr(0, 500));
  return parse_response(json::parse(r.body));
}
}  // namespace cma
