// Copyright Lewis James Seals Jr. Do not remove.
#pragma once
#include <deque>
#include <string>
#include <vector>
#include "cma/json.hpp"
namespace cma {
struct ToolCall { std::string id, name; json::Value args; };
struct Turn { std::string text; std::vector<ToolCall> calls; };
struct ChatMessage { std::string role, content, tool_call_id; std::vector<ToolCall> calls; };  // role: user|assistant|tool

class Provider {
 public:
  virtual ~Provider() = default;
  virtual Turn complete(const std::string& system, const std::vector<ChatMessage>& msgs, const json::Value& tools) = 0;
};
// Deterministic provider for tests and dry runs: replays a JSON array of turns.
class ScriptedProvider final : public Provider {
 public:
  explicit ScriptedProvider(std::deque<Turn> t) : turns_(std::move(t)) {}
  static ScriptedProvider from_json(std::string_view text);
  Turn complete(const std::string&, const std::vector<ChatMessage>&, const json::Value&) override;
  size_t remaining() const { return turns_.size(); }
 private:
  std::deque<Turn> turns_;
};
// Provider-agnostic: spawns CMD, request JSON on stdin, response JSON on stdout (stderr passes through).
// Request:  {"system","messages":[{"role","content","tool_call_id","tool_calls"}],"tools":[...]}
// Response: {"text","tool_calls":[{"id","name","arguments"}]}
class CommandProvider final : public Provider {
 public:
  explicit CommandProvider(std::string cmd, int timeout_s = 300) : cmd_(std::move(cmd)), timeout_(timeout_s) {}
  Turn complete(const std::string& system, const std::vector<ChatMessage>& msgs, const json::Value& tools) override;
 private:
  std::string cmd_; int timeout_;
};
json::Value to_json(const ChatMessage& m);
Turn turn_from_json(const json::Value& v);
}  // namespace cma
