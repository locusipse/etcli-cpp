# src/ — the one etcli module and its partitions.
#
# Partition files are named `etcli-<partition>.cppm` for the partition
# `etcli:<partition>`. There is one library target for all of them (see
# cmake/module.cmake's header comment on why partitions must not be split
# across targets).
#
# The argpcli port lands its partitions here — declaration, validation,
# names, input, option/positional grammar, parse state, parser, conversion,
# actions, result, parse errors, help — each renamed from `argpcli-*` and
# rebased onto :introspect for anything that inspects a spec type.

etcli_library(
  INTERFACE
    etcli-version.cppm
    etcli-introspect.cppm
    etcli.cppm)
