# etcli

A C++26 modules-only, allocation-free library for declaring a command tree
and parsing arguments against it.

> **Status: parsing works; rendering does not.** The port from
> [`locumipsum/argpcli`](https://github.com/locumipsum/argpcli) has landed —
> command trees, compile-time validation, argv parsing, conversions, actions,
> and typed results, with 113 tests green on debug/asan/release and 450
> `static_assert`s. Help and error *rendering* are not implemented (they were
> never implemented upstream either), and the introspection seam is not yet
> wired to the declaration layer. See [docs/roadmap.md](docs/roadmap.md) for
> exactly what is and is not here.

## What it is for

etcli's goal is a CLI library driven entirely by reflection: you declare an
ordinary aggregate, and the library derives the command tree, option names,
arities, and bindings from the type. No macros, no registration lists, no
declaration vocabulary duplicating what the struct already says.

Reflection is not available on the pinned toolchain yet (clang 22.1.8 has no
P2996 — [measured, not assumed](docs/toolchain-parity.md#reflection-not-available-on-this-pin)),
so introspection currently enters through one explicit seam that becomes
reflection-backed in a single-file change later. That seam is the load-bearing
design decision in the repository: [ADR 0003](docs/adr/0003-reflection-seam.md).

```cpp
import etcli;

struct opts {
  bool             verbose_{};
  std::string_view output_{};
};

// Today: one explicit description. Under reflection: deleted, derived instead.
namespace etcli {
template <> struct describe<opts> {
  static constexpr std::array<field_info, 2> fields{{
      {.name_ = "verbose", .index_ = 0},
      {.name_ = "output",  .index_ = 1},
  }};
};
} // namespace etcli

static_assert(etcli::field_count<opts>() == 2);
static_assert(etcli::has_field<opts>("output"));
static_assert(etcli::description_is_well_formed<opts>());
```

Note what the seam is: `consteval`, so a runtime call is ill-formed rather
than merely discouraged, and the rest of the library constrains on the
`described` concept rather than on "a specialization exists" — which is what
makes the later swap widen the supported set without editing a constraint.

## Three commitments

| | |
|---|---|
| **[Modules only](docs/adr/0001-modules-only.md)** | No first-party headers, `import std;` only. Enforced at configure time, not at review time. |
| **[Allocation-free](docs/adr/0002-allocation-free-runtime.md)** | Parsing, conversion, results, errors, and rendering allocate nothing. Backed by an instrumented allocator that aborts at the offending call. |
| **[One introspection seam](docs/adr/0003-reflection-seam.md)** | Nothing else in the library ever inspects a caller's type. |

## Requirements

macOS on Apple Silicon, Homebrew LLVM 22.1.8 with libc++, CMake 4.4, Ninja.
The presets own the compiler, standard-library, module-manifest, and linker
configuration — see [docs/toolchain-parity.md](docs/toolchain-parity.md) for
the pin and how it was verified.

Ninja is not a preference: it is the only generator that scans C++ module
dependencies. `import std;` sits behind a CMake experimental gate keyed to
the CMake feature release, and an unrecognized CMake minor fails configure
loudly rather than guessing.

## Build, test, lint

```sh
cmake --preset debug && cmake --build --preset debug && ctest --preset debug
make asan        # ASan + UBSan
make release
make lint        # pinned clang-format + clang-tidy + doxygen (needs a built debug tree)
```

`make` on its own lists the targets. Each preset builds into its own
`build/<preset>/`; configuring also drops a git-ignored `compile_commands.json`
symlink at the root for clangd.

## Consuming it

Two supported paths. Both are expected to keep working, and the second is the
one that rots silently, so it is [tracked as a standing gate](docs/roadmap.md)
rather than trusted:

```cmake
# 1. From source (what planar will do) — the reliable path
CPMAddPackage(NAME etcli ...)
target_link_libraries(app PRIVATE etcli::etcli)

# 2. From an installed package — works, but see the caveat
find_package(etcli REQUIRED)
target_link_libraries(app PRIVATE etcli::etcli)
```

The installed package ships module interface units, which your build
recompiles. BMIs are not portable across compiler versions or flags and are
never installed.

**Caveat on path 2:** on CMake 4.4.2 the exported module property file records
absolute *source-tree* paths, so an installed package still depends on this
checkout existing where it was built. That is a CMake defect, not a design
choice —
[measured and documented](docs/toolchain-parity.md#installed-module-packages-are-not-relocatable-cmake-442),
reported on by the `consumer_check` gate on every test run, and the reason
path 1 is the recommended one today.

## Layout

| Path | Role |
|---|---|
| `src/` | The one `etcli` module and its partitions (`etcli-<partition>.cppm`) |
| `tests/` | Catch2 suites; `allocation_guard.cpp` backs ADR 0002 |
| `cmake/module.cmake` | `etcli_library()` / `etcli_test()` — the only two target factories |
| `cmake/invariants.cmake` | ADR 0001 enforcement at configure time |
| `cmake/install.cmake` | Install + export rules |
| `docs/adr/` | Accepted architectural decisions |
| `docs/toolchain-parity.md` | The pin, how it was verified, and the reflection probes |
| `docs/roadmap.md` | What is not here yet |

## Related

- [`locumipsum/argpcli`](https://github.com/locumipsum/argpcli) — the C++23
  implementation etcli was ported from
- [`rdrsss/etcli-zig`](https://github.com/rdrsss/etcli-zig) — the Zig
  predecessor this library replaces; unrelated code, same job
- `rdrsss/planar` (branch `rewrite/cpp26`) — the first consumer
