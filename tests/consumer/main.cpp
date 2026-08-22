// Standing proof that the INSTALLED etcli package is usable: this file is
// built by a project that knows nothing about etcli's source tree, finds it
// via find_package(etcli), imports the module, and exercises both the
// reflection seam and a real parse.
import std;
import etcli;

// --- the ADR 0003 seam, specialized from a consumer TU --------------------
struct opts {
  bool verbose_{};
};

namespace etcli {
template <>
struct describe<opts> {
  static constexpr std::array<field_info, 1> fields{{{.name_ = "verbose", .index_ = 0}}};
};
} // namespace etcli

static_assert(etcli::field_count<opts>() == 1);
static_assert(etcli::has_field<opts>("verbose"));
static_assert(etcli::description_is_well_formed<opts>());

// --- a real declaration and a real parse ----------------------------------
constexpr auto tree = etcli::cmd({
    .name_    = "tool",
    .summary_ = "Installed-package consumer fixture",
    .options_ = etcli::options(
        etcli::opt({.long_name_  = "--verbose",
                    .short_name_ = 'v',
                    .value_      = etcli::value_kind::boolean,
                    .action_     = etcli::option_action::set_true}),
        etcli::opt({.long_name_ = "--output", .value_ = etcli::value_kind::text, .action_ = etcli::option_action::set})),
    .subcommands_ = etcli::subcommands(etcli::cmd({
        .name_        = "run",
        .summary_     = "Run a target",
        .positionals_ = etcli::positionals(etcli::pos({.name_ = "target", .value_ = etcli::value_kind::text, .required_ = true})),
    })),
});

auto main() -> int {
  std::array<std::string_view, 4> tokens{"run", "--verbose", "--output=out.bin", "app"};
  auto const                      arguments = etcli::borrowed_arguments::from_arguments(tokens);
  auto const                      state     = etcli::parse<tree>(arguments);

  if (state.failed()) {
    std::println("consumer: parse failed: category={} token_index={} token={}", static_cast<int>(state.error().category()),
                 state.error().token_index(), state.error().token());
    return 1;
  }
  if (!state.option_present(0, 0) || state.option_value(0, 1) != "out.bin") {
    std::println("consumer: unexpected option state");
    return 1;
  }
  std::println("etcli {} — installed package parses: verbose={} output={} leaf={}", etcli::version(), state.option_present(0, 0),
               state.option_value(0, 1), state.path().leaf().view());
  return 0;
}
