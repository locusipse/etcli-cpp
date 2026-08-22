# Roadmap

Current state: **M0 complete** — scaffold only. The repository configures,
builds, tests, lints, installs, and is consumable by an external
`find_package(etcli)` project. It does not parse anything yet.

Read this as a statement of what is *not* here, because the surrounding
documentation describes a library whose code has not arrived.

## M0 — Scaffold (complete)

- [x] Pinned-toolchain presets (`debug`, `asan`, `release`), Ninja, `import std;`
- [x] One module target behind `etcli_library()`; test binaries behind `etcli_test()`
- [x] ADR 0001 enforced at configure time (`cmake/invariants.cmake`)
- [x] ADR 0002 allocation guard, armed and scoped
- [x] ADR 0003 introspection seam with `static_assert` coverage
- [x] Lint gate: clang-format + clang-tidy + doxygen, all green
- [x] Install/export rules, verified against a throwaway consumer project

## M1 — argpcli port

Source of truth is `locumipsum/argpcli`, branch `feat/argpcli-m1-declaration`
(43 commits, ahead of its own `main`). The older in-tree copy at
`locumipsum/etc/src/argpcli` is NOT the port source.

Per its `HANDOFF.md`: do not trust that repo's roadmap checkboxes or its
CLAUDE.md status paragraph as a description of its code — both lag the
implementation. Survey `src/*.cppm` and `tests/*.cpp` first.

- [ ] Rename module/namespace/target identity `argpcli` -> `etcli` in one
      mechanical pass, before any new work lands on top
- [ ] Port partitions: declaration, validation, names, input, option grammar,
      positional grammar, parse state, parser, conversion, actions, result,
      parse errors
- [ ] Rebase everything that inspects a spec type onto `etcli:introspect`
      (ADR 0003 rule 1) — this is the part that is a port *plus* a refactor,
      not a copy
- [ ] C++23 -> C++26 (argpcli is at 23; this tree is at 26)
- [ ] Port the full allocation matrix into `tests/allocation.t.cpp`
- [ ] Port ADRs 0003-0006 from argpcli, renumbered

## M2 — Gates argpcli has that this repo does not

- [ ] `compile-fail` lane: declarations that must NOT compile
- [ ] `consumer-check` lane: the installed-package consumer as a standing
      ctest, not a manual smoke test. This is the gate most likely to rot,
      because nothing in a normal build exercises it.
- [ ] Fuzz lane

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
