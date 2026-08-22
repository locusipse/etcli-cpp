# etcli Agent Guide

## Identity

- **Project:** etcli
- **Purpose:** A C++26 modules-only, allocation-free CLI and argument-parsing
  library, intended to be driven entirely by reflection.
- **Stack:** C++26, module interface units only, `import std;`, pinned
  Homebrew LLVM 22.1.8 + libc++, CMake 4.4 + Ninja, CPM for the one
  dependency (Catch2, tests only). No headers, no runtime allocation, no
  macros in the public surface.
- **Repo shape:** The argpcli port has landed (M1). Declaration, validation,
  parsing, conversion, actions, and typed results all work; help and error
  rendering do not exist yet. `docs/roadmap.md` is authoritative for what
  exists — read it before assuming a capability.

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
  paths arrive with allocation-guard coverage in the same change.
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
```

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

## The seam is not yet load-bearing

Worth knowing before you reason about ADR 0003: the ported declaration API is
*value*-based (`cmd({...})`, `opt({...})`), while `etcli:introspect` is
*type*-based. Nothing in the ported code inspects a spec type, so rule 1 is
currently satisfied by vacuum rather than by design.

Do not read that as "the seam is decorative" and route around it. The next
substantial step (docs/roadmap.md M1 tail) is a `cmd_from<Spec>()` bridge
that derives a declaration tree from `fields_of<Spec>()`. Once that exists,
rule 1 becomes real, and M4 is a swap instead of a rewrite. New code that
inspects a caller's type directly makes that harder in proportion to how much
of it there is.

## If you need argpcli again

Source of truth is `locumipsum/argpcli`, branch
`feat/argpcli-m1-declaration` — not `main`, and not the older in-tree copy at
`locumipsum/etc/src/argpcli`. Its `HANDOFF.md` warns that its roadmap
checkboxes and CLAUDE.md status paragraph both lag its implementation.

Still unported there and still wanted here: the compile-fail lane
(`tests/compile_fail/`, 24 cases) and the fuzz lane (`tests/fuzz/`).
