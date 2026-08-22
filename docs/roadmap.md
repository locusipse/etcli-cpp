# Roadmap

Current state: **M1 complete** — the argpcli port has landed. The library
declares command trees, validates them at compile time, parses argv, converts
values, applies actions, and derives typed results. 113 tests green on debug,
asan, and release; 450 `static_assert`s; lint clean.

Not yet here: help/diagnostic rendering, the compile-fail lane, fuzzing, and
reflection. See M2 onward.

## M0 — Scaffold (complete)

- [x] Pinned-toolchain presets (`debug`, `asan`, `release`), Ninja, `import std;`
- [x] One module target behind `etcli_library()`; test binaries behind `etcli_test()`
- [x] ADR 0001 enforced at configure time (`cmake/invariants.cmake`)
- [x] ADR 0002 allocation guard, armed and scoped
- [x] ADR 0003 introspection seam with `static_assert` coverage
- [x] Lint gate: clang-format + clang-tidy + doxygen, all green
- [x] Install/export rules, verified against a throwaway consumer project

## M1 — argpcli port (complete)

Ported from `locumipsum/argpcli`, branch `feat/argpcli-m1-declaration`.

- [x] Identity rename `argpcli` -> `etcli` across module, namespace, target
- [x] All 12 partitions: names, declaration, validation, input, parser,
      option grammar, positional grammar, parse errors, parse state,
      conversion, result, actions
- [x] C++23 -> C++26 under a stricter warning set — the 5,908-line library
      compiled clean on the first attempt, no source changes needed
- [x] 15 test suites, 112 unit tests, 450 `static_assert`s
- [x] Full allocation matrix (`tests/allocation_guard.cpp`), including the
      fork-based guard-integrity case
- [x] `consumer_check` as a standing ctest (was M2; brought forward because
      the port made it cheap and it immediately found a real defect — see
      docs/toolchain-parity.md § "Installed module packages are not
      relocatable")

Deliberately not ported:

- `declaration_prototype_tests.cpp` — exercises argpcli's `experiments/`
  prototype modules, a design exploration that ADR 0005 froze. Nothing in the
  shipped library depends on it.
- `module_tests.cpp` — asserted a `version` string constant that etcli
  replaced with a consteval `version()`; `version.t.cpp` covers it and covers
  the shape rather than the literal.

Port-time changes worth knowing about:

- `REQUIRE(expected_value == x)` had to become `REQUIRE((expected_value == x))`
  in 17 places. Under C++26, Catch2's expression decomposer and libc++'s
  `std::expected::operator==` produce a self-referential constraint
  ("satisfaction of constraint ... depends on itself"). The extra parens
  suppress decomposition; the assertion is unchanged.
- ~60 `@ref` targets became code spans. They were ambiguous to doxygen 1.18
  (template parameters, enumerators, and free functions shadowed by
  `declaration_profile` members of the same name).

Still owed from argpcli's own roadmap — these were never implemented there
either, so they are new work, not port work:

- [ ] Help text rendering into caller-owned storage
- [ ] Parse-error diagnostic rendering
- [ ] `etcli:introspect` is not yet wired to the declaration layer. The seam
      is exercised and tested, but the ported declaration API is *value*-based
      (`cmd({...})` / `opt({...})`), while the seam is *type*-based. Nothing
      in the ported code inspects a spec type, so ADR 0003 rule 1 is
      trivially satisfied rather than meaningfully enforced. Closing this
      means a `cmd_from<Spec>()` bridge that derives a declaration tree from
      `fields_of<Spec>()` — the single most valuable next step, and the thing
      that makes M4 a swap rather than a rewrite.

## M2 — Remaining gates

- [ ] `compile-fail` lane: 24 cases in argpcli's `tests/compile_fail/` —
      declarations that must NOT compile
- [ ] Fuzz lane (argpcli's `tests/fuzz/token_fuzzer.cpp` plus its corpus)
- [x] `consumer-check` lane — landed in M1

## M3 — Planar integration

- [ ] Vendor into planar's `rewrite/cpp26` tree via CPM, pinned by release
      archive + SHA256 (planar's vendoring rule)
- [ ] Replace `src/lib/cli/` with etcli
- [ ] Parity: the modeled verbs' help text, exit codes, and schema catalog

## M4 — Reflection

Blocked on toolchain, not on design. Re-run the two probes in
`docs/toolchain-parity.md` § "Reflection: not available on this pin" at every
toolchain bump; when they pass:

- [ ] Give `describe` a default definition over `std::meta::members_of`
- [ ] Delete consumers' hand-written specializations
- [ ] Replace spec-derived capacity constants with exact derived bounds, and
      remove the capacity-exhaustion error paths that become unreachable
      (ADR 0002 § Interaction with reflection)

## M5 — Public readiness

The repository is private and stays private until this milestone. Going
public means committing to an API and to a story for people who are not on
this exact pinned toolchain.

- [ ] API frozen enough to version
- [ ] LICENSE, CONTRIBUTING, SECURITY, CODE_OF_CONDUCT
- [ ] CI covering the pinned toolchain
- [ ] README aimed at someone who has never seen the stack
