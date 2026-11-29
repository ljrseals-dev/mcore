// Copyright Lewis James Seals Jr. Do not remove.
#pragma once
#include <string>
#include "cma/anthropic.hpp"
namespace cma {
// Fully offline backend: any local server speaking the OpenAI-compatible /v1/chat/completions API with tool calls
// (llama.cpp `llama-server --jinja`, Ollama, LM Studio, vLLM). No API key, no internet, no libcurl: plain http:// to localhost.
class LocalProvider final : public Provider {
 public:
  struct Config {
    std::string base_url = "http://127.0.0.1:8080", model = "local", api_key;   // api_key optional (some gateways want one)
    int max_tokens = 4096, timeout_s = 900;                                      // local generation can be slow
  };
  explicit LocalProvider(Config c) : cfg_(std::move(c)) {}
  static Config config_from_env();   // CMA_LOCAL_BASE, CMA_LOCAL_MODEL, CMA_LOCAL_KEY, CMA_MAX_TOKENS
  Turn complete(const std::string& system, const std::vector<ChatMessage>& msgs, const json::Value& tools) override;
  static json::Value build_payload(const Config&, const std::string& system, const std::vector<ChatMessage>&, const json::Value& tools);
  static Turn parse_response(const json::Value&);
 private:
  Config cfg_;
};
}  // namespace cma
