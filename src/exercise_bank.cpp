// Copyright Lewis James Seals Jr. Do not remove.
#include "cma/exercise.hpp"
namespace cma {
namespace {
const char* kMini = R"CMA(#pragma once
#include <cstdio>
static int cma_failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++cma_failures; } } while (0)
#define TESTS_DONE() (cma_failures == 0 ? 0 : 1)
)CMA";
const char* kCase = R"CMA(#include <cstdio>
static int total_ = 0, passed_ = 0;
static void check(const char* n, bool ok) { ++total_; if (ok) ++passed_; std::printf("CASE %s %s\n", n, ok ? "PASS" : "FAIL"); }
#define SUMMARY() (std::printf("SUMMARY %d/%d\n", passed_, total_), 0)
)CMA";
std::string with_case(const std::string& body) { return std::string(kCase) + body; }

// ------------------------------------------------------------------ Monday: critique
const char* kTarget = R"CMA(// session_cache.cpp - tracks login sessions for a small service
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>

struct Session { char user[16]; int ttl; };

static std::map<std::string, Session*> g_sessions;  // shared by all request threads

Session* create_session(const char* token, const char* user, int ttl) {
  Session* s = static_cast<Session*>(std::malloc(sizeof(Session)));
  std::strcpy(s->user, user);
  s->ttl = ttl;
  g_sessions[token] = s;
  return s;
}

bool is_valid(const char* presented, const char* expected) {
  return std::strcmp(presented, expected) == 0;
}

void expire_all(int elapsed) {
  for (auto it = g_sessions.begin(); it != g_sessions.end(); ++it) {
    it->second->ttl -= elapsed;
    if (it->second->ttl <= 0) {
      std::free(it->second);
      g_sessions.erase(it);
    }
  }
}

int average_ttl() {
  int total = 0;
  for (auto& kv : g_sessions) total += kv.second->ttl;
  return total / g_sessions.size();
}
)CMA";

// ------------------------------------------------------------------ Tuesday: build (ring buffer)
const char* kRingStub = R"CMA(#pragma once
#include <cstddef>
#include <optional>
#include <utility>
// Fixed-capacity FIFO ring buffer.
// Contract:
//  - capacity 0 throws std::invalid_argument
//  - push() returns false and stores nothing when full
//  - pop() returns std::nullopt when empty; strict FIFO order, correct across wrap-around
//  - size()/capacity()/empty()/full() always agree; works for move-only T
template <class T>
class RingBuffer {
 public:
  explicit RingBuffer(std::size_t capacity) { (void)capacity; }   // replace with a real implementation
  bool push(T v) { (void)v; return false; }
  std::optional<T> pop() { return std::nullopt; }
  std::size_t size() const { return 0; }
  std::size_t capacity() const { return 0; }
  bool empty() const { return true; }
  bool full() const { return false; }
};
)CMA";
const char* kRingRef = R"CMA(#pragma once
#include <cstddef>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>
template <class T>
class RingBuffer {
 public:
  explicit RingBuffer(std::size_t capacity) : buf_(capacity) {
    if (capacity == 0) throw std::invalid_argument("capacity must be > 0");
  }
  bool push(T v) {
    if (full()) return false;
    buf_[(head_ + size_) % buf_.size()] = std::move(v);
    ++size_;
    return true;
  }
  std::optional<T> pop() {
    if (empty()) return std::nullopt;
    T v = std::move(*buf_[head_]);
    buf_[head_].reset();
    head_ = (head_ + 1) % buf_.size();
    --size_;
    return v;
  }
  std::size_t size() const { return size_; }
  std::size_t capacity() const { return buf_.size(); }
  bool empty() const { return size_ == 0; }
  bool full() const { return size_ == buf_.size(); }
 private:
  std::vector<std::optional<T>> buf_;
  std::size_t head_ = 0, size_ = 0;
};
)CMA";
const char* kRingHidden = R"CMA(#include "ring.hpp"
#include <memory>
#include <stdexcept>
static int popv(RingBuffer<int>& r) { auto v = r.pop(); return v ? *v : -999; }
int main() {
  { bool t = false; try { RingBuffer<int> r(0); } catch (const std::invalid_argument&) { t = true; } check("zero_capacity_throws", t); }
  { RingBuffer<int> r(3); check("starts_empty", r.empty() && !r.full() && r.size() == 0 && r.capacity() == 3); }
  { RingBuffer<int> r(3); bool ok = r.push(1) && r.push(2) && r.push(3); ok = ok && r.full() && !r.push(4) && r.size() == 3; check("full_rejects_push", ok); }
  { RingBuffer<int> r(3); r.push(1); r.push(2); r.push(3);
    bool ok = popv(r) == 1 && popv(r) == 2 && popv(r) == 3 && !r.pop().has_value(); check("fifo_order_and_empty_pop", ok); }
  { RingBuffer<int> r(3); bool ok = true; for (int i = 0; i < 20; ++i) { ok = ok && r.push(i); ok = ok && popv(r) == i; } check("wraparound_many_cycles", ok); }
  { RingBuffer<int> r(2); r.push(1); r.push(2); r.pop();
    bool ok = r.push(3) && r.full() && popv(r) == 2 && popv(r) == 3 && r.empty(); check("push_after_pop_when_full", ok); }
  { RingBuffer<std::unique_ptr<int>> r(2); bool ok = r.push(std::make_unique<int>(7)); auto v = r.pop(); ok = ok && v && **v == 7; check("move_only_type", ok); }
  { RingBuffer<int> r(1); bool ok = r.push(5) && !r.push(6) && popv(r) == 5 && r.empty(); check("capacity_one", ok); }
  return SUMMARY();
}
)CMA";

// ------------------------------------------------------------------ Wednesday: refactor
const char* kReportMessy = R"CMA(#pragma once
#include <cstdio>
#include <string>
#include <utility>
#include <vector>
// format_report: one line per row "name: score (grade)", then "avg=X.X best=NAME worst=NAME".
// Grades: >=90 A, >=80 B, >=70 C, >=60 D, else F; scores <0 or >100 are "?". No rows => "no data".
// REFACTOR for clarity WITHOUT changing behavior.
inline std::string format_report(const std::vector<std::pair<std::string, int>>& rows) {
  if (rows.size() == 0) { return "no data"; } else {
    std::string out = "";
    int total = 0; int best = -1; int worst = 1000; std::string bn = ""; std::string wn = "";
    for (size_t i = 0; i < rows.size(); i++) {
      std::string g;
      if (rows[i].second < 0) { g = "?"; } else { if (rows[i].second > 100) { g = "?"; } else { if (rows[i].second >= 90) { g = "A"; } else { if (rows[i].second >= 80) { g = "B"; } else { if (rows[i].second >= 70) { g = "C"; } else { if (rows[i].second >= 60) { g = "D"; } else { g = "F"; } } } } } }
      out = out + rows[i].first + ": " + std::to_string(rows[i].second) + " (" + g + ")\n";
      total = total + rows[i].second;
      if (rows[i].second > best) { best = rows[i].second; bn = rows[i].first; }
      if (rows[i].second < worst) { worst = rows[i].second; wn = rows[i].first; }
    }
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.1f", (double)total / (double)rows.size());
    out = out + "avg=" + buf + " best=" + bn + " worst=" + wn + "\n";
    return out;
  }
}
)CMA";
const char* kReportRef = R"CMA(#pragma once
#include <cstdio>
#include <string>
#include <utility>
#include <vector>
namespace report_detail {
struct Band { int min_score; const char* grade; };
inline constexpr Band kBands[] = {{90, "A"}, {80, "B"}, {70, "C"}, {60, "D"}, {0, "F"}};
}  // namespace report_detail

inline std::string grade_of(int score) {
  if (score < 0 || score > 100) return "?";
  for (const auto& band : report_detail::kBands)
    if (score >= band.min_score) return band.grade;
  return "?";
}

inline std::string format_report(const std::vector<std::pair<std::string, int>>& rows) {
  if (rows.empty()) return "no data";
  std::string out, best_name, worst_name;
  int total = 0, best = -1, worst = 1000;
  for (const auto& [name, score] : rows) {
    out += name + ": " + std::to_string(score) + " (" + grade_of(score) + ")\n";
    total += score;
    if (score > best) { best = score; best_name = name; }
    if (score < worst) { worst = score; worst_name = name; }
  }
  char avg[32];
  std::snprintf(avg, sizeof avg, "%.1f", static_cast<double>(total) / static_cast<double>(rows.size()));
  return out + "avg=" + avg + " best=" + best_name + " worst=" + worst_name + "\n";
}
)CMA";
const char* kReportHidden = R"CMA(#include "report.hpp"
#include <utility>
using Rows = std::vector<std::pair<std::string, int>>;
static bool has(const std::string& s, const char* t) { return s.find(t) != std::string::npos; }
int main() {
  check("empty", format_report({}) == "no data");
  check("typical", format_report(Rows{{"ann", 95}, {"bob", 85}, {"cy", 72}, {"di", 61}, {"ed", 10}}) ==
        "ann: 95 (A)\nbob: 85 (B)\ncy: 72 (C)\ndi: 61 (D)\ned: 10 (F)\navg=64.6 best=ann worst=ed\n");
  { auto s = format_report(Rows{{"a", 90}, {"b", 89}, {"c", 80}, {"d", 79}, {"e", 70}, {"f", 69}, {"g", 60}, {"h", 59}, {"i", 0}, {"j", 100}});
    check("grade_boundaries", has(s, "a: 90 (A)") && has(s, "b: 89 (B)") && has(s, "c: 80 (B)") && has(s, "d: 79 (C)") && has(s, "e: 70 (C)") &&
          has(s, "f: 69 (D)") && has(s, "g: 60 (D)") && has(s, "h: 59 (F)") && has(s, "i: 0 (F)") && has(s, "j: 100 (A)")); }
  { auto s = format_report(Rows{{"x", -1}, {"y", 101}}); check("out_of_range", has(s, "x: -1 (?)") && has(s, "y: 101 (?)") && has(s, "avg=50.0 best=y worst=x\n")); }
  check("ties_first_wins", format_report(Rows{{"a", 50}, {"b", 50}}) == "a: 50 (F)\nb: 50 (F)\navg=50.0 best=a worst=a\n");
  check("single_row", format_report(Rows{{"solo", 77}}) == "solo: 77 (C)\navg=77.0 best=solo worst=solo\n");
  check("avg_rounding_half", has(format_report(Rows{{"a", 85}, {"b", 86}}), "avg=85.5"));
  check("avg_not_integer_division", has(format_report(Rows{{"a", 1}, {"b", 2}, {"c", 2}}), "avg=1.7"));
  return SUMMARY();
}
)CMA";

// ------------------------------------------------------------------ Thursday: debug
const char* kStatsBug = R"CMA(#pragma once
#include <cstddef>
#include <vector>
// MovingAverage: mean of the most recent `window` samples (window 0 is treated as 1). value() with no samples is 0.0.
class MovingAverage {
 public:
  explicit MovingAverage(std::size_t window) : window_(window ? window : 1) {}
  void add(double x) {
    samples_.push_back(x);
    if (samples_.size() > window_ + 1) samples_.erase(samples_.begin());
  }
  double value() const {
    if (samples_.empty()) return 0.0;
    double sum = 0.0;
    for (double v : samples_) sum += v;
    return sum / static_cast<double>(samples_.size());
  }
 private:
  std::size_t window_;
  std::vector<double> samples_;
};

// HitCounter: hit() may be called from many threads concurrently; count() returns the exact total.
class HitCounter {
 public:
  void hit() { ++count_; }
  long count() const { return count_; }
 private:
  long count_ = 0;
};
)CMA";
const char* kStatsRef = R"CMA(#pragma once
#include <atomic>
#include <cstddef>
#include <vector>
class MovingAverage {
 public:
  explicit MovingAverage(std::size_t window) : window_(window ? window : 1) {}
  void add(double x) {
    samples_.push_back(x);
    if (samples_.size() > window_) samples_.erase(samples_.begin());
  }
  double value() const {
    if (samples_.empty()) return 0.0;
    double sum = 0.0;
    for (double v : samples_) sum += v;
    return sum / static_cast<double>(samples_.size());
  }
 private:
  std::size_t window_;
  std::vector<double> samples_;
};
class HitCounter {
 public:
  void hit() { count_.fetch_add(1, std::memory_order_relaxed); }
  long count() const { return count_.load(std::memory_order_relaxed); }
 private:
  std::atomic<long> count_{0};
};
)CMA";
const char* kStatsHidden = R"CMA(#include "stats.hpp"
#include <cmath>
#include <thread>
static bool near(double a, double b) { return std::fabs(a - b) < 1e-9; }
int main() {
  { MovingAverage m(3); for (int i = 1; i <= 5; ++i) m.add(i); check("window3_sequence", near(m.value(), 4.0)); }
  { MovingAverage m(1); m.add(2); m.add(9); check("window1_keeps_latest", near(m.value(), 9.0)); }
  { MovingAverage m(4); m.add(2); m.add(4); check("partial_fill", near(m.value(), 3.0)); }
  { MovingAverage m(3); check("empty_is_zero", near(m.value(), 0.0)); }
  { MovingAverage m(0); m.add(5); m.add(7); check("window0_acts_as_1", near(m.value(), 7.0)); }
  { MovingAverage m(2); m.add(1); m.add(2); m.add(3); check("exact_window_boundary", near(m.value(), 2.5)); }
  { HitCounter c; std::thread a([&] { for (int i = 0; i < 50000; ++i) c.hit(); }), b([&] { for (int i = 0; i < 50000; ++i) c.hit(); }),
      d([&] { for (int i = 0; i < 50000; ++i) c.hit(); }), e([&] { for (int i = 0; i < 50000; ++i) c.hit(); });
    a.join(); b.join(); d.join(); e.join(); check("counter_is_thread_safe", c.count() == 200000); }
  return SUMMARY();
}
)CMA";

// ------------------------------------------------------------------ Friday: security
const char* kRecVuln = R"CMA(#pragma once
#include <cstddef>
#include <cstring>
#include <optional>
#include <string>
#include <vector>
// Wire format: repeated [u8 len][len bytes]. parse_records must return std::nullopt for ANY truncated record
// or when the total payload exceeds kMaxTotal. It must never read out of bounds, whatever the input.
inline constexpr std::size_t kMaxTotal = 1024;
inline std::optional<std::vector<std::string>> parse_records(const unsigned char* data, std::size_t n) {
  std::vector<std::string> out;
  std::size_t pos = 0, total = 0;
  while (pos < n) {
    std::size_t len = data[pos++];
    out.emplace_back(reinterpret_cast<const char*>(data + pos), len);
    pos += len;
    total += len;
  }
  return out;
}
// copy_name: copy NUL-terminated src into dst (capacity dst_len including the terminator).
// Returns false if it does not fit (then dst[0] = 0 when dst_len > 0), or if dst is null / dst_len is 0.
inline bool copy_name(char* dst, std::size_t dst_len, const char* src) {
  std::strcpy(dst, src);
  return true;
}
)CMA";
const char* kRecRef = R"CMA(#pragma once
#include <cstddef>
#include <cstring>
#include <optional>
#include <string>
#include <vector>
inline constexpr std::size_t kMaxTotal = 1024;
inline std::optional<std::vector<std::string>> parse_records(const unsigned char* data, std::size_t n) {
  if (data == nullptr && n != 0) return std::nullopt;
  std::vector<std::string> out;
  std::size_t pos = 0, total = 0;
  while (pos < n) {
    const std::size_t len = data[pos++];
    if (len > n - pos) return std::nullopt;
    total += len;
    if (total > kMaxTotal) return std::nullopt;
    out.emplace_back(reinterpret_cast<const char*>(data + pos), len);
    pos += len;
  }
  return out;
}
inline bool copy_name(char* dst, std::size_t dst_len, const char* src) {
  if (dst == nullptr || dst_len == 0) return false;
  const std::size_t n = std::strlen(src);
  if (n >= dst_len) { dst[0] = '\0'; return false; }
  std::memcpy(dst, src, n + 1);
  return true;
}
)CMA";
const char* kRecHidden = R"CMA(#include "records.hpp"
#include <cstring>
using Bytes = std::vector<unsigned char>;
static auto parse(const Bytes& b) { return parse_records(b.data(), b.size()); }
int main() {
  { Bytes b{3, 'a', 'b', 'c', 2, 'x', 'y'}; auto r = parse(b); check("valid_two_records", r && r->size() == 2 && (*r)[0] == "abc" && (*r)[1] == "xy"); }
  { Bytes b; auto r = parse(b); check("empty_input_ok", r && r->empty()); }
  { Bytes b{0, 0}; auto r = parse(b); check("zero_length_records", r && r->size() == 2 && (*r)[0].empty()); }
  { Bytes b{5, 'a', 'b'}; check("truncated_payload_rejected", !parse(b).has_value()); }
  { Bytes b{1, 'a', 3}; check("dangling_length_byte_rejected", !parse(b).has_value()); }
  { Bytes b; for (int i = 0; i < 5; ++i) { b.push_back(255); b.insert(b.end(), 255, 'z'); } check("total_over_cap_rejected", !parse(b).has_value()); }
  { Bytes b; for (int i = 0; i < 4; ++i) { b.push_back(255); b.insert(b.end(), 255, 'z'); } b.push_back(4); b.insert(b.end(), 4, 'q');
    auto r = parse(b); check("total_exactly_cap_ok", r && r->size() == 5); }
  { std::vector<char> d(8); check("copy_fits", copy_name(d.data(), d.size(), "abc") && std::strcmp(d.data(), "abc") == 0); }
  { std::vector<char> d(4); check("copy_exact_fit", copy_name(d.data(), d.size(), "abc") && std::strcmp(d.data(), "abc") == 0); }
  { std::vector<char> d(3, 'x'); bool r = copy_name(d.data(), d.size(), "abcdefghijklmnop"); check("copy_too_long_rejected_safely", !r && d[0] == '\0'); }
  { char c = 'x'; check("copy_zero_capacity", !copy_name(&c, 0, "a") && !copy_name(nullptr, 4, "a")); }
  return SUMMARY();
}
)CMA";

std::vector<Exercise> build() {
  std::vector<Exercise> v;
  { Exercise e; e.id = 1; e.stem = "mon-critique"; e.title = "Read & critique: session cache"; e.kind = ExerciseKind::ReadCritique; e.grade = GradeKind::Findings;
    e.brief = "Review review/target.cpp. It has several real defects (bugs, concurrency, memory, security).\nWrite findings.md, one finding per line: `<line>: <what is wrong, why it matters, how you would prove it with a test>`.\nFalse positives cost you. Then run: cma exercise grade --dir .";
    e.starter = {{"review/target.cpp", kTarget}, {"findings.md", "# Findings (one per line:  <line>: <issue, impact, test idea>)\n"}};
    e.target_file = "review/target.cpp";
    e.defects = {{"std::strcpy(s->user", {"overflow", "strcpy", "bounds", "buffer", "strncpy"}, true},
                 {"g_sessions[token] = s", {"race", "mutex", "lock", "thread", "synchron", "leak", "overwrit"}, false},
                 {"std::strcmp(presented", {"constant-time", "constant time", "timing", "side-channel", "compare"}, true},
                 {"g_sessions.erase(it)", {"iterator", "invalid", "erase", "undefined", "use-after", "skip"}, false},
                 {"total / g_sessions.size()", {"zero", "empty", "division", "divide", "unsigned"}, false}};
    e.hints = {"Five defects: two are security-relevant, one is a concurrency defect, one is undefined behavior while iterating a container, one is an arithmetic edge case.",
               "Look at: copying into a fixed-size field; access to the shared map; how the two token strings are compared; what erase does to the loop iterator; what happens when the map is empty."};
    v.push_back(e); }
  { Exercise e; e.id = 2; e.stem = "tue-ring-buffer"; e.title = "Build test-first: RingBuffer<T>"; e.kind = ExerciseKind::Build; e.header = "ring.hpp";
    e.brief = "Implement RingBuffer<T> in src/ring.hpp to the contract in the header comment.\n1) Write tests in tests/learner_tests.cpp FIRST (use CHECK from mini.hpp) and watch them fail.\n2) Implement. 3) Your tests must pass on your code AND catch faulty implementations (the grader mutates a reference).\nThen: cma exercise grade --dir .";
    e.starter = {{"src/ring.hpp", kRingStub}}; e.reference = {{"src/ring.hpp", kRingRef}}; e.hidden = {{"hidden_main.cpp", with_case(kRingHidden)}};
    e.mutants = {{"src/ring.hpp", "if (capacity == 0) throw std::invalid_argument(\"capacity must be > 0\");", ""},
                 {"src/ring.hpp", "head_ = (head_ + 1) % buf_.size();", "head_ = head_ + 1; if (head_ >= buf_.size() - 1) head_ = 0;"},
                 {"src/ring.hpp", "bool full() const { return size_ == buf_.size(); }", "bool full() const { return size_ + 1 >= buf_.size() && size_ > 0; }"},
                 {"src/ring.hpp", "if (empty()) return std::nullopt;", "if (empty()) return T{};"}};
    e.hints = {"Track head_ and size_ rather than head/tail indices: the write position is (head_ + size_) % capacity.",
               "std::vector<std::optional<T>> storage lets you support move-only T and empty slots without requiring a default-constructible T."};
    v.push_back(e); }
  { Exercise e; e.id = 3; e.stem = "wed-report-refactor"; e.title = "Refactor: format_report"; e.kind = ExerciseKind::Refactor; e.refactor = true; e.header = "report.hpp";
    e.brief = "src/report.hpp works but is a nest of branches. Refactor it for clarity with NO behavior change.\n1) First write characterization tests in tests/learner_tests.cpp that pin today's behavior (boundaries, out-of-range, ties, rounding, empty).\n2) Refactor in small steps keeping them green. The grader checks hidden behavior, measures complexity reduction, and mutates your behavior to see if your tests notice.\nThen: cma exercise grade --dir .";
    e.starter = {{"src/report.hpp", kReportMessy}}; e.reference = {{"src/report.hpp", kReportRef}}; e.hidden = {{"hidden_main.cpp", with_case(kReportHidden)}};
    e.mutants = {{"src/report.hpp", "{80, \"B\"}", "{81, \"B\"}"}, {"src/report.hpp", "if (score < 0 || score > 100) return \"?\";", "if (score < 0) return \"?\";"},
                 {"src/report.hpp", "static_cast<double>(total) / static_cast<double>(rows.size())", "static_cast<double>(total / static_cast<int>(rows.size()))"},
                 {"src/report.hpp", "if (score > best)", "if (score >= best)"}};
    e.hints = {"The grade ladder is data, not control flow: think about a table of (minimum score, grade) pairs and early returns.",
               "Split into grade_of(score) and format_report(rows); in the loop only accumulate. Keep the exact tie-breaking (strict > and <) and initial best/worst values."};
    v.push_back(e); }
  { Exercise e; e.id = 4; e.stem = "thu-stats-debug"; e.title = "Debug: moving average + hit counter"; e.kind = ExerciseKind::Debug; e.sanitizer = "thread"; e.header = "stats.hpp";
    e.brief = "src/stats.hpp contains planted bugs (one logic, one concurrency). Reproduce each, find the ROOT cause, fix it, and add regression tests in tests/learner_tests.cpp that fail on the buggy version.\nThe grader runs hidden tests under ThreadSanitizer.\nThen: cma exercise grade --dir .";
    e.starter = {{"src/stats.hpp", kStatsBug}}; e.reference = {{"src/stats.hpp", kStatsRef}}; e.hidden = {{"hidden_main.cpp", with_case(kStatsHidden)}};
    e.mutants = {{"src/stats.hpp", "if (samples_.size() > window_) samples_.erase", "if (samples_.size() > window_ + 1) samples_.erase"},
                 {"src/stats.hpp", "window_(window ? window : 1)", "window_(window)"}};
    e.hints = {"Two independent bugs. For the first, print the buffer after each add() with window 3 and compare with what you expect.",
               "For the second, ThreadSanitizer will name the racing accesses. Ask what makes ++count_ non-atomic and which standard tool fixes it without a lock."};
    v.push_back(e); }
  { Exercise e; e.id = 5; e.stem = "fri-record-parser"; e.title = "Security: record parser"; e.kind = ExerciseKind::SecurityReview; e.security_focus = true; e.header = "records.hpp";
    e.brief = "src/records.hpp parses untrusted bytes and copies names. Find every memory-safety / contract violation, fix them, and add regression tests (including hostile inputs) that fail on the vulnerable version.\nThe grader runs hidden tests under AddressSanitizer + UBSan.\nThen: cma exercise grade --dir .";
    e.starter = {{"src/records.hpp", kRecVuln}}; e.reference = {{"src/records.hpp", kRecRef}}; e.hidden = {{"hidden_main.cpp", with_case(kRecHidden)}};
    e.mutants = {{"src/records.hpp", "if (len > n - pos) return std::nullopt;", ""}, {"src/records.hpp", "if (total > kMaxTotal) return std::nullopt;", ""},
                 {"src/records.hpp", "if (n >= dst_len) { dst[0] = '\\0'; return false; }", ""}};
    e.hints = {"Three defects. Ask of every length you read from the wire: is it checked against what actually remains?",
               "Compare against the documented limits (kMaxTotal) and against the capacity argument of copy_name. Test with buffers allocated EXACTLY to size so ASan sees the overflow."};
    v.push_back(e); }
  return v;
}
}  // namespace
const std::vector<Exercise>& exercise_bank() { static const std::vector<Exercise> b = build(); return b; }
const char* mini_header_text() { return kMini; }
}  // namespace cma
