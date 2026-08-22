# tests/ — Catch2 suites.
#
# One binary rather than one-per-suite, because allocation_guard.cpp's
# operator new/delete overrides must be linked into the same binary as every
# suite that arms them (cmake/module.cmake's etcli_test()). parser_robustness
# arms that same guard over its adversarial inputs, which is the reason the
# flag has external linkage rather than being file-local.
#
# module_tests.cpp from argpcli is deliberately NOT ported: it asserted the
# module exposed a `version` string constant, which etcli replaces with a
# consteval version() in :version — version.t.cpp covers it, and covers the
# shape rather than the literal.
#
# Still to land (docs/roadmap.md M2): the compile-fail lane (24 cases in
# argpcli's tests/compile_fail/), the installed-package consumer as a
# standing test, and the fuzz lane.

etcli_test(unit
  SOURCES
    allocation_guard.cpp
    version.t.cpp
    introspect.t.cpp
    derive.t.cpp
    render.t.cpp
    name_path.t.cpp
    declaration.t.cpp
    input.t.cpp
    command_selection.t.cpp
    option_grammar.t.cpp
    positional_inherited.t.cpp
    parse_errors.t.cpp
    parse_state.t.cpp
    parser_robustness.t.cpp
    conversion.t.cpp
    option_action.t.cpp
    boolean_count.t.cpp
    typed_result.t.cpp)

# --- installed-package consumer gate (docs/roadmap.md M2) -------------------
#
# The path that rots silently: nothing in a normal build exercises
# find_package(etcli) against a real install, so a broken export set or
# module FILE_SET would go unnoticed until a consumer hit it. Forwards this
# configure's already-resolved toolchain values rather than restating the
# pinned-LLVM flags a second time.
add_test(NAME consumer_check
  COMMAND "${CMAKE_COMMAND}"
    "-DSOURCE_DIR=${CMAKE_SOURCE_DIR}"
    "-DBUILD_DIR=${CMAKE_BINARY_DIR}"
    "-DWORK_DIR=${CMAKE_BINARY_DIR}/consumer-check"
    "-DCXX_COMPILER=${CMAKE_CXX_COMPILER}"
    "-DTOOLCHAIN_CXX_FLAGS=${CMAKE_CXX_FLAGS}"
    "-DTOOLCHAIN_LINKER_FLAGS=${CMAKE_EXE_LINKER_FLAGS}"
    "-DTOOLCHAIN_STDLIB_MODULES_JSON=${CMAKE_CXX_STDLIB_MODULES_JSON}"
    "-DIMPORT_STD_UUID=${CMAKE_EXPERIMENTAL_CXX_IMPORT_STD}"
    -P "${CMAKE_SOURCE_DIR}/scripts/test-consumer.cmake")
set_tests_properties(consumer_check PROPERTIES LABELS "consumer" TIMEOUT 600)
