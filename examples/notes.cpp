// notes: a program run by `etcli::run`.
//
// Shows what `etcli.run` adds to the parser: handlers attached to commands by
// path, the exit-code policy, `--version`, a deprecation warning, help coloured
// for a terminal, and a failure a handler reports. `main` is the whole of the
// process-facing code: it names the streams, says whether stdout is a terminal
// and how to read the environment, and returns the code `run` gives it.
//
//   notes add "buy milk" --tag home
//   notes remove 7
//   notes --version
//
// `stdout` and `stderr` are macros, so `import std;` cannot carry them; a
// program that wants them includes <cstdio> and <unistd.h> before the imports.
#include <cstdio>
#include <unistd.h>

import std;
import etcli;
import etcli.run;

namespace {

// --- the command tree ---------------------------------------------------------
// [declare]
constexpr auto tree = etcli::cmd({
    .name_    = "notes",
    .summary_ = "Keep short notes",
    .options_ = etcli::options(
        etcli::opt({.long_name_   = "--verbose",
                    .short_name_  = 'v',
                    .description_ = "Say more",
                    .value_       = etcli::value_kind::boolean,
                    .action_      = etcli::option_action::count}),
        etcli::opt({.long_name_ = "--legacy", .description_ = "The old format", .visibility_ = etcli::visibility::deprecated})),
    .subcommands_ = etcli::subcommands(
        etcli::cmd({
            .name_        = "add",
            .summary_     = "Add a note",
            .options_     = etcli::options(etcli::opt({.long_name_   = "--tag",
                                                       .short_name_  = 't',
                                                       .description_ = "Label the note; repeatable",
                                                       .value_       = etcli::value_kind::text,
                                                       .action_      = etcli::option_action::append})),
            .positionals_ = etcli::positionals(etcli::pos({.name_ = "text", .description_ = "What to remember"})),
        }),
        etcli::cmd({
            .name_        = "remove",
            .summary_     = "Remove a note",
            .positionals_ = etcli::positionals(etcli::pos(
                {.name_ = "number", .description_ = "The note's number", .value_ = etcli::value_kind::unsigned_integer})),
        }),
        etcli::cmd({.name_ = "list", .summary_ = "List the notes"})),
});

static_assert(etcli::valid(tree));
// [declare]

// Pre-order command numbers: the root is 0, then `add`, `remove` and `list`.
constexpr std::size_t root_command   = 0;
constexpr std::size_t add_command    = 1;
constexpr std::size_t remove_command = 2;

// --- the handlers -------------------------------------------------------------
// [handlers]
// A handler takes its command's invocation: `result()` is the command's own
// typed result, in declaration order (options, then positionals), and
// `result<0>()` the root's, the options `add` inherits.
auto add_note(etcli::invocation<tree, add_command> const& call) -> etcli::handler_result {
  auto const tags    = std::get<0>(call.result());
  auto const text    = std::get<1>(call.result());
  auto const verbose = std::get<0>(call.result<root_command>());
  std::print("added: {}", text);
  for (auto const tag : tags) {
    std::print(" #{}", tag);
  }
  std::println("{}", verbose > 0 ? " (verbose)" : "");
  return {};
}

// A failure is a value: a name and, here, a message. The runner writes
// `error: no_such_note: no note has that number` to stderr and returns 1.
auto remove_note(etcli::invocation<tree, remove_command> const& call) -> etcli::handler_result {
  auto const number = std::get<0>(call.result());
  if (number > 3) {
    return std::unexpected(etcli::handler_failure{.name_ = "no_such_note", .message_ = "no note has that number"});
  }
  std::println("removed note {}", number);
  return {};
}

// `list` has no handler: `run` writes its help instead.
// [handlers]

// The environment lookup: `run` only asks for `NO_COLOR`. A name arrives as a
// view, and `getenv` wants a terminated string, so it is copied into a small
// buffer rather than into a `std::string`. It is a lambda because a lookup is a
// reference to an object, not to a function.
constexpr auto environment = [](std::string_view name) -> std::optional<std::string_view> {
  std::array<char, 64> key{};
  if (name.size() >= key.size()) {
    return std::nullopt;
  }
  std::ranges::copy(name, key.begin());
  char const* const value = std::getenv(key.data());
  return value == nullptr ? std::nullopt : std::optional<std::string_view>{value};
};

} // namespace

auto main(int argc, char const* const* argv) -> int {
  // [run]
  auto const table     = etcli::handlers<tree>(etcli::on<"add">(add_note), etcli::on<"remove">(remove_note));
  auto const arguments = etcli::borrowed_arguments::from_process(argc, argv);

  etcli::stdio_writer       standard_out{stdout};
  etcli::stdio_writer       standard_error{stderr};
  etcli::environment_lookup lookup{environment};

  return etcli::run(tree, table, arguments,
                    etcli::run_options{.stdout_             = standard_out,
                                       .stderr_             = standard_error,
                                       .version_            = "notes 1.0.0",
                                       .environment_        = lookup,
                                       .stdout_is_terminal_ = ::isatty(::fileno(stdout)) != 0});
  // [run]
}
