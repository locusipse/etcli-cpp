# etcli specification

What etcli does today, as the code in [src/](../src/) does it and the tests in
[tests/](../tests/) check it. Each rule has an ID (`SPEC-…`) to cite in issues,
reviews and commits. Where a field can be declared but nothing acts on it, the
rule says so and [§ 12](#12-known-issues) lists it; [parity.md](parity.md)
orders the work that closes those gaps.

This document describes behaviour. Why the library is built the way it is lives
in the [ADRs](adr/README.md); how it is built lives in the source comments of
each partition.

Contents:

1. [Scope and terms](#1-scope-and-terms)
2. [The command tree](#2-the-command-tree)
3. [Options, positionals and constraint groups](#3-options-positionals-and-constraint-groups)
4. [Deriving a tree from a struct](#4-deriving-a-tree-from-a-struct)
5. [Compile-time validation](#5-compile-time-validation)
6. [Parsing](#6-parsing)
7. [Parse errors](#7-parse-errors)
8. [Conversion, actions and typed results](#8-conversion-actions-and-typed-results)
9. [Rendering](#9-rendering)
10. [Memory, evaluation and platform](#10-memory-evaluation-and-platform)
11. [Not supported](#11-not-supported)
12. [Known issues](#12-known-issues)

## 1. Scope and terms

- **SPEC-SCOPE-1.** etcli is one C++26 module, `etcli`. A consumer writes
  `import etcli;` and links the CMake target `etcli::etcli`. There are no
  headers ([ADR 0001](adr/0001-modules-only.md)).
- **SPEC-SCOPE-2.** etcli declares a command tree, checks it at compile time,
  parses an argument list against it, converts values, applies option actions
  and renders help and diagnostics. It does not run handlers, read the
  environment, write to a stream or exit the process. The caller does all of
  that with the values etcli returns.
- **SPEC-SCOPE-3.** `etcli::version()` returns the library version as a
  `MAJOR.MINOR.PATCH` string (`0.1.0`).

Terms:

| Term | Meaning |
|---|---|
| tree | A `command_tree<Caps>` value: every command of a program in one fixed-capacity value |
| command | A `command_node`: a name, its options, positionals, constraint groups and a parent |
| option | An `option_node`: a named argument (`--name`, `-n`) |
| positional | A `positional_node`: an argument bound by position |
| constraint group | A `constraint_node`: a rule over several options of one command |
| capacity profile | A `capacities` value that bounds every array and string in a tree |
| occurrence | One recognized option or positional token, recorded as a borrowed view of argv |
| sink | A `text_sink`: a non-owning writer over caller-owned `std::span<char>` |

## 2. The command tree

- **SPEC-TREE-1.** A tree is built with `etcli::cmd({...})`, which takes a
  `command_spec` by designated initializers: `.name_`, `.summary_`,
  `.description_`, `.aliases_`, `.options_`, `.positionals_`, `.constraints_`
  and `.subcommands_`. Every field has a default.
- **SPEC-TREE-2.** Subcommands are other `cmd(...)` values passed through
  `etcli::subcommands(...)`. `cmd` flattens the whole subtree into one value.
- **SPEC-TREE-3.** Nodes are stored in pre-order: each command before its
  subtree, siblings in declaration order. Each node records only its parent's
  index (`parent_`, or `etcli::npos` for the root). The root is index 0. A
  command's pre-order index is how every later API names it.
- **SPEC-TREE-4.** The root may have no subcommands. A tree with one command
  parses and renders like any other (`Usage: tool [OPTIONS]`).
- **SPEC-TREE-5.** A command may have subcommands and positionals at the same
  time. Subcommand names are matched first ([SPEC-PARSE-2](#command-selection)).
- **SPEC-TREE-6.** A tree is a structural value. It is passed to the parser as
  a non-type template parameter (`parse<tree>(...)`), so it must be
  `constexpr`.
- **SPEC-TREE-7.** `command_aliases(...)` gives a command other spellings that
  select it. Help lists them after the name (`copy, cp`).
- **SPEC-TREE-8.** A command has a one-line `summary_` and an optional
  `description_`. Help prints both ([SPEC-RENDER-3](#9-rendering)).

### Capacity profiles

- **SPEC-CAP-1.** Every array and string in a tree has a fixed bound, set by a
  `capacities` value. The defaults (`default_capacities`) are:

  | Field | Default | Bounds |
  |---|---|---|
  | `max_text_` | 32 | bytes in any stored string |
  | `max_aliases_` | 4 | aliases of one command or option |
  | `max_candidates_` | 8 | completion candidates of one argument |
  | `max_options_` | 8 | options declared on one command |
  | `max_positionals_` | 4 | positionals declared on one command |
  | `max_group_members_` | 8 | members of one constraint group |
  | `max_constraints_` | 4 | constraint groups on one command |
  | `max_children_` | 8 | direct subcommands of one command |
  | `max_nodes_` | 32 | commands in one tree |

- **SPEC-CAP-2.** A larger profile is passed as the leading template argument
  of every helper: `constexpr etcli::capacities caps{.max_text_ = 64};` then
  `etcli::cmd<caps>(...)`, `etcli::opt<caps>(...)` and so on.
  `etcli::declaration_profile<caps>` bundles the same helpers as static members.
- **SPEC-CAP-3.** Too many entries for a bound is a compile error: too many
  options, positionals, constraint groups, subcommands, aliases, group members
  or completion candidates fails a `static_assert`, and too many commands in
  the tree fails constant evaluation with `etcli declaration: too many nodes`.
- **SPEC-CAP-4.** A string longer than `max_text_` is stored truncated with an
  overflow flag. It is not an error by itself: `etcli::overflowed(tree)`
  reports it, and `etcli::valid(tree)` fails on it ([SPEC-VAL-1](#5-compile-time-validation)).

## 3. Options, positionals and constraint groups

### Names

- **SPEC-NAME-1.** A command name, a positional name and a dynamic-completion
  provider name are identifiers: an ASCII letter, then letters, digits, `-` or
  `_`.
- **SPEC-NAME-2.** A long option name is `--` followed by an identifier
  (`--dry-run`). It is stored with its `--`.
- **SPEC-NAME-3.** A short option name is one ASCII letter. `etcli::no_short_name`
  (`'\0'`, the default) means the option has none. Digits are not short names.
- **SPEC-NAME-4.** The predicates `is_command_name`, `is_positional_name`,
  `is_long_option_name`, `is_short_option_name` and `is_completion_provider`
  are exported and `constexpr`.

### Options

An option is authored with `etcli::opt({...})` and collected with
`etcli::options(...)`.

- **SPEC-OPT-1.** Fields: `.long_name_`, `.short_name_`, `.description_`,
  `.value_`, `.action_`, `.visibility_`, `.required_`, `.negatable_`,
  `.default_value_`, `.aliases_` and `.completion_`.
- **SPEC-OPT-2.** `.aliases_ = etcli::option_aliases("--out")` adds long
  spellings that select the same option. Help lists them after the canonical
  name.
- **SPEC-OPT-3.** Value kinds (`value_kind`): `boolean`, `signed_integer`,
  `unsigned_integer`, `floating`, `text` and `choice`. The default is
  `boolean`.
- **SPEC-OPT-4.** Actions (`option_action`):

  | Action | Takes a value | Effect when applied ([SPEC-ACT-1](#actions)) |
  |---|---|---|
  | `set` (default) | yes | the last occurrence's converted value wins |
  | `append` | yes | every occurrence's value, in order, into caller storage |
  | `count` | no | the number of occurrences |
  | `set_true` | no | `true` |
  | `set_false` | no | `false` |

  `count`, `set_true` and `set_false` require `value_kind::boolean`.
- **SPEC-OPT-5.** With the defaults, `opt({.long_name_ = "--verbose"})` is a
  boolean option with action `set`, so it **takes a value** (`--verbose true`).
  A flag that takes no value must say `.action_ = etcli::option_action::set_true`.
- **SPEC-OPT-6.** A `choice` option's candidates are its completion metadata:
  `.completion_ = etcli::choice_completion("json", "text")`. A `choice` option
  must have `choices` completion, and only a `choice` option may have it.
- **SPEC-OPT-7.** `.negatable_ = true` on a boolean option with action `set` or
  `set_true` makes the parser accept `--no-<name>`, built from the canonical
  long name only (not from aliases). `--no-<name>` stores `false`. It takes no
  value: `--no-color=x` is an `unexpected_option_value` error.
- **SPEC-OPT-8.** Visibility (`visibility`): `visible` (default), `hidden`
  (parsed, left out of help) or `deprecated` (parsed, shown with
  `(deprecated)`). A required option may not be hidden.
- **SPEC-OPT-9.** `.required_ = true` makes the option mandatory at the
  command that declares it and at every descendant ([SPEC-PARSE-14](#postconditions)).
  Help appends `(required)`.
- **SPEC-OPT-10.** `.default_value_` holds a default as text. It is checked at
  compile time ([SPEC-VAL-8](#5-compile-time-validation)) and then ignored: the
  parser does not apply it and help does not show it ([SPEC-ISSUE-1](#12-known-issues)).
- **SPEC-OPT-11.** Options declared on a command are accepted at that command
  and at every descendant ("inherited"). Each spelling is declared once along
  any path from the root; there is no shadowing ([SPEC-VAL-3](#5-compile-time-validation)).

### Positionals

A positional is authored with `etcli::pos({...})` and collected with
`etcli::positionals(...)`.

- **SPEC-POS-1.** Fields: `.name_`, `.description_`, `.value_` (default
  `text`), `.required_` (default `true`), `.maximum_count_` (default 1) and
  `.completion_`.
- **SPEC-POS-2.** A `maximum_count_` above 1 makes the positional variadic: it
  takes up to that many tokens. Only the last positional may be variadic.
- **SPEC-POS-3.** Required positionals come before optional ones.
- **SPEC-POS-4.** Positionals belong to the command that declares them. They
  are not inherited.
- **SPEC-POS-5.** A positional's `value_` is recorded but not acted on: every
  positional value is returned as text ([SPEC-ISSUE-2](#12-known-issues)).

### Constraint groups

A group is authored with `etcli::constraint({...})` and collected with
`etcli::constraints(...)`.

- **SPEC-GRP-1.** Fields: `.kind_`, an optional `.name_`, and `.members_ =
  etcli::members("--json", "--text")`, the canonical long names of options
  declared on the same command.
- **SPEC-GRP-2.** Kinds (`constraint_kind`): `mutual_exclusion` (at most one
  member present), `at_least_one` and `exactly_one`.
- **SPEC-GRP-3.** A group declared on a command is checked whenever that
  command or a descendant is selected ([SPEC-PARSE-15](#postconditions)). Help
  lists it under `Constraints:`.

### Completion metadata

- **SPEC-COMP-1.** Options and positionals carry a `completion` descriptor,
  built with `no_completion()` (default), `choice_completion(...)`,
  `static_completion(...)`, `file_completion()`, `directory_completion()` or
  `dynamic_completion("provider")`.
- **SPEC-COMP-2.** Apart from `choices` (which defines a `choice` value's
  candidates, [SPEC-OPT-6](#options)), completion metadata is checked at
  compile time and used by nothing: no completion script, `__complete` command
  or provider exists ([SPEC-ISSUE-4](#12-known-issues)).

## 4. Deriving a tree from a struct

The second way to declare a command. It produces an ordinary `command_tree`,
so everything else in this document applies to it unchanged
([ADR 0003](adr/0003-reflection-seam.md)).

- **SPEC-DER-1.** A type is *described* when `etcli::describe<Spec>` is
  specialized with a `static constexpr std::array<field_info, N> fields`. The
  concept `etcli::described<Spec>` checks this. Nothing outside
  `etcli:introspect` reads `describe`; use `fields_of<Spec>()`,
  `field_count<Spec>()`, `index_of<Spec>(name)` and `has_field<Spec>(name)`.
- **SPEC-DER-2.** A `field_info` has `.name_` (the member identifier),
  `.index_` (declaration order), `.value_`, `.role_` (`field_role::option`, the
  default, or `positional`) and `.required_`.
- **SPEC-DER-3.** `value_kind_of<T>()` maps a member type to a value kind:
  `bool` → `boolean`, `std::string_view` → `text`, floating point →
  `floating`, unsigned integral → `unsigned_integer`, signed integral →
  `signed_integer`. Any other type is a compile error. It never yields
  `choice`.
- **SPEC-DER-4.** `cmd_from<Spec>(name, summary, subcommands = {})` builds a
  command from the fields: option fields through `options_from<Spec>()`,
  positional fields through `positionals_from<Spec>()`.
- **SPEC-DER-5.** A derived option's long name is the identifier with one
  trailing `_` removed and every other `_` turned into `-`, behind `--`
  (`dry_run_` → `--dry-run`). A derived positional's name drops the trailing
  `_` and keeps the others (`dry_run_` → `dry_run`).
- **SPEC-DER-6.** A derived boolean option has action `set_true`; every other
  derived option has action `set`. `append`, `count`, `choice`, aliases, help
  text, constraint groups and short names cannot be derived; declare them with
  the value API.
- **SPEC-DER-7.** A derived tree equals, by `operator==`, the tree written by
  hand with the same fields (`tests/derive.t.cpp`).
- **SPEC-DER-8.** Introspection is `consteval`: calling it at run time is
  ill-formed.

## 5. Compile-time validation

Validation is a set of `consteval` predicates over a tree. `etcli::valid(tree)`
is their conjunction. **The parser does not call `valid`.** A program asserts it
once:

```cpp
static_assert(etcli::valid(tree));
```

A test that must pin which rule failed asserts the single predicate with a
marker message. Each rule below has a compile-fail fixture in
[tests/compile_fail/](../tests/compile_fail/) that checks its marker.

| ID | Predicate | Rejects | Marker (fixture) |
|---|---|---|---|
| SPEC-VAL-1 | `!overflowed(tree)` | a string longer than `max_text_` | `etcli declaration: text exceeds max_text` (`declaration_text_overflow`) |
| SPEC-VAL-2 | `valid_names` | a malformed command, option, alias, short or positional name | `etcli declaration: malformed name` (`declaration_name_grammar`) |
| SPEC-VAL-3 | `unique_path_option_names` | a visible option spelling (long, alias, short or generated `--no-`) declared again on a descendant | `etcli declaration: option collides along invocation path` (`declaration_path_option_collision`); `... generated option collides along invocation path` (`declaration_generated_path_collision`) |
| SPEC-VAL-4 | `unique_long_option_names` | two options on one command sharing a long spelling or short name | `etcli declaration: duplicate option name` (`declaration_duplicate_option`) |
| SPEC-VAL-5 | `unique_command_names` | sibling commands sharing a name or alias; an alias equal to its own name | `etcli declaration: duplicate command name` (`declaration_duplicate_command`) |
| SPEC-VAL-6 | `coherent_visibility` | a required, hidden option | `etcli declaration: incoherent visibility` (`declaration_visibility`) |
| SPEC-VAL-7 | `ordered_positionals` | required after optional; anything after a variadic positional; `maximum_count_` of 0 | `etcli declaration: positional ordering` (`declaration_positional_order`) |
| SPEC-VAL-8 | `coherent_defaults` | a default on a `count`/`set_true`/`set_false` option; a `choice` default outside its candidates | `etcli declaration: incoherent default value` (`declaration_default_value`) |
| SPEC-VAL-9 | `coherent_actions` | `count`/`set_true`/`set_false` on a non-boolean option; `negatable_` on a non-boolean option, on any action but `set`/`set_true`, or where `--no-<name>` would exceed `max_text_` | `etcli declaration: incoherent option action` (`declaration_option_action`); `... incoherent boolean negation` (`declaration_negation`); `... negation exceeds max_text` (`declaration_negation_capacity`) |
| SPEC-VAL-10 | `valid_constraints` | an empty group; a repeated member; a member that is not the canonical long name of an option on the same command | `etcli declaration: invalid constraint reference` (`declaration_constraint_reference`) |
| SPEC-VAL-11 | `coherent_completion` | inconsistent completion metadata ([SPEC-COMP-1](#completion-metadata)); a `choice` argument without `choices` completion or the reverse | `etcli declaration: incoherent completion metadata` (`declaration_completion`) |
| SPEC-VAL-12 | `valid_completion_providers` | a dynamic provider name that is not an identifier | `etcli declaration: malformed completion provider` (`declaration_completion_provider`) |
| SPEC-VAL-13 | `distinct_generated_names` | a boolean option `--x` beside a declared `--no-x` on the same command | `etcli declaration: generated name collision` (`declaration_generated_name`) |

Other compile-time rules, outside `valid`:

- **SPEC-VAL-14.** Capacity bounds ([SPEC-CAP-3](#capacity-profiles)):
  `declaration_option_overflow`, `declaration_node_overflow`.
- **SPEC-VAL-15.** A `fixed_string` source longer than its capacity sets
  `overflow_` (`name_capacity`), and the name predicates reject an overflowed
  name (`name_grammar`).
- **SPEC-VAL-16.** Naming a command, option or positional index outside the
  tree in a typed-result alias is a compile error
  (`typed_result_command_index`, `typed_result_option_index`,
  `typed_result_positional_index`).
- **SPEC-VAL-17.** `apply_option_action` asserts `coherent_actions(Tree)`
  itself.
- **SPEC-VAL-18.** A `sentinel` fixture checks that the compile-fail harness
  can fail.

## 6. Parsing

### Input

- **SPEC-PARSE-1.** Input is borrowed. `borrowed_arguments::from_process(argc,
  argv)` treats `argv[0]` as the program name (`program_name()`) and the rest as
  tokens. `from_arguments(span)` and `from_arguments(program_name, span)` take
  `std::string_view` tokens directly. etcli does not split a command line.
  Every view in a parse result points into the caller's storage and must not
  outlive it.

### Command selection

- **SPEC-PARSE-2.** `parse<Tree>(arguments)` (or `parse<Tree>(cursor)`) starts
  at the root. While the next token names a direct child, by canonical name
  first and then by alias, it descends. It stops at the first token that is not
  a child's name. The deepest command reached is the *selected* command; its
  pre-order index is `state.command_index()` and its canonical path, made of
  canonical names even when an alias was typed, is `state.path()`.
- **SPEC-PARSE-3.** Command names match exactly. There is no prefix or
  case-insensitive matching.

### Options

- **SPEC-PARSE-4.** After selection, tokens are read as options until the
  first token that is not option-shaped. A token is option-shaped when it has
  at least two characters and starts with `-`. A lone `-` is a positional.
- **SPEC-PARSE-5.** Long forms: `--name`, `--name=value` and `--name value`.
  `--name=` gives an empty value. A spelling is matched against the selected
  command's options and then each ancestor's, by canonical name and aliases,
  then against opted-in `--no-<name>` forms.
- **SPEC-PARSE-6.** Short forms: `-x`, `-xvalue` and `-x value`. In a cluster
  such as `-abc`, flags are read left to right; the first value-taking option
  ends the cluster and takes the rest of the cluster as its value (`-abovalue`)
  or, when nothing is left, the next token (`-abo value`).
- **SPEC-PARSE-7.** A separate value is always the next whole token, whatever
  it looks like: `--output -x` gives `-x`, and `--output --` gives `--`.
- **SPEC-PARSE-8.** `--` ends option recognition. It is consumed and every
  later token is positional (`state.terminated()` is true).
- **SPEC-PARSE-9.** An option that takes no value given `=value`
  (`--verbose=x`) is an error. A value-taking option at the end of the input is
  an error.
- **SPEC-PARSE-10.** Options are recognized only between the command words and
  the first positional. An option-shaped token after a positional is treated as
  a positional value. An option before the last command word stops selection,
  so the command word after it is not selected ([SPEC-ISSUE-6](#12-known-issues)).

### Positionals

- **SPEC-PARSE-11.** The remaining tokens fill the selected command's
  positionals left to right. Each takes one token; a variadic last positional
  takes up to its `maximum_count_`.
- **SPEC-PARSE-12.** A required positional with no token is an error. Tokens
  left over after the last positional is full are an error.

### Residual words

- **SPEC-PARSE-13.** When options ended on a plain word, the selected command
  has subcommands and declares no positionals, that word is reported as an
  unknown command. When the command declares positionals, the word fills one.

### Postconditions

Checked after the whole input is read, and only when nothing above failed.

- **SPEC-PARSE-14.** Required options: for the selected command and each
  ancestor, nearest first, the first required option with no occurrence is
  reported.
- **SPEC-PARSE-15.** Constraint groups: for the selected command and each
  ancestor, the first group whose count of present members breaks its kind is
  reported. A `--no-<name>` occurrence counts as present.

### Order of checks and bounds

- **SPEC-PARSE-16.** A parse keeps only the first error, in this order: option
  syntax, unknown command, positional errors, missing required option,
  violated constraint group. The occurrence stores are filled as far as the
  walk got even when it failed.
- **SPEC-PARSE-17.** Bounds: at most 32 option occurrences and 32 positional
  occurrences by default (`default_max_occurrences`,
  `default_max_positional_occurrences`), and a path as deep as the tree's
  deepest command. Larger bounds are template arguments:
  `parse<Tree, MaxDepth, MaxOptionOccurrences, MaxPositionalOccurrences>`. A
  `MaxDepth` smaller than the tree's depth is a compile error. Running out of
  occurrence storage is a `capacity_exceeded` error, never growth.
- **SPEC-PARSE-18.** `parse` never throws. Failure is a value: `state.failed()`
  and `state.error()`.

### Reading a parse

- **SPEC-PARSE-19.** A `parse_state` answers: `command_index()`, `path()`,
  `terminated()`, `option_count(command, option)`, `option_present(...)`,
  `option_value(command, option, occurrence = 0)`,
  `positional_count(positional)`, `positional_present(...)` and
  `positional_value(positional, occurrence = 0)`. Options are keyed by the
  declaring command's index, which for an inherited option is the ancestor's.
  Values are raw text views.
- **SPEC-PARSE-20.** The stages are exported on their own as well:
  `select_command<Tree>`, `parse_options<Tree>` and `parse_positionals<Tree>`
  over an `argument_cursor`.

## 7. Parse errors

- **SPEC-ERR-1.** A `parse_error` has a `category_` and, where they apply, the
  offending token and its index, the command, option or positional index, the
  short-option character and the constraint-group index.
- **SPEC-ERR-2.** Categories (`parse_error_category`) and the phrase
  `parse_error_text` gives each:

  | Category | Phrase |
  |---|---|
  | `none` | (empty) |
  | `unknown_command` | unrecognized command |
  | `unknown_long_option` | unrecognized option |
  | `unknown_short_option` | unrecognized short option |
  | `missing_option_value` | option requires a value |
  | `unexpected_option_value` | option takes no value |
  | `missing_required_positional` | missing required argument |
  | `too_many_positionals` | unexpected extra argument |
  | `capacity_exceeded` | too many occurrences |
  | `missing_required_option` | missing required option |
  | `constraint_violated` | constraint not satisfied |

- **SPEC-ERR-3.** There are no typo suggestions.

## 8. Conversion, actions and typed results

### Conversion

- **SPEC-CONV-1.** Built-in converters, all `constexpr` and returning
  `std::expected<T, conversion_error>`:

  | Function | Accepts | Result |
  |---|---|---|
  | `convert_boolean` | exactly `true` or `false` | `bool` |
  | `convert_signed_integer` | base-10, whole token, in range | `std::int64_t` |
  | `convert_unsigned_integer` | base-10, whole token, in range | `std::uint64_t` |
  | `convert_floating` | locale-independent, whole token, finite | `double` |
  | `convert_text` | anything, including empty | the same `std::string_view` |
  | `convert_choice` | exactly one declared candidate | `choice_value` (the candidate's index) |

- **SPEC-CONV-2.** Failure categories (`conversion_error_category`):
  `invalid`, `out_of_range`, `non_finite` and `unknown_choice`, with the byte
  offset in the token where conversion failed.
- **SPEC-CONV-3.** `convert_custom(converter, token)` calls a caller-supplied
  converter that satisfies the `value_parser` concept: a `noexcept` callable
  from `std::string_view` to the same kind of `std::expected` result.

### Actions

- **SPEC-ACT-1.** `apply_option_action<Tree, Command, Option>(occurrences,
  append_storage = {})` applies one option's action to the recorded
  occurrences and returns an `option_action_state` or an
  `option_action_error`. `set` converts each occurrence and keeps the last;
  `append` writes each converted value into the caller's span, in order;
  `set_true` stores `true` (`false` for `--no-<name>`); `set_false` stores
  `false`; every action reports `count()` and `present()`.
- **SPEC-ACT-2.** The overload taking an unsigned-integer destination applies a
  `count` action into it and fails with `counter_overflow`, leaving the
  destination unchanged, when the count does not fit.
- **SPEC-ACT-3.** Action failures (`option_action_error_category`):
  `conversion_failed` (with the conversion error and token index),
  `capacity_exceeded` (append storage too small; required and available sizes
  given) and `counter_overflow`.
- **SPEC-ACT-4.** An absent option's state holds the value type's default
  (`false`, `0`, empty), not the declared `default_value_`
  ([SPEC-ISSUE-1](#12-known-issues)).

### Typed results

- **SPEC-RES-1.** Each value kind has a result type: `bool`, `std::int64_t`,
  `std::uint64_t`, `double`, `std::string_view` and `choice_value`
  (`value_result_type<Kind>`).
- **SPEC-RES-2.** `option_result_type<Tree, Command, Index>`,
  `positional_result_type<Tree, Command, Index>` and
  `command_result<Tree, Command>` name the types. `command_result` is a
  `std::tuple` of the command's local options, then its local positionals.
- **SPEC-RES-3.** Only the types exist. Nothing builds a `command_result` from
  a parse ([SPEC-ISSUE-3](#12-known-issues)); a caller reads `parse_state` and
  applies actions option by option.

## 9. Rendering

All rendering writes into a `text_sink` over caller-owned `std::span<char>`
and returns a `render_result`.

- **SPEC-RENDER-1.** A sink stores what fits and keeps counting after it is
  full. `render_result` reports `size_` (bytes written), `required_` (bytes the
  whole output needs) and `truncated_`. Rendering into an empty span measures
  the output; rendering again into a buffer of `required_` bytes produces it
  whole. Truncation is always reported.
- **SPEC-RENDER-2.** `render_usage(tree, command, sink)` writes one line:
  `Usage: ` and the command's full path from the root, then ` [OPTIONS]` when
  the command declares a visible option of its own (inherited options do not
  count), then each positional (`<name>` required, `[name]`
  optional, `...` after a variadic one), then ` <command>` when the command has
  subcommands.
- **SPEC-RENDER-3.** `render_help(tree, command, sink)` writes, leaving out
  empty sections: the summary; the usage line; the description; `Arguments:`;
  `Options:` (local); `Global options:` (inherited from ancestors);
  `Constraints:`; `Commands:`. One label column is shared by every section.
- **SPEC-RENDER-4.** An option's label is `-x, ` (or padding), the canonical
  long name, its aliases, and, for any value kind but `boolean`, a placeholder:
  `<int>`, `<uint>`, `<float>`, `<text>`, or the candidates of a choice
  (`<json|text>`). Its description follows, then `(required)` or
  `(deprecated)`. Hidden options are left out. A command's label is its name
  and aliases.
- **SPEC-RENDER-5.** A constraint line is `name: ` (when named), the rule
  (`at most one of`, `at least one of`, `exactly one of`) and the members.
- **SPEC-RENDER-6.** `render_parse_error(tree, error, sink)` writes one line,
  `error: <phrase>` followed by the offending token in quotes, or the missing
  declaration (`<source>`, `'--config'`), or the group (`constraint not
  satisfied: volume: at most one of --quiet, --loud`). It writes nothing for
  `none`.
- **SPEC-RENDER-7.** Every declaration field is exported, so a program can
  render its own help format from the tree; `tests/foreign_renderer.t.cpp`
  does so byte for byte.
- **SPEC-RENDER-8.** Help and usage layout are asserted whole in
  `tests/render.t.cpp`. A change to spacing, order or wording is a change to
  this specification.

## 10. Memory, evaluation and platform

- **SPEC-MEM-1.** Parsing, conversion, actions, results, errors and rendering
  allocate nothing ([ADR 0002](adr/0002-allocation-free-runtime.md)).
  `tests/allocation_guard.cpp` replaces `operator new` with one that aborts
  while armed and runs those paths under it.
- **SPEC-MEM-2.** Every bound is fixed: exceeding one is a compile error or a
  structured error value, never truncation and never a heap fallback.
- **SPEC-MEM-3.** A parse result holds views into the input; the input must
  outlive it.
- **SPEC-EVAL-1.** Declaration, validation and introspection are `consteval`.
  Parsing, conversion, actions and rendering are `constexpr`, so a whole parse
  or a whole help page can be checked with `static_assert`.
- **SPEC-FUZZ-1.** A libFuzzer target (`tests/fuzz/token_fuzzer.cpp`) parses
  arbitrary token streams and renders the result into a large and a tiny
  buffer. Its seed corpus runs as a test.
- **SPEC-PLAT-1.** Verified on macOS on Apple Silicon with Homebrew LLVM 23
  (clang and libc++), CMake 4.5 or newer and Ninja
  ([toolchain-parity.md](toolchain-parity.md)). No other platform is verified.
- **SPEC-PLAT-2.** A consumer builds etcli from source (CPM or
  `add_subdirectory`) or from an installed package (`find_package(etcli)`).
  The installed package ships module interface units, which the consumer
  compiles; BMIs are never installed.

## 11. Not supported

- **SPEC-NOT-1.** Handlers, dispatch, a runner, exit codes, `--help` and
  `--version`. etcli does not recognize `--help`; a program declares it as an
  option and calls `render_help` itself.
- **SPEC-NOT-2.** Prefix matching and case-insensitive matching of commands
  and options.
- **SPEC-NOT-3.** Negative numbers as option values or positionals without
  `--`: `-5` is option-shaped and is an unknown short option.
- **SPEC-NOT-4.** A short option written `-x=value`: the `=` becomes part of
  the value.
- **SPEC-NOT-5.** Optional option values. A value-taking option always takes
  one.
- **SPEC-NOT-6.** Environment variables, configuration files and any value
  source other than the argument list.
- **SPEC-NOT-7.** Custom value validators on options or positionals, beyond a
  custom converter.
- **SPEC-NOT-8.** Hidden or deprecated commands: visibility applies to
  options only.
- **SPEC-NOT-9.** Shell completion scripts, man pages, a command schema and
  packaging artifacts.
- **SPEC-NOT-10.** Line wrapping and colour in help.
- **SPEC-NOT-11.** Typo suggestions in errors.

[parity.md](parity.md) lists which of these etcli-zig has and the order they
are planned in.

## 12. Known issues

Declared but not acted on, or behaviour a reader would not expect. Each is a
gap, not a design decision.

- **SPEC-ISSUE-1. `default_value_` is inert.** It is stored and checked at
  compile time, then neither applied to a result nor shown in help
  ([SPEC-OPT-10](#options), [SPEC-ACT-4](#actions)).
- **SPEC-ISSUE-2. Positionals are not converted.** A positional's `value_` is
  ignored; `positional_value` returns text and no positional counterpart of
  `apply_option_action` exists.
- **SPEC-ISSUE-3. Nothing builds a typed result.** `command_result` is a type
  with no producer ([SPEC-RES-3](#typed-results)).
- **SPEC-ISSUE-4. Completion metadata is unused** beyond a choice option's
  candidates ([SPEC-COMP-2](#completion-metadata)).
- **SPEC-ISSUE-5. `--no-<name>` is reserved too widely.** `distinct_generated_names`
  rejects a boolean `--x` beside a declared `--no-x` even when `--x` is not
  negatable ([SPEC-VAL-13](#5-compile-time-validation)). Help does not show
  `--no-<name>` forms.
- **SPEC-ISSUE-6. Option placement is strict.** Options are recognized only
  after the last command word and before the first positional
  ([SPEC-PARSE-10](#options-1)). `tool --verbose run` does not select `run`
  (`run` is then an unknown command, or a positional of `tool`), and in
  `tool copy a.txt --force` the `--force` is a positional value. The second
  case has no test.
- **SPEC-ISSUE-7. Validation is opt-in.** `parse` accepts a tree that fails
  `valid`; a program must `static_assert(etcli::valid(tree))` itself
  ([§ 5](#5-compile-time-validation)).
- **SPEC-ISSUE-8. A bare boolean option takes a value.** The defaults give
  action `set` ([SPEC-OPT-5](#options)); a flag needs `set_true`. Help shows no
  placeholder for any boolean option, so a boolean `set` option is shown as a
  flag although the parser requires a value.
- **SPEC-ISSUE-9. Usage omits `[OPTIONS]` for inherited options.** A
  subcommand whose only options are inherited gets no ` [OPTIONS]` in its
  usage line, though help lists them under `Global options:`
  ([SPEC-RENDER-2](#9-rendering)).
