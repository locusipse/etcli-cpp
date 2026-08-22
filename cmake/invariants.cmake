# etcli_check_invariants() — configure-time enforcement of ADR 0001.
#
# planar has cmake/architecture.cmake walking its module graph for the D15
# layering rule. etcli has one library target, so there is no layering to
# check; what it has instead is a modules-only invariant (ADR 0001) that is
# easy to violate accidentally — one `#include "foo.hpp"` of a first-party
# header, one stray .hpp added "just for the tests", and the no-header
# guarantee is gone with nothing complaining. This walk makes that a
# configure failure rather than a code-review catch.
#
# Deliberately NOT checked here: allocation-freedom (ADR 0002). That is a
# runtime property and is enforced where runtime properties belong — an
# instrumented operator new in the test tree that aborts when armed. A
# configure-time grep for `new` would be theater; the ported allocation
# guard is the real evidence.

function(etcli_check_invariants)
  if(NOT ETCLI_IS_TOP_LEVEL)
    # A consumer building etcli through add_subdirectory/CPM is not
    # authoring it. Their source tree is not ours to police.
    return()
  endif()

  set(_violations "")

  # --- ADR 0001: no first-party header files -------------------------------
  #
  # CONFIGURE_DEPENDS so adding a header re-triggers the glob rather than
  # sailing through until the next clean configure.
  file(GLOB_RECURSE _headers CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/src/*.h"
    "${CMAKE_SOURCE_DIR}/src/*.hpp"
    "${CMAKE_SOURCE_DIR}/src/*.hxx"
    "${CMAKE_SOURCE_DIR}/src/*.ipp"
    "${CMAKE_SOURCE_DIR}/tests/*.h"
    "${CMAKE_SOURCE_DIR}/tests/*.hpp"
    "${CMAKE_SOURCE_DIR}/tests/*.hxx")
  foreach(_header IN LISTS _headers)
    file(RELATIVE_PATH _rel "${CMAKE_SOURCE_DIR}" "${_header}")
    list(APPEND _violations
      "ADR 0001 violation: first-party header ${_rel} — etcli is "
      "modules-only. Move its contents into a module partition (*.cppm).")
  endforeach()

  # --- ADR 0001: the library's own sources must not include textual std ----
  #
  # Mixing `#include <vector>` with `import std;` in one TU is the single
  # most reliable way to produce an unactionable clang module error, and it
  # silently reintroduces the textual-inclusion cost modules exist to
  # avoid. Test TUs are exempt: Catch2 ships headers, and the
  # include-before-import order they need is itself the documented pattern
  # (see tests/*.cpp header comments).
  get_property(_interface_units GLOBAL PROPERTY ETCLI_INTERFACE_UNITS)
  get_property(_impl_units GLOBAL PROPERTY ETCLI_IMPLEMENTATION_UNITS)
  foreach(_unit IN LISTS _interface_units _impl_units)
    set(_path "${CMAKE_SOURCE_DIR}/src/${_unit}")
    if(NOT EXISTS "${_path}")
      list(APPEND _violations
        "etcli_library() declares ${_unit}, which does not exist under src/.")
      continue()
    endif()
    file(STRINGS "${_path}" _std_includes REGEX "^[ \t]*#[ \t]*include[ \t]*<")
    if(_std_includes)
      list(JOIN _std_includes "; " _joined)
      list(APPEND _violations
        "ADR 0001 violation: src/${_unit} includes a textual header "
        "(${_joined}). Library units use `import std;` only.")
    endif()
  endforeach()

  if(_violations)
    list(JOIN _violations "\n  " _report)
    message(FATAL_ERROR "etcli invariant check failed:\n  ${_report}")
  endif()
endfunction()
