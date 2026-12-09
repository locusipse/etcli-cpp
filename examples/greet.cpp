// greet: a single-command tool.
//
// Shows the smallest complete program: declare a tree with the value API,
// parse argv, answer `--help`, report parse errors, and read typed values.
// The tree is checked at compile time; parsing and rendering allocate
// nothing.
//
//   greet --name Ada --times 2 --shout
import std;
import etcli;

namespace {

// --- the command tree ---------------------------------------------------------
// [declare]
constexpr auto tree = etcli::cmd({
    .name_    = "greet",
    .summary_ = "Print a greeting",
    .options_ = etcli::options(etcli::opt({.long_name_   = "--help",
                                           .short_name_  = 'h',
                                           .description_ = "Show this help",
                                           .value_       = etcli::value_kind::boolean,
                                           .action_      = etcli::option_action::set_true}),
                               etcli::opt({.long_name_   = "--name",
                                           .short_name_  = 'n',
                                           .description_ = "Who to greet",
                                           .value_       = etcli::value_kind::text,
                                           .action_      = etcli::option_action::set}),
                               etcli::opt({.long_name_   = "--times",
                                           .short_name_  = 't',
                                           .description_ = "How many times",
                                           .value_       = etcli::value_kind::signed_integer,
                                           .action_      = etcli::option_action::set}),
                               etcli::opt({.long_name_   = "--shout",
                                           .description_ = "Use capital letters",
                                           .value_       = etcli::value_kind::boolean,
                                           .action_      = etcli::option_action::set_true})),
});

static_assert(etcli::valid(tree));
// [declare]

// Option indices, in declaration order. Results are read by index today; a
// typed result struct is not filled in yet (docs/parity.md).
constexpr std::size_t root       = 0;
constexpr std::size_t help_opt   = 0;
constexpr std::size_t name_opt   = 1;
constexpr std::size_t times_opt  = 2;
constexpr std::size_t shout_opt  = 3;
constexpr int         exit_usage = 2;

// [help]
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
// [help]

// [error]
// Render a parse error into a fixed buffer and print it to stderr.
auto print_error(etcli::parse_error const& error) -> int {
  std::array<char, 256> message{};
  etcli::text_sink      sink{message};
  etcli::render_parse_error(tree, error, sink);
  std::println(std::cerr, "greet: {}", sink.view());
  std::println(std::cerr, "Try 'greet --help'.");
  return exit_usage;
}
// [error]

} // namespace

auto main(int argc, char const* const* argv) -> int {
  // [parse]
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
  // [parse]

  // [values]
  // A declared default is not applied yet (docs/parity.md), so the program
  // supplies its own.
  std::string_view const name = state.option_present(root, name_opt) ? state.option_value(root, name_opt) : "world";

  // `apply_option_action` converts the raw text to the declared value kind:
  // `signed_integer` becomes std::int64_t.
  auto const times = etcli::apply_option_action<tree, root, times_opt>(state.options().occurrences());
  if (!times) {
    std::println(std::cerr, "greet: --times needs a whole number");
    return exit_usage;
  }
  std::int64_t const count = times->present() ? times->value() : 1;
  // [values]

  bool const shout = state.option_present(root, shout_opt);
  for (std::int64_t round = 0; round < count; ++round) {
    if (shout) {
      std::string loud{name};
      std::ranges::transform(loud, loud.begin(), [](char letter) {
        return letter >= 'a' && letter <= 'z' ? static_cast<char>(letter - 'a' + 'A') : letter;
      });
      std::println("HELLO, {}!", loud);
    } else {
      std::println("Hello, {}.", name);
    }
  }
  return 0;
}
