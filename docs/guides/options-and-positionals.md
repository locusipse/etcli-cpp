# Options and positionals

An option is named (`--name`, `-n`). A positional is placed. Both are
declared on a command and accepted by it; options are also accepted by every
descendant command ([commands and trees](commands-and-trees.md)).

## Options

Declare an option with `etcli::opt` and list them with `etcli::options`.
From [examples/greet.cpp](../../examples/greet.cpp):

```cpp
                               etcli::opt({.long_name_   = "--times",
                                           .short_name_  = 't',
                                           .description_ = "How many times",
                                           .value_       = etcli::value_kind::signed_integer,
                                           .action_      = etcli::option_action::set}),
```

| Field | Meaning |
|---|---|
| `long_name_` | Required. `--` then a letter, then letters, digits, `-` or `_`. |
| `short_name_` | Optional single letter. |
| `description_` | One line for help. |
| `value_` | The value kind; see below. |
| `action_` | What an occurrence does; see below. |
| `visibility_` | `visible` (default), `hidden` (parsed, left out of help) or `deprecated` (help marks it). |
| `required_` | The parse fails when the option is missing. |
| `negatable_` | Also accept `--no-<name>`. |
| `default_value_` | Stored and checked, but **not applied yet** ([parity.md](../parity.md)). |
| `aliases_` | Other long names: `etcli::option_aliases("--overwrite")`. |
| `completion_` | Completion metadata; see below. |

The parser accepts `--name value`, `--name=value`, `-n value`, `-nvalue`,
bundles of short flags (`-vf`) and `--` to end options.

### Value kinds

| `value_kind` | Converts to | Help shows |
|---|---|---|
| `boolean` | `bool` | nothing (a flag) |
| `signed_integer` | `std::int64_t` | `<int>` |
| `unsigned_integer` | `std::uint64_t` | `<uint>` |
| `floating` | `double` | `<float>` |
| `text` | `std::string_view` (borrowed from argv) | `<text>` |
| `choice` | `etcli::choice_value` (index of the candidate) | `<a\|b>` |

The parser stores the raw text. Conversion happens when you call
`apply_option_action` ([parsing and results](parsing-and-results.md)).

### Actions

| `option_action` | An occurrence… | Read with |
|---|---|---|
| `set` | stores its value; the last one wins | `apply_option_action(...)->value()` |
| `append` | adds its value to caller-owned storage | `->values()` |
| `count` | adds one (`-vvv` is 3) | `option_count(...)` or `->count()` |
| `set_true` | sets `true` | `option_present(...)` or `->value()` |
| `set_false` | sets `false` | `->value()` |

`count`, `set_true` and `set_false` take no value. The examples in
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

Help does not show the `--no-color` spelling yet.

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

The parser does not check membership. A value outside the set is reported
when `apply_option_action` converts it, so your program reports it: run
`files list --sort date` to see the example's message. etcli-zig rejects it
during parsing and suggests the nearest candidate
([parity.md](../parity.md)).

### Required options

`required_ = true` makes the parse fail with `missing_required_option` when
the option is absent. An inherited required option is owed by every
descendant command.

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
| `value_` | Declared, but positionals are **not converted yet**: every value is a `std::string_view` ([parity.md](../parity.md)). |

Positionals are local to their command; they are not inherited.

## Completion metadata

`completion_` records how a shell could complete a value:
`choice_completion`, `static_completion`, `file_completion`,
`directory_completion` or `dynamic_completion("provider")`. etcli stores and
validates it, and help uses the choices. Nothing generates completion
scripts from it yet ([parity.md](../parity.md), step 5).
