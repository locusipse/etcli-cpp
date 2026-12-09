# Parsing and results

## Parsing argv

`etcli::parse<tree>` takes borrowed arguments and returns a `parse_state`.
It allocates nothing and throws nothing. From
[examples/greet.cpp](../../examples/greet.cpp):

```cpp
  auto const arguments = etcli::borrowed_arguments::from_process(argc, argv);
  auto const state     = etcli::parse<tree>(arguments);

  // Options are recorded even when a later stage fails, so `--help` wins
  // over an error elsewhere on the line.
  if (state.option_present(root, help_opt)) {
    return print_help(state.command_index());
  }
  if (state.failed()) {
    return print_error(state.error());
  }
```

`from_process` keeps `argv[0]` as the program name and parses the rest. To
parse a list you already have, use `borrowed_arguments::from_arguments`
with a span of `std::string_view`, as the tests do.

The state **borrows** the argument strings. Keep `argv`, or the array you
passed, alive as long as you read the state.

A parse runs in stages: select the command, read options, read
positionals, then check required options and constraint groups. The first
error wins, and errors in the syntax rank above a missing required option.
Options read before a failure stay recorded, which is why the example checks
`--help` before `failed()`.

## Reading results

Results are read by number: the command's pre-order index and the option's or
positional's index within its command
([commands and trees](commands-and-trees.md)).

| Call | Returns |
|---|---|
| `state.command_index()` | the matched command |
| `state.option_present(command, option)` | whether the option appeared |
| `state.option_count(command, option)` | how many times |
| `state.option_value(command, option, n = 0)` | the raw text of the n-th occurrence |
| `state.positional_present(index)` | whether the matched command's positional got a value |
| `state.positional_count(index)` | how many values (for a variadic one) |
| `state.positional_value(index, n = 0)` | the n-th value |

For an **inherited** option, pass the number of the command that declares
it. From [examples/files.cpp](../../examples/files.cpp):

```cpp
  // An inherited option is read with the index of the command that declares
  // it (the root), whichever subcommand matched.
  result.verbosity_ = state.option_count(root_cmd, verbose_opt);
```

A variadic positional:

```cpp
  for (std::size_t index = 0; index < state.positional_count(source_pos); ++index) {
    std::println("  source: {}", state.positional_value(source_pos, index));
  }
```

## Converting values

`etcli::apply_option_action<tree, command, option>` applies the option's
action to its occurrences and converts each value to the declared kind. It
returns `std::expected`: the error says whether a value failed to convert or
did not fit.

```cpp
  // `apply_option_action` converts the raw text to the declared value kind:
  // `signed_integer` becomes std::int64_t.
  auto const times = etcli::apply_option_action<tree, root, times_opt>(state.options().occurrences());
  if (!times) {
    std::println(std::cerr, "greet: --times needs a whole number");
    return exit_usage;
  }
  std::int64_t const count = times->present() ? times->value() : 1;
```

An `append` option writes into storage you supply. More occurrences than the
storage holds is an error, never a truncation:

```cpp
  // Repeated values are written into storage the caller owns.
  std::array<std::string_view, 8> include_storage{};
  auto const includes = etcli::apply_option_action<tree, list_cmd, include_opt>(state.options().occurrences(), include_storage);
  if (!includes) {
    std::println(std::cerr, "files: at most {} --include patterns", include_storage.size());
    return exit_usage;
  }
```

A choice converts to the index of its candidate; `choice_name` gives back
the spelling:

```cpp
  // A choice converts to the index of the declared candidate.
  auto const sort = etcli::apply_option_action<tree, list_cmd, sort_opt>(state.options().occurrences());
  if (!sort) {
    std::println(std::cerr, "files: --sort must be one of: name, size");
    return exit_usage;
  }
  constexpr auto const&  sort_choices = tree.nodes_[list_cmd].options_[sort_opt].completion_;
  std::string_view const order        = sort->present() ? etcli::choice_name(sort->value(), sort_choices) : "name";
```

The single-value converters (`convert_boolean`, `convert_signed_integer`,
`convert_unsigned_integer`, `convert_floating`, `convert_choice`) are
exported too, for values you read yourself, such as positionals.

## Not there yet

These are planned ([parity.md](../parity.md)):

- **Defaults.** `default_value_` is not applied. Supply the fallback in your
  program, as `greet` does for `--name`.
- **Positional conversion.** Positionals are always text.
- **A typed result.** Nothing fills a struct with named fields.
- **Handlers and dispatch.** Switch on the matched command yourself:

```cpp
  // There is no handler dispatch yet (docs/parity.md): the program switches on
  // the index of the matched command. An alias selects the same index.
  auto const global = read_globals(state);
  switch (state.command_index()) {
  case copy_cmd:
    return run_copy(state, global);
  case list_cmd:
    return run_list(state, global);
  default:
    return print_help(root_cmd);
  }
```
