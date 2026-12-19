// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The status labels for unit orders and the live table.
#pragma once

#include "oa/kingdoms/data/languages.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"

#include "oa/ui/services/commands.hpp"

#include <array>
#include <cstdint>
#include <cstddef>
#include <span>
#include <string_view>

namespace oa::kingdoms::ui::console {

/// Status labels registered before the ground, air and order blocks.
inline constexpr std::size_t ready_label_count = 1;

/// Ground-unit status labels.
inline constexpr std::size_t ground_label_count = 25;

/// Aircraft status labels.
inline constexpr std::size_t air_label_count = 27;

/// Order and unit-state labels used by every unit.
inline constexpr std::size_t order_label_count = 24;

/// The overlay shown for an order, or none.
enum class LabelOverlay : uint8_t { none, path, weapon, build, beam };

/// A script and its resolved display information. The name token counts from
/// one in registration order. Scripts with a common handler use the first
/// such token for the handler. The name and key are static strings.
struct StatusLabel {
    const char* name{};
    const char* status_key{};
    LabelOverlay overlay{};
    uint32_t options{};
    sim::orders::ScriptKind script{};
};

/// The game registers each of the four fixed blocks once before play.
struct StatusTable {
    std::array<
        StatusLabel,
        ready_label_count + ground_label_count + air_label_count + order_label_count>
        labels{};
    uint32_t count{};

    /// Load the four fixed blocks once, before looking up scripts by name or index.
    void register_orders();
    /// Find the registered order by name.
    /// @param name script label
    /// @return the index in the sorted label table
    [[nodiscard]] uint8_t find(const char* name) const noexcept;
    /// Resolve an order index against the registered scripts.
    /// @param index position in the sorted label table
    /// @return the script or null for an invalid index
    [[nodiscard]] const sim::orders::ScriptKind* script_at(uint8_t index) const noexcept;
};

/// Returns an order kind's registered label: its drawing bits in `options`
/// and its cursor in the script's `code`.
///
/// @param table registered status labels in script order
/// @param kind the order's kind
/// @return the label; a kind past the registered labels ends the program
[[nodiscard]] const StatusLabel& sim_named_record_at(const StatusTable& table, uint8_t kind);

/// Looks up the action shown on a unit card in the current language.
///
/// @param unit inspected unit or null
/// @param queue match owning the unit's orders
/// @param table registered status labels in script order
/// @param language current battle messages
/// @return the current order's caption, or the ready caption without an order
[[nodiscard]] const char* text_lookup_indexed_string(
    const KingdomsUnit* unit,
    const sim::orders::OrderQueueEnv& queue,
    const StatusTable& table,
    const data::languages::TranslationTable& language
) noexcept;

/// The unnamed ready label, followed by ground, air and common orders.
extern const std::array<StatusLabel, ready_label_count> ready_labels;
extern const std::array<StatusLabel, ground_label_count> ground_labels;
extern const std::array<StatusLabel, air_label_count> air_labels;
extern const std::array<StatusLabel, order_label_count> order_labels;

/// Appends a block and orders all live labels by name without regard to case.
/// A block exceeding the four blocks' joint capacity ends the program.
///
/// @param[in,out] table live labels and count
/// @param block resolved labels to add
void console_insert_status_labels(StatusTable& table, std::span<const StatusLabel> block);

/// Drops all live labels while retaining their storage.
///
/// @param[in,out] table labels to clear
void console_clear_status_labels(StatusTable& table);

/// Directives recognized by the computer player before the match commands open.
inline constexpr std::array profile_names{"plan", "weight", "limit"};
inline constexpr uint32_t profile_class = 8;

/// The profile reader supplies these three token-line handlers. Each takes
/// the parsed line and returns no result. All three must be bound.
struct ProfileDirectives {
    oa::ui::services::CommandHandler plan{};
    oa::ui::services::CommandHandler weight{};
    oa::ui::services::CommandHandler limit{};
};

/// Enables weight and limit updates for the matching plan.
///
/// @param[out] match the profile reader's full match word
void core_set_quality_match_flag(uint32_t& match);

/// Registers plan, weight and limit under the profile command mask.
/// A missing handler or a full command table ends the program.
///
/// @param[in,out] commands named commands of the current session
/// @param handlers the profile reader's three handlers
void core_add_debug_vars(oa::ui::services::CommandTable& commands, ProfileDirectives handlers);

/// Registers the ready, ground, aircraft and order labels, sorting after
/// each block, then installs the profile directives.
///
/// @param[in,out] table empty status table for this session
/// @param[in,out] commands named commands of the current session
/// @param handlers the profile reader's three handlers
void core_register_status_labels(
    StatusTable& table, oa::ui::services::CommandTable& commands, ProfileDirectives handlers
);

/// Names the routines of the console that have no body yet.
///
/// @return names awaiting implementation
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

/// Prints `not implemented:` and the routine name, then ends the program.
///
/// @param name the routine that has no body yet
[[noreturn]] void not_implemented(std::string_view name) noexcept;

} // namespace oa::kingdoms::ui::console
