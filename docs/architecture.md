# Architecture

How etcli-cpp is built: the one `etcli` module and its partitions, what runs
at compile time and what runs at run time, the main flows, where state lives,
and how the build and the tests are put together. Why each choice was made is
in the [ADRs](adr/README.md). What is still missing, measured against
[etcli-zig](https://github.com/locusipse/etcli-zig), is in
[parity.md](parity.md); this document describes the code as it is.

Status (2026-12-09): describes version 0.1.0 (`etcli:version`) on the
LLVM 23 and CMake 4.5 toolchain ([toolchain-parity.md](toolchain-parity.md)).

## Purpose

etcli is a C++26 library for command-line programs. A program declares its
commands, options and positional arguments once, as one constant value: a
`command_tree`. The compiler validates that tree, and the program passes it as
a template argument to the parser, which reads argv against it without
allocating. The tree can be written by hand with the value API (`cmd`, `opt`,
`pos`) or derived from a plain struct (`cmd_from<Spec>()`). Help, usage and
parse errors render from the same tree into storage the caller owns.

Three decisions shape everything below:

| ADR | Decision | Enforced by |
|---|---|---|
| [0001](adr/0001-modules-only.md) | Modules only: no first-party headers, `import std;` only | `cmake/invariants.cmake` at configure time |
| [0002](adr/0002-allocation-free-runtime.md) | No dynamic allocation in parsing, conversion, results, errors or rendering | The allocation guard in the unit tests |
| [0003](adr/0003-reflection-seam.md) | Everything etcli learns about a caller's type goes through one seam, `etcli:introspect` | `cmake/invariants.cmake` at configure time |

## Terms

| Term | Meaning |
|---|---|
| Declaration, tree | A `command_tree<Caps>` value: every command node, flattened in pre-order, each node recording only its parent's index. |
| Node | One `command_node`: name, summary, description, aliases, its own options, positionals and constraint groups, and `parent_`. |
| Capacity profile | A `capacities` value: the fixed bounds (text length, options, positionals, aliases, children, nodes, and so on) every array in the tree is sized by. `default_capacities` is the simple tier. |
| Command index | A node's position in the pre-order table. The root is 0. |
| Path | The names from the root to a node, derived by walking parent indices (`derive_path`). |
| Inherited option | An option declared on an ancestor of the selected command. The option grammar looks it up by walking `parent_` to the root. |
| Spec type | A caller's plain struct, described through `describe<Spec>`, from which `cmd_from<Spec>()` derives a tree. |
| Occurrence | One recognised option or positional token, with a borrowed view of its value. |
| Postcondition | A rule checked after the whole stream is consumed: required options and constraint groups. |
| Sink | A `text_sink` over a caller's `std::span<char>`. It stores what fits and counts what it would have needed. |

## Module map

There is one module, `etcli`, built as one library target. Its partitions are
files under [src/](../src/) named `etcli-<partition>.cppm`. Only
[etcli.cppm](../src/etcli.cppm) re-exports them, so a consumer writes
`import etcli;` and never names a partition. Every partition imports `std`.

```mermaid
flowchart BT
  subgraph core["Names and declaration"]
    names
    declaration
    validation
  end
  subgraph seam["Introspection seam"]
    introspect
    derive
  end
  subgraph parse_path["Parsing"]
    input
    parser
    option_grammar
    positional_grammar
    parse_errors
    parse_state
  end
  subgraph values["Values"]
    conversion
    result
    actions
  end
  render
  version

  declaration --> names
  validation --> names
  validation --> declaration
  introspect --> declaration
  derive --> names
  derive --> declaration
  derive --> introspect
  parser --> names
  parser --> declaration
  parser --> input
  option_grammar --> names
  option_grammar --> declaration
  option_grammar --> input
  positional_grammar --> names
  positional_grammar --> declaration
  positional_grammar --> input
  parse_errors --> names
  parse_errors --> declaration
  parse_errors --> input
  parse_errors --> parser
  parse_errors --> option_grammar
  parse_errors --> positional_grammar
  parse_state --> names
  parse_state --> declaration
  parse_state --> input
  parse_state --> parser
  parse_state --> option_grammar
  parse_state --> positional_grammar
  parse_state --> parse_errors
  conversion --> declaration
  result --> declaration
  result --> conversion
  actions --> conversion
  actions --> declaration
  actions --> option_grammar
  actions --> result
  actions --> validation
  render --> names
  render --> declaration
  render --> parse_errors
```

An arrow points from a partition to one it imports. `input` and `version`
import nothing but `std`.

| Partition | Owns |
|---|---|
| [`version`](../src/etcli-version.cppm) | `version()`, a `consteval` string. |
| [`names`](../src/etcli-names.cppm) | `fixed_string<N>`, the structural string every stored name uses; the name grammar (`is_command_name` and friends); `command_path` and `derive_path`, which walk parent indices. |
| [`declaration`](../src/etcli-declaration.cppm) | The vocabulary: `capacities`, `option_node`, `positional_node`, `constraint_node`, `command_node`, `command_tree`, `completion`, the enums (`value_kind`, `option_action`, `visibility`, `completion_kind`, `constraint_kind`); the authoring helpers `cmd`, `opt`, `pos`; `declaration_profile<Caps>` for an advanced-tier tree; `overflowed`, the storage-integrity check. |
| [`validation`](../src/etcli-validation.cppm) | One `consteval` predicate per semantic rule (`unique_long_option_names`, `ordered_positionals`, `coherent_actions`, `valid_constraints`, and so on) and `valid`, their conjunction. |
| [`introspect`](../src/etcli-introspect.cppm) | The seam: `describe<Spec>`, the `described` concept, `field_info`, `field_role`, `value_kind_of<T>()`, and the accessors `fields_of`, `field_count`, `index_of`, `has_field`. |
| [`derive`](../src/etcli-derive.cppm) | The bridge from a described spec type to declaration values: `option_long_name`, `option_from`, `positional_from`, `options_from`, `positionals_from`, `cmd_from`. |
| [`input`](../src/etcli-input.cppm) | `borrowed_arguments` (from `argc`/`argv` or a span of `std::string_view`) and `argument_cursor`. Nothing is copied. |
| [`parser`](../src/etcli-parser.cppm) | Command selection: `select_command<Tree>`, `command_selection`, `selection_stop`. |
| [`option_grammar`](../src/etcli-option-grammar.cppm) | Option token forms (`--name`, `--name=value`, `--name value`, `-s`, `-svalue`, bundles, `--`), inherited lookup, `--no-<name>`: `parse_options<Tree>`, `option_parse`, `option_occurrence`, `option_error`. |
| [`positional_grammar`](../src/etcli-positional-grammar.cppm) | Left-to-right assignment of the remaining tokens to positional slots: `parse_positionals<Tree>`, `positional_parse`, `positional_error`. |
| [`parse_errors`](../src/etcli-parse-errors.cppm) | One canonical `parse_error` with a `parse_error_category`, and `to_parse_error` adapters from each stage's signal. |
| [`parse_state`](../src/etcli-parse-state.cppm) | `parse<Tree>`, which runs the whole walk, and `parse_state`, the fixed-capacity result: selection, occurrences, presence, counts and the first error. |
| [`conversion`](../src/etcli-conversion.cppm) | Text to value: `convert_boolean`, `convert_signed_integer`, `convert_unsigned_integer`, `convert_floating`, `convert_text`, `convert_choice`, `choice_name`; the `value_parser` concept for caller converters. |
| [`result`](../src/etcli-result.cppm) | Typed result *types*: `value_result_type<Kind>`, `option_result_type`, `positional_result_type`, `command_result<Tree, Command>`. |
| [`actions`](../src/etcli-actions.cppm) | `apply_option_action`: folds an option's occurrences into a value under `set`, `append`, `count`, `set_true` or `set_false`. |
| [`render`](../src/etcli-render.cppm) | `text_sink`, `render_result`, `render_usage`, `render_help`, `render_parse_error`, `parse_error_text`. |

`conversion`, `result` and `actions` are not yet joined to `parse`: nothing
builds a `command_result` from a `parse_state`, defaults are not applied, and
positionals are not converted. [parity.md](parity.md) step 2 closes that.

## Compile time and run time

The rule ([AGENTS.md](../AGENTS.md)): everything spec-shaped is `consteval`;
everything argv-shaped is `constexpr`.

- **`consteval`:** the authoring helpers (`cmd`, `opt`, `pos`), every
  validation predicate, the whole seam, and every derivation function. A
  runtime call to any of them is ill-formed. Descriptions never reach run
  time, so swapping hand-written descriptions for reflection cannot change
  run-time behaviour.
- **`constexpr`:** input, selection, both grammars, error adaptation,
  `parse`, conversion, actions and rendering. A program runs them on real
  argv; the tests run them in constant evaluation too, and check whole parses
  and whole help pages with `static_assert`. A change that pushes the parse
  path out of constant evaluation breaks those tests even when run-time
  behaviour is unchanged.

The tree reaches the parser as an `auto` non-type template parameter:
`parse<tree>(arguments)`. That is why every stored string is a
`fixed_string` and every collection a `std::array` with a count: a structural
type cannot hold an owning `std::string` or a `std::string_view`. Each parse
function is instantiated for one concrete tree value and reads its nodes by
index.

## Main flows

### 1. Declaring and validating a tree

```mermaid
sequenceDiagram
  participant Program as Program source
  participant Decl as declaration
  participant Val as validation
  Program->>Decl: cmd({.name_, .options_ = {opt(...)}, ...})
  Decl->>Decl: copy into fixed arrays, flatten children in pre-order
  alt too many nodes, options or text
    Decl-->>Program: compile error with a rule marker
  end
  Decl-->>Program: command_tree value
  Program->>Val: static_assert(etcli::valid(tree))
  Val->>Val: one consteval predicate per rule
  alt a rule fails
    Val-->>Program: static_assert fails
  end
```

Two kinds of failure, kept apart on purpose. **Storage integrity** belongs
to `declaration`: a node-count overflow is a hard error inside the authoring
helper, and text that does not fit is reported by `overflowed(tree)`.
Truncation never happens silently. **Semantic validity** belongs to
`validation`: names, uniqueness along an invocation path, positional order
(required before optional, at most one variadic slot and only last), action
and value-kind coherence, defaults, constraint references, completion
metadata, visibility, and generated names such as `--no-<name>`. Each rule is
its own predicate, so each compile-fail fixture can match a diagnostic marker
specific to that rule.

### 2. Deriving a tree from a struct

```mermaid
sequenceDiagram
  participant Program as Program source
  participant Derive as derive
  participant Seam as introspect
  participant Decl as declaration
  Program->>Seam: specialise describe<Spec> (fields, roles, value kinds)
  Program->>Derive: cmd_from<Spec>(name, summary)
  Derive->>Seam: fields_of<Spec>()
  Seam-->>Derive: span of field_info
  Derive->>Derive: member name to option or positional name
  Derive->>Decl: option_node and positional_node values
  Decl-->>Program: ordinary command_tree
```

`field_info` carries a member's name, index, `value_kind`, role (option or
positional) and requiredness. `option_long_name` drops a trailing `_` and turns
interior underscores into hyphens (`dry_run_` becomes `--dry-run`). The result
is an ordinary `command_tree`; `derive.t.cpp` asserts it equals the same tree
written by hand, so derivation inherits validation, parsing and rendering
rather than reimplementing them.

The seam has three rules (ADR 0003): nothing outside `etcli:introspect` names
`describe`; everything else constrains on the `described` concept and reads
through the accessors; and descriptions are consumed only at compile time.
When the toolchain gains P2996 reflection, `describe` gets a default
definition and no other file changes. LLVM 23.1.7 does not have it yet.

### 3. Parsing argv

```mermaid
stateDiagram-v2
  [*] --> Input: borrowed_arguments, argument_cursor
  Input --> Selection: select_command
  Selection --> Options: parse_options on the selected command
  Options --> Positionals: parse_positionals, always run
  Positionals --> Required: no error recorded so far
  Positionals --> Done: an error is already recorded
  Required --> Constraints: every required option present
  Required --> Done: first missing required option
  Constraints --> Done: first violated group, or none
  Done --> [*]: parse_state with the first parse_error
```

`parse<Tree>(arguments)` in [etcli-parse-state.cppm](../src/etcli-parse-state.cppm)
drives one `argument_cursor` through the stages in a single pass:

1. **Input.** `borrowed_arguments::from_process(argc, argv)` treats `argv[0]`
   as the program name and the rest as tokens. Every token is a
   `std::string_view` into the caller's storage; the parse state must not
   outlive it.
2. **Command selection** (`parser`). From the root, the next token is matched
   against each child's canonical name, then its aliases. Selection stops when
   the tokens run out or the next token is not a subcommand, and leaves the
   cursor on the first unconsumed token.
3. **Option grammar** (`option_grammar`). Recognises option forms for the
   selected command and its ancestors, records one `option_occurrence` per
   match (with a borrowed value view when the form carries one) and stops at
   the first positional-shaped token or after `--`. An option takes a value
   exactly when its action is `set` or `append`. If a plain word is left at a
   command that has subcommands but no positionals, it is an unknown command.
4. **Positional grammar** (`positional_grammar`). Fills slots left to right;
   each slot takes up to `maximum_count_` tokens. Declaration order rules
   make one greedy pass unambiguous. It runs even after an earlier error, so
   the state carries every occurrence that was parsed.
5. **Postconditions.** If no stage failed: the first missing required option
   (on the command or an ancestor), then the first unsatisfied constraint
   group (`mutual_exclusion`, `at_least_one`, `exactly_one`).

Each stage reports its own narrow signal; `parse_errors` adapts each into one
`parse_error` (category, token index and view, command index, declaration
index). The state keeps the **first** error. Failures are values: `parse`
throws nothing.

Occurrence stores have fixed capacities (`MaxOptionOccurrences`,
`MaxPositionalOccurrences`, template parameters with defaults). Overflow
becomes `parse_error_category::capacity_exceeded`.

### 4. Rendering help, usage and errors

```mermaid
sequenceDiagram
  participant Program
  participant Render as render
  participant Sink as text_sink
  Program->>Sink: text_sink over an empty span
  Program->>Render: render_help(tree, command, sink)
  Render->>Sink: write(...) for every line
  Sink-->>Program: render_result.required_ (exact size)
  Program->>Sink: text_sink over a buffer of that size
  Program->>Render: render_help(tree, command, sink)
  Render->>Sink: write(...)
  Sink-->>Program: view(), truncated_ false
```

`render_usage`, `render_help` and `render_parse_error` all write through a
`text_sink`. A sink stores what fits, sets `truncated_` when it runs out, and
keeps counting, so rendering into an empty span measures the exact size.
Measuring and rendering are the same code, so they cannot disagree. Help
shows aliases, required options, constraint groups and `(deprecated)`, and
omits hidden options.

The renderer is a default, not a requirement. Every declaration field is
exported, so a program with its own help format can render from the tree;
`tests/foreign_renderer.t.cpp` reproduces another tool's help byte for byte
using only public types.

## Memory and state

- **No heap.** Parsing, conversion, actions, results, errors and rendering
  allocate nothing ([ADR 0002](adr/0002-allocation-free-runtime.md)).
- **Fixed storage.** Strings are `fixed_string<Caps.max_text_>`; alias and
  candidate lists are `text_list` (a `std::array` plus a count); node, option,
  positional and constraint storage are `std::array`s sized by the capacity
  profile. A tree that does not fit fails to compile.
- **Two capacity tiers.** The simple tier uses `default_capacities` (for
  example 32-byte text, 8 options per command, 32 nodes). The advanced tier
  passes its own `capacities{...}` as the leading template argument, or binds
  it once through `declaration_profile<Caps>`.
- **Borrowed input.** The parser stores views into argv, never copies.
- **Caller-owned output.** Rendering writes into a span the caller provides.
- **No global state.** Every function works on its arguments and returns a
  value, so parses are independent of each other.

## Build and test

### The build graph

[cmake/module.cmake](../cmake/module.cmake) provides the only two target
factories:

- `etcli_library()` creates the one static library `etcli` (alias
  `etcli::etcli`), adds every partition to its public `CXX_MODULES` file set,
  and sets `CXX_MODULE_STD` on that target only. Splitting partitions across
  targets would give one BMI two owners, which Ninja reports as a cycle.
- `etcli_test(name ...)` creates a Catch2 test binary linked to `etcli`.

[cmake/invariants.cmake](../cmake/invariants.cmake) runs at configure time
when etcli is the top-level project and fails the configure if:

- any `.h`, `.hpp`, `.hxx` or `.ipp` file exists under `src/` or `tests/`
  (ADR 0001);
- a library unit has a textual `#include <...>` (ADR 0001);
- any unit other than `etcli-introspect.cppm` names `describe<` outside a
  comment (ADR 0003, rule 2).

Allocation-freedom is not checked here: it is a run-time property, tested at
run time.

[cmake/install.cmake](../cmake/install.cmake) installs the library, its module
interface units (never BMIs; they are not portable across compilers or flags)
and an `etcliConfig.cmake` package. On CMake 4.5 the exported module paths
are relative to the install prefix, so an installed package can move.

### Test lanes

All lanes are registered with `ctest` in [tests/CMakeLists.txt](../tests/CMakeLists.txt).

| Lane | Label | What it proves |
|---|---|---|
| Unit | `unit` | One binary of Catch2 suites, one per partition or behaviour. Many cases are `static_assert`s over whole parses and whole help pages. |
| Allocation guard | `unit` | [allocation_guard.cpp](../tests/allocation_guard.cpp) replaces `operator new` in the test binary; when armed, any allocation aborts. Suites arm it around parsing, conversion and rendering. A forked case checks the guard itself fires. |
| Compile-fail | `compile-fail` | Each fixture in [tests/compile_fail/](../tests/compile_fail/) is an object library excluded from the build. Its test builds it, requires the build to fail, and requires a rule-specific marker in the diagnostic ([scripts/test-compile-fail.cmake](../scripts/test-compile-fail.cmake)), so a fixture failing for an unrelated reason fails the test. A sentinel fixture proves the harness. |
| Consumer | `consumer` | `consumer_check` installs etcli into a throwaway prefix, configures [tests/consumer/](../tests/consumer/) as a separate project with `find_package(etcli)`, builds and runs it, and fails if the exported paths point into the source tree ([scripts/test-consumer.cmake](../scripts/test-consumer.cmake)). |
| Fuzz | `fuzz` | `fuzz_seed_corpus` replays the checked-in seeds through the libFuzzer target [tests/fuzz/token_fuzzer.cpp](../tests/fuzz/token_fuzzer.cpp), which parses a hostile token stream and renders from the result into a generous and a tiny buffer. Built by default with Clang. |

The compile-fail lane and `consumer_check` drive the build system, so they
share a `RESOURCE_LOCK` and never run at the same time; `ctest -j` is safe.
`cmake --build --preset debug --target fuzz-smoke` runs a 30-second
exploratory fuzz campaign outside `ctest`.

### Presets and lint

[CMakePresets.json](../CMakePresets.json) carries the toolchain: Homebrew
LLVM with its own libc++, Ninja (the only generator that scans module
dependencies), and the `debug`, `asan` and `release` presets. `make lint`
runs the pinned clang-format, clang-tidy (identifier naming) and Doxygen with
warnings as errors; it needs a built debug tree. `make toolchain-check` fails
when the LLVM major drifts off the pin and reports whether reflection has
arrived.

## How to extend

- **A new declaration field** arrives with the code that acts on it, a
  validation predicate if it can be malformed, a compile-fail fixture with its
  marker, help rendering if users should see it, and a fuzz touch if it reads
  input. A field nothing reads is a bug.
- **A new parse rule** keeps the stage boundaries: a grammar stage records
  occurrences and its first error; whole-stream rules are postconditions in
  `parse_state`; a new failure is a new `parse_error_category`, which every
  adapter must handle (they switch without a `default`).
- **A new rendered output** writes through a `text_sink` and returns a
  `render_result`, and stays `constexpr` so tests can pin it with
  `static_assert`.
