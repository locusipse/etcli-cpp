export module etcli:parse_state;

import :names;
import :declaration;
import :input;
import :parser;
import :option_grammar;
import :positional_grammar;
import :parse_errors;
import std;

// ---------------------------------------------------------------------------
// Bounded parse state (the Milestone-2 compose)
//
// This partition is the culminating Milestone-2 (allocation-free parser core)
// stage (roadmap slug `bounded-parse-state`). Where the four preceding stages
// each parse one facet of the token stream — command selection (`:parser`),
// option grammar (`:option_grammar`), positional grammar (`:positional_grammar`),
// and the canonical error model (`:parse_errors`) — this partition composes the
// whole walk into ONE fixed-capacity value. @ref etcli::parse drives selection
// -> options -> positionals over a single @ref etcli::argument_cursor in one
// pass and folds their outcomes into a @ref etcli::parse_state: the matched
// command node and its canonical path, the raw option and positional occurrences,
// per-declaration presence and bounded counts, and the FIRST canonical
// @ref etcli::parse_error encountered along the walk.
//
// The result stays deliberately RAW, matching the milestone boundary: it records
// which options and positionals were present, how many times, and their borrowed
// value views, but it converts nothing to a typed result, applies no set/append/
// count action, runs no caller-supplied validator, and formats no diagnostic.
// Typed conversion, action semantics, and dispatch are Milestone-3 work; the
// presence and raw-value surface here is exactly what that stage needs to apply
// defaults and actions.
//
// It DOES enforce the two postconditions the declaration states about the parse
// as a whole — required options and constraint groups — because neither is
// decidable by a stage mid-stream, and leaving them unchecked made a declared
// `required_` or `constraint_node` metadata the parser read and ignored.
//
// Two accepted invariants are load-bearing, and this partition is where they
// become a property of the WHOLE parse rather than of one stage:
//
//   * ADR 0002 (stack-only runtime): the entire @ref etcli::parse_state and the
//     @ref etcli::parse pass are fixed-capacity. Every sub-result the state owns
//     (@ref etcli::command_selection, @ref etcli::option_parse,
//     @ref etcli::positional_parse, @ref etcli::parse_error) is itself a
//     fixed-size aggregate of caller-templated capacity, so the composed value
//     allocates nothing and grows nothing; overflow anywhere in the walk becomes a
//     @ref etcli::parse_error_category::capacity_exceeded value, never a growth
//     (tech-spec invariant 5). Presence and counts are read from the bounded
//     occurrence stores, so they add no storage and cannot exceed the store bound.
//   * Tech-spec invariant 7 (parse failures are values): @ref etcli::parse
//     returns a @ref etcli::parse_state by value and throws nothing; a malformed
//     input yields a state whose @ref etcli::parse_state::error is a non-`none`
//     @ref etcli::parse_error, not an exception.
//
// Capacity contract (Q804 two tiers). The state is dimensioned by four bounds:
// the selection path's segment @p Capacity and @p MaxDepth, the option store's
// @p MaxOptionOccurrences, and the positional store's @p MaxPositionalOccurrences.
// The simple tier takes every bound from its default (the same defaults the
// per-stage partitions publish), so `parse<Tree>(cursor)` needs no capacity
// argument. The advanced tier supplies the bounds explicitly — for example
// `parse<Tree, MaxDepth, 64, 16>(cursor)` — exactly as the declaration side takes
// an explicit `capacities` profile. The path segment capacity is derived from the
// tree's own command-name text width, and `MaxDepth` defaults to the tree's own
// deepest command path (never below the simple-tier depth), so neither needs
// stating and a default-tier parse can never silently truncate a canonical path;
// an explicit `MaxDepth` below the tree's depth is a compile error, not a
// truncation. Every bound is a hard fixed capacity: exceeding a store is a
// `capacity_exceeded` error the compose surfaces as the first error, never a
// reallocation.
//
// Error precedence (which failure is "first"). The walk is linear over one cursor,
// so the token stream itself orders the stages: a command miss precedes the
// options, which precede the positionals. The compose records the first error in
// that order:
//
//   1. Option-grammar error. Option tokens are consumed first and the option
//      stage stops at its own first error, so any option error is the earliest.
//   2. Unknown command. When the option stage found no error but selection halted
//      on a residual token that sits in COMMAND position — the selected command
//      has subcommands, declares no positional that would consume the token, and
//      the residual is a plain (non-option) word — the residual is an unrecognized
//      subcommand, mapped through @ref etcli::unknown_command_error. A residual
//      that a later stage does consume (an option, or a positional the command
//      declares) is a normal token, not a command miss; the command-versus-
//      positional precedence for a command that declares BOTH children and
//      positionals is a Milestone-4 concern (roadmap slug `grammar-precedence`),
//      and until then a declared positional consumes the token.
//   3. Positional-grammar error. Otherwise the positional stage's first error
//      (missing-required, too-many, or capacity) is mapped.
//
// The occurrence stores are always populated (the positional stage runs even when
// an earlier error is already recorded), so a @ref etcli::parse_state carries
// the raw occurrences it did parse regardless of where the walk failed; only the
// single retained @ref etcli::parse_error reflects the precedence above.
// ---------------------------------------------------------------------------

namespace etcli {

namespace detail {

// The concrete command-node type carried by a declaration tree threaded as a
// non-type template parameter, mirroring the `:parser` derivation so the compose
// sizes its selection path from the tree's own text capacity without a separate
// template argument.
template <auto Tree>
using state_node = typename std::remove_cvref_t<decltype(Tree.nodes_)>::value_type;

// The text capacity of a tree's command names, used as the selection path segment
// capacity of the composed @ref parse_state.
template <auto Tree>
inline constexpr std::size_t state_capacity = node_name_capacity<state_node<Tree>>;

// Whether the command at @p command_index declares at least one direct
// subcommand. A plain residual word at a command that has children but no
// positional to absorb it is an unrecognized subcommand rather than a positional.
template <auto Tree>
[[nodiscard]] constexpr auto command_has_children(std::size_t command_index) -> bool {
  for (std::size_t index = 0; index < Tree.size(); ++index) {
    if (Tree.nodes_[index].parent_ == command_index) {
      return true;
    }
  }
  return false;
}

// The number of positionals the command at @p command_index declares locally, or
// zero for an out-of-range index. Positionals are never inherited.
template <auto Tree>
[[nodiscard]] constexpr auto command_positional_count(std::size_t command_index) -> std::size_t {
  if (command_index >= Tree.size()) {
    return 0;
  }
  return Tree.nodes_[command_index].positional_count_;
}

// Whether a token is option-shaped: at least two characters beginning with '-'.
// Mirrors the option stage's candidate rule so the compose classifies a residual
// the same way the option stage would have. "-" alone is a positional.
[[nodiscard]] constexpr auto is_option_shaped(std::string_view token) -> bool {
  return token.size() >= 2 && token.front() == '-';
}

// Whether the option declared at (@p command_index, @p option_index) occurred at
// least once in @p occurrences. Occurrences record their *declaring* command, so
// an inherited option is found under the ancestor that declares it — the same
// identity `resolve_long_option` assigned when the token was recognized.
template <typename Occurrences>
[[nodiscard]] constexpr auto occurred(Occurrences const& occurrences, std::size_t command_index, std::size_t option_index)
    -> bool {
  for (std::size_t index = 0; index < occurrences.size(); ++index) {
    auto const& occurrence = occurrences[index];
    if (occurrence.command_index() == command_index && occurrence.option_index() == option_index) {
      return true;
    }
  }
  return false;
}

// The first unsatisfied required option along the selected command's ancestry, or
// no failure.
//
// The walk covers the selected command *and* its ancestors because that is
// exactly the set of options the parser was willing to recognize: an inherited
// option is accepted at any descendant, so a required one is owed at any
// descendant too. Checking only the leaf would let a required global option be
// skipped by naming a subcommand.
//
// Ancestors are walked leaf-first so the nearest declaration is reported first,
// matching how help lists them.
template <auto Tree, typename Occurrences>
[[nodiscard]] constexpr auto first_missing_required_option(std::size_t command_index, Occurrences const& occurrences)
    -> parse_error {
  for (std::size_t current = command_index; current != npos; current = Tree.nodes_[current].parent_) {
    auto const& command = Tree.nodes_[current];
    for (std::size_t index = 0; index < command.option_count_; ++index) {
      if (!command.options_[index].required_ || occurred(occurrences, current, index)) {
        continue;
      }
      // No token index and no token view: the failure is an *absence*, and
      // pointing at an arbitrary token would misdirect the reader. The renderer
      // names the missing option from the declaration instead.
      return parse_error{
          .category_      = parse_error_category::missing_required_option,
          .command_index_ = current,
          .option_index_  = index,
      };
    }
  }
  return {};
}

// Whether a constraint group is satisfied by the recorded occurrences.
//
// Members are resolved by canonical long name against the *declaring* command's
// local options. `valid_constraints` already guarantees at consteval time that
// every member resolves there, so a member that does not resolve here cannot
// happen for a valid tree; it is treated as absent rather than asserted, because
// this function is on the argv path and must stay total.
template <auto Tree, typename Occurrences>
[[nodiscard]] constexpr auto constraint_satisfied(std::size_t command_index, std::size_t group_index,
                                                  Occurrences const& occurrences) -> bool {
  auto const& command = Tree.nodes_[command_index];
  auto const& group   = command.constraints_[group_index];

  std::size_t present = 0;
  for (std::size_t member = 0; member < group.members_.size(); ++member) {
    for (std::size_t index = 0; index < command.option_count_; ++index) {
      if (command.options_[index].long_name_ == group.members_[member] && occurred(occurrences, command_index, index)) {
        ++present;
        break;
      }
    }
  }

  switch (group.kind_) {
  case constraint_kind::mutual_exclusion:
    return present <= 1;
  case constraint_kind::at_least_one:
    return present >= 1;
  case constraint_kind::exactly_one:
    return present == 1;
  }
  return true;
}

// The first violated constraint group along the selected command's ancestry, or
// no failure. Ancestry for the same reason required options use it: a group
// declared on an ancestor governs options that are recognized here.
template <auto Tree, typename Occurrences>
[[nodiscard]] constexpr auto first_violated_constraint(std::size_t command_index, Occurrences const& occurrences) -> parse_error {
  for (std::size_t current = command_index; current != npos; current = Tree.nodes_[current].parent_) {
    auto const& command = Tree.nodes_[current];
    for (std::size_t group = 0; group < command.constraint_count_; ++group) {
      if (constraint_satisfied<Tree>(current, group, occurrences)) {
        continue;
      }
      return parse_error{
          .category_         = parse_error_category::constraint_violated,
          .command_index_    = current,
          .constraint_index_ = group,
      };
    }
  }
  return {};
}

} // namespace detail

/**
 * @brief The whole outcome of parsing a token stream against a declaration tree.
 *
 * A single fixed-capacity value composing the three grammar stages: the matched
 * command (@ref command_selection, with its canonical alias-invariant path), the
 * raw option occurrences (@ref option_parse), the raw positional occurrences
 * (@ref positional_parse), and the first canonical failure (@ref parse_error,
 * category `parse_error_category::none` on success). It owns no runtime storage
 * beyond the fixed-capacity sub-results and the borrowed value views inside their
 * occurrences, which alias the caller's argv storage (tech-spec invariant 4) and
 * are valid only for that storage's lifetime. Presence and counts are read from
 * the bounded occurrence stores, so the value neither allocates nor grows.
 *
 * The state is deliberately raw: it records which options and positionals were
 * present, how many times, and their borrowed values, but performs no typed
 * conversion, action application, or rendering — those are later-milestone
 * concerns that consume this presence-and-values surface. Required options and
 * declared constraint groups are the exception: they are checked, because they
 * are statements about the finished parse that no later stage is better placed
 * to make. Data members precede the accessors per the project layout convention.
 *
 * @tparam Capacity Character capacity of each stored selection path segment.
 * @tparam MaxDepth Maximum representable selection path depth.
 * @tparam MaxOptionOccurrences Fixed capacity of the option occurrence store.
 * @tparam MaxPositionalOccurrences Fixed capacity of the positional occurrence store.
 */
export template <std::size_t Capacity = default_name_capacity, std::size_t MaxDepth = default_path_depth,
                 std::size_t MaxOptionOccurrences     = default_max_occurrences,
                 std::size_t MaxPositionalOccurrences = default_max_positional_occurrences>
struct parse_state {
  /** @brief The matched command, its depth, stop reason, and canonical path. */
  command_selection<Capacity, MaxDepth> selection_{};
  /** @brief The raw option occurrences, first option error, and terminator state. */
  option_parse<MaxOptionOccurrences> options_{};
  /** @brief The raw positional occurrences and first positional error. */
  positional_parse<MaxPositionalOccurrences> positionals_{};
  /** @brief The first canonical failure along the walk; `parse_error_category::none` on success. */
  parse_error error_{};

  /**
   * @brief The matched command selection.
   * @return The selection outcome, including the canonical path and stop reason.
   */
  [[nodiscard]] constexpr auto selection() const -> command_selection<Capacity, MaxDepth> const& {
    return selection_;
  }

  /**
   * @brief The pre-order index of the matched command.
   * @return The command index, or `npos` when the tree held no commands.
   */
  [[nodiscard]] constexpr auto command_index() const -> std::size_t {
    return selection_.index();
  }

  /**
   * @brief The matched command's canonical, root-first path.
   * @return The alias-invariant path of the selected command.
   */
  [[nodiscard]] constexpr auto path() const -> command_path<Capacity, MaxDepth> const& {
    return selection_.path();
  }

  /**
   * @brief The recorded option occurrences and option-stage state.
   * @return The option parse: raw occurrences, first option error, and `--` state.
   */
  [[nodiscard]] constexpr auto options() const -> option_parse<MaxOptionOccurrences> const& {
    return options_;
  }

  /**
   * @brief The recorded positional occurrences and positional-stage state.
   * @return The positional parse: raw occurrences and first positional error.
   */
  [[nodiscard]] constexpr auto positionals() const -> positional_parse<MaxPositionalOccurrences> const& {
    return positionals_;
  }

  /**
   * @brief Whether a bare `--` terminated option recognition.
   * @return True when the option stage consumed a `--` terminator.
   */
  [[nodiscard]] constexpr auto terminated() const -> bool {
    return options_.terminated();
  }

  /**
   * @brief The first canonical failure encountered along the walk.
   * @return The parse error; `parse_error_category::none` when parsing succeeded.
   */
  [[nodiscard]] constexpr auto error() const -> parse_error const& {
    return error_;
  }

  /**
   * @brief Whether the parse recorded a failure.
   * @return True when @ref error carries a category other than
   *         `parse_error_category::none`.
   */
  [[nodiscard]] constexpr auto failed() const -> bool {
    return error_.failed();
  }

  /**
   * @brief How many times an option was present, keyed by its declaration.
   *
   * Counts the recorded occurrences whose declaring command and option index match
   * (@p command_index, @p option_index) — the same pair @ref option_occurrence
   * carries, so an inherited option is queried by its ancestor's index just as it
   * was recorded. The count is bounded by the option store capacity; scanning the
   * store allocates nothing.
   *
   * @param command_index Pre-order index of the command declaring the option (the
   *        matched command for a local option, an ancestor for an inherited one).
   * @param option_index Index of the option within that command's local options.
   * @return The number of matching recorded occurrences.
   */
  [[nodiscard]] constexpr auto option_count(std::size_t command_index, std::size_t option_index) const -> std::size_t {
    std::size_t total = 0;
    for (std::size_t index = 0; index < options_.size(); ++index) {
      auto const& occurrence = options_[index];
      if (occurrence.command_index() == command_index && occurrence.option_index() == option_index) {
        ++total;
      }
    }
    return total;
  }

  /**
   * @brief Whether an option was present at least once.
   * @param command_index Pre-order index of the declaring command.
   * @param option_index Index of the option within that command's local options.
   * @return True when @ref option_count is non-zero.
   */
  [[nodiscard]] constexpr auto option_present(std::size_t command_index, std::size_t option_index) const -> bool {
    return option_count(command_index, option_index) != 0;
  }

  /**
   * @brief The raw borrowed value of one option occurrence.
   *
   * Returns the value view of the @p occurrence-th (zero-based) recorded
   * occurrence of the option declared at (@p command_index, @p option_index), in
   * the order the tokens appeared. A flag occurrence and an empty `--name=` value
   * both yield an empty view; use @ref option_present or the occurrence's
   * @ref option_occurrence::has_value to distinguish them. An out-of-range
   * @p occurrence yields an empty view.
   *
   * @param command_index Pre-order index of the declaring command.
   * @param option_index Index of the option within that command's local options.
   * @param occurrence Zero-based occurrence ordinal among matching occurrences.
   * @return The borrowed value view, or an empty view when none applies.
   */
  [[nodiscard]] constexpr auto option_value(std::size_t command_index, std::size_t option_index, std::size_t occurrence = 0) const
      -> std::string_view {
    std::size_t seen = 0;
    for (std::size_t index = 0; index < options_.size(); ++index) {
      auto const& recorded = options_[index];
      if (recorded.command_index() == command_index && recorded.option_index() == option_index) {
        if (seen == occurrence) {
          return recorded.value();
        }
        ++seen;
      }
    }
    return {};
  }

  /**
   * @brief How many tokens filled a positional slot.
   *
   * Counts the recorded occurrences assigned to the local positional at
   * @p positional_index; a variadic tail slot yields its absorbed-token count. The
   * count is bounded by the positional store capacity; scanning allocates nothing.
   *
   * @param positional_index Index of the positional within the matched command's
   *        local positionals.
   * @return The number of tokens assigned to the slot.
   */
  [[nodiscard]] constexpr auto positional_count(std::size_t positional_index) const -> std::size_t {
    std::size_t total = 0;
    for (std::size_t index = 0; index < positionals_.size(); ++index) {
      if (positionals_[index].positional_index() == positional_index) {
        ++total;
      }
    }
    return total;
  }

  /**
   * @brief Whether a positional slot received at least one token.
   * @param positional_index Index of the positional within the matched command.
   * @return True when @ref positional_count is non-zero.
   */
  [[nodiscard]] constexpr auto positional_present(std::size_t positional_index) const -> bool {
    return positional_count(positional_index) != 0;
  }

  /**
   * @brief The raw borrowed value of one positional occurrence.
   *
   * Returns the value view of the @p occurrence-th (zero-based) token assigned to
   * the positional at @p positional_index, in token order. An out-of-range
   * @p occurrence yields an empty view.
   *
   * @param positional_index Index of the positional within the matched command.
   * @param occurrence Zero-based ordinal among tokens assigned to the slot.
   * @return The borrowed value view, or an empty view when none applies.
   */
  [[nodiscard]] constexpr auto positional_value(std::size_t positional_index, std::size_t occurrence = 0) const
      -> std::string_view {
    std::size_t seen = 0;
    for (std::size_t index = 0; index < positionals_.size(); ++index) {
      auto const& recorded = positionals_[index];
      if (recorded.positional_index() == positional_index) {
        if (seen == occurrence) {
          return recorded.value();
        }
        ++seen;
      }
    }
    return {};
  }

  /**
   * @brief Compare two parse states by their contents.
   * @return True when selection, option parse, positional parse, and error match.
   */
  constexpr auto operator==(parse_state const&) const -> bool = default;
};

/**
 * @brief Parse a token stream against a declaration tree into one bounded state.
 *
 * Drives the whole Milestone-2 walk over a single @p cursor: it selects the
 * matched command (@ref select_command), parses that command's options together
 * with its inherited ancestor options (@ref parse_options), then assigns the
 * remaining tokens to the command's positionals (@ref parse_positionals). The
 * three outcomes are folded into a @ref parse_state whose retained
 * @ref parse_error is the FIRST failure in stream order — an option error, then an
 * unknown command in command position, then a positional error (see the partition
 * overview for the exact precedence and the command-versus-positional rule). The
 * occurrence stores are populated regardless of where the walk failed.
 *
 * Once the stream is consumed without a syntax failure, two postconditions run:
 * every required option must have occurred (`missing_required_option`), then
 * every declared constraint group must be satisfied (`constraint_violated`).
 * Both are checked over the selected command and its ancestors, because an
 * inherited option is recognized at any descendant and so is owed there. Both
 * rank below every syntax error: a misspelled option should be reported as
 * misspelled, not as the requirement it happens to leave unmet.
 *
 * On return the cursor rests where the last stage left it. The parse allocates
 * nothing and throws nothing; a malformed input is reported through the state's
 * @ref parse_state::error, never an exception.
 *
 * @tparam Tree The declaration tree value threaded as a non-type template
 *         parameter (ADR 0005); its commands, options, and positionals are matched.
 * @tparam MaxDepth Maximum representable selection path depth. Defaults to the
 *         larger of the simple-tier depth and @p Tree's own deepest command path,
 *         so a default caller can never under-size the canonical path; an explicit
 *         value smaller than that depth is rejected by a `static_assert` in
 *         @ref select_command rather than truncating the path silently.
 * @tparam MaxOptionOccurrences Fixed capacity of the option occurrence store.
 * @tparam MaxPositionalOccurrences Fixed capacity of the positional occurrence store.
 * @param cursor The token cursor; consumed across all three stages and left at the
 *        first unconsumed token.
 * @return The composed bounded parse state. Performs no dynamic allocation.
 */
export template <auto Tree, std::size_t MaxDepth = detail::selection_path_depth<Tree>,
                 std::size_t MaxOptionOccurrences     = default_max_occurrences,
                 std::size_t MaxPositionalOccurrences = default_max_positional_occurrences>
[[nodiscard]] constexpr auto parse(argument_cursor& cursor)
    -> parse_state<detail::state_capacity<Tree>, MaxDepth, MaxOptionOccurrences, MaxPositionalOccurrences> {
  parse_state<detail::state_capacity<Tree>, MaxDepth, MaxOptionOccurrences, MaxPositionalOccurrences> result{};

  auto const selection            = select_command<Tree, MaxDepth>(cursor);
  result.selection_               = selection;
  std::size_t const command_index = selection.index();

  auto const options = parse_options<Tree, MaxOptionOccurrences>(command_index, cursor);
  result.options_    = options;

  parse_error error{};
  if (options.has_error()) {
    // An option error is the earliest failure: option tokens precede positionals
    // and the option stage stopped at its own first error.
    error = to_parse_error(options.error(), command_index);
  } else if (!options.terminated() && !cursor.exhausted() && !detail::is_option_shaped(cursor.peek()) &&
             detail::command_has_children<Tree>(command_index) && detail::command_positional_count<Tree>(command_index) == 0) {
    // The option stage consumed everything option-shaped and left a plain residual
    // word at a command that has subcommands but no positional to absorb it: the
    // residual sits in command position and names no subcommand. `selection` still
    // reports non_command_token and the cursor still rests on the residual, so the
    // canonical unknown-command builder reads the offending token directly.
    error = unknown_command_error(selection, cursor);
  }

  // Always drain the positional tail so the state carries the raw occurrences it
  // did parse, even when an earlier error is already recorded.
  auto const positionals = parse_positionals<Tree, MaxPositionalOccurrences>(command_index, cursor);
  result.positionals_    = positionals;

  if (!error.failed() && positionals.has_error()) {
    error = to_parse_error(positionals.error(), command_index);
  }

  // Postconditions, checked only once the stream is fully consumed and only when
  // nothing earlier failed. Both answer questions about the parse as a whole
  // rather than about a token, so neither can be decided by a stage:
  // "--output never appeared" and "--json and --quiet are mutually exclusive"
  // are properties of the finished walk.
  //
  // They run last because a syntax error is the more actionable report: telling
  // someone they omitted a required option when what they actually did was
  // misspell it would send them looking in the wrong place. Required-option
  // checking precedes constraints because a missing requirement is the more
  // basic failure — a group whose members are all absent is usually a
  // consequence of that, not a separate mistake.
  if (!error.failed()) {
    error = detail::first_missing_required_option<Tree>(command_index, options.occurrences());
  }
  if (!error.failed()) {
    error = detail::first_violated_constraint<Tree>(command_index, options.occurrences());
  }

  result.error_ = error;
  return result;
}

/**
 * @brief Parse borrowed arguments against a declaration tree into one bounded state.
 *
 * A convenience entry point that builds an @ref argument_cursor over @p arguments
 * and forwards to the cursor overload of @ref parse. The returned
 * @ref parse_state borrows the value views inside @p arguments (tech-spec
 * invariant 4), so it is valid only for that storage's lifetime; the transient
 * cursor is not retained.
 *
 * @tparam Tree The declaration tree value threaded as a non-type template
 *         parameter (ADR 0005).
 * @tparam MaxDepth Maximum representable selection path depth; defaults from
 *         @p Tree's own depth so a default caller cannot under-size the path.
 * @tparam MaxOptionOccurrences Fixed capacity of the option occurrence store.
 * @tparam MaxPositionalOccurrences Fixed capacity of the positional occurrence store.
 * @param arguments The borrowed argument tokens; caller-owned for the state's
 *        lifetime.
 * @return The composed bounded parse state. Performs no dynamic allocation.
 */
export template <auto Tree, std::size_t MaxDepth = detail::selection_path_depth<Tree>,
                 std::size_t MaxOptionOccurrences     = default_max_occurrences,
                 std::size_t MaxPositionalOccurrences = default_max_positional_occurrences>
[[nodiscard]] constexpr auto parse(borrowed_arguments const& arguments)
    -> parse_state<detail::state_capacity<Tree>, MaxDepth, MaxOptionOccurrences, MaxPositionalOccurrences> {
  argument_cursor cursor{arguments};
  return parse<Tree, MaxDepth, MaxOptionOccurrences, MaxPositionalOccurrences>(cursor);
}

} // namespace etcli
