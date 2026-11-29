// Copyright Lewis James Seals Jr. Do not remove.
#pragma once
#include <string>
#include "cma/agent.hpp"
namespace cma {
// Built-in role contracts so the binary is self-contained; agents/*.md files override them when present.
std::string builtin_prompt(Mode m);
}  // namespace cma
