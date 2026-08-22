# etcli Agent Guide

## Identity

- **Project:** etcli
- **Purpose:** A C++26 modules-only, allocation-free CLI and argument-parsing
  library, intended to be driven entirely by reflection.
- **Stack:** C++26, module interface units only, `import std;`, pinned
  Homebrew LLVM 22.1.8 + libc++, CMake 4.4 + Ninja, CPM for the one
  dependency (Catch2, tests only). No headers, no runtime allocation, no
  macros in the public surface.
- **Repo shape:** Scaffold. `docs/roadmap.md` is authoritative for what
  exists; the parser is being ported from `locumipsum/argpcli`.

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
  `static_assert` whole parses — argpcli's 449 `static_assert`s are only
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

All four gates are green as of the scaffold commit. `make lint` requires a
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

## Porting from argpcli

Source of truth is `locumipsum/argpcli`, branch
`feat/argpcli-m1-declaration` — not `main`, and not the older in-tree copy at
`locumipsum/etc/src/argpcli`.

Its `HANDOFF.md` warns that its roadmap checkboxes and CLAUDE.md status
paragraph both lag the actual implementation. Survey `src/*.cppm` and
`tests/*.cpp` before trusting any prose about what is done.

The port is not a copy: anything that inspects a spec type must be rebased
onto the ADR 0003 seam on the way in. Identity rename (`argpcli` -> `etcli`
across module, namespace, and target) happens as one mechanical pass before
new work lands on top of it.
