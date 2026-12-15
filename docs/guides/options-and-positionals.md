# Options and positionals

An option is named (`--name`, `-n`). A positional is placed. Both are
declared on a command and accepted by it; options are also accepted by every
descendant command ([commands and trees](commands-and-trees.md)).

## Options

Declare an option with `etcli::opt` and list them with `etcli::options`.
From [examples/greet.cpp](../../examples/greet.cpp):

```cpp
                               etcli::opt({.long_name_     = "--times",
                                           .short_name_    = 't',
                                           .description_   = "How many times",
                                           .value_         = etcli::value_kind::signed_integer,
                                           .action_        = etcli::option_action::set,
                                           .default_value_ = "1"}),
```

| Field | Meaning |
|---|---|
| `long_name_` | Required. `--` then a letter, then letters, digits, `-` or `_`. |
| `short_name_` | Optional single letter. |
| `description_` | One line for help. |
| `value_` | The value kind; see below. |
| `action_` | What an occurrence does; see below. Left out, it is `set_true` for a `boolean` option and `set` for every other kind. |
| `visibility_` | `visible` (default), `hidden` (parsed, left out of help) or `deprecated` (help marks it, and `etcli.run` warns on stderr before the handler: [deprecation warnings](running-a-program.md#deprecation-warnings)). |
| `deprecation_` | The replacement and message shown with a `deprecated` option and in `run`'s warning: `etcli::deprecation{.replacement_ = "--new"}`. Text on an option that is not `deprecated` is a compile error. |
| `required_` | The parse fails when the option is missing. |
| `negatable_` | Also accept `--no-<name>`; help shows it. |
| `default_value_` | The value of the option when it is absent, as text; see below. |
| `environment_` | The name of an environment variable `etcli::run` falls back to when the command line leaves the option out; help shows `(env: NAME)`; see [the environment fallback](#the-environment-fallback). |
| `aliases_` | Other long names: `etcli::option_aliases("--overwrite")`. |
| `completion_` | Completion metadata; see below. |

The parser accepts `--name value`, `--name=value`, `-n value`, `-nvalue`,
bundles of short flags (`-vf`) and `--` to end options. Options may stand
anywhere before `--`, among the command words and the positionals
([commands and trees](commands-and-trees.md#selecting-a-command)). `--help` and
`-h` are the parse's own and cannot be declared
([help and errors](help-and-errors.md)).

### Value kinds

| `value_kind` | Converts to | Help shows |
|---|---|---|
| `boolean` | `bool` | nothing (a flag), or `<bool>` when the action is `set` |
| `signed_integer` | `std::int64_t` | `<int>` |
| `unsigned_integer` | `std::uint64_t` | `<uint>` |
| `floating` | `double` | `<float>` |
| `text` | `std::string_view` (borrowed from argv) | `<text>` |
| `choice` | `etcli::choice_value` (index of the candidate) | `<a\|b>` |

The parser stores the raw text. Conversion happens when you call
`result_from` or `apply_option_action`
([parsing and results](parsing-and-results.md)).

### Actions

| `option_action` | An occurrence… | Read with |
|---|---|---|
| `set` | stores its value; the last one wins | `apply_option_action(...)->value()` |
| `append` | adds its value to caller-owned storage | `->values()` |
| `count` | adds one (`-vvv` is 3) | `option_count(...)` or `->count()` |
| `set_true` | sets `true`, or the value of `=true` or `=false` | `option_present(...)` or `->value()` |
| `set_false` | sets `false` | `->value()` |

`count`, `set_true` and `set_false` take no value. `set_true` is what a boolean
option without an action gets, so `opt({.long_name_ = "--shout"})` is a flag:
`--shout`, `--shout=true` and `--shout=false`. A separate token is not its
value, so `--shout true` leaves `true` as a positional. To take it as a value,
say `.action_ = etcli::option_action::set`. The examples in
[examples/files.cpp](../../examples/files.cpp) show each one. A repeatable
option:

```cpp
                                           etcli::opt({.long_name_   = "--include",
                                                       .short_name_  = 'i',
                                                       .description_ = "Pattern to include; repeatable",
                                                       .value_       = etcli::value_kind::text,
                                                       .action_      = etcli::option_action::append}),
```

A count option:

```cpp
                                   etcli::opt({.long_name_   = "--verbose",
                                               .short_name_  = 'v',
                                               .description_ = "More output; repeat for more",
                                               .value_       = etcli::value_kind::boolean,
                                               .action_      = etcli::option_action::count}),
```

### Defaults

`default_value_` is the option's value when it does not appear. It is text,
converted by `value_`, so `.default_value_ = "3"` on a `signed_integer` option
gives `std::int64_t{3}` in the typed result, and help shows it as
`(default: 3)`. `greet`'s `--name` and `--times` declare one:

```cpp
                               etcli::opt({.long_name_     = "--name",
                                           .short_name_    = 'n',
                                           .description_   = "Who to greet",
                                           .value_         = etcli::value_kind::text,
                                           .action_        = etcli::option_action::set,
                                           .default_value_ = "world"}),
```

A default that does not convert (`"many"` for an integer) or names no
candidate of a `choice` is a compile error. A default is not an occurrence: the
option is still absent for `option_present`, and it satisfies neither
`required_` nor a constraint group. The actions that determine their own value
take none: `count` and `set_false` never, and `set_true` only as `"true"`
on a negatable option, so a flag can be on by default and `--no-<name>` turns it
off:

```cpp
        etcli::opt({.long_name_     = "--color",
                    .description_   = "Colour the output",
                    .value_         = etcli::value_kind::boolean,
                    .action_        = etcli::option_action::set_true,
                    .negatable_     = true,
                    .default_value_ = "true"}),
```

For an `append` option the default is the one value stored when none is given.

### Negation

With `negatable_ = true`, a boolean `set` or `set_true` option also accepts
`--no-<name>`, which sets `false`. The last occurrence wins:

```cpp
                                   etcli::opt({.long_name_   = "--color",
                                               .description_ = "Colour the output",
                                               .value_       = etcli::value_kind::boolean,
                                               .action_      = etcli::option_action::set_true,
                                               .negatable_   = true})),
```

Help lists the spelling after the option's aliases (`--color, --no-color`).
`--no-<name>` takes no value (`--no-color=x` is an error). Only a negatable
option accepts or reserves it: `--no-verbose` is an unknown option when
`--verbose` is not negatable, and an option you declare as `--no-verbose`
beside it is an ordinary option.

### Choices

A `choice` option takes its candidates from `etcli::choice_completion`, which
also renders them in help:

```cpp
                                           etcli::opt({.long_name_   = "--sort",
                                                       .description_ = "Sort order",
                                                       .value_       = etcli::value_kind::choice,
                                                       .action_      = etcli::option_action::set,
                                                       .completion_  = etcli::choice_completion("name", "size")}),
```

The parser checks membership as it reads the value, for options and for
positionals. A value that is not exactly one candidate fails with
`unknown_choice`, and the error carries the candidate within edit distance 2 of
the value, nearest first, as a suggestion. Run `files list --sort date` to see
it: `error: unrecognized choice value 'date'; did you mean 'name'?`.

### Required options

`required_ = true` makes the parse fail with `missing_required_option` when
the option is absent. An inherited required option is owed by every
descendant command.

### The environment fallback

`environment_` names a variable, `FOO_BAR`: a letter or `_`, then letters,
digits or `_`. It is not allowed on a `count` or `set_false` option, since no
value could say what they mean. `parse` and `dispatch` never read the
environment. `etcli::run` does, through the lookup in `run_options`, and
`etcli::with_environment` does it for a program that wants the augmented
arguments itself ([running a program](running-a-program.md#the-environment-fallback)).
Help marks the option after its description, required and default marks:

```text
  -c, --config <text>  Config file (env: TOOL_CONFIG)
```

From [tests/command_lifecycle.t.cpp](../../tests/command_lifecycle.t.cpp):

```cpp
                       etcli::opt({.long_name_   = "--config",
                                   .short_name_  = 'c',
                                   .description_ = "Config file",
                                   .value_       = etcli::value_kind::text,
                                   .action_      = etcli::option_action::set,
                                   .environment_ = "TOOL_CONFIG"}),
```

## Constraint groups

A command can limit how its options combine:

```cpp
            .constraints_ = etcli::constraints(etcli::constraint({.kind_    = etcli::constraint_kind::mutual_exclusion,
                                                                  .name_    = "format",
                                                                  .members_ = etcli::members("--json", "--text")})),
```

| `constraint_kind` | Holds when |
|---|---|
| `mutual_exclusion` | at most one member is present |
| `at_least_one` | at least one member is present |
| `exactly_one` | exactly one member is present |

Members are canonical long names of options visible at that command,
inherited ones included. A violated group fails the parse with
`constraint_violated`, and help lists the group under "Constraints".

## Positionals

Declare positionals with `etcli::pos` and list them with
`etcli::positionals`. From [examples/files.cpp](../../examples/files.cpp):

```cpp
            .positionals_ = etcli::positionals(etcli::pos({.name_          = "source",
                                                           .description_   = "Files to copy",
                                                           .value_         = etcli::value_kind::text,
                                                           .required_      = true,
                                                           .maximum_count_ = 8,
                                                           .completion_    = etcli::file_completion()})),
```

| Field | Meaning |
|---|---|
| `name_` | Shown in usage as `<name>`. |
| `required_` | Required positionals must come before optional ones. |
| `maximum_count_` | More than 1 makes it variadic; only the last positional may be. |
| `value_` | The value kind, as for an option: `result_from` and `apply_positional` convert each token by it. A token that does not convert is a `conversion_failed` error with the token's index. |
| `default_value_` | The value when no token fills the positional, as text. Only an optional, single-valued positional may declare one. Help shows it as `(default: <text>)`. |

Positionals are local to their command; they are not inherited.

## Completion metadata

`completion_` records how a shell could complete a value:
`choice_completion`, `static_completion`, `file_completion`,
`directory_completion` or `dynamic_completion("provider")`. etcli stores and
validates it, and help uses the choices. Nothing generates completion
scripts from it yet ([parity.md](../parity.md), step 5).
