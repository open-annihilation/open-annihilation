// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/data/defs_units/expression.hpp"

#include "oa/formats/tdf.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <cstdint>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace {
using namespace oa::kingdoms::data::defs_units;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/data/defs/units/tests/cases/expression_test.txt"};

enum MaskExpressionBuffer : int8_t { mask_expression_result_area, mask_expression_input, mask_expression_text, mask_expression_operators, mask_expression_position, mask_expression_all, mask_expression_group, mask_expression_heap };

struct MaskExpressionCase {
    oa::test::Ref result_ptr{};
    oa::test::Ref expression{};
    oa::test::Ref input_ptr{};
    uint32_t input_length{};
    uint32_t input_room{};
    uint8_t text_chars[48]{};
    uint8_t operators_chars[8]{};
    oa::test::Ref position_found{};
    oa::test::Ref position_mask{};
    uint32_t all_mask[16]{};
    uint32_t group_mask[16]{};
    oa::test::Ref ops{};
    uint32_t ops_size{};
    oa::test::Ref end{};
    oa::test::Ref result{};
    bool ops_size_written{};
    uint32_t ops_size_after{};
    /// Index into mask_expression_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into mask_expression_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MaskExpressionCalled : uint8_t { mask_expression_calls_allocate, mask_expression_calls_release, mask_expression_calls_unit, mask_expression_calls_known, mask_expression_calls_lookup, mask_expression_calls_find_all, mask_expression_calls_all_entry };
using MaskExpressionCall = oa::test::Call<MaskExpressionCalled, 3>;

inline const auto& mask_expression_cases = reference_file.cases<MaskExpressionCase, 54>("mask_expression");
inline const auto& mask_expression_changes = reference_file.changes<331>("mask_expression");
inline const auto& mask_expression_calls = reference_file.calls<MaskExpressionCalled, 3, 1246>("mask_expression");

enum CategoryKeysBuffer : int8_t { category_keys_result_area, category_keys_input, category_keys_text, category_keys_operators, category_keys_tree, category_keys_title, category_keys_all, category_keys_units, category_keys_game, category_keys_heap, category_keys_shared_text };

struct CategoryKeysCase {
    oa::test::Ref result_ptr{};
    oa::test::Ref expression{};
    oa::test::Ref input_ptr{};
    uint32_t input_length{};
    uint32_t input_room{};
    uint8_t text_chars[32]{};
    uint8_t operators_chars[8]{};
    oa::test::Ref tree_left{};
    oa::test::Ref tree_root{};
    oa::test::Ref tree_right{};
    oa::test::Ref tree_parent{};
    oa::test::Ref tree_title{};
    uint32_t tree_size{};
    oa::test::Ref tree_mask{};
    uint8_t title_chars[8]{};
    uint32_t all_mask[16]{};
    uint8_t units_name[8]{};
    uint16_t units_slot{};
    int32_t game_count{};
    oa::test::Ref game_table{};
    oa::test::Ref ops{};
    uint32_t ops_size{};
    uint32_t ops_room{};
    oa::test::Ref end{};
    oa::test::Ref nil{};
    oa::test::Ref active{};
    oa::test::Ref result{};
    bool ops_size_written{};
    uint32_t ops_size_after{};
    bool ops_room_written{};
    uint32_t ops_room_after{};
    /// Index into category_keys_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into category_keys_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CategoryKeysCalled : uint8_t { category_keys_calls_allocate, category_keys_calls_release, category_keys_calls_make_string, category_keys_calls_drop_string };

inline const auto& category_keys_cases = reference_file.cases<CategoryKeysCase, 7>("category_keys");
inline const auto& category_keys_changes = reference_file.changes<63>("category_keys");
inline const auto& category_keys_calls = reference_file.calls<CategoryKeysCalled, 1, 110>("category_keys");

// clang-format on

/// Restores the result from a zero-filled destination and every changed byte.
template <class Case, class Changes>
CategoryMask expected(const Case& c, const Changes& changes, int8_t destination) {
    OA_CHECK(c.result.buffer == destination && !c.result.offset);
    CategoryMask mask{};
    for (const auto& change : std::span{changes}.subspan(c.first_change, c.change_count)) {
        OA_CHECK(change.buffer == destination && change.offset < sizeof mask);
        if (change.offset < sizeof mask)
            reinterpret_cast<uint8_t*>(mask.data())[change.offset] = change.value;
    }
    return mask;
}

/// The two allocators own separate ranges and release every temporary.
struct Allocations {
    std::set<std::pair<int8_t, int64_t>> live;

    /// Records one distinct allocation or the release of exactly that allocation.
    template <class Call>
    void observe(const Call& call, bool allocate) {
        OA_CHECK(call.argument_count == 1);
        const auto link = allocate ? call.result : call.arguments[0];
        const auto key = std::pair{link.buffer, link.offset};
        if (allocate) {
            OA_CHECK(call.arguments[0].offset > 0 && call.arguments[0].offset <= 128);
            OA_CHECK(live.insert(key).second);
        } else {
            OA_CHECK(live.erase(key) == 1);
        }
    }
};

/// Supplies separate unit results for each operand to distinguish the operations.
struct Answers {
    const MaskExpressionCase& input;
    std::span<const MaskExpressionCall> calls;
    CategoryMask group;
    CategoryMask all;
    Allocations storage{};

    /// Consumes allocations between the name requests.
    void skip_storage() {
        while (!calls.empty()) {
            const auto& call = calls.front();
            const bool allocate = call.called == mask_expression_calls_allocate;
            if (!allocate && call.called != mask_expression_calls_release)
                return;
            storage.observe(call, allocate);
            calls = calls.subspan(1);
        }
    }

    /// Matches each request to the next call and returns the recorded answer.
    oa::test::Ref answer(MaskExpressionCalled kind) {
        skip_storage();
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return {};
        const auto& call = calls.front();
        OA_CHECK(call.called == kind && call.arguments[0].buffer == -3);
        calls = calls.subspan(1);
        return call.result;
    }

    /// Type lookup always precedes the category check.
    static uint16_t unit(void* context, std::string_view name) {
        OA_CHECK(name.empty());
        auto& self = *static_cast<Answers*>(context);
        const auto id = self.answer(mask_expression_calls_unit);
        OA_CHECK(id.buffer == -1 && id.offset >= 0 && id.offset < 512);
        return static_cast<uint16_t>(id.offset);
    }

    /// ALL uses a direct map search, other names go through a presence check.
    static const CategoryMask* category(void* context, std::string_view name) {
        auto& self = *static_cast<Answers*>(context);
        if (name == "ALL") {
            const auto found = self.answer(mask_expression_calls_find_all);
            OA_CHECK(found.buffer == mask_expression_position);
            if (self.input.position_found.buffer < 0)
                return nullptr;
            const auto entry = self.answer(mask_expression_calls_all_entry);
            OA_CHECK(entry.buffer == mask_expression_position);
            return &self.all;
        }
        OA_CHECK(name.empty());
        if (!self.answer(mask_expression_calls_known).offset)
            return nullptr;
        const auto entry = self.answer(mask_expression_calls_lookup);
        OA_CHECK(entry.buffer == mask_expression_group);
        return &self.group;
    }
};

/// Checks precedence and all lookup decisions, even for invalid syntax.
void compare(const MaskExpressionCase& c) {
    Answers answers{
        c,
        std::span{mask_expression_calls}.subspan(c.first_call, c.call_count),
        std::to_array(c.group_mask),
        std::to_array(c.all_mask)
    };
    const std::string_view text(reinterpret_cast<const char*>(c.text_chars), c.input_length);
    const auto actual =
        defs_compile_category_mask(text, {&answers, Answers::unit, Answers::category});
    OA_CHECK(actual == expected(c, mask_expression_changes, mask_expression_result_area));
    answers.skip_storage();
    OA_CHECK(answers.calls.empty() && answers.storage.live.empty());
}

/// One real type and one category. Both tables can contain an empty name.
struct Tables {
    const CategoryKeysCase& input;
    CategoryMask group;

    /// Compares against the non-sentinel unit.
    static uint16_t unit(void* context, std::string_view name) {
        const auto& c = static_cast<Tables*>(context)->input;
        const auto* key = reinterpret_cast<const char*>(c.units_name);
        return oa::formats::tdf::compare_nocase(std::string(name).c_str(), key) ? 0 : c.units_slot;
    }

    /// An absent category does not add an entry.
    static const CategoryMask* category(void* context, std::string_view name) {
        const auto& self = *static_cast<Tables*>(context);
        const auto* key = reinterpret_cast<const char*>(self.input.title_chars);
        return name == std::string_view(key, self.input.tree_size) ? &self.group : nullptr;
    }
};

/// Distinguishes a cleared operand from a lookup of the original spelling.
void compare(const CategoryKeysCase& c) {
    Tables tables{c, std::to_array(c.all_mask)};
    const std::string_view text(reinterpret_cast<const char*>(c.text_chars), c.input_length);
    const auto actual = defs_compile_category_mask(text, {&tables, Tables::unit, Tables::category});
    OA_CHECK(actual == expected(c, category_keys_changes, category_keys_result_area));
    Allocations storage;
    for (const auto& call : std::span{category_keys_calls}.subspan(c.first_call, c.call_count))
        storage.observe(
            call,
            call.called == category_keys_calls_allocate ||
                call.called == category_keys_calls_make_string
        );
    OA_CHECK(storage.live.empty());
}
} // namespace

int main() {
    for (const auto& c : mask_expression_cases)
        compare(c);
    for (const auto& c : category_keys_cases)
        compare(c);
    return oa::test::check_exit_status();
}
