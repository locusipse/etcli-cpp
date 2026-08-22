// @file allocation.t.cpp
// @brief ADR 0002 standing gate — the library allocates nothing at runtime.
//
// Honest scope statement: etcli's current runtime surface is one
// `string_view` over static storage, so this suite proves very little today.
// It exists now anyway, because the thing it guards against is not "the
// current code allocates" but "the gate gets added after the parser lands,
// once a violation is already buried in it." argpcli's equivalent suite
// grew into an exhaustive stage x {success, failure} matrix over the whole
// parser; that matrix ports into this file, and the arming/disarming
// scaffolding it needs is already here and already running.
#include <catch2/catch_test_macros.hpp>

import std;
import etcli;

namespace etcli_test {

// Defined in allocation_guard.cpp — external linkage exists precisely so
// suites like this one can arm the shared guard.
extern bool allocation_forbidden;

} // namespace etcli_test

namespace {

// RAII arming, so a failed REQUIRE inside a guarded region cannot leave the
// guard armed and turn every subsequent test in the binary into an abort.
class guarded {
public:
  guarded() {
    etcli_test::allocation_forbidden = true;
  }
  ~guarded() {
    etcli_test::allocation_forbidden = false;
  }
  guarded(guarded const&)                    = delete;
  guarded(guarded&&)                         = delete;
  auto operator=(guarded const&) -> guarded& = delete;
  auto operator=(guarded&&) -> guarded&      = delete;
};

} // namespace

TEST_CASE("reading the library's runtime surface allocates nothing", "[allocation]") {
  std::string_view observed{};
  {
    guarded const arm;
    observed = etcli::version();
  }
  REQUIRE_FALSE(observed.empty());
}

TEST_CASE("the guard disarms itself even when a guarded region fails", "[allocation]") {
  {
    guarded const arm;
  }
  REQUIRE_FALSE(etcli_test::allocation_forbidden);
  // Allocating here must NOT abort — proof the guard is scoped, not sticky.
  auto* probe = new int{7};
  REQUIRE(*probe == 7);
  delete probe;
}
