# 0003: All spec introspection goes through one seam

- Status: Accepted
- Date: 2026-08-22

## Context

etcli's goal is a CLI library that is `100%` reflection-driven: a caller
declares an ordinary aggregate and the library derives the command tree,
option names, arities, and bindings from the type itself, with no macro, no
registration list, and no duplicated declaration vocabulary.

That goal is not buildable on the pinned toolchain today. Verified on
2026-08-22 against Homebrew LLVM 22.1.8 (`/opt/homebrew/opt/llvm`), the pin
planar's D10 derives:

```
constexpr auto r = ^^S;   // error: type name requires a specifier or qualifier
#include <meta>           // fatal error: 'meta' file not found
```

P2996 was adopted into C++26 at the Sofia meeting, and GCC's feature branch
has landed in trunk, but upstream Clang does not carry it. LLVM 23 is still
a release candidate. The complete implementation remains Bloomberg's
`clang-p2996` fork.

So the choice was not "reflection or not". It was: adopt a compiler fork now,
switch to GCC and lose `import std;`, or build the reflection-shaped API on
the supported pin and swap the implementation later.

## Decision

Every fact etcli learns about a caller's spec type enters through
`etcli:introspect` (`src/etcli-introspect.cppm`) and nowhere else.

Three rules make that seam load-bearing rather than decorative:

1. No parser, validator, renderer, or result type may inspect a spec type
   directly. They consume `field_info`, never `Spec`.
2. Nothing outside the seam may name `describe`. Callers and partitions use
   `fields_of<Spec>()`, `field_count<Spec>()`, `index_of<Spec>()`,
   `has_field<Spec>()`.
3. Descriptions are consumed at compile time only — the seam is `consteval`,
   not `constexpr`. `std::meta::info` can never exist at runtime, so a
   runtime dependency on introspection is precisely the coupling that would
   make the later swap impossible.

Rule 3 is enforced by the language: `consteval` makes a runtime call
ill-formed rather than merely discouraged.

The constraint the rest of the library binds to is the `described<Spec>`
concept, never "a `describe` specialization exists". Under reflection,
`describe` gains a default definition derived from `std::meta::members_of`;
because every constraint names the concept, the set of satisfying types
widens without a single constraint being edited.

## Consequences

- Until reflection lands, a spec type opts in with an explicit
  `describe<Spec>` specialization. This is boilerplate, and it is temporary.
- A hand-written description can disagree with the struct it describes, and a
  wrong index binds a token to the wrong destination silently.
  `description_is_well_formed<Spec>()` turns that class of mistake into a
  `static_assert` failure, and survives the swap as a cheap invariant on
  derived descriptions rather than becoming dead code.
- The library stays buildable and fully testable on the D10 pin, and planar
  is never asked to adopt a compiler fork to consume it.
- When reflection arrives, the migration is one file plus the deletion of
  consumers' specializations. It is not a rewrite, and it does not break a
  consumer that keeps its specialization as an explicit override.

## Alternatives considered

### Adopt bloomberg/clang-p2996 now

Real reflection immediately. Rejected: it makes a compiler fork the pin for
etcli and, transitively, for planar — contradicting D10 ("latest LLVM is the
toolchain") — and it means debugging two experimental features (reflection
and modules) simultaneously, where every failure is ambiguous between them.
Revisit when upstream Clang ships P2996.

### GCC trunk

Has reflection today. Rejected: its `import std;` support is well behind
libc++'s, which would break ADR 0001 to satisfy this one.

### Wait — port argpcli unchanged, revisit reflection later

Defensible, and rejected only because it is strictly worse than this: it
lands the same code without the seam, and then needs the same refactor
anyway, at a point where far more code inspects spec types directly.

### Macro-based registration in the interim

The conventional answer, and the one this decision exists to avoid. A macro
surface becomes API the moment a consumer writes it, and it would have to be
supported after reflection makes it unnecessary.
