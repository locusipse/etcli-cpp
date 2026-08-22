# Architecture Decision Records

Durable architectural choices for `etcli`. One decision per file, numbered in
acceptance order, never edited in place once accepted — a decision that turns
out wrong gets a new ADR that supersedes it, so the reasoning trail stays
readable.

| ADR | Decision | Status |
|---|---|---|
| [0001](0001-modules-only.md) | Modules only, no header tree | Accepted |
| [0002](0002-allocation-free-runtime.md) | Allocation-free core runtime | Accepted |
| [0003](0003-reflection-seam.md) | All spec introspection goes through one seam | Accepted |

## Inherited from argpcli

etcli is extracted from `locumipsum/argpcli`, which carries six accepted ADRs.
0001 and 0002 above restate its 0001 and 0002. The remaining four — the
compile-time command tree, Catch2 as the test framework, the declaration
syntax and derived-metadata shape, and compile-time option-collision
resolution — describe code that has not been ported into this repository yet.
They land here, renumbered and rebased onto ADR 0003's seam, with the port
that brings the code they describe. Until then they are not this project's
decisions to claim.
