# test-consumer.cmake — the installed-package consumer gate, in script mode.
#
# Run by ctest as the `consumer_check` test (tests/CMakeLists.txt). It does
# the four things nothing else in a normal build does:
#
#   1. installs the just-built etcli into a throwaway prefix,
#   2. configures tests/consumer/ as its OWN CMake project against that
#      prefix, via find_package(etcli) — not add_subdirectory, not an in-tree
#      target,
#   3. builds it, which recompiles etcli's installed module interface units
#      in a foreign build tree (BMIs are not portable, so this is the real
#      test of the FILE_SET install), and
#   4. runs it, so a package that links but misbehaves still fails.
#
# Everything toolchain-specific is forwarded from the parent configure rather
# than duplicated here — a second hardcoded copy of the pinned-LLVM flags
# would drift, and would make this gate pass or fail for reasons unrelated to
# the install rules.
#
# Required -D arguments: SOURCE_DIR, BUILD_DIR, CMAKE_COMMAND is implicit.

foreach(required IN ITEMS SOURCE_DIR BUILD_DIR WORK_DIR CXX_COMPILER IMPORT_STD_UUID)
  if(NOT DEFINED ${required})
    message(FATAL_ERROR "test-consumer.cmake: -D${required} is required")
  endif()
endforeach()

set(_prefix "${WORK_DIR}/prefix")
set(_project "${SOURCE_DIR}/tests/consumer")
set(_build "${WORK_DIR}/build")

# Start from nothing every run: a stale prefix or build tree could mask a
# regression by leaving a previously-good artifact in place.
file(REMOVE_RECURSE "${WORK_DIR}")
file(MAKE_DIRECTORY "${WORK_DIR}")

function(run_step label)
  execute_process(COMMAND ${ARGN}
    RESULT_VARIABLE _result
    OUTPUT_VARIABLE _output
    ERROR_VARIABLE _error)
  if(NOT _result EQUAL 0)
    message(FATAL_ERROR
      "consumer_check: ${label} failed (${_result})\n"
      "--- stdout ---\n${_output}\n--- stderr ---\n${_error}")
  endif()
  set(_last_output "${_output}" PARENT_SCOPE)
endfunction()

run_step("install" "${CMAKE_COMMAND}" --install "${BUILD_DIR}" --prefix "${_prefix}")

# --- assert the install actually shipped the module interface units --------
#
# What this catches that the build below does not: a PARTIAL install. CMake
# refuses outright to export a module target whose file set is not installed
# ("target etcli is exported but not all of its interface file sets are
# installed"), so a wholly-missing FILE_SET rule is a configure error, not
# something this gate needs to find. A .cppm added to src/ but never listed in
# etcli_library()'s INTERFACE is NOT caught anywhere else — it simply is not
# built, not installed, and not missed — and that is the realistic mistake.
#
# It matters more than usual here because the export records source-tree paths
# (see the path-mode probe below), so the consumer build can compile a module
# that the PACKAGE does not actually contain.
file(GLOB _installed_units "${_prefix}/lib/etcli/modules/*.cppm")
list(LENGTH _installed_units _installed_count)
file(GLOB _source_units "${SOURCE_DIR}/src/*.cppm")
list(LENGTH _source_units _source_count)
if(NOT _installed_count EQUAL _source_count)
  message(FATAL_ERROR
    "consumer_check: the install shipped ${_installed_count} module interface "
    "unit(s) but src/ declares ${_source_count}. The package is incomplete — "
    "check the FILE_SET CXX_MODULES install rule in cmake/install.cmake.")
endif()

# --- probe the export's path mode (known CMake 4.4.2 limitation) -----------
#
# Reports rather than fails: an absolute source path here is the documented
# limitation recorded in cmake/install.cmake and docs/toolchain-parity.md, and
# failing on it would mean committing a red test for someone else's defect.
# Failing on the OPPOSITE would be worse — punishing the fix. So this prints
# which mode is in effect, and the message is the thing to watch after a CMake
# bump.
file(GLOB _module_props "${_prefix}/lib/cmake/etcli/modules/target-etcli-*.cmake")
if(_module_props)
  list(GET _module_props 0 _module_prop)
  file(READ "${_module_prop}" _module_prop_text)
  if(_module_prop_text MATCHES "${SOURCE_DIR}/src/")
    message(STATUS
      "consumer_check: exported module paths still point at the source tree "
      "(known CMake ${CMAKE_VERSION} limitation; package is not relocatable).")
  else()
    message(STATUS
      "consumer_check: exported module paths no longer reference the source "
      "tree — CMake may have fixed relocatable module exports. Re-read "
      "docs/toolchain-parity.md and cmake/install.cmake and update both.")
  endif()
endif()

run_step("configure" "${CMAKE_COMMAND}"
  -S "${_project}" -B "${_build}" -G Ninja
  "-DCMAKE_CXX_COMPILER=${CXX_COMPILER}"
  "-DCMAKE_CXX_FLAGS=${TOOLCHAIN_CXX_FLAGS}"
  "-DCMAKE_EXE_LINKER_FLAGS=${TOOLCHAIN_LINKER_FLAGS}"
  "-DCMAKE_CXX_STDLIB_MODULES_JSON=${TOOLCHAIN_STDLIB_MODULES_JSON}"
  "-DIMPORT_STD_UUID=${IMPORT_STD_UUID}"
  "-DCMAKE_PREFIX_PATH=${_prefix}")

run_step("build" "${CMAKE_COMMAND}" --build "${_build}")

run_step("run" "${_build}/etcli_consumer")

# The consumer prints a line proving it actually parsed, not merely linked.
# Assert on it: a consumer that silently returned 0 without doing the work
# would otherwise pass this gate.
if(NOT _last_output MATCHES "installed package parses")
  message(FATAL_ERROR
    "consumer_check: the consumer ran but did not report a successful parse.\n"
    "--- output ---\n${_last_output}")
endif()

message(STATUS "consumer_check: ${_last_output}")
