# C++ toolchain pin

## Status

Derived independently for etcli, following the pin-and-verify method planar's
`docs/toolchain-parity.md` uses (and that tabula and centurion use before it).
The method is shared; the value is each project's own. Every finding below was
verified on this machine on 2026-08-22.

etcli's pin currently coincides with planar's, which is not an accident but is
also not a constraint: etcli is a library planar vendors, so a divergence
would have to be resolved at the point of vendoring anyway.

## Pinned versions (macOS, Homebrew, Apple Silicon)

| Component | Pinned version | Notes |
|---|---|---|
| LLVM/clang | **22.1.8** (Homebrew formula `llvm`, keg-only, `/opt/homebrew/opt/llvm`) | The latest stable major. LLVM 23 is still a release candidate and Homebrew's `llvm` tracks latest stable. |
| CMake | **4.4.2** | `import std;` is gated behind a UUID keyed to the CMake feature release. Verified against the installed 4.4.2. |
| Ninja | **1.13.2** | Required for C++ module dependency scanning; no other generator supports it. |
| Doxygen | 1.18.0, tracked as-installed | The `doxygen Doxyfile.lint` gate is live via `make lint`. See the SIGBUS note below. |

## Reflection: not available on this pin

ADR 0003 rests on this, so it is recorded as a measurement rather than a
recollection. Against `/opt/homebrew/opt/llvm/bin/clang++` 22.1.8:

```
$ clang++ -std=c++26 -stdlib=libc++ -fsyntax-only refl.cpp
refl.cpp:2:33: error: type name requires a specifier or qualifier
    2 | int main(){ constexpr auto r = ^^S; (void)r; }
      |                                 ^

$ echo '#include <meta>' | clang++ -std=c++26 -stdlib=libc++ -x c++ -fsyntax-only -
<stdin>:1:10: fatal error: 'meta' file not found
```

There is no `-freflection` / `-freflection-latest` / `-fexperimental-reflection`
flag on this build; libc++ 22 ships no `<meta>`. P2996 is in C++26 and GCC's
feature branch has merged to trunk, but upstream Clang does not carry it and
the complete implementation is still Bloomberg's `clang-p2996` fork.

**Re-run these two probes on every toolchain bump.** The day both succeed is
the day ADR 0003's swap becomes a one-file change that is worth making.

## Derived import-std flag set (macOS, verified)

Homebrew LLVM is keg-only, so none of this is discoverable from a bare
`clang++` on `PATH`. `CMakePresets.json`'s `base` preset carries it:

```
CMAKE_EXPERIMENTAL_CXX_IMPORT_STD = f35a9ac6-8463-4d38-8eec-5d6008153e7d   # CMake 4.4.x gate UUID
CMAKE_CXX_COMPILER               = /opt/homebrew/opt/llvm/bin/clang++
CMAKE_CXX_FLAGS                  = -stdlib=libc++ -nostdinc++ -isystem /opt/homebrew/opt/llvm/include/c++/v1
CMAKE_EXE_LINKER_FLAGS           = -stdlib=libc++ -L/opt/homebrew/opt/llvm/lib/c++ -Wl,-rpath,/opt/homebrew/opt/llvm/lib/c++
CMAKE_CXX_STDLIB_MODULES_JSON    = /opt/homebrew/opt/llvm/lib/c++/libc++.modules.json
```

The gate UUID table in `CMakeLists.txt` covers CMake 4.3.x and 4.4.x and
fails loudly on an unrecognized minor rather than guessing. It is kept
byte-equivalent to planar's on purpose.

`CXX_MODULE_STD` is set per target, never globally — forcing it onto vendored
CPM targets breaks their own configure.

## Warning-set carve-outs

Deliberate, narrow, and recorded so they are not mistaken for oversights:

| Carve-out | Scope | Why |
|---|---|---|
| `-Wno-c2y-extensions` | test binaries only (`cmake/module.cmake`, `etcli_test()`) | Catch2's `TEST_CASE` expands `__COUNTER__`, which clang 22 diagnoses as a C2y extension under `-Wpedantic`. Under warnings-as-errors that makes every `TEST_CASE` a build error. The library itself keeps the full strict set. |

## Doxygen SIGBUS

Doxygen 1.18.0 has a nondeterministic upstream defect that kills the process
with SIGBUS on a clean tree, unrelated to load or content — planar measured a
25-50% crash rate. `scripts/cpp-lint-doxygen.sh` (shared verbatim with planar)
retries up to 3 attempts, but ONLY on a signal death (exit >= 128); a genuine
lint failure under `WARN_AS_ERROR=YES` exits 1 and fails immediately with no
retry, so the gate stays honest under the flake.

## Platform coverage

Only macOS/Apple Silicon is verified. A Linux lane (apt.llvm.org,
`/usr/lib/llvm-<N>/bin/clang++`) follows if and when etcli needs one; do not
trust an unverified row here, add it after running the probes above under the
target image.
