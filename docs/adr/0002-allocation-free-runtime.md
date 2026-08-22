# 0002: Allocation-free core runtime

- Status: Accepted
- Date: 2026-08-22
- Ported from: argpcli ADR 0002 (accepted 2026-07-11), unchanged in substance

## Context

Predictable memory behavior is a primary reason this library exists. A claim
that only the parser's main loop avoids allocation is insufficient if
results, errors, help text, conversions, or dispatch allocate indirectly.

"Stack-only" needs a precise project meaning, because borrowed input and
static compile-time metadata are not literally stored on the call stack.

## Decision

Core runtime operations — parsing, value conversion, result construction,
result inspection, help and diagnostic rendering, and optional core dispatch
— perform no dynamic allocation initiated by the library.

They may use automatic/inline storage, immutable static metadata derived at
compile time, borrowed caller-owned views, and explicit caller-provided
bounded storage or sinks. Capacity exhaustion returns a structured error. The
core does not fall back to heap storage.

Allocation instrumentation, boundary tests, and supported-toolchain
verification are required evidence for this contract.

## Consequences

- Owning runtime strings, growing containers, heap-backed callable wrappers,
  and unverified convenience formatting are excluded from core paths.
- Repetition and rendering capacities must be explicit and testable.
- Text results normally borrow `argv`; lifetime rules are part of the API.
- Applications remain free to allocate outside the library.
- Any future allocating convenience adapter must be clearly separated and may
  not redefine the core's guarantee.

## Evidence

`tests/allocation_guard.cpp` overrides the global allocation functions and
`std::abort()`s while armed, so a violation surfaces as a stack trace at the
offending allocation rather than as a number at the end of a run. The flag has
external linkage so sibling suites arm the same guard.

Today's coverage is honestly thin — the runtime surface is one `string_view`
— and `tests/allocation.t.cpp` says so in its own header comment. The
argpcli suite it replaces is an exhaustive stage x {success, failure} matrix
over the entire parser; that matrix arrives with the parser port. The
scaffolding exists now so the gate predates the code it guards, rather than
being retrofitted onto a violation already in the tree.

## Interaction with reflection (ADR 0003)

Reflection cannot threaten this contract: all introspection is compile-time,
so it cannot allocate at runtime by construction.

It materially improves the capacity story. argpcli declares a `capacities`
profile of hand-set bounds (`max_options_ = 8`, `max_children_ = 8`,
`max_nodes_ = 32`, ...), every one of which a user can exceed, making
"capacity exceeded" a permanent error category and a permanent tuning chore.
Derived from a reflection, spec-determined bounds become exact — the option
count is the member count — and that entire class of error stops being
reachable for anything the spec itself determines.

What still needs caller-provided bounds is the input-dependent part:
repetition counts (`-vvv`), append-list arity, and rendering sinks. That is
irreducible; it is a property of `argv`, not of the spec, and the
bounded-storage/structured-error/never-silently-truncate rule continues to
cover it.

## Alternatives considered

### Caller-supplied polymorphic allocator

Gives allocation control but not allocation absence, and makes basic parse
behavior depend on an allocator protocol.

### Small-buffer optimization with heap fallback

Convenient in the common case; makes worst-case memory unpredictable exactly
when input is largest.

### Allocation-free parsing only

A narrower promise that permits hidden allocation in results, errors, help,
or dispatch — too easy for an application to misread as the broader one.
