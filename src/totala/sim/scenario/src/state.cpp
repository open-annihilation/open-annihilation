// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/scenario/state.hpp"

#include "totala_rules.hpp"

#include <cstdint>

namespace oa::sim::scenario {
const char* definition_error_text(DefinitionError error) noexcept {
    switch (error) {
    case DefinitionError::none:
        return "no error";
    case DefinitionError::type_name_too_long:
        return "scenario unit type exceeds the 32-byte name field";
    case DefinitionError::group_full:
        return "scenario handler array capacity exceeded";
    case DefinitionError::missing_unit_type:
        return "scenario condition requires alphabetic unit type";
    case DefinitionError::missing_comma:
        return "scenario condition missing comma";
    case DefinitionError::missing_integer:
        return "scenario condition missing integer";
    case DefinitionError::integer_out_of_range:
        return "scenario integer outside signed 32-bit range";
    case DefinitionError::embedded_nul:
        return "embedded NUL in scenario definition";
    }
    return "unknown scenario definition error";
}

const Descriptor* descriptor(Kind kind) noexcept {
    const auto i = static_cast<std::size_t>(kind);
    return i < kind_count ? &oa::sim::victory::descriptors[i] : nullptr;
}

std::optional<Condition> build_unit_type_condition(std::string_view type) {
    return oa::sim::victory::named_type_condition<TotalaBind>(Kind::build_unit_type, type);
}

std::optional<Condition>
move_unit_to_radius_condition(std::string_view type, int32_t x, int32_t z, int32_t radius) {
    return oa::sim::victory::move_to_radius_condition<TotalaBind>(type, x, z, radius);
}

std::optional<Condition>
unit_type_passes_condition(Kind kind, std::string_view type, int32_t line) {
    return oa::sim::victory::pass_line_condition<TotalaBind>(kind, type, line);
}

std::optional<Condition> kill_all_of_type_condition(std::string_view type) {
    return oa::sim::victory::named_type_condition<TotalaBind>(Kind::kill_all_of_type, type);
}

std::optional<Condition> all_units_killed_of_type_condition(std::string_view type) {
    return oa::sim::victory::named_type_condition<TotalaBind>(Kind::all_units_killed_of_type, type);
}

void construct(Controller& c) {
    c = Controller{};
}

void destroy(Controller& c) {
    for (auto& condition : c.victory)
        condition.reset();
    for (auto& condition : c.defeat)
        condition.reset();
    c.victory_count = 0;
    c.defeat_count = 0;
    c.registration_complete = false;
}

void disable(Controller& c) {
    c.enabled = 0;
}

DefinitionError register_conditions(Controller& c, DefinitionHost& h) {
    struct Host {
        DefinitionHost& inner;

        int32_t integer(std::string_view key, int32_t fallback) {
            return inner.integer(key, fallback);
        }

        auto text(std::string_view key) { return inner.text(key); }
    } host{h};

    const auto& kinds = oa::sim::victory::descriptors;
    return oa::sim::victory::register_conditions<TotalaBind>(
        c, host, kinds.data(), kinds.size(), true, true
    );
}

bool condition_count_valid(int32_t count) noexcept {
    return count >= 0 && count <= static_cast<int32_t>(handler_capacity);
}

void notify_unit_created(Controller& c, UnitHandle) {
    (void)visit_conditions(c, [](Condition&) {});
}
} // namespace oa::sim::scenario
