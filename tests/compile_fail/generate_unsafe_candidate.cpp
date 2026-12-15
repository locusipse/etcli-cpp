// Must not compile: a completion script for a tree whose candidate a shell would expand.
import std;
import etcli;
import etcli.generate;

constexpr auto tree = etcli::cmd({
    .name_    = "tool",
    .summary_ = "Unsafe candidate fixture",
    .options_ = etcli::options(etcli::opt({.long_name_  = "--mode",
                                           .value_      = etcli::value_kind::choice,
                                           .completion_ = etcli::choice_completion("fast", "$(slow)")})),
});

// The scripts embed candidates in a word list the shell expands, so this has no script.
constexpr auto script = etcli::completion_script<etcli::shell::bash, tree>();

auto main() -> int {
  return static_cast<int>(script.size());
}
