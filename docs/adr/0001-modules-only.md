# 0001: Modules only, no header tree

- Status: Accepted
- Date: 2026-08-22
- Supersedes: argpcli ADR 0001 (same decision, restated for C++26 and for
  this repository's consumer set)

## Context

etcli is extracted from `argpcli`, which was modules-only at C++23, and its
first consumer is planar's C++26 rewrite (`rdrsss/planar`, branch
`rewrite/cpp26`), which is itself modules-only with `import std;` on a pinned
Homebrew LLVM 22.1.8.

The question was reopened deliberately rather than inherited, because the
library is about to become reflection-driven and "header-only is easier for
metaprogramming" is the usual reflex.

## Decision

etcli ships C++26 module interface units and nothing else. No first-party
`.h`/`.hpp`. Library translation units use `import std;` and never a textual
standard header.

## Rationale

- The consumer tree already does this. A header library would drag textual
  `#include <...>` into TUs that also `import std;` — a documented source of
  clang ODR failures and internal compiler errors, and a reintroduction of
  the per-TU parse cost modules exist to remove.
- Reflection strengthens this rather than weakening it. P2996's model is
  `consteval` functions over `std::meta::info` producing ordinary constexpr
  data; that is compile-time-expensive code, not visibility-hungry code, and
  it is exactly what benefits from being parsed once into a BMI instead of
  re-evaluated per TU.
- `export` is a real API boundary. A reflection-driven library carries a
  large internal surface that should not participate in a consumer's name
  lookup; `detail::` is a convention, `export` is enforcement.

## Consequences

- Ninja is mandatory (it is the only generator that scans module
  dependencies), and CMake's `import std;` support is experimental and gated
  behind a per-release UUID. Both are pinned; see `docs/toolchain-parity.md`.
- clangd support for modules lags. This is a real, accepted cost.
- BMIs are not portable, so the installed package ships interface units and
  the consumer recompiles them. `cmake/install.cmake` does this; a consumer
  smoke test verified it against a `find_package(etcli)` project.
- Enforcement is not left to review: `cmake/invariants.cmake` fails configure
  on a first-party header anywhere under `src/` or `tests/`, and on a textual
  `#include <...>` in any library unit. Test TUs are exempt from the second
  rule only, because Catch2 ships headers.

## Alternatives considered

### Header-only

Maximum portability and the best tooling story. Rejected because etcli's
consumer set is one pinned toolchain, `100%`-reflection already forecloses
broad portability far more decisively than modules do, and the mixing hazard
with `import std;` in planar is concrete rather than theoretical.

### Modules with a thin header shim for consumers

A compatibility layer nobody in the consumer set needs, that would have to
duplicate every exported declaration, and that would rot silently because no
first-party build exercises it.
