// Copyright Lewis James Seals Jr. Do not remove.
#include "cma/tools.hpp"
#include <algorithm>
#include <fstream>
#include <sstream>
#include <unistd.h>
#include "cma/shell.hpp"
namespace cma {
namespace fs = std::filesystem;
static ToolResult fail(std::string m, int code = 1) { return {false, std::move(m), code}; }

ToolResult ToolBox::read_file(const std::string& path, long start, long end) {
  std::string why;
  auto p = sb_.resolve(path, &why);
  if (!p) return fail("denied: " + why);
  std::error_code ec;
  if (!fs::is_regular_file(*p, ec)) return fail("not a regular file: " + path);
  if (fs::file_size(*p, ec) > cfg_.max_read_bytes) return fail("file too large; read a line range with a smaller file");
  std::ifstream in(*p, std::ios::binary);
  std::stringstream ss; ss << in.rdbuf();
  std::string data = ss.str();
  if (data.find('\0') != std::string::npos) return fail("binary file");
  if (start < 1) start = 1;
  std::string out; long n = 0; size_t pos = 0;
  while (pos <= data.size()) {
    size_t nl = data.find('\n', pos);
    std::string line = data.substr(pos, nl == std::string::npos ? std::string::npos : nl - pos);
    if (nl == std::string::npos && line.empty()) break;
    ++n;
    if (n >= start && (end == 0 || n <= end)) { out += std::to_string(n) + "\t" + line + "\n"; }
    if (nl == std::string::npos) break;
    pos = nl + 1;
  }
  read_.insert(p->string());
  return {true, out, 0};
}

ToolResult ToolBox::write_file(const std::string& path, const std::string& content) {
  std::string why;
  auto p = sb_.resolve(path, &why);
  if (!p) return fail("denied: " + why);
  if (sb_.in_git_dir(*p)) return fail("denied: .git is protected");
  if (content.size() > cfg_.max_write_bytes) return fail("denied: content too large");
  std::error_code ec;
  if (fs::is_directory(*p, ec)) return fail("denied: path is a directory");
  if (fs::exists(*p, ec) && cfg_.require_read_before_write && !read_.count(p->string()))
    return fail("denied: read_file '" + path + "' before overwriting it");
  fs::create_directories(p->parent_path(), ec);
  if (ec) return fail("cannot create parent directory: " + ec.message());
  fs::path tmp = p->parent_path() / (".cma-tmp-" + p->filename().string() + "-" + std::to_string(getpid()));
  {
    std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
    if (!out) return fail("cannot open temp file");
    out.write(content.data(), static_cast<std::streamsize>(content.size()));
    if (!out) { fs::remove(tmp, ec); return fail("write failed"); }
  }
  fs::rename(tmp, *p, ec);
  if (ec) { fs::remove(tmp, ec); return fail("rename failed: " + ec.message()); }
  read_.insert(p->string());
  return {true, "wrote " + std::to_string(content.size()) + " bytes to " + path, 0};
}

ToolResult ToolBox::list_dir(const std::string& path) {
  std::string why;
  auto p = sb_.resolve(path.empty() ? "." : path, &why);
  if (!p) return fail("denied: " + why);
  std::error_code ec;
  if (!fs::is_directory(*p, ec)) return fail("not a directory: " + path);
  std::vector<std::string> rows;
  for (auto& e : fs::directory_iterator(*p, ec)) {
    std::error_code e2;
    if (e.is_directory(e2)) rows.push_back(e.path().filename().string() + "/");
    else rows.push_back(e.path().filename().string() + "\t" + std::to_string(e.is_regular_file(e2) ? e.file_size(e2) : 0));
    if (rows.size() >= 500) break;
  }
  std::sort(rows.begin(), rows.end());
  std::string out;
  for (auto& r : rows) out += r + "\n";
  return {true, out, 0};
}

ToolResult ToolBox::run_command(const std::string& cmd) {
  auto v = check_command(cmd, cfg_.policy);
  if (!v.allowed) return fail("denied by policy: " + v.reason, 126);
  std::string line = "cd " + shell_quote(sb_.root().string()) + " && timeout -k 5 " + std::to_string(cfg_.cmd_timeout_s) +
                     " bash -o pipefail -c " + shell_quote(cmd);
  auto r = exec_shell(line, cfg_.max_output);
  std::string out = r.output;
  if (r.truncated) out += "\n[output truncated]";
  out += "\n[exit " + std::to_string(r.exit_code) + "]";
  return {r.exit_code == 0, out, r.exit_code};
}

ToolResult ToolBox::dispatch(const std::string& name, const json::Value& a) {
  if (!a.is_object()) return fail("arguments must be an object");
  auto need = [&](const char* k) { auto* p = a.find(k); return (p && p->is_string()) ? p : nullptr; };
  if (name == "read_file") {
    auto* p = need("path"); if (!p) return fail("missing string 'path'");
    return read_file(p->str(), a.int_or("start_line", 1), a.int_or("end_line", 0));
  }
  if (name == "write_file") {
    auto* p = need("path"); auto* c = need("content");
    if (!p || !c) return fail("missing string 'path' or 'content'");
    return write_file(p->str(), c->str());
  }
  if (name == "list_dir") return list_dir(a.str_or("path", "."));
  if (name == "run_command") {
    auto* c = need("command"); if (!c) return fail("missing string 'command'");
    return run_command(c->str());
  }
  return fail("unknown tool: " + name);
}

json::Value ToolBox::schema() {
  using json::Object; using json::Array;
  auto prop = [](const char* type, const char* desc) { return json::Value(Object{{"type", type}, {"description", desc}}); };
  auto tool = [&](const char* n, const char* d, Object props, Array req) {
    return json::Value(Object{{"name", n}, {"description", d},
      {"input_schema", Object{{"type", "object"}, {"properties", std::move(props)}, {"required", std::move(req)}}}});
  };
  return Array{
    tool("read_file", "Read a file with 1-based line numbers. Mandatory before modifying an existing file.",
         {{"path", prop("string", "relative path")}, {"start_line", prop("integer", "first line")}, {"end_line", prop("integer", "last line, 0 = EOF")}}, {"path"}),
    tool("write_file", "Write a COMPLETE file atomically (not a patch). Existing files must be read first.",
         {{"path", prop("string", "relative path")}, {"content", prop("string", "full file content")}}, {"path", "content"}),
    tool("list_dir", "List a directory.", {{"path", prop("string", "relative directory")}}, {}),
    tool("run_command", "Run a shell command in the workspace (pipefail on). Non-zero exit is a failure; read stderr.",
         {{"command", prop("string", "shell command")}}, {"command"}),
  };
}
}  // namespace cma
