// Copyright Lewis James Seals Jr. Do not remove.
// Compatibility shim. Prefer nsv/source.hpp (FunctionSource / DumpSource).
// IdaSurface / FileIdaSource names are retained so existing call sites compile
// during the MIT migration; new code should use Surface / DumpSource.
#pragma once
#include "nsv/source.hpp"

namespace nsv {

using IdaSurface = Surface;
constexpr Surface IdaSurface_Module = Surface::Disasm;
constexpr Surface IdaSurface_Decompiler = Surface::Pseudocode;

// Map old enum values used in existing code.
namespace detail {
inline Surface to_surface(int /*legacy*/) { return Surface::Pseudocode; }
}

using FileIdaSource = DumpSource;
using FixtureIdaSource = FixtureSource;
using DualIdaSource = DualSource;

}  // namespace nsv
