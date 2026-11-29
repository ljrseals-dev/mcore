// Copyright Lewis James Seals Jr. Do not remove.
#pragma once
#include <string>
#include <utility>
#include <vector>
#include "cma/llm.hpp"
namespace cma {
struct HttpResponse { int status = 0; std::string body; };
using Headers = std::vector<std::pair<std::string, std::string>>;
// POST. http:// is implemented natively over POSIX sockets (Content-Length and chunked bodies).
// https:// needs libcurl: build with -DCMA_HAVE_CURL (Makefile/CMake detect it); otherwise throws a clear error.
HttpResponse http_post(const std::string& url, const Headers& headers, const std::string& body, int timeout_s);
bool https_supported();

// Native Anthropic Messages API client (tool use). No Python, no shell-out.
class AnthropicProvider final : public Provider {
 public:
  struct Config {
    std::string api_key, base_url = "https://api.anthropic.com", model = "claude-sonnet-5-5";
    int max_tokens = 8000, timeout_s = 300;
  };
  explicit AnthropicProvider(Config c) : cfg_(std::move(c)) {}
  static Config config_from_env();   // ANTHROPIC_API_KEY, CMA_MODEL, CMA_API_BASE, CMA_MAX_TOKENS
  Turn complete(const std::string& system, const std::vector<ChatMessage>& msgs, const json::Value& tools) override;
  static json::Value build_payload(const Config&, const std::string& system, const std::vector<ChatMessage>&, const json::Value& tools);
  static Turn parse_response(const json::Value&);
 private:
  Config cfg_;
};
}  // namespace cma
