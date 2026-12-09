# Parity with etcli-zig

etcli-cpp is to become the argument library of every first-party locusipse
C++ CLI, as [etcli-zig](https://github.com/locusipse/etcli-zig) is for every
Zig CLI. This document lists what etcli-zig does that etcli-cpp does not,
what etcli-cpp does that etcli-zig does not, and the order the gaps close in.
The reference is etcli-zig's [spec](https://github.com/locusipse/etcli-zig/blob/master/docs/spec.md)
(cited as `SPEC-…`) at commit `d9f6f37`, compared with etcli-cpp at
`5ef0f9f` on 2026-12-09.

Parity means the same capabilities, not the same API. etcli-cpp keeps its
three invariants: modules only, no allocation at runtime, and one
introspection seam ([ADRs](adr/README.md)). Every gap below is closed inside
them. Where etcli-zig generates at comptime, etcli-cpp generates in
`consteval`/`constexpr` code into caller-owned storage.

## Where etcli-cpp stands

Status: **have**, **partial** (declared but not acted on, or a subset), or
**gap**.

### Declaration

| Capability | etcli-zig | etcli-cpp |
|---|---|---|
| Command tree with nested subcommands | `Cmd` | have (`cmd`, `command_tree`) |
| Command summary and long description | `desc`, `long_desc` | have (`summary_`, `description_`) |
| Command aliases | have | have |
| Hidden and deprecated commands | have | **gap**: visibility exists on options only |
| Long and short flags, flag aliases | have | have |
| Hidden and deprecated flags | have | have (`visibility`; help marks `(deprecated)`) |
| Value kinds: bool, string, int, float, choice | have | have (`boolean`, `text`, `signed_integer`, `floating`, `choice`); also `unsigned_integer` |
| `duration` kind (`10m`, `500ms`) | have | **gap** |
| `path` kind (string that completes files) | have | partial: `text` plus `completion_kind::files` |
| List flags (repeatable) | `.list` | have (`append`) |
| Count flags (`-vvv`) | `.count` | have (`count`) |
| `--no-<name>` negation | have | have (`negatable_`) |
| Required flags | have | have, enforced |
| Flag groups: mutually exclusive, at least one, exactly one | have | have, enforced |
| Flag defaults | have | **partial**: `default_value_` stored, never applied or shown |
| Positional defaults | have | **gap** |
| Positional value conversion | have | **gap**: every positional is a string |
| Custom value validators | `validator` | **gap** |
| `value_name` placeholder in help and man pages | have | **gap** |
| Environment fallback (`Flag.env`) | have, runner only | **gap** |
| Man-page-only content (`Cmd.doc`: examples, exit statuses, see also) | have | **gap** |
| Static and file/directory value completion | have | partial: declared (`completion`), nothing generates from it |
| Dynamic value completion | `Completion.dynamic` | partial: a reserved provider name only |
| Compile-time validation of the tree, with compile-fail tests | have | have (24 fixtures) |

### Parsing

| Capability | etcli-zig | etcli-cpp |
|---|---|---|
| `--name value`, `--name=value`, `-nvalue`, bool bundles, `--` | have | have |
| Flags inherited by subcommands | have | have |
| Options anywhere after the command words, including after positionals | have | **gap**: options are recognized only between the last command word and the first positional; `tool copy a.txt --force` takes `--force` as a positional ([spec](spec.md)) |
| Choice membership with a nearest-match suggestion | have | partial: membership only |
| Typed result for the matched command | `ArgsType` | **partial**: the type exists, nothing fills it in (roadmap M2.5) |
| No allocation in the parser | have | have, with an allocation guard |
| Structured parse errors | error set plus detail | have (`parse_error`, categories) |

### Running a program

| Capability | etcli-zig | etcli-cpp |
|---|---|---|
| Handlers attached to commands, and dispatch | `run`, `dispatch` | **gap** |
| A runner owning help, `--version`, `--about`, exit codes 0/2/1 | `cli.run` | **gap** |
| Deprecation warnings when a deprecated command is used | runner | **gap** |
| Coloured help with `NO_COLOR` and TTY detection | runner | **gap** |

### Generated outputs

| Capability | etcli-zig | etcli-cpp |
|---|---|---|
| Help and usage | have | have, rendered into caller storage |
| Parse-error messages | have | have |
| bash, zsh and fish completion scripts | have | **gap** |
| `__complete` builtin for dynamic completion | have | **gap** |
| Man pages | have | **gap** |
| Command schema JSON | have | **gap** |
| Packaging artifacts (name, category, destination hint) | `cli.artifacts` | **gap** |

### What etcli-cpp has that etcli-zig does not

Keep these; none is a reason to diverge from etcli-zig's behaviour.

- A tree derived from a plain struct (`cmd_from<Spec>()`), through the one
  seam that C++ reflection (P2996) replaces.
- Whole parses checked with `static_assert`.
- A fuzz lane over the parser and the renderer.
- Capacity profiles: overflow is a compile error, never truncation.
- Foreign renderers: every declaration field is exported, so a consumer can
  render its own help format (`tests/foreign_renderer.t.cpp`).
- Variadic positionals (`maximum_count_`), which etcli-zig lists as
  unsupported (SPEC-NOT-9).

### Not in scope

etcli-zig's own "Not supported" list (SPEC-NOT-1 to SPEC-NOT-15) applies here
too: no prefix or case-insensitive matching, no config files, no other
shells, no line wrapping, no writing files. Zig-specific decisions
(one module under two names, the pinned Zig compiler) have no C++ meaning.

## Order of work

Each step is one pull request or a short series of them, with the spec, the
tests and the compile-fail fixtures in the same change. Steps 1 and 2 come
first because nothing can consume the library without them; after that the
order follows what the first consumer needs.

1. **Toolchain** (done 2026-12-09). The pin moved from LLVM 22.1.8 and
   CMake 4.4 to LLVM 23 and CMake 4.5, which the C++ programs that will
   consume etcli-cpp already require. Reflection is still unavailable on
   LLVM 23.1.7 ([toolchain-parity.md](toolchain-parity.md)).
2. **Close the inert vocabulary** (roadmap M2.5): apply defaults, convert
   positionals, fill in `command_result`. After this, a consumer reads its own
   struct instead of `state.option_present(0, 0)`.
   The same step fixes what writing [spec.md](spec.md) found: options after
   positionals, a usage line that ignores inherited options, help that shows
   a value-taking boolean option as a plain flag, `--no-<name>` reserved for
   every boolean option rather than only negatable ones, and `parse` not
   requiring `valid(tree)`. Writing the examples found more: options before
   the command word stop command selection (`tool -v copy` fails), there is no
   built-in `--help`, choice membership is checked only when the action is
   applied rather than during the parse, help never shows `--no-<name>`, and a
   derived option has no description because `field_info` carries none.
3. **Run a program:** handlers, dispatch and a runner with etcli-zig's policy
   (help and `--version` to stdout with 0, usage errors to stderr with 2,
   handler errors with 1), deprecation warnings and coloured help.
4. **Declaration parity:** hidden and deprecated commands, `value_name`,
   positional defaults, custom validators, `duration` and `path` kinds,
   nearest-match suggestions, environment fallback in the runner, `doc`
   content for man pages.
5. **Generators:** completion scripts for bash, zsh and fish with static
   value completion; the `__complete` builtin; man pages; schema JSON;
   packaging artifacts. Their output should match etcli-zig's for the same
   tree wherever the formats allow, so one set of golden files can check both.
6. **First consumers:** the first-party C++ command-line programs, which
   today parse their arguments through a thin wrapper over CLI11. Each moves
   in its own change and pins an etcli-cpp release.
7. **Release:** version tags, and a release archive with a SHA-256 that
   consumers vendor the way they vendor every other dependency
   ([release.md](release.md)).

The roadmap's M3 (Planar integration) is superseded: Planar's CLI is Zig and
moves to etcli-zig. Its findings still apply to every consumer: real strings need
a larger capacity profile, and a consumer with a fixed help format renders
from the tree.
