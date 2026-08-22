# Install and export rules.
#
# etcli exists to be consumed — by planar first, by whatever comes after —
# so the installed package is part of the deliverable, not an afterthought.
# Installing a C++ module library means installing its module interface
# units as a FILE_SET, which the consuming project recompiles into its own
# BMIs. BMIs themselves are NOT portable across compiler versions or flags
# and are never installed.
#
# Two supported consumption paths, both of which must keep working:
#
#   1. CPM / add_subdirectory — the consumer builds etcli from source in
#      its own build tree. This is what planar will do.
#   2. `cmake --install` + `find_package(etcli)` — a real installed
#      package with a config file.
#
# Path 2 is the one that silently rots, because nothing in a normal build
# exercises it. argpcli had a standing `consumer-check` test that
# configured a throwaway project against the installed package; porting
# that gate is tracked and NOT yet done here (see docs/roadmap.md).

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

get_property(_etcli_target GLOBAL PROPERTY ETCLI_LIBRARY_TARGET)

install(TARGETS ${_etcli_target}
  EXPORT etcliTargets
  ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
  FILE_SET CXX_MODULES DESTINATION "${CMAKE_INSTALL_LIBDIR}/etcli/modules"
  CXX_MODULES_BMI DESTINATION "${CMAKE_INSTALL_LIBDIR}/etcli/bmi")

install(EXPORT etcliTargets
  FILE etcliTargets.cmake
  NAMESPACE etcli::
  DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/etcli"
  CXX_MODULES_DIRECTORY "modules")

write_basic_package_version_file(
  "${CMAKE_CURRENT_BINARY_DIR}/etcliConfigVersion.cmake"
  VERSION "${PROJECT_VERSION}"
  COMPATIBILITY SameMajorVersion)

configure_package_config_file(
  "${CMAKE_CURRENT_SOURCE_DIR}/cmake/etcliConfig.cmake.in"
  "${CMAKE_CURRENT_BINARY_DIR}/etcliConfig.cmake"
  INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/etcli")

install(FILES
  "${CMAKE_CURRENT_BINARY_DIR}/etcliConfig.cmake"
  "${CMAKE_CURRENT_BINARY_DIR}/etcliConfigVersion.cmake"
  DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/etcli")
