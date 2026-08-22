export module etcli:actions;

import :conversion;
import :declaration;
import :option_grammar;
import :result;
import :validation;
import std;

namespace etcli {

/**
 * @brief Stable category for a failure while applying option occurrences.
 */
export enum class option_action_error_category {
  conversion_failed, ///< A value-bearing occurrence could not be converted.
  capacity_exceeded, ///< Caller-supplied append storage could not hold another value.
  counter_overflow   ///< A bounded count destination cannot represent the exact count.
};

/**
 * @brief Structured failure from allocation-free option-action application.
 *
 * The declaration identity is the declaring command/option pair recorded by the
 * raw occurrence, including when the option was inherited. Token text remains
 * available through the caller-owned parse state; this value stores only stable
 * identity, conversion detail, and append-capacity detail.
 */
export struct option_action_error {
  /** @brief Failure category. */
  option_action_error_category category_{};
  /** @brief Conversion detail when @ref category_ is conversion_failed. */
  conversion_error conversion_{};
  /** @brief Index of the argv token whose occurrence failed. */
  std::size_t token_index_{};
  /** @brief Pre-order index of the command declaring the option. */
  std::size_t command_index_{npos};
  /** @brief Local index of the option within its declaring command. */
  std::size_t option_index_{npos};
  /** @brief Total number of occurrences matching the requested option. */
  std::size_t matched_count_{};
  /** @brief Number of append values written before failure; zero for other actions. */
  std::size_t written_count_{};
  /** @brief Total append capacity required; zero for non-append failures. */
  std::size_t required_capacity_{};
  /** @brief Append capacity supplied by the caller; zero for non-append failures. */
  std::size_t available_capacity_{};
  /** @brief Largest value representable by a bounded counter; zero otherwise. */
  std::uintmax_t counter_limit_{};

  /**
   * @brief Compare two action failures by their structured contents.
   * @return True when every field is equal.
   */
  constexpr auto operator==(option_action_error const&) const -> bool = default;
};

/**
 * @brief Staged result of applying one declared option's action.
 *
 * This value deliberately does not redefine `command_result` or prescribe
 * the future repeated-value container. `set`, `set_true`, and `set_false` expose
 * their scalar through @ref value; `append` exposes the populated prefix of
 * caller-owned storage through @ref values; and every action exposes its matched
 * occurrence count. The appended span and any text scalar borrow caller storage.
 *
 * @tparam Value Scalar conversion destination derived from the declaration.
 */
export template <typename Value>
struct option_action_state {
  /** @brief Scalar value produced by set or boolean flag actions. */
  Value value_{};
  /** @brief Populated caller-owned append storage, empty for other actions. */
  std::span<Value> values_{};
  /** @brief Number of matching occurrences applied. */
  std::size_t count_{};
  /** @brief Whether at least one matching occurrence was applied. */
  bool present_{};

  /**
   * @brief Inspect the scalar action value.
   * @return The last converted set value, boolean flag value, or default value
   *         when absent or when the action is append/count.
   */
  [[nodiscard]] constexpr auto value() const -> Value const& {
    return value_;
  }

  /**
   * @brief Inspect values written by an append action.
   * @return The populated prefix of caller-owned append storage.
   */
  [[nodiscard]] constexpr auto values() const -> std::span<Value const> {
    return values_;
  }

  /**
   * @brief Inspect how many matching occurrences were applied.
   * @return The exact bounded occurrence count.
   */
  [[nodiscard]] constexpr auto count() const -> std::size_t {
    return count_;
  }

  /**
   * @brief Report whether the option occurred.
   * @return True when at least one matching occurrence was applied.
   */
  [[nodiscard]] constexpr auto present() const -> bool {
    return present_;
  }
};

namespace detail {

template <auto Tree, std::size_t Command, std::size_t Option>
[[nodiscard]] constexpr auto convert_option_occurrence(std::string_view input)
    -> std::expected<option_result_type<Tree, Command, Option>, conversion_error> {
  constexpr auto kind = Tree.nodes_[Command].options_[Option].value_;
  if constexpr (kind == value_kind::boolean) {
    return convert_boolean(input);
  } else if constexpr (kind == value_kind::signed_integer) {
    return convert_signed_integer(input);
  } else if constexpr (kind == value_kind::unsigned_integer) {
    return convert_unsigned_integer(input);
  } else if constexpr (kind == value_kind::floating) {
    return convert_floating(input);
  } else if constexpr (kind == value_kind::text) {
    return convert_text(input);
  } else {
    return convert_choice(input, Tree.nodes_[Command].options_[Option].completion_);
  }
}

} // namespace detail

/**
 * @brief Apply all raw occurrences for one declared option without allocation.
 *
 * Occurrences are filtered by their declaring command/option identity, so the
 * same call works for local options and for an ancestor option inherited by the
 * matched command. `set` converts each occurrence and retains the last value;
 * `append` converts in input order into @p append_storage; `count` records the
 * exact bounded occurrence count; and `set_true`/`set_false` set their boolean
 * scalar on occurrence. An empty occurrence set succeeds with default-initialized state.
 * The count cannot wrap: it never exceeds the representable size of the input
 * span. A separately bounded counter destination and its overflow category are
 * intentionally left to the checked-counter result policy.
 *
 * Append capacity is supplied explicitly by the caller. The implementation
 * first counts matching occurrences without converting or writing. If the total
 * exceeds the supplied capacity, capacity failure takes precedence over any
 * conversion failure and no values are written. Otherwise conversion proceeds
 * in input order. A later conversion failure leaves the valid converted prefix
 * in caller storage and reports its exact length through
 * @ref option_action_error::written_count_, together with the total matching
 * count and append-capacity fields. For a non-append conversion failure,
 * `written_count_`, `required_capacity_`, and `available_capacity_` are zero;
 * `matched_count_` still reports the total matching occurrences.
 *
 * The staged seam does not apply declaration defaults or choose the public
 * repeated result container; those remain separate result-population policy.
 *
 * @tparam Tree Canonical structural declaration passed as an `auto` NTTP.
 * @tparam Command Pre-order index of the command declaring the option.
 * @tparam Option Zero-based local option index within @p Command.
 * @param occurrences Raw occurrences, normally `parse_state::options().occurrences()`.
 * @param append_storage Caller-owned bounded destination used only by append.
 * @return Applied staged state, or stable conversion/capacity failure context.
 */
export template <auto Tree, std::size_t Command, std::size_t Option>
[[nodiscard]] constexpr auto apply_option_action(std::span<option_occurrence const>                   occurrences,
                                                 std::span<option_result_type<Tree, Command, Option>> append_storage = {})
    -> std::expected<option_action_state<option_result_type<Tree, Command, Option>>, option_action_error> {
  static_assert(coherent_actions(Tree), "etcli declaration: incoherent option action");

  using value_type                       = option_result_type<Tree, Command, Option>;
  constexpr auto                  action = Tree.nodes_[Command].options_[Option].action_;
  constexpr auto                  kind   = Tree.nodes_[Command].options_[Option].value_;
  option_action_state<value_type> state{};

  std::size_t matched_count            = 0;
  std::size_t first_excess_token_index = 0;
  for (auto const& occurrence : occurrences) {
    if (occurrence.command_index() != Command || occurrence.option_index() != Option) {
      continue;
    }
    if constexpr (action == option_action::append) {
      if (matched_count == append_storage.size()) {
        first_excess_token_index = occurrence.token_index();
      }
    }
    ++matched_count;
  }

  if constexpr (action == option_action::append) {
    if (matched_count > append_storage.size()) {
      return std::unexpected(option_action_error{
          .category_           = option_action_error_category::capacity_exceeded,
          .token_index_        = first_excess_token_index,
          .command_index_      = Command,
          .option_index_       = Option,
          .matched_count_      = matched_count,
          .required_capacity_  = matched_count,
          .available_capacity_ = append_storage.size(),
      });
    }
  }

  for (auto const& occurrence : occurrences) {
    if (occurrence.command_index() != Command || occurrence.option_index() != Option) {
      continue;
    }

    state.present_ = true;
    if constexpr (action == option_action::set || action == option_action::append) {
      if constexpr (action == option_action::set) {
        if constexpr (kind == value_kind::boolean) {
          if (occurrence.negated()) {
            state.value_ = false;
            ++state.count_;
            continue;
          }
        }
        auto converted = detail::convert_option_occurrence<Tree, Command, Option>(occurrence.value());
        if (!converted) {
          return std::unexpected(option_action_error{
              .category_      = option_action_error_category::conversion_failed,
              .conversion_    = converted.error(),
              .token_index_   = occurrence.token_index(),
              .command_index_ = Command,
              .option_index_  = Option,
              .matched_count_ = matched_count,
          });
        }
        state.value_ = *converted;
      } else {
        auto converted = detail::convert_option_occurrence<Tree, Command, Option>(occurrence.value());
        if (!converted) {
          return std::unexpected(option_action_error{
              .category_           = option_action_error_category::conversion_failed,
              .conversion_         = converted.error(),
              .token_index_        = occurrence.token_index(),
              .command_index_      = Command,
              .option_index_       = Option,
              .matched_count_      = matched_count,
              .written_count_      = state.count_,
              .required_capacity_  = matched_count,
              .available_capacity_ = append_storage.size(),
          });
        }
        append_storage[state.count_] = *converted;
      }
    } else if constexpr (action == option_action::set_true) {
      state.value_ = !occurrence.negated();
    } else if constexpr (action == option_action::set_false) {
      state.value_ = false;
    }
    ++state.count_;
  }

  if constexpr (action == option_action::append) {
    state.values_ = append_storage.first(state.count_);
  }
  return state;
}

/**
 * @brief Apply a count action into an unsigned bounded destination transactionally.
 *
 * The exact matching occurrence count is staged in `std::size_t` first. If it
 * exceeds @p destination's representable maximum, the destination is unchanged
 * and a stable @ref option_action_error_category::counter_overflow failure names
 * the declaring command, option, first unrepresentable occurrence token, exact
 * required count, and destination limit. Otherwise the exact count is assigned.
 *
 * @tparam Tree Canonical structural declaration.
 * @tparam Command Command declaring the count option.
 * @tparam Option Local option index.
 * @tparam Counter Mutable, non-volatile unsigned integral destination type other than `bool`.
 * @param occurrences Raw occurrences to filter by declaring identity.
 * @param destination Counter to assign only after the preflight succeeds.
 * @return The ordinary staged action state, or structured overflow detail.
 */
export template <auto Tree, std::size_t Command, std::size_t Option, std::unsigned_integral Counter>
  requires(!std::same_as<std::remove_cv_t<Counter>, bool> && !std::is_const_v<Counter> && !std::is_volatile_v<Counter>)
[[nodiscard]] constexpr auto apply_option_action(std::span<option_occurrence const> occurrences, Counter& destination)
    -> std::expected<option_action_state<option_result_type<Tree, Command, Option>>, option_action_error> {
  static_assert(Tree.nodes_[Command].options_[Option].action_ == option_action::count,
                "etcli option action: bounded counter requires count action");

  auto const staged = apply_option_action<Tree, Command, Option>(occurrences);
  if (!staged) {
    return std::unexpected(staged.error());
  }

  auto const     exact               = staged->count();
  constexpr auto limit               = std::numeric_limits<Counter>::max();
  constexpr auto counter_is_narrower = std::numeric_limits<Counter>::digits < std::numeric_limits<std::size_t>::digits;
  bool const     overflow            = counter_is_narrower && exact > static_cast<std::size_t>(limit);
  if (overflow) {
    std::size_t seen               = 0;
    std::size_t first_excess_token = 0;
    for (auto const& occurrence : occurrences) {
      if (occurrence.command_index() == Command && occurrence.option_index() == Option &&
          ++seen == static_cast<std::size_t>(limit) + 1U) {
        first_excess_token = occurrence.token_index();
        break;
      }
    }
    return std::unexpected(option_action_error{
        .category_      = option_action_error_category::counter_overflow,
        .token_index_   = first_excess_token,
        .command_index_ = Command,
        .option_index_  = Option,
        .matched_count_ = exact,
        .counter_limit_ = limit,
    });
  }

  destination = static_cast<Counter>(exact);
  return staged;
}

} // namespace etcli
