# etcli Agent Guide

## Identity

- **Project:** etcli
- **Purpose:** A C++26 modules-only, allocation-free CLI and argument-parsing
  library, intended to be driven entirely by reflection.
- **Stack:** C++26, module interface units only, `import std;`, pinned
  Homebrew LLVM 22.1.8 + libc++, CMake 4.4 + Ninja, CPM for the one
  dependency (Catch2, tests only). No headers, no runtime allocation, no
  macros in the public surface.
- **Repo shape:** Feature-complete for a first consumer. Declaration (written
  or derived from a struct), validation, parsing, conversion, actions, typed
  results, and help/diagnostic rendering all work. Still open: the
  reflection itself and integration into a real consumer. `docs/roadmap.md` is
  authoritative — read it before assuming a capability.

## Read first

1. `docs/adr/` — 0001 (modules only), 0002 (allocation-free), 0003 (the
   introspection seam). These are the invariants; nothing here is a
   preference.
2. `docs/toolchain-parity.md` — the pin, and the two reflection probes whose
   failure is the reason ADR 0003 exists.
3. `docs/roadmap.md` — do not assume a capability exists because the README
   describes the library's purpose.

## Hard rules

- **Modules only.** No `.h`/`.hpp` anywhere. No textual `#include <...>` in a
  library unit — `import std;` only. Test TUs may include Catch2 headers, in
  include-then-import order. `cmake/invariants.cmake` fails configure on
  violations; do not weaken it to land a change.
- **No dynamic allocation** in parsing, conversion, results, errors,
  rendering, or dispatch. Capacity exhaustion is a structured error or a
  compile error, never silent truncation, never a heap fallback. New runtime
  paths arrive with allocation-guard coverage in the same change. Rendering is
  where this is easiest to abandon by accident — anything that returns text
  writes into a caller's `span<char>` via `text_sink` and reports truncation,
  never returns an owning string.
- **A new compile-time rule arrives with a compile-fail fixture.** If you add
  a `static_assert` or validator that rejects a malformed declaration, add a
  case under `tests/compile_fail/` and register it in `tests/CMakeLists.txt`
  with the marker text your diagnostic emits. A rule with no fixture can be
  deleted later and nothing will notice — which is precisely how compile-time
  guarantees rot.
- **Anything that touches argv or writes into a caller's buffer belongs in the
  fuzz walk.** `tests/fuzz/token_fuzzer.cpp` parses a hostile token stream and
  then renders from the result, into both a generous and a deliberately tiny
  buffer, so the truncation path runs on every input. A new surface that reads
  untrusted input or does bounds arithmetic over caller storage should be
  touched there in the same change.
- **Declaration vocabulary that nothing enforces is a bug, not a TODO.** A
  field a caller can set that the parser reads and ignores is a silent wrong
  answer: the declaration says one thing and the runtime does another, with no
  diagnostic. `option_node::required_` and every `constraint_node` were exactly
  that until the postcondition checks in `:parse_state` landed. Still inert and
  still owed (docs/roadmap.md M2.5): `option_node::default_value_`, positional
  value conversion, and populating `command_result`. Do not add a new
  declaration field without the code that acts on it.

- **Help layout is asserted exactly.** `render.t.cpp` compares whole pages
  under `static_assert`. Changing spacing, section order, or wording is
  supposed to fail the build and be re-approved by editing an expectation —
  help text is a user interface, and a test that only checked "contains
  --verbose" would let it rot while staying green.
- **Introspection only through `etcli:introspect`.** No parser, validator,
  renderer, or result type may inspect a spec type directly — they consume
  `field_info`. Nothing outside the seam names `describe`. Constrain on the
  `described` concept, never on the existence of a specialization. The seam
  is `consteval` and stays that way.
- **Everything spec-shaped is `consteval`; everything argv-shaped is
  `constexpr`.** Keep the parse path constant-evaluable so tests can
  `static_assert` whole parses — the suite's 450 `static_assert`s are only
  possible because nothing in that path escapes constant evaluation. Losing
  that is a real regression even when the runtime behavior is unchanged.
- **One library target.** Module partitions all belong to the `etcli` target
  (`cmake/module.cmake`); splitting them across targets produces duplicate
  BMI ownership that Ninja reports as a dependency cycle.
- **Pinned tools.** Use `/opt/homebrew/opt/llvm/bin/clang-format` and
  `clang-tidy`, not whatever `PATH` finds. These are versioned dialects.

## Build and test

```sh
cmake --preset debug && cmake --build --preset debug && ctest --preset debug
make asan       # ASan + UBSan — the failure mode that replaces heap bugs here
make release
make lint       # clang-format + clang-tidy + doxygen; needs a BUILT debug tree
make format     # rewrite in place

ctest --preset debug -L compile-fail   # just the must-not-compile lane
ctest --preset debug -L fuzz           # deterministic seed-corpus replay
ctest --preset debug -R consumer_check # just the installed-package gate
cmake --build --preset debug --target fuzz-smoke   # 30s exploratory fuzz run
```

`compile_fail.*` and `consumer_check` drive the build system, so they hold a
shared `RESOURCE_LOCK` and never run concurrently with each other — `ctest -j`
is safe. `tests/compile_fail/` is excluded from `make lint`: those fixtures
are supposed to be ill-formed.

All gates are green as of the M1 port commit. `make lint` requires a
built debug tree, not merely a configured one: clang-tidy needs a compilation
database with materialized module BMIs.

Doxygen runs with `WARN_AS_ERROR=YES` over `src/`, so every exported entity
needs a doc comment — including `@param`/`@return`. A new export without docs
fails the gate.

## Conventions

- Identifier naming is enforced by clang-tidy: `lower_case` everywhere, `_`
  suffix on public non-static members, `_` prefix on private members, and
  `CamelCase` template parameters as the deliberate exception — the visual
  signal separating a template parameter from a concrete type. Static data
  members are plain `lower_case` with no suffix (this catches people out;
  `describe<T>::fields`, not `fields_`).
- Partition files are `etcli-<partition>.cppm` for partition
  `etcli:<partition>`. Only `etcli.cppm` re-exports; a consumer writes
  `import etcli;` and never names a partition.
- Comments explain why, not what. The existing files are the reference for
  density: a decision that took thought gets a paragraph, a mechanical line
  gets nothing.
- Warning carve-outs are scoped to the target that needs them and recorded in
  `docs/toolchain-parity.md` § Warning-set carve-outs. Never global.

## etcli's renderer is a default, not a requirement

A consumer with its own byte-exact help format renders it themselves, from the
declaration tree — every field of `command_node`, `option_node`, and
`positional_node` is exported for exactly that reason.
`tests/foreign_renderer.t.cpp` is the standing proof, reproducing planar's
help format byte-for-byte using only public types.

Keep it that way. If something a foreign renderer needs is only reachable
through `detail`, that is a gap in the exported surface, not a reason for the
consumer to reach in.

## The two front doors

etcli has two ways to declare a CLI, and both are supported:

- The **value API** — `cmd({...})`, `opt({...})`, `pos({...})`. Full
  expressive range: aliases, constraint groups, choice sets, `append`/`count`
  actions, per-command capacity profiles.
- The **derived API** — `cmd_from<Spec>()` over a described struct
  (`etcli:derive`). Concise, and the path reflection eventually makes
  automatic.

They are not parallel implementations. `cmd_from<Spec>()` produces an ordinary
`command_tree`, and `derive.t.cpp` asserts it is `static_assert`-equal to the
hand-written equivalent. Keep it that way: if you add behavior to derivation
that the value API cannot express, you have created a second declaration
system, and the equality assertions will tell you so.

What is deliberately NOT derivable, and should stay that way: `append` and
`count` actions (statements about repetition, not properties of a type),
`choice` value sets (a closed candidate list is authored, not inferred), and a
command's name, summary, and subcommand structure (facts about the program,
which reflection will not supply either — they are arguments to `cmd_from`).

## If you need argpcli again

Source of truth is `locumipsum/argpcli`, branch
`feat/argpcli-m1-declaration` — not `main`, and not the older in-tree copy at
`locumipsum/etc/src/argpcli`. Its `HANDOFF.md` warns that its roadmap
checkboxes and CLAUDE.md status paragraph both lag its implementation.

Still unported there and still wanted here: the compile-fail lane
(`tests/compile_fail/`, 24 cases) and the fuzz lane (`tests/fuzz/`).
