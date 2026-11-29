// Copyright Lewis James Seals Jr. Do not remove.
#include "cma/anthropic.hpp"
#include <cstdlib>
#include <cstring>
#include <netdb.h>
#include <stdexcept>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#ifdef CMA_HAVE_CURL
#include <curl/curl.h>
#endif
namespace cma {
namespace {
constexpr size_t kMaxBody = 32u << 20;
struct Url { std::string scheme, host, port, path; };
Url parse_url(const std::string& u) {
  Url r; auto s = u.find("://");
  if (s == std::string::npos) throw std::runtime_error("bad url: missing scheme");
  r.scheme = u.substr(0, s);
  std::string rest = u.substr(s + 3); auto sl = rest.find('/');
  r.path = sl == std::string::npos ? "/" : rest.substr(sl);
  std::string hp = sl == std::string::npos ? rest : rest.substr(0, sl);
  auto c = hp.rfind(':');
  if (c != std::string::npos) { r.host = hp.substr(0, c); r.port = hp.substr(c + 1); }
  else { r.host = hp; r.port = r.scheme == "https" ? "443" : "80"; }
  if (r.host.empty()) throw std::runtime_error("bad url: empty host");
  return r;
}
std::string lower(std::string s) { for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); return s; }

std::string decode_chunked(const std::string& b) {
  std::string out; size_t p = 0;
  while (true) {
    size_t e = b.find("\r\n", p);
    if (e == std::string::npos) throw std::runtime_error("bad chunked body");
    size_t n = std::stoul(b.substr(p, e - p), nullptr, 16);
    if (n == 0) return out;
    if (out.size() + n > kMaxBody || e + 2 + n > b.size()) throw std::runtime_error("bad chunk size");
    out.append(b, e + 2, n); p = e + 2 + n + 2;
  }
}
HttpResponse socket_post(const Url& u, const std::string& raw_path, const Headers& h, const std::string& body, int timeout_s) {
  addrinfo hints{}; hints.ai_socktype = SOCK_STREAM; addrinfo* res = nullptr;
  if (getaddrinfo(u.host.c_str(), u.port.c_str(), &hints, &res) != 0) throw std::runtime_error("cannot resolve " + u.host);
  int fd = -1;
  for (auto* a = res; a; a = a->ai_next) { fd = socket(a->ai_family, a->ai_socktype, a->ai_protocol); if (fd < 0) continue; if (connect(fd, a->ai_addr, a->ai_addrlen) == 0) break; close(fd); fd = -1; }
  freeaddrinfo(res);
  if (fd < 0) throw std::runtime_error("cannot connect to " + u.host + ":" + u.port);
  timeval tv{timeout_s, 0}; setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv); setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
  std::string req = "POST " + raw_path + " HTTP/1.1\r\nHost: " + u.host + "\r\nConnection: close\r\nContent-Length: " + std::to_string(body.size()) + "\r\n";
  for (auto& [k, v] : h) { if (k.find_first_of("\r\n") != std::string::npos || v.find_first_of("\r\n") != std::string::npos) { close(fd); throw std::runtime_error("header injection attempt"); } req += k + ": " + v + "\r\n"; }
  req += "\r\n" + body;
  for (size_t off = 0; off < req.size();) { ssize_t w = send(fd, req.data() + off, req.size() - off, MSG_NOSIGNAL); if (w <= 0) { close(fd); throw std::runtime_error("send failed"); } off += static_cast<size_t>(w); }
  std::string raw; char buf[8192];
  while (true) { ssize_t n = recv(fd, buf, sizeof buf, 0); if (n < 0) { close(fd); throw std::runtime_error("receive failed or timed out"); } if (n == 0) break; raw.append(buf, static_cast<size_t>(n)); if (raw.size() > kMaxBody) { close(fd); throw std::runtime_error("response too large"); } }
  close(fd);
  auto he = raw.find("\r\n\r\n");
  if (he == std::string::npos || raw.compare(0, 5, "HTTP/") != 0) throw std::runtime_error("malformed HTTP response");
  HttpResponse r; r.status = std::atoi(raw.c_str() + raw.find(' ') + 1);
  std::string head = lower(raw.substr(0, he)); std::string rest = raw.substr(he + 4);
  r.body = head.find("transfer-encoding: chunked") != std::string::npos ? decode_chunked(rest) : rest;
  return r;
}
#ifdef CMA_HAVE_CURL
size_t wcb(char* p, size_t s, size_t n, void* u) { auto* o = static_cast<std::string*>(u); if (o->size() + s * n > kMaxBody) return 0; o->append(p, s * n); return s * n; }
HttpResponse curl_post(const std::string& url, const Headers& h, const std::string& body, int timeout_s) {
  CURL* c = curl_easy_init(); if (!c) throw std::runtime_error("curl init failed");
  curl_slist* hs = nullptr; for (auto& [k, v] : h) hs = curl_slist_append(hs, (k + ": " + v).c_str());
  std::string out; long status = 0;
  curl_easy_setopt(c, CURLOPT_URL, url.c_str()); curl_easy_setopt(c, CURLOPT_HTTPHEADER, hs);
  curl_easy_setopt(c, CURLOPT_POSTFIELDS, body.c_str()); curl_easy_setopt(c, CURLOPT_POSTFIELDSIZE_LARGE, static_cast<curl_off_t>(body.size()));
  curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, wcb); curl_easy_setopt(c, CURLOPT_WRITEDATA, &out); curl_easy_setopt(c, CURLOPT_TIMEOUT, static_cast<long>(timeout_s));
  CURLcode rc = curl_easy_perform(c); curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &status);
  curl_slist_free_all(hs); curl_easy_cleanup(c);
  if (rc != CURLE_OK) throw std::runtime_error(std::string("https request failed: ") + curl_easy_strerror(rc));
  return {static_cast<int>(status), out};
}
#endif
}  // namespace

bool https_supported() {
#ifdef CMA_HAVE_CURL
  return true;
#else
  return false;
#endif
}
HttpResponse http_post(const std::string& url, const Headers& headers, const std::string& body, int timeout_s) {
  Url u = parse_url(url);
  if (u.scheme == "http") return socket_post(u, u.path, headers, body, timeout_s);
  if (u.scheme != "https") throw std::runtime_error("unsupported url scheme: " + u.scheme);
#ifdef CMA_HAVE_CURL
  return curl_post(url, headers, body, timeout_s);
#else
  throw std::runtime_error("HTTPS support is not compiled in: install libcurl development headers and rebuild (make detects it), or point CMA_API_BASE at an http:// gateway");
#endif
}

AnthropicProvider::Config AnthropicProvider::config_from_env() {
  Config c;
  if (const char* k = std::getenv("ANTHROPIC_API_KEY")) c.api_key = k;
  if (const char* m = std::getenv("CMA_MODEL")) c.model = m;
  if (const char* b = std::getenv("CMA_API_BASE")) c.base_url = b;
  if (const char* t = std::getenv("CMA_MAX_TOKENS")) c.max_tokens = std::max(1, std::atoi(t));
  return c;
}
json::Value AnthropicProvider::build_payload(const Config& cfg, const std::string& system, const std::vector<ChatMessage>& msgs, const json::Value& tools) {
  using json::Array; using json::Object;
  Array ms;
  for (auto& m : msgs) {
    if (m.role == "tool") {
      Object blk{{"type", "tool_result"}, {"tool_use_id", m.tool_call_id}, {"content", m.content}};
      bool merge = !ms.empty() && ms.back().str_or("role") == "user" && ms.back().find("content")->is_array() && !ms.back().find("content")->arr().empty() &&
                   ms.back().find("content")->arr()[0].str_or("type") == "tool_result";
      if (merge) std::get<Array>(std::get<Object>(ms.back().v)["content"].v).push_back(std::move(blk));
      else ms.push_back(Object{{"role", "user"}, {"content", Array{std::move(blk)}}});
    } else if (m.role == "assistant") {
      Array blocks;
      if (!m.content.empty()) blocks.push_back(Object{{"type", "text"}, {"text", m.content}});
      for (auto& c : m.calls) blocks.push_back(Object{{"type", "tool_use"}, {"id", c.id}, {"name", c.name}, {"input", c.args}});
      if (blocks.empty()) blocks.push_back(Object{{"type", "text"}, {"text", "(no output)"}});
      ms.push_back(Object{{"role", "assistant"}, {"content", std::move(blocks)}});
    } else ms.push_back(Object{{"role", "user"}, {"content", m.content}});
  }
  Object p{{"model", cfg.model}, {"max_tokens", cfg.max_tokens}, {"system", system}, {"messages", std::move(ms)}};
  if (tools.is_array() && !tools.arr().empty()) p["tools"] = tools;
  return p;
}
Turn AnthropicProvider::parse_response(const json::Value& v) {
  Turn t; auto* c = v.find("content");
  if (!c || !c->is_array()) throw std::runtime_error("response has no content array");
  for (auto& b : c->arr()) {
    std::string type = b.str_or("type");
    if (type == "text") t.text += b.str_or("text");
    else if (type == "tool_use") { ToolCall tc; tc.id = b.str_or("id"); tc.name = b.str_or("name"); if (auto* i = b.find("input")) tc.args = *i; else tc.args = json::Object{}; t.calls.push_back(std::move(tc)); }
  }
  return t;
}
Turn AnthropicProvider::complete(const std::string& system, const std::vector<ChatMessage>& msgs, const json::Value& tools) {
  if (cfg_.api_key.empty()) throw std::runtime_error("ANTHROPIC_API_KEY is not set");
  auto r = http_post(cfg_.base_url + "/v1/messages",
                     {{"x-api-key", cfg_.api_key}, {"anthropic-version", "2023-06-01"}, {"content-type", "application/json"}},
                     json::dump(build_payload(cfg_, system, msgs, tools)), cfg_.timeout_s);
  if (r.status != 200) throw std::runtime_error("API error HTTP " + std::to_string(r.status) + ": " + r.body.substr(0, 500));
  return parse_response(json::parse(r.body));
}
}  // namespace cma
