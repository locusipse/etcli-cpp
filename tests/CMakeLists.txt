# tests/ — Catch2 suites.
#
# One binary rather than one-per-suite, because allocation_guard.cpp's
# operator new/delete overrides must be linked into the same binary as every
# suite that arms them (cmake/module.cmake's etcli_test()).
#
# The argpcli port brings its own suites in here — declaration, validation,
# option/positional grammar, parse state, conversion, actions, typed results,
# parse errors, name paths, robustness — plus the two lanes not yet wired:
# compile-fail (a declaration that must NOT compile) and consumer-check (a
# throwaway project configured against the installed package). Both are
# tracked in docs/roadmap.md.

etcli_test(unit
  SOURCES
    allocation_guard.cpp
    allocation.t.cpp
    version.t.cpp
    introspect.t.cpp)
