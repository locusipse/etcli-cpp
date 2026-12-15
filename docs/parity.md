# Parity with etcli-zig

etcli-cpp is to become the argument library of every first-party locusipse
C++ CLI, as [etcli-zig](https://github.com/locusipse/etcli-zig) is for every
Zig CLI. This document lists what etcli-zig does that etcli-cpp does not,
what etcli-cpp does that etcli-zig does not, and the order the gaps close in.
The reference is etcli-zig's specification (cited as `SPEC-…`; kept with
the owning product's documents, outside this repository) at commit `d9f6f37`, compared with etcli-cpp at
`5ef0f9f` on 2026-12-09.

Parity means the same capabilities, not the same API. etcli-cpp keeps its
three invariants: modules only, no allocation at runtime, and one
introspection seam (ADR 0001 to 0003). Every gap below is closed inside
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
| Hidden and deprecated commands | have | have (`visibility_`, `deprecation_`; help marks or leaves them out) |
| Long and short flags, flag aliases | have | have |
| Hidden and deprecated flags | have | have (`visibility`; help marks `(deprecated)`) |
| Value kinds: bool, string, int, float, choice | have | have (`boolean`, `text`, `signed_integer`, `floating`, `choice`); also `unsigned_integer` |
| `duration` kind (`10m`, `500ms`) | have | have (`value_kind::duration`, `convert_duration`; the same syntax, into `std::chrono::nanoseconds`; a default is checked at compile time) |
| `path` kind (string that completes files) | have | have (`value_kind::path`, `convert_path`; help shows `<path>`; an argument with no declared completion carries `file_completion()`, which nothing reads until step 5) |
| List flags (repeatable) | `.list` | have (`append`) |
| Count flags (`-vvv`) | `.count` | have (`count`) |
| `--no-<name>` negation | have | have (`negatable_`) |
| Required flags | have | have, enforced |
| Flag groups: mutually exclusive, at least one, exactly one | have | have, enforced |
| Flag defaults | have | have (`default_value_` applied and shown in help; a negatable `set_true` flag may default to `true`) |
| Positional defaults | have | have (`default_value_` on an optional, single-valued positional) |
| Positional value conversion | have | have (`apply_positional`, `result_from`) |
| Custom value validators | `validator` | have (`validator_`, a pointer to a constant function of the text; the parse runs it on each value, after the choice check and before conversion; a rejection is `rejected_value`; a default it rejects is a compile error) |
| `value_name` placeholder in help and man pages | have | have (`value_name_`; help shows it, and the man pages of step 5 will; see the note below) |
| Environment fallback (`Flag.env`) | have, runner only | have (`environment_`; `run` and `with_environment`; `parse` and `dispatch` never read it) |
| Man-page-only content (`Cmd.doc`: examples, exit statuses, see also) | have | **gap**: lands with the man pages, in step 5 |
| Static and file/directory value completion | have | partial: declared (`completion`), nothing generates from it |
| Dynamic value completion | `Completion.dynamic` | partial: a reserved provider name only |
| Compile-time validation of the tree, with compile-fail tests | have | have (42 fixtures; the handler table is checked against the tree at compile time) |

A deliberate difference in help: etcli-zig's help ignores `value_name` and
only its man pages and schema show it (SPEC-HELP-6); etcli-cpp's help already
writes a placeholder for every value (`<text>`, `<int>`), so `value_name_`
replaces it there (`--output <FILE>`). A tool of ours that declares a value name
therefore shows it in help in C++ and does not in Zig. Neither is a reason to
change the other's help.

### Parsing

| Capability | etcli-zig | etcli-cpp |
|---|---|---|
| `--name value`, `--name=value`, `-nvalue`, bool bundles, `--` | have | have |
| Flags inherited by subcommands | have | have |
| Command words and options anywhere before `--`, including after positionals | have (SPEC-PARSE-2, -3) | have (`tool -v copy a.txt --force`; an option's value is not read as a command word) |
| A bool flag takes `--x`, `--x=true`, `--x=false` and, when negatable, `--no-x`; `--x true` leaves `true` as a positional | have | have (a boolean option with no action is `set_true`) |
| `--help` and `-h` before `--` end the parse with a help outcome | have (SPEC-PARSE-8) | have (`help_requested()`; the caller renders; `--help` and `h` are reserved names) |
| Choice membership checked during the parse, with a nearest-match suggestion | have (edit distance 2) | have (`unknown_choice`; the suggestion is the candidate's index) |
| A validator runs on each value as it is read, and a rejection fails the parse with its message | have (`InvalidValue`) | have (`rejected_value`, `error: invalid value '<token>': <message>`; under `run`, code 2) |
| Nearest-match suggestion for an unknown command or option | have | have (`suggestion()`, edit distance 2; hidden names never) |
| `parse` requires a valid tree | comptime | have (compile error; fixture `parse_invalid_tree`) |
| Typed result for the matched command | `ArgsType` | have (`result_from`; a repeated field is a span over caller storage) |
| No allocation in the parser | have | have, with an allocation guard |
| Structured parse errors | error set plus detail | have (`parse_error`, categories) |

### Running a program

| Capability | etcli-zig | etcli-cpp |
|---|---|---|
| Handlers attached to commands, and dispatch | `run`, `dispatch` | have (`etcli.run`: `handlers<tree>(on<"copy">(copy))`, `dispatch`; a handler takes its typed invocation, so there is no cast) |
| A runner owning help, `--version`, `--about`, exit codes 0/2/1 | `cli.run` | have (`etcli::run`; the caller passes writers, `stdout_is_terminal_` and an environment lookup, and gets the code back) |
| Deprecation warnings when a deprecated option is used | runner | have (`warning: '--name' is deprecated`, canonical name, in declaration order, before the handler) |
| Deprecation warning for a deprecated command | runner | have (`warning: 'name' is deprecated[; use X][; message]`, before the option warnings) |
| Deprecation warning for a deprecated flag that came from the environment fallback | runner | have (warns as if typed) |
| Coloured help with `NO_COLOR` and TTY detection | runner | have (`render_options{.color_ = true}`; `color_mode`, `stdout_is_terminal_`, the lookup) |
| What the runner does when a write fails | `cli.run` returns the error | have (`exit_codes::write_error_`, default 1; nothing more is written and no later handler runs; `dispatch_result::write_failed()`) |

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
- `value_name_` in help (etcli-zig's help ignores it) and a typed
  `std::chrono::nanoseconds` result for a duration (etcli-zig's is a `u64`).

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
2. **Close the inert vocabulary** (done 2026-12-14; roadmap M2.5, change
   P-151, in two pull requests). *First pull request:* defaults applied and
   shown in help, positionals converted and given defaults, and
   `result_from` filling in `command_result`, so a consumer reads its own
   struct instead of `state.option_present(0, 0)`. *Second pull request:* the
   parse behaves as etcli-zig's does: command words and options anywhere
   before `--`, a boolean option is a flag, `parse` requires `valid(tree)`,
   `--help` and `-h` end the parse with a help outcome (and are reserved
   names), a choice outside its candidates fails during the parse with a
   suggestion, `--no-<name>` is reserved only where it is accepted and shown
   in help, and the usage line shows `[OPTIONS]` for inherited options. A
   derived option still has no description because `field_info` carries none
   (recorded, not fixed).
3. **Run a program** (done 2026-12-14; roadmap M2.6, change P-164): a second
   module, `etcli.run`, with handlers declared by path beside the tree,
   `dispatch`, and a runner with etcli-zig's policy (help and `--version` to
   stdout with 0, usage errors to stderr with 2, handler errors with 1),
   deprecation warnings for deprecated options and coloured help. The runner
   reaches the process only through the caller's writers, terminal flag and
   environment lookup, so the core keeps its guarantees. Two parts needed what
   step 4a adds, and it landed both: the warning for a deprecated command and the
   warning for a deprecated flag set by the environment fallback.
4. **Declaration parity** (done 2026-12-15), in two pull requests.
   *4a, commands and environment* (done 2026-12-15, change P-167): hidden and
   deprecated commands with deprecation text on commands and options,
   nearest-match suggestions for unknown commands and options, the
   environment fallback in the runner (with the deprecation warning for a
   flag it sets), the warning for a deprecated command, what the runner does
   when a writer fails (`write_error_`), and an unconvertible value reported
   as `invalid_value`.
   *4b, values and validators* (done 2026-12-15, change P-170):
   `value_name_`, shown in help in place of the kind's placeholder (a
   difference from etcli-zig's help, above); custom validators, constant
   functions of a value's text that the parse runs on each value, with the new
   parse error `rejected_value`; the `duration` kind into
   `std::chrono::nanoseconds`; and the `path` kind, completing file names unless
   declared otherwise.
5. **Generators:** completion scripts for bash, zsh and fish with static
   value completion; the `__complete` builtin; man pages, with the `doc`
   content only they read (examples, exit statuses, see also); schema JSON;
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
