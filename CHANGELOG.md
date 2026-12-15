# Changelog

All notable changes to etcli-cpp are recorded here. The format is based on
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and this project
adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html) as
[docs/release.md](docs/release.md) describes. No version has been tagged yet;
the first tag will be `v0.1.0`.

## [Unreleased]

### Added

- Commands and environment (change P-167, parity step 4a).
  - `command_node` and `command_spec` gain `visibility_` and `deprecation_`
    (after `aliases_`, before `options_`). A hidden command is left out of its
    parent's `Commands:` list and of ` <command>` in usage when every child is
    hidden, and is still selected by name and alias, with its own help. A
    deprecated command is listed with `(deprecated[; use X][; message])`.
  - `deprecation<Caps>`, the two strings `replacement_` and `message_`, and
    `option_node::deprecation_`; help marks a deprecated option the same way.
  - `option_node::environment_` and help's `(env: NAME)`, after the description,
    `(required)`, the deprecation and `(default: ...)`.
  - Validation: `coherent_visibility` (SPEC-VAL-6) also rejects deprecation text
    on a declaration that is not deprecated and a root that is not visible;
    `coherent_environment` (SPEC-VAL-21) rejects a variable name outside
    `[A-Za-z_][A-Za-z0-9_]*` and an environment on a `count` or `set_false`
    option. Four compile-fail fixtures: `declaration_environment_name`,
    `declaration_environment_action`, `declaration_deprecation_text`,
    `declaration_root_visibility`.
  - `parse_error::suggestion()`, a `std::string_view`, and
    `; did you mean '<x>'?` on `render_parse_error` for an unknown command, long
    option (also with `=value`) and short option: the nearest visible name or
    alias within edit distance 2, the first declared on a tie, never a hidden
    one. It allocates nothing. The staged `select_command` finds the same
    suggestion (`command_selection::suggestion()`), which `unknown_command_error`
    carries into its error.
  - `etcli.run`: `with_environment(tree, arguments, lookup, storage)` inserts
    `--name value` after the last command word, for each option with
    `environment_` that the arguments leave out, into
    `environment_storage<Tree, MaxArguments>` and returns
    `std::expected<borrowed_arguments, parse_error>`; storage too small is
    `capacity_exceeded`. `environment_argument_capacity<Tree>` is the size `run`
    uses. `run` fills the environment before the parse when the lookup is set;
    `parse` and `dispatch` never read it. The arguments win under every
    spelling; `set_true` takes `true` or `false` only, and any other value is an
    `unexpected_option_value` error returned by `with_environment` with the
    whole value as its token (`parse_error::from_environment()`), rendered as
    `error: option takes no value '--color=<value>'` and never shortened;
    `append` receives one item; a partner in a mutual-exclusion or exactly-one group already named
    stops the fill; a root with subcommands and no command word gets nothing.
  - `run` warns for a deprecated selected command, before the option warnings
    (no warning for a deprecated ancestor), and a deprecated option filled from
    the environment warns as if typed. Warnings carry `; use <replacement>` and
    `; <message>`.
  - `exit_codes::write_error_` (default 1): `run` stops at the first failed
    write or flush, writes nothing more, calls no handler after it and returns
    it. `dispatch_result::write_failed()` reports the same.
  - The src partitions `etcli:argument_scan` and `etcli.run:environment`.

- `etcli.run`, a second module (`import etcli.run;`, CMake target `etcli::run`,
  change P-164), which runs a program. It imports `etcli` and is installed and
  exported with it. The core module still never runs a handler, reads the
  environment, writes to a stream or exits; `etcli.run` does those only through
  what its caller passes.
  - `handlers<tree>(on<"copy">(copy), ...)` attaches a handler to a command by
    its path without the root (`on<"">` is the root). A handler takes
    `invocation<tree, command>`, which gives `result()`, `result<Ancestor>()`
    and `state()`, and returns `handler_result`
    (`std::expected<void, handler_failure>`). A path that names no command, a
    path named twice and a handler that does not fit are compile errors.
  - `dispatch(tree, handlers, arguments, writer)` parses, calls the matched
    handler, or writes plain help or the parse error to one writer, and returns
    a `dispatch_result`. It never colours, warns or chooses an exit code.
  - `run(tree, handlers, arguments, run_options)` returns the exit code: help
    and a command without a handler to stdout with 0, a parse error to stderr as
    one line with 2, a handler failure as `error: <name>[: <message>]` with 1 or
    the code of an `on_handler_failure_` hook. `--version` and `--about`, and the
    words `version` and `about` when the root has no such command, are answered
    when they are the only argument. Help is coloured for `color_mode::always`,
    or for `automatic` when `stdout_is_terminal_` is set and the environment
    lookup finds no `NO_COLOR`. One `warning: '--name' is deprecated` line per
    deprecated option used goes to stderr before the handler. The codes are
    configurable (`exit_codes`).
  - `writer`, a non-owning reference to a callable taking a `std::string_view`;
    `stdio_writer`, a writer's backing object over a `std::FILE*`;
    `environment_lookup` and `failure_hook`, non-owning references too
    (`callable_ref`).
  - When `run` builds a command's typed result, a value that does not convert
    is reported as `error: invalid value for '--name'` (or `'name'` for a
    positional) with the parse error code.
  - `run` and `dispatch` allocate nothing and are `constexpr`, so a whole run
    over array writers is checked in a `static_assert`.
- `render_help` takes a `render_options` argument. `{.color_ = true}` makes
  section headers bold and command and option names cyan, with the plain page's
  padding; the default is the plain page, unchanged. `character_sink`, a
  concept satisfied by `text_sink`, and `render_parse_error` accepts any such
  sink.
- Declared defaults are applied (change P-151). An absent option's result holds
  its `default_value_` converted by its kind, and help shows
  `(default: <text>)`. `positional_node` gains `default_value_`, and an
  optional, single-valued positional holds it when no token fills it.
- `apply_positional`, the positional counterpart of `apply_option_action`: it
  converts each token by the positional's `value_` kind, and a token that does
  not convert is a `conversion_failed` error with its token index.
  `option_action_error` gains `positional_index_`.
- `result_from<Tree, Command>(state, storage)` builds a command's
  `command_result` from a parse, in constant evaluation too, with
  `result_storage` for the repeated fields, and `option_value_type` and
  `positional_value_type`, the scalar behind a field.
- The parse reads a line as etcli-zig does (change P-151, second pull request).
  Command words and options may stand anywhere before `--`, so
  `tool -v copy a.txt --force` selects `copy`, sets both options and leaves
  `a.txt` the only positional; after `--` every token is a positional.
- `parse_state::help_requested()`: `--help` or `-h`, as a token of its own
  before `--`, ends the parse with a help outcome naming the command selected up
  to the token. `option_parse::help_requested()` is the same for the staged
  `parse_options`.
- `parse_error_category::unknown_choice` (with `option_error_kind::unknown_choice`
  and `positional_error_kind::unknown_choice`): the value of a `choice` option or
  positional is checked during the parse. The error carries
  `suggestion_index()`, the candidate within edit distance 2 of the value, and
  `render_parse_error` ends its line with `; did you mean '<candidate>'?`.
- `option_action::automatic`, the default of `option_node::action_`, and
  `effective_action(option)`, the action it stands for: `set_true` for a
  `boolean` option, `set` for every other kind. `opt` and `options` store it;
  the parser, the action applier, the result field types, help and the
  validation predicates read it through `effective_action`, so an option node
  built by hand behaves the same.
- `unreserved_names`, part of `valid`.
- `docs/quickstart.md`, `docs/guides/` and `examples/`. The examples are built and run by `ctest`.
- `docs/parity.md`: what etcli-cpp lacks against
  [etcli-zig](https://github.com/locusipse/etcli-zig), and the order the gaps
  close in.
- `docs/release.md`: versioning, what counts as public API, and the release
  checklist.

### Changed

- **Compatibility** (change P-167): `command_node`, `command_spec`,
  `option_node`, `option_error`, `parse_error` and `command_selection` gain fields, `exit_codes` gains
  `write_error_`, and `dispatch_result` gains `write_failed_`. An aggregate
  initialised positionally needs the new fields in declaration order; designated
  initialisers are unaffected.
- **Compatibility** (change P-167): a failed write or flush now makes `run`
  return `write_error_` where it used to change nothing.
- **Compatibility** (change P-167): the invalid-value line for a positional is
  `error: invalid value for 'number'` where it was `<number>`.
- **Compatibility** (change P-167): an unknown command, long option or short
  option may end its error line with `; did you mean '<x>'?`.
- **Compatibility:** the installed package exports a second target,
  `etcli::run`, and installs `etcli.run`'s module interface units beside the
  core's. `find_package(etcli)` is otherwise unchanged. `render_parse_error` is
  now a template over any `character_sink` where it took a `text_sink&`; a call
  with a `text_sink` compiles as before.
- `examples/notes.cpp` and `docs/guides/running-a-program.md` show the runner;
  `consumer_check` imports `etcli.run` from the installed package.
- **Compatibility:** the field of an `append` option or a variadic positional in
  `command_result` is a `std::span` of its value type over caller storage, and a
  `count` option's field is a `std::uint64_t`. `option_result_type` and
  `positional_result_type` name these field types; the scalar they used to name
  is `option_value_type` and `positional_value_type`.
  `apply_option_action`'s signatures use the scalar.
- **Compatibility:** validation (`coherent_defaults`, rule SPEC-VAL-8) rejects a
  default that does not convert as its kind says, a default on a positional
  that is required or variadic, and any default on a `set_true` option other
  than `true` on a negatable one. A negatable `set_true` option may default to
  `true`.
- **Compatibility:** `apply_option_action` also asserts `coherent_defaults`.
- **Compatibility:** `render_help` appends `(default: <text>)` to an option or a
  positional that declares a default.
- **Compatibility:** a `boolean` option with no explicit action is `set_true`, a
  flag, where it was `set`, which took a value. `--x`, `--x=true` and
  `--x=false` set it, and `--x true` now leaves `true` as a positional where it
  used to be the value. A declaration that relied on a separate value says
  `.action_ = etcli::option_action::set`; help then shows `<bool>`.
  `option_node::action_` defaults to `option_action::automatic`, which means
  the same for every option however it was built, by `opt`, `options` or
  aggregate initialization; `valid` accepts such a node.
- **Compatibility:** `--help` and `-h` mean help. The parse ends with a help
  outcome on either token before `--`, instead of reading it as an option or a
  positional, and `--help` as a long name or alias and `h` as a short name are
  reserved: `valid` rejects an option that declares one
  (`declaration_reserved_help`). A program that declared its own `--help`
  option reads `state.help_requested()` instead.
- **Compatibility:** `parse` requires a valid tree. `valid(tree)` is checked at
  compile time inside `parse`, so a tree that breaks any rule, including one
  whose strings overflow `max_text_`, no longer compiles where it used to parse
  (`parse_invalid_tree`).
- **Compatibility:** command words and options are read anywhere before `--`.
  A word that equals a child command's name selects the child wherever it
  stands, where an option or a positional used to end command selection: a
  program that took such a word as a positional (`tool foo copy`) now has
  `foo` and the later words in the positionals of the command found last. A
  command line that reported `unrecognized command` because an option came
  before the command word (`tool -v copy`) now parses.
- **Compatibility:** `parse_error_category` gains `unknown_choice`, and a choice
  value outside its candidates is a parse error, where it used to parse and fail
  when `apply_option_action` converted it. `parse_error_text` gives it
  "unrecognized choice value". `parse_error`, `option_error` and
  `positional_error` gain `suggestion_index_`.
- **Compatibility:** `--no-<name>` is reserved, and generated, only for a
  `negatable_` option. A boolean option that is not negatable no longer
  reserves the name (`distinct_generated_names`), and `--no-<name>` is an
  unknown option for it.
- **Compatibility:** `render_help` lists `--no-<name>` after a negatable option's
  aliases, shows `<bool>` for a boolean option with action `set`, and
  `render_usage` shows ` [OPTIONS]` when only an ancestor's visible options
  apply.
- `select_command`, `parse_options` and `parse_positionals` stay exported and
  read a line in that staged order; `parse` no longer calls them in turn, and
  shares their option and positional readers. `parse_options` therefore also
  recognizes `--help` and `-h`, `=true` and `=false` on a flag and checks a
  choice value.
- Requires LLVM 23 and CMake 4.5 (was LLVM 22.1.8 and CMake 4.4). CMake 4.5
  made `import std;` stable, so the per-release experimental gate is gone.
- The installed package is relocatable on CMake 4.5. `consumer_check` now
  fails if exported module paths point at the source tree.
- The repository moved to `locusipse/etcli-cpp`; GitHub redirects the old
  address. The module (`import etcli;`) and the CMake package
  (`find_package(etcli)`, `etcli::etcli`) keep their names.
- `AGENTS.md` is the contributor and agent guide; `CLAUDE.md` links to it.

### Fixed

- The README no longer claims the library is ready for a consumer.

## Before the changelog

The library was built between 2026-08-22 and 2026-08-23, before this file
existed:

- A port of argpcli, a C++23 argument parser, to C++26 modules: names,
  declaration, validation, input, parser, option and positional grammars,
  parse errors, parse state, conversion, results and actions.
- The introspection seam (`etcli:introspect`) and the derived front door
  (`cmd_from<Spec>()`).
- Help, usage and parse-error rendering into caller-owned storage, including
  aliases, constraint groups and required options.
- Enforcement of required options and constraint groups after parsing.
- The compile-fail lane (24 declarations that must not compile), the fuzz
  lane over the parser and the renderer, and the installed-package consumer
  check.
- LICENSE (MIT), CONTRIBUTING, SECURITY, CODE_OF_CONDUCT, the CI workflow and
  the toolchain probe.
