import etcli;

// A choice option declares a default (`yaml`) that is not a member of its own
// choice set (`json`, `text`). The completion metadata is otherwise coherent, so
// asserting default coherence must fail compilation with a rule-specific marker.
constexpr auto invalid_tree = etcli::cmd({
    .name_ = "tool",
    .summary_ = "Incoherent default",
    .options_ = etcli::options(etcli::opt({
        .long_name_ = "--format",
        .description_ = "Output format",
        .value_ = etcli::value_kind::choice,
        .action_ = etcli::option_action::set,
        .default_value_ = "yaml",
        .completion_ = etcli::choice_completion("json", "text"),
    })),
});

static_assert(etcli::coherent_defaults(invalid_tree),
              "etcli declaration: incoherent default value");
