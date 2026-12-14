# Changelog

All notable changes to etcli-cpp are recorded here. The format is based on
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and this project
adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html) as
[docs/release.md](docs/release.md) describes. No version has been tagged yet;
the first tag will be `v0.1.0`.

## [Unreleased]

### Added

- Declared defaults are applied (change P-151). An absent option's result holds
  its `default_value_` converted by its kind, and help shows
  `(default: <text>)`. `positional_node` gains `default_value_`, and an
  optional, single-valued positional holds it when no token fills it.
- `apply_positional`, the positional counterpart of `apply_option_action`: it
  converts each token by the positional's `value_` kind, and a token that does
  not convert is a `conversion_failed` error with its token index.
  `option_action_error` gains `positional_index_`.
- `result_from<Tree, Command>(state, storage)` builds a command's
  `command_result` from a parse, in constant evaluation too, with
  `result_storage` for the repeated fields, and `option_value_type` and
  `positional_value_type`, the scalar behind a field.
- `docs/spec.md`, `docs/architecture.md`, `docs/quickstart.md`, `docs/guides/`
  and `examples/`. The examples are built and run by `ctest`.
- `docs/parity.md`: what etcli-cpp lacks against
  [etcli-zig](https://github.com/locusipse/etcli-zig), and the order the gaps
  close in.
- `docs/release.md`: versioning, what counts as public API, and the release
  checklist.

### Changed

- **Compatibility:** the field of an `append` option or a variadic positional in
  `command_result` is a `std::span` of its value type over caller storage, and a
  `count` option's field is a `std::uint64_t`. `option_result_type` and
  `positional_result_type` name these field types; the scalar they used to name
  is `option_value_type` and `positional_value_type`.
  `apply_option_action`'s signatures use the scalar.
- **Compatibility:** validation (`coherent_defaults`, rule SPEC-VAL-8) rejects a
  default that does not convert as its kind says, a default on a positional
  that is required or variadic, and any default on a `set_true` option other
  than `true` on a negatable one. A negatable `set_true` option may default to
  `true`.
- **Compatibility:** `apply_option_action` also asserts `coherent_defaults`.
- **Compatibility:** `render_help` appends `(default: <text>)` to an option or a
  positional that declares a default.
- Requires LLVM 23 and CMake 4.5 (was LLVM 22.1.8 and CMake 4.4). CMake 4.5
  made `import std;` stable, so the per-release experimental gate is gone.
- The installed package is relocatable on CMake 4.5. `consumer_check` now
  fails if exported module paths point at the source tree.
- The repository moved to `locusipse/etcli-cpp`; GitHub redirects the old
  address. The module (`import etcli;`) and the CMake package
  (`find_package(etcli)`, `etcli::etcli`) keep their names.
- `AGENTS.md` is the contributor and agent guide; `CLAUDE.md` links to it.

### Fixed

- The README no longer claims the library is ready for a consumer.

## Before the changelog

The library was built between 2026-08-22 and 2026-08-23, before this file
existed:

- A port of argpcli, a C++23 argument parser, to C++26 modules: names,
  declaration, validation, input, parser, option and positional grammars,
  parse errors, parse state, conversion, results and actions.
- The introspection seam (`etcli:introspect`) and the derived front door
  (`cmd_from<Spec>()`).
- Help, usage and parse-error rendering into caller-owned storage, including
  aliases, constraint groups and required options.
- Enforcement of required options and constraint groups after parsing.
- The compile-fail lane (24 declarations that must not compile), the fuzz
  lane over the parser and the renderer, and the installed-package consumer
  check.
- LICENSE (MIT), CONTRIBUTING, SECURITY, CODE_OF_CONDUCT, the CI workflow and
  the toolchain probe.
