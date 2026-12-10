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

etcli was ported from argpcli, a C++23 library that is no longer published,
which carried six accepted ADRs. 0001 and 0002 above restate its 0001 and
0002. The other four — the compile-time command tree, Catch2 as the test
framework, the declaration syntax and derived-metadata shape, and
compile-time option-collision resolution — describe code that the port
brought here, but they have not been written up in this repository yet.
Source comments that cite "ADR 0005" or "ADR 0006", the "tech-spec" or
"product-spec", Q-numbers, task numbers, milestone numbers or "roadmap slugs"
refer to argpcli's own planning documents; this repository's milestones are in
[docs/roadmap.md](../roadmap.md). Until
those decisions are recorded here, [docs/spec.md](../spec.md) and
[docs/architecture.md](../architecture.md) describe what the code does.
