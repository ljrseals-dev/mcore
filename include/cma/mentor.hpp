// Copyright Lewis James Seals Jr. Do not remove.
#pragma once
#include <chrono>
#include <string>
#include <vector>
namespace cma {
enum class ExerciseKind { ReadCritique, Build, Refactor, Debug, SecurityReview, SystemsDesign, OwnRepos };
ExerciseKind exercise_for(std::chrono::weekday wd);          // Mon..Sun rotation
std::string to_string(ExerciseKind);
std::string exercise_file_stem(ExerciseKind);                  // mon, tue, ...
std::chrono::weekday weekday_of(int y, unsigned m, unsigned d);

struct Scores {
  int correctness = 0, clarity = 0, testing = 0, security = 0;
  bool valid() const;                  // every category 1..5
  bool all_at_least(int n) const;
};
struct SessionRecord { int id = 0; std::string date, title; Scores s; };

// Hint ladder: nudge -> bigger hint -> solution. The solution is locked until level 3 is explicitly requested.
class HintLadder {
 public:
  enum Level { None = 0, Nudge = 1, Clue = 2, Solution = 3 };
  Level request() { if (level_ < Solution) level_ = static_cast<Level>(level_ + 1); return level_; }
  Level level() const { return level_; }
  bool solution_unlocked() const { return level_ == Solution; }
 private:
  Level level_ = None;
};

class Progress {
 public:
  static constexpr int kStartDifficulty = 3, kMaxDifficulty = 5;
  void add(SessionRecord r) { recs_.push_back(std::move(r)); }
  const std::vector<SessionRecord>& records() const { return recs_; }
  int difficulty() const;              // +1 per 3 consecutive sessions with all categories >= 4 (streak resets)
  bool needs_remedial() const;         // latest session has any score <= 2
  std::vector<std::string> weaknesses(size_t n = 3) const;
  std::string render_markdown(const std::string& start_date) const;
  static Progress parse_markdown(const std::string& md, std::string* start_date = nullptr);
 private:
  std::vector<SessionRecord> recs_;
};
std::string weekly_review(const Progress& p);
}  // namespace cma
