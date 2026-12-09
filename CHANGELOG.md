# Changelog

All notable changes to etcli-cpp are recorded here. The format is based on
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and this project
adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html) as
[docs/release.md](docs/release.md) describes. No version has been tagged yet;
the first tag will be `v0.1.0`.

## [Unreleased]

### Added

- `docs/spec.md`, `docs/architecture.md`, `docs/quickstart.md`, `docs/guides/`
  and `examples/`. The examples are built and run by `ctest`.
- `docs/parity.md`: what etcli-cpp lacks against
  [etcli-zig](https://github.com/locusipse/etcli-zig), and the order the gaps
  close in.
- `docs/release.md`: versioning, what counts as public API, and the release
  checklist.

### Changed

- Requires LLVM 23 and CMake 4.5 (was LLVM 22.1.8 and CMake 4.4). CMake 4.5
  made `import std;` stable, so the per-release experimental gate is gone.
- The installed package is relocatable on CMake 4.5. `consumer_check` now
  fails if exported module paths point at the source tree.
- CI runs on every push to `main` and on every pull request.
- The repository moved to `locusipse/etcli-cpp`; GitHub redirects the old
  address. The module (`import etcli;`) and the CMake package
  (`find_package(etcli)`, `etcli::etcli`) keep their names.
- `AGENTS.md` is the contributor and agent guide; `CLAUDE.md` links to it.

### Fixed

- The README no longer claims the library is ready for a consumer: defaults
  are not applied, positionals are not converted, and nothing fills in a
  typed result yet.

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
