# etcli — top-level build entry.
#
# Pure C++26 modules (ADR 0001): no header tree for first-party code,
# Ninja-only (module dependency scanning requires it), `import std;` behind
# CMake's per-release experimental gate. See docs/toolchain-parity.md for
# the pinned toolchain this file assumes — CMakePresets.json is the
# supported way to configure; a bare `cmake -S . -B build` works but skips
# the pins the presets carry.
#
# The layout deliberately mirrors planar's C++26 tree (rdrsss/planar,
# branch rewrite/cpp26), which is etcli's first consumer: same import-std
# gate table, same pinned-LLVM preset shape, same clang-format/clang-tidy/
# doxygen lint gates. Where planar has many internal module targets behind
# planar_module(), etcli has exactly one public module behind
# etcli_library() — see cmake/module.cmake.

cmake_minimum_required(VERSION 4.3)

# --- In-source-build rejection, before project() ---------------------------
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_BINARY_DIR)
  message(FATAL_ERROR
    "etcli does not support in-source builds. Configure into build/<preset>, "
    "e.g.:\n  cmake --preset debug\nRemove CMakeCache.txt and CMakeFiles/ "
    "from the source root before retrying.")
endif()

# --- `import std;` experimental gate ----------------------------------------
#
# CMake gates `import std;` support behind a per-release UUID that must be
# set before CXX is enabled by project() below. The UUID is not a secret or
# a stable API — it changes between CMake feature releases as the underlying
# P1689/modules-json format changes, and using the wrong one degrades to a
# CMake authoring warning followed by a hard configure failure ("Experimental
# `import std` support not enabled"), not a silent fallback. Fail loudly
# rather than guess for an unrecognized minor. This table is kept
# byte-equivalent to planar's on purpose: both trees are built by the same
# operator on the same pinned CMake, and a divergence here is a
# configure-time failure in one tree and not the other.
if(CMAKE_VERSION VERSION_LESS 4.4)
  set(CMAKE_EXPERIMENTAL_CXX_IMPORT_STD
      "451f2fe2-a8a2-47c3-bc32-94786d8fc91b") # CMake 4.3.x
elseif(CMAKE_VERSION VERSION_LESS 4.5)
  set(CMAKE_EXPERIMENTAL_CXX_IMPORT_STD
      "f35a9ac6-8463-4d38-8eec-5d6008153e7d") # CMake 4.4.x — verified, docs/toolchain-parity.md
else()
  message(FATAL_ERROR
    "Unsupported CMake ${CMAKE_VERSION}: this project's import-std gate "
    "table (CMakeLists.txt) only covers 4.3.x and 4.4.x. Discover the new "
    "minor's gate UUID (grep the cmake binary for CxxImportStd, or read "
    "Source/cmExperimental.cxx from that CMake's own release tag), add a "
    "row here, and record the finding in docs/toolchain-parity.md before "
    "building etcli with it.")
endif()

# ------------------------------------------------------------------------------
# Project
# ------------------------------------------------------------------------------
project(etcli
  VERSION 0.1.0
  DESCRIPTION "C++26 modules-only, allocation-free CLI and argument-parsing library"
  LANGUAGES CXX)

if(NOT CMAKE_GENERATOR STREQUAL "Ninja")
  message(FATAL_ERROR
    "etcli requires the Ninja generator for C++26 module dependency "
    "scanning. Configure with -G Ninja or a preset (CMakePresets.json).")
endif()

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# CXX_MODULE_STD is opted in per-target, not here (cmake/module.cmake):
# forcing it onto vendored CPM targets breaks their own configure.

# Warnings-as-errors is applied per target by cmake/module.cmake, never as a
# global compiler flag: CMAKE_CXX_MODULE_STD compiles libc++'s std.cppm as an
# internal CMake target we do not control, and a global -Werror would make
# every configure fail on CMake's own std-module plumbing warnings rather
# than on etcli's code.
option(ETCLI_WARNINGS_AS_ERRORS "Build etcli_* targets with -Werror" OFF)

# Whether etcli is the top-level project or is being consumed (CPM /
# add_subdirectory) by something else — planar, eventually. Tests, lint
# fixtures, and the invariant guard are for developing etcli, not for
# consumers building it.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  set(ETCLI_IS_TOP_LEVEL ON)
else()
  set(ETCLI_IS_TOP_LEVEL OFF)
endif()
option(ETCLI_BUILD_TESTS "Build etcli's test binaries" ${ETCLI_IS_TOP_LEVEL})

if(ETCLI_BUILD_TESTS)
  enable_testing()
endif()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

include(dependencies)   # CPM + vendored packages (cmake/dependencies.cmake)
include(module)         # etcli_library() / etcli_test() (cmake/module.cmake)
include(invariants)     # ADR 0001/0002 configure-time guards

add_subdirectory(src)

if(ETCLI_BUILD_TESTS)
  add_subdirectory(tests)
endif()

# ADR 0001 enforcement over the configured source tree — run last, after
# every source file the build actually consumes is known.
etcli_check_invariants()

include(install)        # install/export rules (cmake/install.cmake)

# --- clangd symlink ----------------------------------------------------------
# compile_commands.json always lands in the build tree; symlink it to the
# source root for zero-config clangd. The symlink itself is git-ignored and
# always points at whichever build directory was configured most recently.
if(ETCLI_IS_TOP_LEVEL AND NOT WIN32)
  file(CREATE_LINK
    "${CMAKE_BINARY_DIR}/compile_commands.json"
    "${CMAKE_SOURCE_DIR}/compile_commands.json"
    COPY_ON_ERROR SYMBOLIC)
endif()

message(STATUS "etcli ${PROJECT_VERSION}")
message(STATUS "  C++ standard ......... ${CMAKE_CXX_STANDARD}")
message(STATUS "  compiler ............. ${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}")
message(STATUS "  warnings as errors ... ${ETCLI_WARNINGS_AS_ERRORS}")
message(STATUS "  tests ................ ${ETCLI_BUILD_TESTS}")
