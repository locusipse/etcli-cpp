# Commands and trees

A program's arguments are one value: a `command_tree`. You build it with
`etcli::cmd`, either at namespace scope as `constexpr` or inside a
`consteval` function. Nothing about it is decided at run time.

## A tree with subcommands

From [examples/files.cpp](../../examples/files.cpp), shortened to the
command structure:

```cpp
constexpr auto tree = etcli::cmd({
    .name_        = "files",
    .summary_     = "Copy and list files",
    .options_     = etcli::options(/* --verbose, --color */),
    .subcommands_ = etcli::subcommands(
        etcli::cmd({
            .name_        = "copy",
            .summary_     = "Copy files into a directory",
            .aliases_     = etcli::command_aliases("cp"),
            /* options and positionals */
        }),
        etcli::cmd({
            .name_        = "list",
            .summary_     = "List matching files",
            .aliases_     = etcli::command_aliases("ls"),
            /* options and a constraint group */
        })),
});

static_assert(etcli::valid(tree));
```

The full declaration is in the example file. Each command has:

| Field | Meaning |
|---|---|
| `name_` | The word that selects it: a letter, then letters, digits, `-` or `_`. |
| `summary_` | One line, shown first in its help and in its parent's command list. |
| `description_` | Optional longer text, shown in its own help. |
| `aliases_` | Other words that select it: `etcli::command_aliases("cp")`. |
| `options_` | `etcli::options(...)`; see [options and positionals](options-and-positionals.md). |
| `positionals_` | `etcli::positionals(...)`. |
| `constraints_` | `etcli::constraints(...)`: groups of options that limit each other. |
| `subcommands_` | `etcli::subcommands(...)`: nested `cmd` values. |

Fields are designated initializers and must appear in the order above.

## Validation

`etcli::valid(tree)` checks the whole tree: name grammar, duplicate names and
aliases, generated `--no-` names colliding with others, positional order,
constraint members that do not exist, defaults that contradict their action,
the reserved names `--help` and `-h`, and more. A bad declaration does not
compile: `parse` checks `valid(tree)` itself, so an invalid tree cannot be
parsed, and a `static_assert(etcli::valid(tree))` next to the declaration
reports the same failure where the tree is written. Each rule has a fixture in
[tests/compile_fail/](../../tests/compile_fail/) that must fail to build.

## How commands are numbered

Results are read by number, so you need to know the numbers. Commands are
numbered in pre-order: the root is 0, then each subtree in declaration order.
In `files`, the root is 0, `copy` is 1 and `list` is 2. Options and
positionals are numbered within the command that declares them, starting at
0. The example names them once:

```cpp
constexpr std::size_t root_cmd = 0;
constexpr std::size_t copy_cmd = 1;
constexpr std::size_t list_cmd = 2;

constexpr std::size_t verbose_opt = 0; // on root, inherited
constexpr std::size_t color_opt   = 1; // on root, inherited
constexpr std::size_t to_opt      = 0; // on copy
constexpr std::size_t force_opt   = 1; // on copy
```

`result_from` returns the typed result of a command, whose fields sit at the
same numbers ([parsing and results](parsing-and-results.md#typed-results)).

## Selecting a command

Command words and options may stand anywhere before `--`. A word that equals
the name or an alias of a child of the current command moves the path to that
child, wherever it stands; an alias selects the same command, with the same
number: `files cp` and `files copy` both match command 1. Every other word is
a positional of the command finally selected.

```text
files copy -vv --to out a.txt     # selects copy
files -vv copy --to out a.txt     # the same command line
files copy a.txt --to out -vv     # so is this
```

Matching is exact. A word that is the name of a child always selects it, so a
command that has subcommands cannot take a positional with the same text; put
it after `--`, where every token is a positional and no word is a command:

```text
files copy -- list a.txt          # sources: list, a.txt
```

While the path is being resolved, an option of a command already on the path
that takes a value keeps its value from being read as a command word:
`tool --profile copy copy a.txt` gives `--profile` the value `copy`. An option
of a command not yet reached is not known at that point, so
`tool --out copy a` reads `--out` as a flag, selects `copy`, and then `--out`
takes `a`. Once the whole line is read, every option is matched against the
selected command and its ancestors.

The staged functions `select_command`, `parse_options` and `parse_positionals`
read a line in that order and stop where the next stage starts, so `-v copy`
stops `select_command` at the root. `parse` does not call them in turn; it reads
the whole line, using the same option and positional readers. They stay for a
program that wants the stages.

## Inherited options

An option declared on a command is accepted by all of its descendants. In
`files`, `--verbose` and `--color` are declared on the root, so
`files copy --color` and `files list -v` work. Help lists them under
"Global options". You read an inherited option with the number of the
command that declares it, not the matched command; see
[parsing and results](parsing-and-results.md).

## Single-command programs

A tree with no subcommands is fine: the root is the command.
[examples/greet.cpp](../../examples/greet.cpp) is one.
