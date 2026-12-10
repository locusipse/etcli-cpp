# Roadmap

> **2026-12-09:** this repository moved to `locusipse/etcli-cpp`. The work
> ahead is ordered in [parity.md](parity.md): parity with etcli-zig, then the
> engine as first consumer. M2.5's open items are its step 2; M3 below is
> superseded (Planar's CLI is Zig).

Current state: **the declaration and parse halves are complete; the result half
is not.** The library declares command trees — by hand or derived from a plain
struct — validates them at compile time, parses argv, enforces required options
and constraint groups, converts option values, applies option actions, derives
the typed result *type*, and renders help and diagnostics into caller-owned
storage. 176 tests green on debug, asan, and release; lint clean.

Not yet here: populating a typed result (nothing constructs a `command_result`),
converting positionals, applying declared defaults, reflection itself, and
integration into a real consumer. See M2.5 onward, and read M2.5 before
believing a capability exists — the earlier milestones describe what was built,
not everything a consumer needs.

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

- [x] Help text rendering into caller-owned storage (`etcli:render`), including
      option and command aliases, declared constraint groups, and required
      options — all four are enforced by the parser, so help omitting them meant
      the declaration and the documentation disagreeing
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

## M2.5 — Parse postconditions (partial)

A review found that three pieces of declaration vocabulary were authored,
validated, and then ignored at parse time. A caller could state something in a
declaration and have the parser silently disagree — the worst failure mode this
library has, because nothing reports it.

Two are fixed:

- [x] **Required options are enforced.** `option_node::required_` was declared,
      derivable from `field_info::required_`, rendered in help, and checked by
      nothing: a required option could be omitted and the parse succeeded.
      `parse` now reports `missing_required_option` over the selected command
      and its ancestors (an inherited option is recognized at a descendant, so
      it is owed there), and help annotates the option `(required)`.
- [x] **Constraint groups are enforced.** `constraint_node` was validated for
      well-formedness at declaration time and never evaluated against a parse,
      so `render.cppm`'s claim that constraints "are enforced by the library"
      was false. `parse` now reports `constraint_violated` for an unsatisfied
      `mutual_exclusion`, `at_least_one`, or `exactly_one` group.

Both are postconditions rather than stage failures: neither is decidable
mid-stream, so both run after the positional stage and rank below every syntax
error. Both stayed `constexpr`, so `required_constraints.t.cpp` asserts whole
parses under `static_assert`.

Still open, and the reason this milestone is *partial* — the same class of
declared-but-inert vocabulary, plus the layer that would consume it:

- [ ] **`option_node::default_value_` is inert.** Stored and coherence-checked,
      never applied to a result and never printed in help.
- [ ] **Positionals have no conversion path.** `positional_result_type` is
      exported but no `convert_positional` exists; a declared
      `value_kind::signed_integer` positional is only ever a `string_view`.
- [ ] **`command_result` has no producer.** Every use in the tree is
      `std::same_as` or `tuple_size_v`; nothing constructs one. The round trip
      *spec struct -> tree -> parse -> spec struct* does not close, which is why
      `tests/consumer/main.cpp` reads `state.option_present(0, 0)` by hand
      instead of reading its own `tool_options`.

These three were assigned to "Milestone-3 tasks" in comments in `:actions` and
`:result`, and then M3 was rewritten into planar integration — so they fell
between milestones rather than being dropped deliberately. They are the
remaining library work; M3 and M4 are integration and toolchain.

## M3 — Planar integration (superseded)

Superseded on 2026-12-09: Planar's CLI is Zig, and the first C++ consumer is
centurion-engine ([parity.md](parity.md), step 6). Kept for its findings.

**The original form of this milestone was wrong.** It said "replace
`src/lib/cli/` with etcli", written at scaffold time before planar's
constraints were checked. They were checked before touching planar, and two
things make a wholesale replacement the wrong move:

1. **planar's help text is under a byte-for-byte parity contract.** Its
   `src/lib/cli/help.t.cpp` shells the Zig reference binaries and diffs
   `--help` stdout exactly, and the Zig tree stays the parity oracle through
   planar's M9 (its D13). planar's format — `USAGE:` / `FLAGS:` /
   `POSITIONAL ARGUMENTS:` in caps, `(string)` type names, `default=`
   annotations, an em-dash before descriptions — is nothing like etcli's.
   Adopting etcli's renderer there would break a live gate.
2. **planar's `lib/cli` is more than argument parsing.** Alongside
   `cmd`/`parser`/`flag`/`help` it carries `schema` (a deterministic JSON
   catalog with its own lint-parity tool), `completion`, `output` (Glaze-backed
   text/JSON emission), `exit` (typed-error to exit-code mapping), and
   `version`. Only the first group is etcli's business.

The workable shape, and the one to plan against: planar takes etcli's
**declaration, validation, parsing, and typed results**, and keeps its own
**help, schema, completion, output, and exit** layers, rendering them from
etcli's declaration tree.

`tests/foreign_renderer.t.cpp` proves that is possible rather than assuming it:
it reproduces `planar task done --help` byte-for-byte from an etcli tree using
only exported declaration types. Writing it surfaced two integration facts a
consumer needs on day one:

- planar's real strings exceed the default `max_text_` of 32 (a 60-character
  summary, a 51-character flag description), so it needs an advanced-tier
  `capacities` profile. This fails at compile time rather than truncating.
- etcli refuses a declared `default_value_` on a `set_true`/`set_false`/`count`
  option, because the action already determines the default. planar's help
  nonetheless prints `default=false` for those flags, so the consumer derives
  that annotation from the action. etcli's rule is correct and stays.

### Blocked on a decision

- [ ] **How is etcli vendored?** planar's vendoring rule requires a pinned
      release archive (`URL` + `URL_HASH SHA256`), never a git checkout or a
      path dependency. etcli is a **private** repository, so CPM cannot fetch a
      release archive from it without credentials, and planar's build is
      supposed to work offline from a committed `vendor/` tree. The options are
      to make etcli public (deferred to M5 by explicit decision), to vendor the
      source tree by hand as a documented exception, or to defer integration
      until etcli goes public. This needs an operator decision before any
      planar edit.

### Then

- [ ] Port planar's command declarations to etcli's vocabulary, advanced-tier
      profile
- [ ] Rewrite `planar.cli.help` / `schema` / `completion` to render from the
      etcli tree, keeping every existing parity assertion green
- [ ] Retire planar's `cmd`/`flag`/`parser` partitions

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

The repository is private and stays private until this milestone. Going public
means committing to an API and to a story for people who are not on this exact
pinned toolchain.

- [x] LICENSE (MIT), CONTRIBUTING, SECURITY (with an explicit threat model),
      CODE_OF_CONDUCT
- [~] CI covering the pinned toolchain — written and correct, but **deferred to
      manual trigger** (`workflow_dispatch`). macOS runners bill Actions minutes
      at 10x on a private repository, and every gate it runs is run locally on
      the machine that pins the toolchain anyway. Enabling it is a four-line
      edit, and going public is the moment: runners are free there, and CI stops
      being optional once other people's changes start arriving.
- [x] `scripts/toolchain-probe.sh` / `make toolchain-check`: fails when the
      LLVM major drifts off the pin, and announces when P2996 reflection
      becomes available. Automates the two standing "remember to re-check"
      notes in docs/toolchain-parity.md.
- [ ] **API frozen enough to version.** The judgment call, and an operator
      decision rather than an engineering task. The surface has not changed
      shape since the port, but `field_info` gained members when the derivation
      bridge landed, which is exactly the kind of change a tag makes expensive.
- [ ] README aimed at someone who has never seen this stack

Note that M3 has a decision waiting that this milestone would also resolve: if
etcli goes public, planar can vendor it by pinned release archive with no
exception to its vendoring rule.
