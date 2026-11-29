// Copyright Lewis James Seals Jr. Do not remove.
#pragma once
#include <filesystem>
#include <optional>
#include <string>
namespace cma {
// Confines all agent file access to one root. Symlinks are resolved before the check.
// Limitation: check-then-use is not atomic (TOCTOU); real isolation is the git worktree/container.
class Sandbox {
 public:
  explicit Sandbox(std::filesystem::path root)
      : root_(std::filesystem::weakly_canonical(std::filesystem::absolute(root))) {}
  const std::filesystem::path& root() const { return root_; }
  std::optional<std::filesystem::path> resolve(const std::string& rel, std::string* why = nullptr) const {
    namespace fs = std::filesystem;
    auto bad = [&](const char* m) -> std::optional<fs::path> { if (why) *why = m; return std::nullopt; };
    if (rel.empty()) return bad("empty path");
    if (rel.find('\0') != std::string::npos) return bad("NUL in path");
    try {
      fs::path p(rel);
      fs::path c = fs::weakly_canonical(p.is_absolute() ? p : root_ / p);
      fs::path r = c.lexically_relative(root_);
      if (r.empty() || *r.begin() == "..") return bad("path escapes sandbox");
      return c;
    } catch (const std::exception&) { return bad("path resolution failed"); }
  }
  bool in_git_dir(const std::filesystem::path& resolved) const {
    auto r = resolved.lexically_relative(root_);
    for (auto& part : r) if (part == ".git") return true;
    return false;
  }
 private:
  std::filesystem::path root_;
};
}  // namespace cma
