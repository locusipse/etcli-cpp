# Roadmap

Current state: **feature-complete for a first consumer.** The library declares
command trees — by hand or derived from a plain struct — validates them at
compile time, parses argv, converts values, applies actions, derives typed
results, and renders help and diagnostics into caller-owned storage. 161 tests
green on debug, asan, and release; lint clean.

Not yet here: reflection itself, and integration into a real consumer. See M3
onward.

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

- [x] Help text rendering into caller-owned storage (`etcli:render`)
- [x] Parse-error diagnostic rendering
- [x] `etcli:introspect` wired to the declaration layer via `etcli:derive`
      (`cmd_from<Spec>()`), with `static_assert(derived == handwritten)` as
      the fidelity proof and ADR 0003 rule 2 enforced at configure time. M4
      is now a swap rather than a rewrite.

## M2 — Gates (complete)

- [x] `compile-fail` lane: 24 fixtures that must NOT compile, each matched
      against a rule-specific marker so a fixture failing for an unrelated
      reason is itself a failure. Both harness guards were negative-tested.
- [x] `consumer-check` lane — landed in M1
- [x] Fuzz lane: a libFuzzer target over the parser AND the renderer, built by
      default on Clang, with a deterministic seed-corpus ctest and a
      `fuzz-smoke` target for exploratory runs. First campaign: 4,000,000
      executions under ASan+UBSan, zero findings.

## M3 — Planar integration

- [ ] Vendor into planar's `rewrite/cpp26` tree via CPM, pinned by release
      archive + SHA256 (planar's vendoring rule)
- [ ] Replace `src/lib/cli/` with etcli
- [ ] Parity: the modeled verbs' help text, exit codes, and schema catalog

## M4 — Reflection

Blocked on toolchain, not on design — and now genuinely a swap: `describe` is
the only thing that changes, because `cmd_from<Spec>()` and everything below
it already consume descriptions through the accessors. Re-run the two probes
in `docs/toolchain-parity.md` § "Reflection: not available on this pin" at
every toolchain bump; when they pass:

- [ ] Give `describe` a default definition over `std::meta::members_of`,
      taking each field's name from `identifier_of` and its value category
      from `value_kind_of<[:type_of(member):]>()` — the same function
      hand-written descriptions already call, so today's descriptions agree
      with tomorrow's derivation rather than merely resembling it
- [ ] Add annotations for the two things a type cannot express: `field_role`
      (option vs positional) and requiredness
- [ ] Delete consumers' hand-written specializations — `derive.t.cpp`'s
      `derived == handwritten` assertions then run against reflected
      descriptions and catch any disagreement as a compile error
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
