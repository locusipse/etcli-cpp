/// @file etcli.cppm
/// @brief `etcli` primary module interface — the single name a consumer
/// imports.
///
/// etcli is a C++26 modules-only, allocation-free library for declaring a
/// command tree and parsing arguments against it. The public surface is one
/// module (`etcli`) composed of partitions; a consumer writes `import etcli;`
/// and never names a partition. Partitions are an internal organizing device,
/// not API — re-exported here, and only here, so that the set of names etcli
/// publishes is readable in one file.
///
/// This is the scaffold seed. It carries the two structural commitments the
/// library is built around — ADR 0001 (modules only, `import std;` only) and
/// ADR 0003 (all spec introspection behind one seam) — as working code, so
/// that the argpcli port lands against a shape that already compiles rather
/// than defining that shape as it goes.

export module etcli;

export import :version;
export import :introspect;
