// Copyright Lewis James Seals Jr. Do not remove.
// Hermetic unit tests for the neuro-symbolic verifier core.
#include "nsv/facts.hpp"
#include "nsv/gates.hpp"
#include "nsv/loop.hpp"
#include "nsv/memory.hpp"
#include "nsv/verify.hpp"
#include <algorithm>
#include <cassert>
#include <iostream>
#include <map>
#include <memory>
#include <string>
#include <vector>

using namespace nsv;

static int g_fail = 0;
#define CHECK(cond) do { if (!(cond)) { std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << " " #cond "\n"; ++g_fail; } } while(0)

// Real sample from MotoFanRu/IDA_Decompiler_M-CORE README (BAP_AnyStateExit fragment).
static const char* kSample = R"(
int BAP_AnyStateExit(int a1)
{
  int v3;
  if ( *(int *)(a1 + 28) )
  {
    UIS_Delete(*(int *)(a1 + 28));
    *(int *)(a1 + 28) = 0;
  }
  return v3;
}
)";

void test_parse() {
  Facts f = parse_pseudocode(kSample);
  CHECK(f.name == "BAP_AnyStateExit");
  CHECK(f.args.size() == 1 && f.args[0] == "a1");
  CHECK(!f.derefs.empty());
  bool saw28 = false;
  for (auto& d : f.derefs)
    if (d.base == "a1" && d.offset == 28 && d.width == 4) saw28 = true;
  CHECK(saw28);
  bool saw_call = false;
  for (auto& c : f.calls)
    if (c.name == "UIS_Delete" && c.argc == 1) saw_call = true;
  CHECK(saw_call);
}

void test_gates() {
  Facts f = parse_pseudocode(kSample);
  std::map<std::string, std::string> taken;

  Proposal good_field;
  good_field.kind = Kind::StructField;
  good_field.target = "a1";
  good_field.field = "ui_handle";
  good_field.offset = 28;
  good_field.size = 4;
  good_field.confidence = 0.9;
  CHECK(check_local(f, good_field, taken).ok);

  Proposal bad_off = good_field;
  bad_off.offset = 40;
  CHECK(!check_local(f, bad_off, taken).ok);

  Proposal bad_size = good_field;
  bad_size.size = 2;
  CHECK(!check_local(f, bad_size, taken).ok);

  Proposal rename;
  rename.kind = Kind::RenameVar;
  rename.target = "a1";
  rename.name = "state";
  rename.confidence = 0.8;
  CHECK(check_local(f, rename, taken).ok);

  Proposal kw = rename;
  kw.name = "int";
  CHECK(!check_local(f, kw, taken).ok);

  Proposal fn;
  fn.kind = Kind::RenameFunc;
  fn.target = "UIS_Delete";
  fn.name = "ui_delete";
  fn.argc = 1;
  fn.confidence = 0.7;
  CHECK(check_local(f, fn, taken).ok);

  Proposal bad_argc = fn;
  bad_argc.argc = 3;
  CHECK(!check_local(f, bad_argc, taken).ok);
}

void test_semantic_gate() {
  std::string before = "if (a1 == 0) return;";
  std::string after  = "if (state == 0) return;";
  CHECK(only_identifiers_changed(before, after));
  std::string bad = "if (a1 == 1) return;";
  CHECK(!only_identifiers_changed(before, bad));
}

void test_verify_and_apply() {
  std::vector<Proposal> props;
  Proposal p1; p1.kind = Kind::StructField; p1.target = "a1"; p1.field = "ui_handle";
  p1.offset = 28; p1.size = 4; p1.confidence = 0.9;
  Proposal p2; p2.kind = Kind::RenameVar; p2.target = "a1"; p2.name = "state"; p2.confidence = 0.8;
  Proposal p3; p3.kind = Kind::StructField; p3.target = "a1"; p3.field = "extra";
  p3.offset = 40; p3.size = 4; p3.confidence = 0.6;
  props = {p1, p2, p3};

  auto vr = verify(kSample, props);
  CHECK(vr.accepted.size() == 2);
  CHECK(vr.rejected.size() == 1);
  auto out = apply_renames(kSample, vr.accepted);
  CHECK(only_identifiers_changed(kSample, out));
  CHECK(out.find("state") != std::string::npos);
}

void test_memory_max_width() {
  Memory mem;
  mem.note_width("g:buf_len", 2);
  mem.note_width("g:buf_len", 4);  // max becomes 4

  Proposal u16; u16.kind = Kind::SetType; u16.target = "g:buf_len"; u16.ctype = "u16";
  u16.confidence = 0.9;
  auto r1 = mem.try_accept_shared(u16, "f1");
  CHECK(!r1.ok);  // 2 < global max 4

  Proposal u32 = u16; u32.ctype = "u32"; u32.confidence = 0.7;
  auto r2 = mem.try_accept_shared(u32, "f2");
  CHECK(r2.ok);
}

void test_loop_scripted() {
  // Round 1: bad offset. Round 2: corrected.
  auto replies = std::make_shared<std::vector<std::string>>();
  replies->push_back(R"JSON({"proposals":[{"kind":"struct_field","target":"a1","value":{"field":"x","offset":40,"size":4},"confidence":0.8,"rationale":"guess"}]})JSON");
  replies->push_back(R"JSON({"proposals":[{"kind":"struct_field","target":"a1","value":{"field":"ui_handle","offset":28,"size":4},"confidence":0.9,"rationale":"deref a1+28"}]})JSON");
  replies->push_back(R"JSON({"proposals":[]})JSON");
  auto idx = std::make_shared<size_t>(0);
  ModelFn model = [replies, idx](const std::string&) {
    size_t i = std::min(*idx, replies->size() - 1);
    ++(*idx);
    return (*replies)[i];
  };
  LoopConfig cfg;
  cfg.system_prompt = "test";
  cfg.max_rounds = 3;
  auto r = run_loop(kSample, model, cfg);
  CHECK(r.accepted.size() == 1);
  CHECK(r.accepted[0].field == "ui_handle");
  CHECK(r.rounds >= 2);
}

void test_json_roundtrip_memory() {
  Memory mem;
  Proposal p; p.kind = Kind::RenameFunc; p.target = "UIS_Delete"; p.name = "ui_delete";
  p.confidence = 0.8;
  mem.try_accept_shared(p, "BAP_AnyStateExit");
  auto text = mem.to_json();
  auto mem2 = Memory::from_json(text);
  CHECK(mem2.store().size() == 1);
  CHECK(mem2.find("rename_func:UIS_Delete") != nullptr);
}

int main() {
  test_parse();
  test_gates();
  test_semantic_gate();
  test_verify_and_apply();
  test_memory_max_width();
  test_loop_scripted();
  test_json_roundtrip_memory();
  if (g_fail) {
    std::cerr << g_fail << " check(s) failed\n";
    return 1;
  }
  std::cout << "all checks passed\n";
  return 0;
}
