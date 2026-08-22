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

namespace {

constexpr auto fuzz_tree = etcli::cmd({
    .name_        = "tool",
    .summary_     = "Parser-robustness fuzz tree",
    .options_     = etcli::options(etcli::opt(
        {.long_name_ = "--config", .short_name_ = 'c', .value_ = etcli::value_kind::text, .action_ = etcli::option_action::set})),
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
                etcli::pos({.name_ = "dest", .value_ = etcli::value_kind::text, .required_ = false}),
                etcli::pos({.name_ = "extra", .value_ = etcli::value_kind::text, .required_ = false, .maximum_count_ = 3})),
        }),
        etcli::cmd({
            .name_    = "ping",
            .summary_ = "Argument-less leaf command",
        })),
});

static_assert(etcli::valid(fuzz_tree));

// Bounded token storage. An input with more NUL-separated runs than this is
// truncated to the first `max_tokens` — a deliberate trade: the alternative is
// allocating per input, and no realistic command line approaches this bound
// anyway. Sized well above the tree's own capacities so the parser's bounds,
// not the harness's, are what the fuzzer explores.
constexpr std::size_t max_tokens = 64;

// A sink the optimizer cannot elide, so every touched accessor is a real read.
volatile std::size_t fuzz_sink = 0;

} // namespace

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

  fuzz_sink = sink;
  return 0;
}
