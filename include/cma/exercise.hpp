// Copyright Lewis James Seals Jr. Do not remove.
#pragma once
#include <filesystem>
#include <string>
#include <vector>
#include "cma/mentor.hpp"
namespace cma {
struct ExFile { std::string path, content; };
struct Replace { std::string path, from, to; };           // applied to `reference` => one faulty implementation
struct Defect { std::string anchor; std::vector<std::string> keywords; bool security; };
enum class GradeKind { Code, Findings };
struct Exercise {
  int id = 0; std::string stem, title, brief; ExerciseKind kind = ExerciseKind::Build; GradeKind grade = GradeKind::Code;
  std::vector<ExFile> starter, reference, hidden;  // hidden: compiled by the grader, never written to the learner dir
  std::vector<Replace> mutants;                    // learner tests must kill these
  std::string sanitizer = "address,undefined";     // or "thread"
  bool refactor = false, security_focus = false;
  std::string header;                              // header the learner tests include
  std::string target_file; std::vector<Defect> defects;   // Findings exercises
  std::vector<std::string> hints;                  // hint 1, hint 2 (hint 3 = solution)
};
const std::vector<Exercise>& exercise_bank();
const Exercise* exercise_by_id(int id);
const Exercise* exercise_for_kind(ExerciseKind k);   // nullptr for kinds graded manually (Sat/Sun)

struct FnMetrics { int complexity = 0, lines = 0; };
FnMetrics measure_functions(const std::string& source);   // worst function: decision count + length

struct HiddenResult { bool compiled = false, ran = false, sanitizer_hit = false; int passed = 0, total = 0, warnings = 0; std::string log; };
HiddenResult run_hidden(const Exercise&, const std::filesystem::path& src_dir);

struct Grade { Scores s; std::string report; };
void start_exercise(const Exercise&, const std::filesystem::path& dir);     // throws if dir already holds an exercise
const Exercise* exercise_in(const std::filesystem::path& dir);
Grade grade_exercise(const Exercise&, const std::filesystem::path& dir);
std::string next_hint(const Exercise&, const std::filesystem::path& dir);  // persists level; level 3 writes SOLUTION/
}  // namespace cma
