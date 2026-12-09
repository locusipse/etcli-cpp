# Help and errors

etcli renders help, usage lines and parse errors as text. It never allocates
and never prints: each renderer writes into a `text_sink` over a buffer you
own, and you print the result.

## Help

From [examples/greet.cpp](../../examples/greet.cpp):

```cpp
// Render help for one command into a fixed buffer and print it.
auto print_help(std::size_t command) -> int {
  std::array<char, 1024> page{};
  etcli::text_sink       sink{page};
  if (etcli::render_help(tree, command, sink).truncated_) {
    std::println(std::cerr, "greet: help text does not fit in {} bytes", page.size());
    return 1;
  }
  std::print("{}", sink.view());
  return 0;
}
```

Pass the number of the command to describe. To show help for the command the
user typed, pass `state.command_index()`. `files list --help` prints:

```text
List matching files

Usage: files list [OPTIONS]

Options:
  -i, --include <text>    Pattern to include; repeatable
      --sort <name|size>  Sort order
      --json              Print JSON
      --text              Print plain text

Global options:
  -h, --help              Show this help
  -v, --verbose           More output; repeat for more
      --color             Colour the output

Constraints:
  format: at most one of --json, --text
```

A page has the summary, the usage line, the description, then sections for
arguments, options, inherited ("global") options, subcommands and
constraint groups. Hidden options are left out; deprecated ones are marked
`(deprecated)`; required options are marked `(required)`. The layout is
fixed and checked character by character in
[tests/render.t.cpp](../../tests/render.t.cpp).

`render_usage(tree, command, sink)` writes the usage line alone.

etcli does not answer `--help` by itself. Declare a `--help` option on the
root and check it after parsing ([parsing and results](parsing-and-results.md)).
A runner that does this for you is planned ([parity.md](../parity.md),
step 3).

## Measuring first

A sink over an empty span writes nothing and counts what it would have
written. Render into it to learn the size, then render for real. Both calls
run the same code, so the two cannot disagree. From
[tests/consumer/main.cpp](../../tests/consumer/main.cpp):

```cpp
  etcli::text_sink measure{std::span<char>{}};
  auto const       needed = etcli::render_help(tree, 0, measure).required_;

  std::array<char, 512> page{};
  if (needed > page.size()) {
    std::println("consumer: help needs {} bytes, buffer holds {}", needed, page.size());
    return 1;
  }
```

`render_result` has `required_` (bytes the full text needs) and
`truncated_` (whether the buffer was too small). A truncated render still
writes as much as fits.

## Parse errors

`render_parse_error` turns a failed parse into one line:

```cpp
// Render a parse error into a fixed buffer and print it to stderr.
auto print_error(etcli::parse_error const& error) -> int {
  std::array<char, 256> message{};
  etcli::text_sink      sink{message};
  etcli::render_parse_error(tree, error, sink);
  std::println(std::cerr, "greet: {}", sink.view());
  std::println(std::cerr, "Try 'greet --help'.");
  return exit_usage;
}
```

Messages the examples produce:

```text
greet: error: unrecognized option '--nmae'
files: error: missing required option '--to'
files: error: constraint not satisfied: format: at most one of --json, --text
derived: error: missing required argument <destination>
```

The error itself is data. `parse_error` carries a `category()`
(`unknown_long_option`, `unknown_command`, `missing_option_value`,
`missing_required_option`, `constraint_violated` and others), the command,
option or positional it concerns, and the offending token. A program can
render its own messages from it; `parse_error_text(category)` gives the
standard wording.

## Exit codes

etcli does not choose exit codes. The examples use 0 for help, 2 for a usage
error and 1 for other failures, the convention etcli-zig's runner follows.

## Your own help format

Every field of the tree is public, so a program with a help format of its
own can render it from the tree.
[tests/foreign_renderer.t.cpp](../../tests/foreign_renderer.t.cpp)
reproduces another CLI's help page byte for byte that way.
