// Copyright Lewis James Seals Jr. Do not remove.
#include "cma/command_policy.hpp"
#include <algorithm>
#include <vector>
namespace cma {
namespace {
struct Segment { std::vector<std::string> argv; bool after_pipe = false; };

bool split(const std::string& cmd, std::vector<Segment>& out, std::string& why) {
  Segment cur; std::string tok; bool in_tok = false; char q = 0;
  auto flush_tok = [&] { if (in_tok) { cur.argv.push_back(tok); tok.clear(); in_tok = false; } };
  auto flush_seg = [&](bool pipe) { flush_tok(); if (!cur.argv.empty()) out.push_back(cur); cur = Segment{}; cur.after_pipe = pipe; };
  for (size_t i = 0; i < cmd.size(); ++i) {
    char c = cmd[i];
    bool subst = c == '`' || (c == '$' && i + 1 < cmd.size() && cmd[i + 1] == '(');
    if (q) {
      if (c == q) q = 0;
      else if (q == '"' && subst) { why = "command substitution is not allowed; run steps separately"; return false; }
      else tok += c;
      continue;
    }
    if (c == '\'' || c == '"') { q = c; in_tok = true; continue; }
    if (subst) { why = "command substitution is not allowed; run steps separately"; return false; }
    if (c == '\\' && i + 1 < cmd.size()) { tok += cmd[++i]; in_tok = true; continue; }
    if (c == ' ' || c == '\t') { flush_tok(); continue; }
    if (c == '\n' || c == ';' || c == '(' || c == ')' || c == '{' || c == '}') { flush_seg(false); continue; }
    if (c == '&') { if (i + 1 < cmd.size() && cmd[i + 1] == '&') ++i; flush_seg(false); continue; }
    if (c == '|') { bool pipe = true; if (i + 1 < cmd.size() && cmd[i + 1] == '|') { ++i; pipe = false; } flush_seg(pipe); continue; }
    tok += c; in_tok = true;
  }
  if (q) { why = "unterminated quote"; return false; }
  flush_seg(false);
  return true;
}
bool has(const std::vector<std::string>& a, std::initializer_list<const char*> names) {
  for (auto& x : a) for (auto n : names) if (x == n) return true;
  return false;
}
bool is_assign(const std::string& t) {
  auto eq = t.find('=');
  if (eq == std::string::npos || eq == 0) return false;
  for (size_t i = 0; i < eq; ++i) if (!(std::isalnum(static_cast<unsigned char>(t[i])) || t[i] == '_')) return false;
  return !std::isdigit(static_cast<unsigned char>(t[0]));
}
std::string check_git(std::vector<std::string> a, const PolicyConfig& cfg) {
  size_t i = 0;
  while (i < a.size() && !a[i].empty() && a[i][0] == '-') i += (a[i] == "-C" || a[i] == "-c") ? 2 : 1;
  if (i >= a.size()) return "";
  std::string sub = a[i];
  std::vector<std::string> r(a.begin() + i + 1, a.end());
  if (sub == "clean") return "git clean deletes untracked files";
  if (sub == "reset" && has(r, {"--hard", "--merge", "--keep"})) return "git reset --hard discards work";
  if (sub == "checkout" && (has(r, {"--", "-f", "--force", ".", "-B"}))) return "git checkout -- / . overwrites working tree changes";
  if (sub == "switch" && has(r, {"-f", "--force", "--discard-changes"})) return "forced switch discards work";
  if (sub == "restore" && !(has(r, {"--staged"}) && !has(r, {"--worktree", "-W"}))) return "git restore overwrites working tree changes";
  if (sub == "stash" && !r.empty() && (r[0] == "drop" || r[0] == "clear")) return "stash drop/clear loses work";
  if (sub == "push") {
    if (has(r, {"-f", "--force", "--force-with-lease", "--force-if-includes", "--mirror", "--delete", "-d", "--prune"})) return "force/destructive push";
    for (auto& x : r) if (!x.empty() && x[0] == '+') return "force push refspec";
  }
  if (sub == "add" && (has(r, {"-A", "--all", "-u", "--update", ".", "*", ":/"}))) return "blanket git add stages unrelated files; add explicit paths";
  if (sub == "commit") {
    if (!cfg.allow_commit) return "commits require explicit approval";
    if (has(r, {"--all", "--amend", "--no-verify", "-n"})) return "commit --all/--amend/--no-verify not allowed";
    for (auto& x : r) if (x.size() > 1 && x[0] == '-' && x[1] != '-' && x.find('a') != std::string::npos) return "commit -a stages everything";
  }
  if (sub == "branch" && has(r, {"-D", "--force", "-f"})) return "forced branch deletion";
  if (sub == "rebase" || sub == "filter-branch" || sub == "filter-repo" || sub == "prune" || sub == "update-ref") return "history-rewriting command";
  if (sub == "reflog" && has(r, {"expire", "delete"})) return "reflog destruction";
  if (sub == "gc" && has(r, {"--prune=now", "--aggressive"})) return "destructive gc";
  if (sub == "worktree" && !r.empty() && (r[0] == "remove" || r[0] == "prune")) return "worktrees are managed by the harness";
  return "";
}
std::string check_rm(const std::vector<std::string>& r) {
  bool rec = false; std::vector<std::string> targets;
  for (auto& x : r) {
    if (x.size() > 1 && x[0] == '-') { if (x == "--recursive" || x.find('r') != std::string::npos || x.find('R') != std::string::npos) rec = true; }
    else targets.push_back(x);
  }
  if (!rec) return "";
  for (auto& t : targets) {
    if (t.empty() || t[0] == '/' || t[0] == '~' || t[0] == '$' || t == "." || t == ".." || t.find("..") != std::string::npos ||
        t.find('*') != std::string::npos || t == ".git" || t.rfind(".git/", 0) == 0)
      return "recursive rm target is not a plain relative path: " + t;
  }
  return "";
}
}  // namespace

Verdict check_command(const std::string& cmd, const PolicyConfig& cfg) {
  auto deny = [](std::string why) { return Verdict{false, std::move(why)}; };
  if (cmd.find('\0') != std::string::npos) return deny("NUL in command");
  if (cmd.find(".git/") != std::string::npos && (cmd.find('>') != std::string::npos || cmd.find("tee") != std::string::npos))
    return deny("writes into .git are not allowed");
  std::vector<Segment> segs; std::string why;
  if (!split(cmd, segs, why)) return deny(why);
  if (segs.empty()) return deny("empty command");
  for (auto& s : segs) {
    size_t i = 0;
    while (i < s.argv.size()) {
      const auto& t = s.argv[i];
      if (is_assign(t) || t == "env" || t == "command" || t == "time" || t == "nice" || t == "nohup" || t == "exec") ++i;
      else if (t == "timeout") { ++i; while (i < s.argv.size() && !s.argv[i].empty() && (s.argv[i][0] == '-' )) ++i; if (i < s.argv.size()) ++i; }
      else break;
    }
    if (i >= s.argv.size()) continue;
    const std::string head = s.argv[i];
    std::vector<std::string> args(s.argv.begin() + i + 1, s.argv.end());
    if (head == "sudo" || head == "su" || head == "doas") return deny("privilege escalation");
    if (head == "dd" || head.rfind("mkfs", 0) == 0 || head == "shutdown" || head == "reboot" || head == "halt" || head == "eval")
      return deny("dangerous command: " + head);
    if (head == "curl" || head == "wget" || head == "nc" || head == "ncat" || head == "ssh" || head == "scp")
      return deny("network tools are disabled in the agent shell");
    if (head == "sh" || head == "bash" || head == "zsh" || head == "dash") {
      if (s.after_pipe || has(args, {"-c"})) return deny("nested shell / piping into a shell hides commands");
    }
    if (head == "find" && has(args, {"-delete", "-exec", "-execdir"})) return deny("find -delete/-exec is not allowed");
    if (head == "xargs" && has(args, {"rm", "sh", "bash"})) return deny("xargs with destructive target");
    if (head == "rm") { auto m = check_rm(args); if (!m.empty()) return deny(m); }
    if (head == "git") { auto m = check_git(args, cfg); if (!m.empty()) return deny(m); }
  }
  return {};
}
}  // namespace cma
