// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/data/defs_units/categories.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <span>

namespace {
using namespace oa::kingdoms::data::defs_units;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/data/defs/units/tests/cases/categories_test.txt"};

enum ProfileMaskBuffer : int8_t { profile_mask_mask, profile_mask_text, profile_mask_single, profile_mask_group };

struct ProfileMaskCase {
    const char* name{};
    oa::test::Ref mask_ref{};
    oa::test::Ref text_ref{};
    oa::test::Ref single_ref{};
    uint32_t mask_bits[16]{};
    uint8_t text_key[4]{};
    uint32_t single_flag{};
    uint32_t group_words[16]{};
    /// Index into profile_mask_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into profile_mask_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ProfileMaskCalled : uint8_t { profile_mask_calls_unit, profile_mask_calls_category };

inline const auto& profile_mask_cases = reference_file.cases<ProfileMaskCase, 4>("profile_mask");
inline const auto& profile_mask_changes = reference_file.changes<22>("profile_mask");
inline const auto& profile_mask_calls = reference_file.calls<ProfileMaskCalled, 1, 5>("profile_mask");


enum CategoryKeyBuffer : int8_t { category_key_text, category_key_canonical, category_key_operators, category_key_heap, category_key_result_node, category_key_miss, category_key_index, category_key_existing, category_key_new_mask };

struct CategoryKeyCase {
    oa::test::Ref name_ref{};
    uint8_t text_chars[16]{};
    uint8_t operators_chars[8]{};
    oa::test::Ref result_node_mask{};
    oa::test::Ref index_node{};
    oa::test::Ref ops{};
    uint32_t ops_size{};
    oa::test::Ref end{};
    oa::test::Ref expression_end{};
    oa::test::Ref result{};
    bool ops_size_written{};
    uint32_t ops_size_after{};
    /// Index into category_key_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into category_key_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CategoryKeyCalled : uint8_t { category_key_calls_allocate, category_key_calls_release, category_key_calls_new_text, category_key_calls_free_text, category_key_calls_find, category_key_calls_insert };
using CategoryKeyCall = oa::test::Call<CategoryKeyCalled, 3>;

inline const auto& category_key_cases = reference_file.cases<CategoryKeyCase, 20>("category_key");
inline const auto& category_key_changes = reference_file.changes<138>("category_key");
inline const auto& category_key_calls = reference_file.calls<CategoryKeyCalled, 3, 324>("category_key");

enum CategoryMemberBuffer : int8_t { category_member_cache, category_member_label, category_member_group, category_member_all };

struct CategoryMemberCase {
    oa::test::Ref object{};
    oa::test::Ref categories{};
    uint16_t cache_id{};
    uint8_t label_text[12]{};
    uint32_t group_words[16]{};
    uint32_t all_words[16]{};
    /// Index into category_member_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into category_member_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CategoryMemberCalled : uint8_t { category_member_calls_lookup };

inline const auto& category_member_cases = reference_file.cases<CategoryMemberCase, 8>("category_member");
inline const auto& category_member_changes = reference_file.changes<8>("category_member");
inline const auto& category_member_calls = reference_file.calls<CategoryMemberCalled, 1, 16>("category_member");

enum CategoryNamedBuffer : int8_t { category_named_text, category_named_operators, category_named_position, category_named_all, category_named_heap, category_named_row, category_named_root, category_named_nil, category_named_mask, category_named_found, category_named_write_pos, category_named_entry };

struct CategoryNamedCase {
    uint8_t text_chars[48]{};
    uint8_t operators_chars[8]{};
    oa::test::Ref position_found{};
    oa::test::Ref position_mask{};
    uint32_t all_mask[16]{};
    oa::test::Ref row_expression{};
    uint32_t row_length{};
    uint32_t row_room{};
    oa::test::Ref root_first{};
    oa::test::Ref root_base{};
    oa::test::Ref root_last{};
    uint8_t nil_flag{};
    oa::test::Ref found_place{};
    oa::test::Ref write_pos_place{};
    oa::test::Ref ops{};
    uint32_t ops_size{};
    oa::test::Ref end{};
    oa::test::Ref tree{};
    oa::test::Ref leaf{};
    uint32_t count{};
    oa::test::Ref begin_rows{};
    oa::test::Ref end_rows{};
    bool ops_size_written{};
    uint32_t ops_size_after{};
    bool count_written{};
    uint32_t count_after{};
    /// Index into category_named_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into category_named_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CategoryNamedCalled : uint8_t { category_named_calls_allocate, category_named_calls_release, category_named_calls_unit, category_named_calls_known, category_named_calls_find_all, category_named_calls_all_entry, category_named_calls_reset };

inline const auto& category_named_cases = reference_file.cases<CategoryNamedCase, 4>("category_named");
inline const auto& category_named_changes = reference_file.changes<151>("category_named");
inline const auto& category_named_calls = reference_file.calls<CategoryNamedCalled, 3, 52>("category_named");

enum CategoryResolveBuffer : int8_t { category_resolve_text, category_resolve_operators, category_resolve_position, category_resolve_all, category_resolve_heap, category_resolve_node, category_resolve_root, category_resolve_nil, category_resolve_mask };

struct CategoryResolveCase {
    uint8_t text_chars[48]{};
    uint8_t operators_chars[8]{};
    oa::test::Ref position_found{};
    oa::test::Ref position_mask{};
    uint32_t all_mask[16]{};
    oa::test::Ref node_left{};
    oa::test::Ref node_parent{};
    oa::test::Ref node_right{};
    oa::test::Ref node_expression{};
    uint32_t node_length{};
    uint32_t node_room{};
    oa::test::Ref node_target{};
    oa::test::Ref root_first{};
    oa::test::Ref root_base{};
    oa::test::Ref root_last{};
    uint8_t nil_flag{};
    oa::test::Ref ops{};
    uint32_t ops_size{};
    oa::test::Ref end{};
    oa::test::Ref tree{};
    oa::test::Ref leaf{};
    uint32_t count{};
    oa::test::Ref begin_rows{};
    oa::test::Ref end_rows{};
    bool ops_size_written{};
    uint32_t ops_size_after{};
    bool count_written{};
    uint32_t count_after{};
    /// Index into category_resolve_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into category_resolve_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CategoryResolveCalled : uint8_t { category_resolve_calls_allocate, category_resolve_calls_release, category_resolve_calls_unit, category_resolve_calls_known, category_resolve_calls_find_all, category_resolve_calls_all_entry, category_resolve_calls_store, category_resolve_calls_reset };
using CategoryResolveCall = oa::test::Call<CategoryResolveCalled, 4>;

inline const auto& category_resolve_cases = reference_file.cases<CategoryResolveCase, 5>("category_resolve");
inline const auto& category_resolve_changes = reference_file.changes<360>("category_resolve");
inline const auto& category_resolve_calls = reference_file.calls<CategoryResolveCalled, 4, 126>("category_resolve");

// clang-format on

void keys() {
    for (const auto& row : category_key_cases) {
        UnitCategories categories{};
        const auto calls = std::span(category_key_calls).subspan(row.first_call, row.call_count);
        const bool delayed =
            std::ranges::count(calls, category_key_calls_find, &CategoryKeyCall::called) == 2;
        std::array<char, 32> canonical{};
        for (const auto& change :
             std::span(category_key_changes).subspan(row.first_change, row.change_count)) {
            if (change.buffer == category_key_canonical)
                canonical[change.offset] = static_cast<char>(change.value);
        }
        auto& index = delayed ? categories.expressions : categories.names;
        if (row.result.buffer == category_key_existing) {
            categories.masks.emplace_back();
            categories.masks.front().fill(1);
            index.emplace(canonical.data() + 4, 1);
        }
        const auto* text = reinterpret_cast<const char*>(row.text_chars);
        OA_CHECK(category_expression(text) == delayed);
        const auto link = defs_get_category_mask(categories, text);
        UnitTable units;
        CategoryLookup lookup{units, categories};
        const auto names = lookup.names();
        const auto* named = names.category(names.context, text);
        OA_CHECK(named == (delayed ? nullptr : categories.masks.data()));
        OA_CHECK(categories.masks.size() == 1);
        OA_CHECK(index.contains(canonical.data() + 4));
        OA_CHECK(index.size() == 1 && link == 1);
        OA_CHECK(
            categories.masks.front()[0] == (row.result.buffer == category_key_existing ? 1u : 0u)
        );
    }
}

void membership() {
    for (const auto& row : category_member_cases) {
        UnitCategories categories;
        const auto* label = reinterpret_cast<const char*>(row.label_text);
        const auto group = defs_get_category_mask(categories, label);
        const auto all = defs_get_category_mask(categories, "ALL");
        std::ranges::copy(row.group_words, categories.masks[group - 1].begin());
        std::ranges::copy(row.all_words, categories.masks[all - 1].begin());
        auto expected = categories.masks;
        for (const auto& change :
             std::span(category_member_changes).subspan(row.first_change, row.change_count)) {
            auto& mask = expected[(change.buffer == category_member_group ? group : all) - 1];
            std::as_writable_bytes(std::span(mask))[change.offset] = std::byte{change.value};
        }
        LoadedUnit unit{};
        unit.def.id = row.cache_id;
        unit.assets.categories = {label, "ALL"};
        defs_load_category(categories, unit);
        OA_CHECK(row.call_count == unit.assets.categories.size());
        OA_CHECK(category_member_calls[row.first_call].result.buffer == category_member_group);
        OA_CHECK(category_member_calls[row.first_call + 1].result.buffer == category_member_all);
        OA_CHECK(categories.masks == expected);
    }
}

template <class Row, class Change>
CategoryMask recorded_mask(const Row& row, const Change& changes, int buffer) {
    CategoryMask expected{};
    auto bytes = std::as_writable_bytes(std::span(expected));
    std::ranges::fill(bytes, std::byte{0xa5});
    for (const auto& change : std::span(changes).subspan(row.first_change, row.change_count)) {
        if (change.buffer == buffer)
            bytes[change.offset] = std::byte{change.value};
    }
    return expected;
}

void named() {
    for (const auto& row : category_named_cases) {
        UnitCategories categories;
        const auto all = defs_get_category_mask(categories, "ALL");
        std::ranges::copy(row.all_mask, categories.masks[all - 1].begin());
        const auto calls = std::span(category_named_calls).subspan(row.first_call, row.call_count);
        OA_CHECK(calls.front().called == category_named_calls_find_all);
        const auto writes = std::ranges::count_if(calls, [](const auto& call) {
            return call.called == category_named_calls_all_entry &&
                   call.result.buffer == category_named_write_pos;
        });
        OA_CHECK(writes == (row.found_place.buffer == category_named_entry ? 0 : 1));
        if (row.found_place.buffer == category_named_entry) {
            const auto existing = defs_get_category_mask(categories, "GROUP");
            categories.masks[existing - 1].fill(0xa5a5a5a5u);
        }
        categories.pending.emplace_back("GROUP", reinterpret_cast<const char*>(row.text_chars));
        defs_resolve_category_masks(categories, {});
        OA_CHECK(categories.pending.empty());
        OA_CHECK(categories.names.contains("GROUP"));
        OA_CHECK(categories.masks.size() == 2);
        OA_CHECK(
            categories.masks.back() ==
            recorded_mask(row, category_named_changes, category_named_mask)
        );
    }
}

void delayed() {
    for (const auto& row : category_resolve_cases) {
        UnitCategories categories;
        const auto all = defs_get_category_mask(categories, "ALL");
        std::ranges::copy(row.all_mask, categories.masks[all - 1].begin());
        const auto link =
            defs_get_category_mask(categories, reinterpret_cast<const char*>(row.text_chars));
        categories.masks[link - 1].fill(0xa5a5a5a5u);
        const auto calls =
            std::span(category_resolve_calls).subspan(row.first_call, row.call_count);
        OA_CHECK(
            std::ranges::count(calls, category_resolve_calls_store, &CategoryResolveCall::called) ==
            row.count
        );
        OA_CHECK(calls.back().called == category_resolve_calls_reset);
        OA_CHECK(categories.expressions.size() == row.count);
        defs_resolve_category_masks(categories, {});
        OA_CHECK(row.count_written && categories.expressions.size() == row.count_after);
        OA_CHECK(
            categories.masks[link - 1] ==
            recorded_mask(row, category_resolve_changes, category_resolve_mask)
        );
    }
}

/// Checks single-type priority over a category and merging into a nonempty mask.
void profile_masks() {
    for (const auto& row : profile_mask_cases) {
        const auto calls = std::span(profile_mask_calls).subspan(row.first_call, row.call_count);
        const auto* name = reinterpret_cast<const char*>(row.text_key);
        UnitCategories table;
        const auto link = defs_get_category_mask(table, name);
        table.masks[link - 1] = std::to_array(row.group_words);
        UnitTable units;
        OA_CHECK(calls.front().called == profile_mask_calls_unit);
        if (const auto id = calls.front().result.offset) {
            units.units.resize(2);
            units.units[1].def.id = static_cast<uint16_t>(id);
            std::memcpy(units.units[1].def.unitname, name, sizeof row.text_key);
        } else {
            OA_CHECK(calls.back().called == profile_mask_calls_category);
        }
        CategoryLookup lookup{units, table};
        const auto names = lookup.names();
        OA_CHECK(names.unit(names.context, name) == calls.front().result.offset);
        auto bits = std::to_array(row.mask_bits);
        auto expected = bits;
        auto single = row.single_flag;
        for (const auto& change :
             std::span(profile_mask_changes).subspan(row.first_change, row.change_count)) {
            if (change.buffer == profile_mask_mask)
                std::as_writable_bytes(std::span(expected))[change.offset] =
                    std::byte{change.value};
            else {
                OA_CHECK(change.buffer == profile_mask_single);
                std::as_writable_bytes(std::span(&single, 1))[change.offset] =
                    std::byte{change.value};
            }
        }
        const bool single_unit = defs_or_name_into_bitset(bits, name, units, table);
        OA_CHECK(static_cast<uint32_t>(single_unit) == single);
        OA_CHECK(bits == expected);
    }
}

/// A selection holds 512 types. A type past them is left out, by name as by category.
void type_past_mask() {
    UnitTable units;
    units.units.resize(2);
    auto& unit = units.units[1];
    std::memcpy(unit.def.unitname, "A", 2);
    unit.assets.categories = {"ALL"};
    for (const uint16_t id : {uint16_t{512}, uint16_t{65535}}) {
        unit.def.id = id;
        UnitCategories table;
        defs_load_category(table, unit);
        CategoryMask bits{};
        bits.fill(4);
        const auto before = bits;
        OA_CHECK(defs_or_name_into_bitset(bits, "A", units, table));
        OA_CHECK(bits == before);
        OA_CHECK(!defs_or_name_into_bitset(bits, "ALL", units, table));
        OA_CHECK(bits == before);
    }
}

void targets() {
    UnitTable units;
    units.units.resize(2);
    auto& unit = units.units[1];
    const auto& member = category_member_cases[0];
    unit.def.id = member.cache_id;
    const auto* label = reinterpret_cast<const char*>(member.label_text);
    unit.assets.categories = {label, "ALL"};
    unit.assets.bad_primary = label;
    unit.assets.bad_secondary = "ALL";
    unit.assets.no_target = label;
    UnitCategories categories;
    bind_unit_categories(categories, units);
    OA_CHECK(!units.units[0].def.bad_target_primary);
    OA_CHECK(unit.def.bad_target_primary == unit.def.no_target);
    OA_CHECK(unit.def.bad_target_secondary == categories.names.at("ALL"));
    OA_CHECK(unit.def.bad_target_special == categories.names.at("NONE"));
    OA_CHECK(unit.def.bad_target_primary == categories.names.at("FLYING"));
}
} // namespace

int main() {
    keys();
    membership();
    named();
    delayed();
    targets();
    profile_masks();
    type_past_mask();
    return oa::test::check_exit_status();
}
