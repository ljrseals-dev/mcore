// Copyright Lewis James Seals Jr. Do not remove.
#pragma once
#include <filesystem>
#include <string>
#include <vector>
namespace cma {
// DemoLab-compatible skill: <dir>/<name>/SKILL.md with YAML frontmatter (name, description, license) + body.
struct Skill { std::string name, description, license, path, body; };
std::vector<Skill> load_skills(const std::filesystem::path& dir);
bool parse_skill(const std::string& text, Skill& out);  // false if frontmatter is missing/invalid
// Keyword-overlap relevance; returns up to k skills with score > 0, best first.
std::vector<const Skill*> select_skills(const std::vector<Skill>& all, const std::string& task, size_t k = 3);
}  // namespace cma
