// @file token_fuzzer.cpp
// @brief libFuzzer target for the argv token parser.
//
// The parser is the one part of etcli that consumes untrusted input: a
// declaration is authored and validated at compile time, but argv is whatever
// someone typed. Everything the parser does to that input is bounded index
// arithmetic over borrowed views — which is exactly the shape that reads one
// past the end when a bound is off by one, and exactly the shape a fuzzer
// under ASan finds.
//
// Input mapping: libFuzzer hands over an arbitrary byte buffer. Each maximal
// run of non-NUL bytes becomes one token, and the tokens borrow directly into
// the fuzzer's buffer — valid for the duration of the call, and closer to how
// a real `argv` behaves than copying would be.
//
// Every result accessor is then touched, so the sanitizers observe the whole
// walk rather than only the parse that produced it. The parser allocates
// nothing and throws nothing, so a heap error or a trap here is a genuine
// defect rather than harness noise.
//
// The harness itself is deliberately allocation-free too — a fixed token array
// rather than a `std::vector`. Not because ADR 0002 requires it (an
// application may allocate freely), but because a harness that allocates on
// every input puts its own allocations in front of the library's behavior in
// every ASan report, and the first question about any finding here should
// never be "is that us or the harness".
//
// This file establishes the fuzz *target* and a bounded, deterministic gate
// over a checked-in seed corpus. A long-running campaign is separate work; see
// docs/roadmap.md.

import std;
import etcli;
import etcli.run;

namespace {

// Validators for the walk. Each reads only its text, as a validator must, and
// they reject different shapes so hostile tokens reach both the accept and the
// reject paths: a range over a number the text may or may not be, a text that
// must not start with a dash and a text that must not be empty.
constexpr auto fuzz_port(std::string_view text) noexcept -> std::optional<std::string_view> {
  auto const number = etcli::convert_unsigned_integer(text);
  if (!number) {
    return "must be a whole number";
  }
  if (*number > 65535) {
    return "must be at most 65535";
  }
  return std::nullopt;
}

constexpr auto fuzz_not_dashed(std::string_view text) noexcept -> std::optional<std::string_view> {
  if (text.starts_with('-')) {
    return "must not start with a dash";
  }
  return std::nullopt;
}

constexpr auto fuzz_not_empty(std::string_view text) noexcept -> std::optional<std::string_view> {
  if (text.empty()) {
    return "must not be empty";
  }
  return std::nullopt;
}

constexpr auto fuzz_tree = etcli::cmd({
    .name_        = "tool",
    .summary_     = "Parser-robustness fuzz tree",
    .options_     = etcli::options(etcli::opt({.long_name_  = "--config",
                                               .short_name_ = 'c',
                                               .value_      = etcli::value_kind::text,
                                               .action_     = etcli::option_action::set}),
                                   // A bare boolean (a flag that also takes `=true` and `=false`), a negatable
                                   // one, and a choice: the placement, boolean and choice-check paths.
                                   etcli::opt({.long_name_ = "--verbose", .short_name_ = 'v'}),
                                   etcli::opt({.long_name_ = "--color", .negatable_ = true}),
                                   etcli::opt({.long_name_  = "--format",
                                               .value_      = etcli::value_kind::choice,
                                               .completion_ = etcli::choice_completion("json", "text")}),
                                   // The environment fallback: a text option, a set_true flag (its value is
                                   // inserted as one `--name=value` token) and an append option, plus a
                                   // deprecated one, so the fallback, the "did you mean" search and the
                                   // warnings all read the hostile tokens.
                                   etcli::opt({.long_name_   = "--env-text",
                                               .value_       = etcli::value_kind::text,
                                               .action_      = etcli::option_action::set,
                                               .environment_ = "FUZZ_TEXT"}),
                                   etcli::opt({.long_name_ = "--env-flag", .environment_ = "FUZZ_FLAG"}),
                                   etcli::opt({.long_name_   = "--env-tag",
                                               .value_       = etcli::value_kind::text,
                                               .action_      = etcli::option_action::append,
                                               .environment_ = "FUZZ_TAG"}),
                                   etcli::opt({.long_name_   = "--env-old",
                                               .visibility_  = etcli::visibility::deprecated,
                                               .deprecation_ = etcli::deprecation{.replacement_ = "--env-text"},
                                               .environment_ = "FUZZ_OLD"})),
    .subcommands_ = etcli::subcommands(
        etcli::cmd({
            .name_        = "copy",
            .summary_     = "Copy files",
            .aliases_     = etcli::command_aliases("cp"),
            .options_     = etcli::options(etcli::opt({.long_name_  = "--force",
                                                       .short_name_ = 'f',
                                                       .value_      = etcli::value_kind::boolean,
                                                       .action_     = etcli::option_action::set_true}),
                                           etcli::opt({.long_name_  = "--output",
                                                       .short_name_ = 'o',
                                                       .value_      = etcli::value_kind::text,
                                                       .action_     = etcli::option_action::set}),
                                           etcli::opt({.long_name_  = "--include",
                                                       .short_name_ = 'I',
                                                       .value_      = etcli::value_kind::text,
                                                       .action_     = etcli::option_action::append})),
            .positionals_ = etcli::positionals(
                etcli::pos({.name_ = "source", .value_ = etcli::value_kind::text, .required_ = false}),
                etcli::pos({.name_       = "dest",
                            .value_      = etcli::value_kind::choice,
                            .required_   = false,
                            .completion_ = etcli::choice_completion("keep", "move")}),
                etcli::pos({.name_ = "extra", .value_ = etcli::value_kind::text, .required_ = false, .maximum_count_ = 3})),
        }),
        // Validators, a duration and a path (P-170): a validated value from the command
        // line and from the environment, an appended one, a duration that may not
        // convert, a path with a value name and a variadic validated positional, so
        // the rejection line, the conversion failure and the operand rendering all
        // meet hostile text.
        etcli::cmd({
            .name_    = "check",
            .summary_ = "Validated values",
            .options_ = etcli::options(
                etcli::opt({.long_name_     = "--port",
                            .value_         = etcli::value_kind::unsigned_integer,
                            .action_        = etcli::option_action::set,
                            .default_value_ = "8080",
                            .environment_   = "FUZZ_PORT",
                            .validator_     = fuzz_port}),
                etcli::opt({.long_name_ = "--name",
                            .value_     = etcli::value_kind::text,
                            .action_    = etcli::option_action::append,
                            .validator_ = fuzz_not_dashed}),
                etcli::opt({.long_name_     = "--wait",
                            .value_         = etcli::value_kind::duration,
                            .default_value_ = "10m",
                            .environment_   = "FUZZ_WAIT"}),
                etcli::opt({.long_name_  = "--where",
                            .value_      = etcli::value_kind::path,
                            .value_name_ = "DIR",
                            .validator_  = [](std::string_view text) noexcept -> std::optional<std::string_view> {
                              return text.empty() ? std::optional<std::string_view>{"must not be empty"} : std::nullopt;
                            }})),
            .positionals_ = etcli::positionals(etcli::pos({.name_          = "files",
                                                           .value_         = etcli::value_kind::path,
                                                           .required_      = false,
                                                           .maximum_count_ = 3,
                                                           .validator_     = fuzz_not_empty})),
        }),
        etcli::cmd({
            .name_    = "ping",
            .summary_ = "Argument-less leaf command",
        }),
        // A hidden command and a deprecated one, so selection, suggestions and
        // the Commands list meet hostile words.
        etcli::cmd({.name_ = "secret", .summary_ = "Hidden", .visibility_ = etcli::visibility::hidden}),
        etcli::cmd({.name_        = "old",
                    .summary_     = "Deprecated",
                    .visibility_  = etcli::visibility::deprecated,
                    .deprecation_ = etcli::deprecation{.replacement_ = "copy", .message_ = "gone"}})),
});

static_assert(etcli::valid(fuzz_tree));

// A second tree carrying the two parse postconditions — a required option and a
// constraint group — declared at the root so both walks climb an ancestry from
// the subcommand.
//
// Kept separate rather than folded into `fuzz_tree` on purpose. A required
// option there would make nearly every input fail the postcondition before the
// grammar was fully explored, so the fuzzer would spend its budget rediscovering
// one error instead of driving the option and positional stages. Two trees, one
// walk each, costs a second parse per input and keeps both surfaces reachable.
constexpr auto postcondition_tree = etcli::cmd({
    .name_        = "guarded",
    .summary_     = "Postcondition fuzz tree",
    .options_     = etcli::options(etcli::opt({.long_name_  = "--config",
                                               .short_name_ = 'c',
                                               .value_      = etcli::value_kind::text,
                                               .action_     = etcli::option_action::set,
                                               .required_   = true}),
                                   etcli::opt({.long_name_  = "--json",
                                               .short_name_ = 'j',
                                               .value_      = etcli::value_kind::boolean,
                                               .action_     = etcli::option_action::set_true}),
                                   etcli::opt({.long_name_  = "--text",
                                               .short_name_ = 't',
                                               .value_      = etcli::value_kind::boolean,
                                               .action_     = etcli::option_action::set_true})),
    .constraints_ = etcli::constraints(etcli::constraint(
        {.kind_ = etcli::constraint_kind::mutual_exclusion, .name_ = "format", .members_ = etcli::members("--json", "--text")})),
    .subcommands_ = etcli::subcommands(etcli::cmd({
        .name_        = "emit",
        .summary_     = "Emit something",
        .options_     = etcli::options(etcli::opt({.long_name_ = "--target",
                                                   .value_     = etcli::value_kind::text,
                                                   .action_    = etcli::option_action::set,
                                                   .required_  = true})),
        .constraints_ = etcli::constraints(
            etcli::constraint({.kind_ = etcli::constraint_kind::at_least_one, .members_ = etcli::members("--target")})),
    })),
});

static_assert(etcli::valid(postcondition_tree));

// A third tree for the typed result. Defaults, conversion and caller storage are
// bounds arithmetic over argv-derived state too: a hostile token reaches a
// converter, fills an append span, or overflows a deliberately small one. The
// positionals are optional so most inputs parse and the walk reaches
// `result_from` rather than stopping at the first missing argument.
constexpr auto result_tree = etcli::cmd({
    .name_    = "typed",
    .summary_ = "Typed-result fuzz tree",
    .options_ =
        etcli::options(etcli::opt({.long_name_     = "--level",
                                   .short_name_    = 'l',
                                   .value_         = etcli::value_kind::signed_integer,
                                   .action_        = etcli::option_action::set,
                                   .default_value_ = "3"}),
                       etcli::opt({.long_name_  = "--tag",
                                   .short_name_ = 't',
                                   .value_      = etcli::value_kind::text,
                                   .action_     = etcli::option_action::append}),
                       etcli::opt({.long_name_  = "--verbose",
                                   .short_name_ = 'v',
                                   .value_      = etcli::value_kind::boolean,
                                   .action_     = etcli::option_action::count}),
                       etcli::opt({.long_name_     = "--color",
                                   .value_         = etcli::value_kind::boolean,
                                   .action_        = etcli::option_action::set_true,
                                   .negatable_     = true,
                                   .default_value_ = "true"}),
                       etcli::opt({.long_name_     = "--ratio",
                                   .value_         = etcli::value_kind::floating,
                                   .action_        = etcli::option_action::set,
                                   .default_value_ = "0.5"}),
                       // A duration (defaulted, so the result holds one when it is left out) and
                       // a validated path: conversion of a hostile duration into nanoseconds, and
                       // a path kept as it is.
                       etcli::opt({.long_name_ = "--wait", .value_ = etcli::value_kind::duration, .default_value_ = "10m"}),
                       etcli::opt({.long_name_ = "--where", .value_ = etcli::value_kind::path, .validator_ = fuzz_not_dashed})),
    .positionals_ = etcli::positionals(
        etcli::pos({.name_ = "delta", .value_ = etcli::value_kind::signed_integer, .required_ = false, .default_value_ = "7"}),
        etcli::pos({.name_ = "rest", .value_ = etcli::value_kind::unsigned_integer, .required_ = false, .maximum_count_ = 3})),
});

static_assert(etcli::valid(result_tree));

// A sink the optimizer cannot elide, so every touched accessor is a real read.
volatile std::size_t fuzz_sink = 0;

// A writer over a fixed array that refuses what does not fit, so the runner's
// write-failure path (a line longer than the buffer) runs on inputs that are
// merely long. The array is the harness's own: nothing here allocates.
template <std::size_t Capacity>
struct bounded_writer {
  std::array<char, Capacity> buffer_{};
  std::size_t                size_{};
  std::size_t                refused_{};

  auto operator()(std::string_view text) -> bool {
    if (text.size() > Capacity - size_) {
      ++refused_;
      return false;
    }
    for (char const character : text) {
      buffer_.at(size_++) = character;
    }
    return true;
  }
};

// The handler of `copy`: when `--force` is given it fails with views taken from
// the hostile tokens themselves (the name from `--output`, the message from the
// first positional), so the runner's `error: <name>: <message>` line is built
// from argv-sized text. Otherwise it reads every field it was handed, the
// root's inherited ones included, so the sanitizers see the whole invocation.
auto copy_handler(etcli::invocation<fuzz_tree, 1> const& call) -> etcli::handler_result {
  auto const& own       = call.result();
  auto const& inherited = call.template result<0>();
  fuzz_sink =
      fuzz_sink + std::get<2>(own).size() + std::get<0>(inherited).size() + static_cast<std::size_t>(std::get<1>(inherited));
  if (std::get<0>(own)) {
    return std::unexpected(etcli::handler_failure{.name_ = std::get<1>(own), .message_ = call.state().positional_value(0)});
  }
  return {};
}

constexpr auto fuzz_handlers = etcli::handlers<fuzz_tree>(etcli::on<"copy">(copy_handler));

// Bounded token storage. An input with more NUL-separated runs than this is
// truncated to the first `max_tokens` — a deliberate trade: the alternative is
// allocating per input, and no realistic command line approaches this bound
// anyway. Sized well above the tree's own capacities so the parser's bounds,
// not the harness's, are what the fuzzer explores.
constexpr std::size_t max_tokens = 64;

} // namespace

// NOLINTNEXTLINE(readability-identifier-naming): libFuzzer requires this name.
extern "C" auto LLVMFuzzerTestOneInput(std::uint8_t const* data, std::size_t size) -> int {
  std::string_view const blob{reinterpret_cast<char const*>(data), size};

  std::array<std::string_view, max_tokens> storage{};
  std::size_t                              count = 0;
  std::size_t                              start = 0;
  for (std::size_t index = 0; index <= blob.size() && count < max_tokens; ++index) {
    if (index == blob.size() || blob[index] == '\0') {
      if (index > start) {
        storage.at(count++) = blob.substr(start, index - start);
      }
      start = index + 1;
    }
  }

  auto const arguments = etcli::borrowed_arguments::from_arguments(std::span{storage}.first(count));
  auto const state     = etcli::parse<fuzz_tree>(arguments);

  // Force materialization of every result surface so the sanitizers inspect
  // the full walk, not just the parse that produced it.
  std::size_t sink = state.command_index();
  sink += state.path().size();
  sink += state.options().size();
  sink += state.positionals().size();
  sink += static_cast<std::size_t>(state.failed());
  sink += static_cast<std::size_t>(state.terminated());
  sink += static_cast<std::size_t>(state.help_requested());
  sink += state.error().suggestion_index();
  sink += state.error().suggestion().size();
  sink += static_cast<std::size_t>(state.error().category());
  for (std::size_t index = 0; index < state.options().size(); ++index) {
    sink += state.options()[index].value().size();
  }
  for (std::size_t index = 0; index < state.positionals().size(); ++index) {
    sink += state.positionals()[index].value().size();
  }

  // Rendering consumes parser output and writes into caller storage with its
  // own bounds arithmetic, so it belongs in the same walk: a diagnostic built
  // from a hostile token is exactly where an off-by-one would hide. Both a
  // generous buffer and a deliberately tiny one, so the truncation path is
  // exercised on every input rather than only when output happens to be long.
  std::array<char, 512> page{};
  etcli::text_sink      help{page};
  sink += etcli::render_help(fuzz_tree, state.command_index(), help).required_;

  std::array<char, 8> cramped{};
  etcli::text_sink    diagnostic{cramped};
  sink += etcli::render_parse_error(fuzz_tree, state.error(), diagnostic).required_;

  // The same token stream against the postcondition tree. The required-option
  // and constraint walks climb an ancestry and scan the occurrence store against
  // fixed-capacity declaration arrays, so they are bounds arithmetic over
  // argv-derived state and belong in the walk. Their diagnostics name a
  // declaration rather than a token, which is its own index path into the tree —
  // rendered into a cramped buffer here for the same reason as above.
  auto const guarded = etcli::parse<postcondition_tree>(arguments);
  sink += guarded.command_index();
  sink += static_cast<std::size_t>(guarded.failed());
  sink += static_cast<std::size_t>(guarded.help_requested());
  sink += static_cast<std::size_t>(guarded.error().category());
  sink += guarded.error().option_index();
  sink += guarded.error().constraint_index();

  std::array<char, 512> guarded_page{};
  etcli::text_sink      guarded_help{guarded_page};
  sink += etcli::render_help(postcondition_tree, guarded.command_index(), guarded_help).required_;

  std::array<char, 8> guarded_cramped{};
  etcli::text_sink    guarded_diagnostic{guarded_cramped};
  sink += etcli::render_parse_error(postcondition_tree, guarded.error(), guarded_diagnostic).required_;

  // The same tokens against the typed-result tree, then `result_from` into
  // storage too small for the `--tag` values, so the capacity failure runs on
  // inputs with more than one, and into storage that always fits.
  auto const typed = etcli::parse<result_tree>(arguments);
  sink += typed.command_index();
  sink += static_cast<std::size_t>(typed.failed());
  sink += static_cast<std::size_t>(typed.help_requested());
  if (!typed.failed() && !typed.help_requested()) {
    etcli::result_storage<result_tree, 0, 2> cramped_storage{};
    auto const                               cramped_result = etcli::result_from<result_tree, 0>(typed, cramped_storage);
    sink += static_cast<std::size_t>(cramped_result.has_value());
    if (!cramped_result) {
      sink += cramped_result.error().token_index_;
    }
    etcli::result_storage<result_tree, 0> roomy_storage{};
    auto const                            roomy_result = etcli::result_from<result_tree, 0>(typed, roomy_storage);
    if (roomy_result) {
      sink += static_cast<std::size_t>(std::get<0>(*roomy_result));
      sink += std::get<1>(*roomy_result).size();
      sink += std::get<2>(*roomy_result);
      sink += static_cast<std::size_t>(std::get<3>(*roomy_result));
      sink += static_cast<std::size_t>(std::get<4>(*roomy_result));
      sink += static_cast<std::size_t>(std::get<5>(*roomy_result).count());
      sink += std::get<6>(*roomy_result).size();
      sink += static_cast<std::size_t>(std::get<7>(*roomy_result));
      sink += std::get<8>(*roomy_result).size();
    } else {
      sink += roomy_result.error().token_index_;
    }
  }

  std::array<char, 512> typed_page{};
  etcli::text_sink      typed_help{typed_page};
  sink += etcli::render_help(result_tree, typed.command_index(), typed_help).required_;

  // The runner and dispatch over the same hostile tokens. The run is given a
  // writer that fits and one that holds eight bytes and refuses the rest, so a
  // help page, an error line quoting a token and a handler's failure line are
  // each written both whole and into a writer that says no. Colour is forced on
  // so the coloured renderer runs too. What a refused write should do is not
  // specified, so only that the run returns, with a code, is recorded.
  bounded_writer<4096> roomy_out{};
  bounded_writer<4096> roomy_err{};
  bounded_writer<8>    tight_out{};
  bounded_writer<8>    tight_err{};
  auto const           version_text = std::string_view{"tool 1.0"};
  auto const           roomy_code =
      etcli::run(fuzz_tree, fuzz_handlers, arguments,
                 etcli::run_options{
                     .stdout_ = roomy_out, .stderr_ = roomy_err, .version_ = version_text, .color_ = etcli::color_mode::always});
  auto const tight_code = etcli::run(fuzz_tree, fuzz_handlers, arguments,
                                     etcli::run_options{.stdout_ = tight_out, .stderr_ = tight_err, .version_ = version_text});
  sink += static_cast<std::size_t>(roomy_code) + static_cast<std::size_t>(tight_code);
  sink += roomy_out.size_ + roomy_err.size_ + tight_out.refused_ + tight_err.refused_;
  bounded_writer<8> dispatched{};
  auto const        dispatch_outcome = etcli::dispatch(fuzz_tree, fuzz_handlers, arguments, dispatched);
  sink += static_cast<std::size_t>(dispatch_outcome.outcome_) + dispatched.refused_;

  // The environment fallback over the same hostile tokens, with a lookup that
  // answers from them too: a variable's value is one of the tokens, so values of
  // any length and any bytes are inserted, checked and (under `run`) converted.
  // Into storage that fits, and into storage too small even for the arguments, so
  // `capacity_exceeded` runs on every input that is merely long.
  auto const lookup_fn = [&storage, count](std::string_view name) -> std::optional<std::string_view> {
    auto const pick = (name.size() * 7 + static_cast<std::size_t>(name.back())) % (count + 1);
    if (pick == count) {
      return std::nullopt;
    }
    return storage.at(pick);
  };
  etcli::environment_lookup const                                                        lookup{lookup_fn};
  etcli::environment_storage<fuzz_tree, etcli::environment_argument_capacity<fuzz_tree>> env_roomy{};
  auto const filled = etcli::with_environment(fuzz_tree, arguments, lookup, env_roomy);
  if (filled) {
    sink += filled->size();
    for (std::size_t index = 0; index < filled->size(); ++index) {
      sink += (*filled)[index].size();
    }
    auto const augmented = etcli::parse<fuzz_tree>(*filled);
    sink += static_cast<std::size_t>(augmented.failed()) + augmented.options().size();
    std::array<char, 8> augmented_cramped{};
    etcli::text_sink    augmented_diagnostic{augmented_cramped};
    sink += etcli::render_parse_error(fuzz_tree, augmented.error(), augmented_diagnostic).required_;
  } else {
    sink += static_cast<std::size_t>(filled.error().category()) + filled.error().token().size();
  }
  etcli::environment_storage<fuzz_tree, 2> env_cramped{};
  auto const                               tight_fill = etcli::with_environment(fuzz_tree, arguments, lookup, env_cramped);
  sink += static_cast<std::size_t>(tight_fill.has_value());
  if (!tight_fill) {
    sink += static_cast<std::size_t>(tight_fill.error().category());
  }
  bounded_writer<4096> env_out{};
  bounded_writer<4096> env_err{};
  bounded_writer<8>    env_tight{};
  auto const           env_code =
      etcli::run(fuzz_tree, fuzz_handlers, arguments,
                 etcli::run_options{.stdout_ = env_out, .stderr_ = env_err, .version_ = version_text, .environment_ = lookup});
  auto const env_tight_code = etcli::run(fuzz_tree, fuzz_handlers, arguments,
                                         etcli::run_options{.stdout_ = env_tight, .stderr_ = env_tight, .environment_ = lookup});
  sink += static_cast<std::size_t>(env_code) + static_cast<std::size_t>(env_tight_code) + env_out.size_ + env_err.size_ +
          env_tight.refused_;

  fuzz_sink = sink;
  return 0;
}
