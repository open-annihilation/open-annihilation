// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Each game's registry and the records agree: every parameter, hack, value and data
// key of the registry is bound to exactly one record field; every field can
// hold every value its parameter allows; every field starts at its
// parameter's 3.1c baseline, so a default-constructed profile is 3.1c; and
// every baseline, default and preset of the registry passes the resolver's
// own checks, presets are complete and constraints hold.

#include "oa/data/mod_profile/bindings.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <cstdio>
#include <limits>
#include <map>
#include <span>
#include <string>
#include <type_traits>

namespace {

using namespace oa::data::mod_profile;
using registry::ValueSpec;
using registry::ValueType;

/// Tells whether a field of some type can hold every value a spec allows.
template <class Field>
bool fits(const ValueSpec& spec, ValueType type) {
    using namespace binding_types;
    if constexpr (std::is_same_v<Field, bool>) {
        return type == ValueType::boolean;
    } else if constexpr (std::is_same_v<Field, double>) {
        return type == ValueType::decimal;
    } else if constexpr (std::is_integral_v<Field>) {
        if (type != ValueType::integer && type != ValueType::integer_or_none)
            return false;
        const auto lowest =
            oa::formats::oamod::number_from_integer(std::numeric_limits<Field>::min());
        const auto highest = oa::formats::oamod::number_from_integer(
            static_cast<int64_t>(
                std::min<uint64_t>(std::numeric_limits<Field>::max(), uint64_t{1} << 53)
            )
        );
        return spec.has_minimum && spec.has_maximum &&
               oa::formats::oamod::compare_numbers(spec.minimum, lowest) >= 0 &&
               oa::formats::oamod::compare_numbers(spec.maximum, highest) <= 0;
    } else if constexpr (std::is_enum_v<Field>) {
        return type == ValueType::enumeration && enum_size(Field{}) == spec.value_count;
    } else if constexpr (std::is_same_v<Field, std::string>) {
        return type == ValueType::string;
    } else if constexpr (is_fixed_text<Field>::value) {
        // A character takes at most four bytes of UTF-8.
        return type == ValueType::string && spec.max_length >= 0 &&
               static_cast<size_t>(spec.max_length) * 4 <= Field{}.bytes.size();
    } else if constexpr (is_optional<Field>::value) {
        return type == ValueType::integer_or_none && fits<typename Field::value_type>(spec, type);
    } else {
        const ValueType item = type == ValueType::integer_list   ? ValueType::integer
                               : type == ValueType::decimal_list ? ValueType::decimal
                               : type == ValueType::string_list  ? ValueType::string
                                                                 : ValueType::enumeration;
        if constexpr (is_array<Field>::value) {
            return type != ValueType::enumeration_set && spec.has_length &&
                   spec.length_minimum == spec.length_maximum &&
                   spec.length_maximum == Field{}.size() &&
                   fits<typename Field::value_type>(spec, item);
        } else if constexpr (is_fixed_list<Field>::value) {
            return type != ValueType::enumeration_set && spec.has_length &&
                   spec.length_maximum <= Field{}.items.size() &&
                   fits<typename decltype(Field{}.items)::value_type>(spec, item);
        } else if constexpr (is_enum_set<Field>::value) {
            return type == ValueType::enumeration_set && Field{}.members.size() == spec.value_count;
        } else if constexpr (is_vector<Field>::value) {
            return type == ValueType::string_list;
        } else {
            return false;
        }
    }
}

/// Checks each binding and counts how often each meaning is bound.
struct Checker {
    const registry::Registry& rules;
    std::map<std::string, int> bound{};

    /// Checks a field against its spec and its baseline.
    template <class Field>
    void check(const std::string& name, const ValueSpec& spec, const Field& field) {
        ++bound[name];
        if (!fits<Field>(spec, spec.type)) {
            std::fprintf(
                stderr, "%s: the field cannot hold every value the registry allows\n", name.c_str()
            );
            OA_CHECK(!"field fits its parameter");
        }
        Field baseline{};
        if (!assign_field(spec, registry::literal_value(spec.baseline, rules), baseline) ||
            !(baseline == field)) {
            std::fprintf(stderr, "%s: the field does not start at its baseline\n", name.c_str());
            OA_CHECK(!"field starts at its baseline");
        }
    }

    template <class Field>
    void value(std::string_view id, const Field& field) {
        const auto* entry = registry::find_entry(id, rules);
        OA_CHECK(entry != nullptr);
        if (entry != nullptr)
            check(std::string{id}, entry->value, field);
    }

    void hack(std::string_view id, const bool& enabled) {
        ++bound[std::string{id} + " enabled"];
        OA_CHECK(!enabled);
    }

    template <class Field>
    void parameter(std::string_view id, std::string_view name, const Field& field) {
        const auto* entry = registry::find_entry(id, rules);
        const int index = entry != nullptr ? registry::find_parameter(*entry, name) : -1;
        OA_CHECK(index >= 0);
        if (index >= 0)
            check(
                std::string{id} + "." + std::string{name},
                registry::parameters_of(*entry)[static_cast<size_t>(index)].value,
                field
            );
    }

    void data_key(std::string_view id, const std::string& field) {
        ++bound[std::string{id}];
        OA_CHECK(field.empty());
    }
};

/// Every meaning of one game's registry was bound once, and nothing else was.
void check_bound_once(const Checker& checker) {
    size_t expected = 0;
    for (const auto& entry : checker.rules.entries) {
        std::vector<std::string> names;
        switch (entry.kind) {
        case registry::EntryKind::identity:
        case registry::EntryKind::layout:
        case registry::EntryKind::string:
        case registry::EntryKind::media:
        case registry::EntryKind::data_key:
            names.emplace_back(entry.id);
            break;
        case registry::EntryKind::hack:
            names.push_back(std::string{entry.id} + " enabled");
            [[fallthrough]];
        case registry::EntryKind::limit:
            for (const auto& parameter : registry::parameters_of(entry))
                names.push_back(std::string{entry.id} + "." + std::string{parameter.name});
            break;
        case registry::EntryKind::script_extension:
            break;
        }
        for (const std::string& name : names) {
            ++expected;
            const auto found = checker.bound.find(name);
            const int count = found == checker.bound.end() ? 0 : found->second;
            if (count != 1)
                std::fprintf(stderr, "%s is bound %d times\n", name.c_str(), count);
            OA_CHECK(count == 1);
        }
    }
    // Nothing is bound that the registry does not name.
    OA_CHECK(checker.bound.size() == expected);
}

/// The rules of 4.0BB: a patrolling builder there repairs and helps, and clears nothing, and one
/// whose site is blocked asks 30 times. The numbers of the hacks that are off are its own too.
oa::data::match_rules::MatchRules kingdoms_rules() {
    namespace rules = oa::data::match_rules;
    rules::MatchRules base{};
    auto& patrol = base.orders.con_patrol_guard_options;
    patrol.patrol_hold_position = rules::OrdersConPatrolGuardOptionsPatrolHoldPosition::assist_only;
    patrol.patrol_maneuver = rules::OrdersConPatrolGuardOptionsPatrolManeuver::assist_only;
    patrol.patrol_roam = rules::OrdersConPatrolGuardOptionsPatrolRoam::assist_only;
    base.orders.build_site_kickout.retry_limit = 30;
    base.ai.income_multipliers.production = {1.0, 1.0, 1.0};
    base.ai.builder_withhold_threshold.builders = 1500;
    base.ai.attack_wave_size.units = 1;
    base.ai.patrol_group_size.units = 1;
    base.repair.rate.mode = rules::RepairRateMode::exact_remainder;
    base.veterancy.model.damage_taken_per_level = 10;
    base.veterancy.model.damage_dealt_per_level = 10;
    base.veterancy.model.damage_taken_cap = 10;
    base.veterancy.model.damage_dealt_cap = 10;
    base.console.atm_amount.amount = 1e15;
    return base;
}

void test_bindings() {
    const ModProfile profile{};
    Checker annihilation{registry::table()};
    visit_bindings(annihilation, profile);
    check_bound_once(annihilation);
    // A Kingdoms profile that changes nothing holds 4.0BB's values.
    ResolveOptions options{};
    options.game = kingdoms_base_game_id;
    const std::string text = base_game_profile_text(kingdoms_base_game_id);
    const std::span<const uint8_t> bytes{
        reinterpret_cast<const uint8_t*>(text.data()), text.size()
    };
    const ResolveResult plain = resolve_profile(bytes, "plain", options);
    OA_CHECK(plain.resolution && plain.resolution->profile.kingdoms);
    if (!plain.resolution || !plain.resolution->profile.kingdoms)
        return;
    Checker kingdoms{registry::registry_for(kingdoms_base_game_id)};
    visit_kingdoms_bindings(kingdoms, plain.resolution->profile);
    check_bound_once(kingdoms);
    OA_CHECK(plain.resolution->profile.rules == kingdoms_rules());
    OA_CHECK(plain.resolution->profile.ui == ModProfile{}.ui);
}

void test_script_extensions() {
    // Each script extension of the registry has its value in ScriptExtension.
    size_t count = 0;
    for (const auto& entry : registry::table().entries) {
        if (entry.kind != registry::EntryKind::script_extension)
            continue;
        ++count;
        OA_CHECK(oa::data::match_rules::script_extension_ids[count] == entry.id);
    }
    OA_CHECK(count + 1 == oa::data::match_rules::script_extension_ids.size());
    OA_CHECK(count <= oa::data::match_rules::max_script_mounts);
}

/// Checks a literal against a spec.
///
/// @param spec the spec
/// @param literal the literal
/// @param where what the literal is, for a failure
/// @param table the registry that owns the literal
void check_literal(
    const ValueSpec& spec,
    uint16_t literal,
    const std::string& where,
    const registry::Registry& table
) {
    Value normal{};
    if (auto problem =
            registry::check_value(spec, registry::literal_value(literal, table), where, normal)) {
        std::fprintf(stderr, "%s: %s\n", problem->path.c_str(), problem->message.c_str());
        OA_CHECK(!"registry value passes its own check");
    }
}

void test_registry_consistency(const registry::Registry& table) {
    for (const auto& entry : table.entries) {
        const std::string id{entry.id};
        if (entry.value.baseline != registry::no_literal)
            check_literal(entry.value, entry.value.baseline, id + " baseline", table);
        const auto parameters = registry::parameters_of(entry);
        for (const auto& parameter : parameters) {
            const std::string where = id + "." + std::string{parameter.name};
            check_literal(parameter.value, parameter.value.baseline, where + " baseline", table);
            check_literal(parameter.value, parameter.default_value, where + " default", table);
            OA_CHECK(
                parameter.setting_source == registry::SettingSource::none ||
                parameter.adjustable != registry::Adjustable::fixed
            );
        }
        for (const auto& preset : registry::presets_of(entry)) {
            OA_CHECK(preset.value_count == parameters.size());
            const auto values = table.preset_values.subspan(preset.first_value, preset.value_count);
            for (const auto& value : values) {
                check_literal(
                    parameters[value.parameter].value,
                    value.literal,
                    id + " preset " + std::string{preset.name},
                    table
                );
                // The baseline preset holds exactly the baselines.
                if (preset.name == "baseline")
                    OA_CHECK(values_equal(
                        registry::literal_value(value.literal, table),
                        registry::literal_value(parameters[value.parameter].value.baseline, table)
                    ));
            }
        }
        if (entry.kind == registry::EntryKind::hack)
            OA_CHECK(!entry.summary.empty());
        else
            OA_CHECK(!entry.implemented);
    }
}

} // namespace

int main() {
    test_bindings();
    test_script_extensions();
    for (const auto& game : base_games)
        test_registry_consistency(registry::registry_for(game.id));
    return oa::test::check_exit_status();
}
