// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Lookup-table release on two record shapes. The second is longer than the
// display record's five pointers laid out together, and every pointer sits
// at a different offset. The flag word is an argument, not a field.
#include "oa/present/display.hpp"
#include "oa/present/display_tables.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <new>

namespace {

namespace tables = oa::present::display_tables;

// Reference cases, generated: set hgmvmjqxkg, 10 cases. Do not edit by hand.
enum ReleaseTablesBuffer : int8_t { release_tables_display, release_tables_profile };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReleaseTablesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReleaseTablesCase {
    const char* name{};
    ReleaseTablesRef record{};
    uint32_t display_alpha{};
    uint32_t display_shade{};
    uint32_t display_light{};
    uint32_t display_gray{};
    uint32_t display_blue{};
    uint8_t display_flags{};
    uint32_t profile_saved{};
    bool system_parameters_written{};
    uint32_t system_parameters_after{};
    /// Index into release_tables_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReleaseTablesCase release_tables_cases[] = {
    {"all five bits",
     {release_tables_display, 0},
     101u,
     102u,
     103u,
     104u,
     105u,
     31u,
     7u,
     false,
     0,
     0,
     9},
    {"no bits", {release_tables_display, 0}, 101u, 102u, 103u, 104u, 105u, 0u, 7u, false, 0, 9, 4},
    {"shade only",
     {release_tables_display, 0},
     101u,
     102u,
     103u,
     104u,
     105u,
     2u,
     7u,
     false,
     0,
     13,
     5},
    {"alpha only",
     {release_tables_display, 0},
     101u,
     102u,
     103u,
     104u,
     105u,
     1u,
     7u,
     false,
     0,
     18,
     5},
    {"light only",
     {release_tables_display, 0},
     101u,
     102u,
     103u,
     104u,
     105u,
     4u,
     7u,
     false,
     0,
     23,
     5},
    {"gray only",
     {release_tables_display, 0},
     101u,
     102u,
     103u,
     104u,
     105u,
     8u,
     7u,
     false,
     0,
     28,
     5},
    {"blue only",
     {release_tables_display, 0},
     101u,
     102u,
     103u,
     104u,
     105u,
     16u,
     7u,
     false,
     0,
     33,
     5},
    {"null slots still released",
     {release_tables_display, 0},
     0u,
     0u,
     0u,
     0u,
     0u,
     31u,
     7u,
     false,
     0,
     38,
     9},
    {"shade and blue",
     {release_tables_display, 0},
     101u,
     102u,
     103u,
     104u,
     105u,
     18u,
     7u,
     false,
     0,
     47,
     6},
    {"other low bits do not add a release",
     {release_tables_display, 0},
     101u,
     102u,
     103u,
     104u,
     105u,
     224u,
     9u,
     false,
     0,
     53,
     4},
};

enum ReleaseTablesCalled : uint8_t {
    release_tables_calls_present,
    release_tables_calls_prepare,
    release_tables_calls_search,
    release_tables_calls_shade,
    release_tables_calls_alpha,
    release_tables_calls_light,
    release_tables_calls_gray,
    release_tables_calls_blue,
    release_tables_calls_profile
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReleaseTablesCall {
    ReleaseTablesCalled called{};
    uint8_t argument_count{};
    ReleaseTablesRef arguments[4]{};
    ReleaseTablesRef result{};
};

inline constexpr ReleaseTablesCall release_tables_calls[] = {
    {release_tables_calls_present, 0, {}, {-1, 0}},
    {release_tables_calls_prepare, 0, {}, {-1, 0}},
    {release_tables_calls_search, 1, {{release_tables_display, 0}}, {-1, 0}},
    {release_tables_calls_shade, 1, {{release_tables_display, 0}}, {-1, 0}},
    {release_tables_calls_alpha, 1, {{release_tables_display, 0}}, {-1, 0}},
    {release_tables_calls_light, 1, {{release_tables_display, 0}}, {-1, 0}},
    {release_tables_calls_gray, 1, {{release_tables_display, 0}}, {-1, 0}},
    {release_tables_calls_blue, 1, {{release_tables_display, 0}}, {-1, 0}},
    {release_tables_calls_profile, 4, {{-1, 93}, {-1, 7}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {release_tables_calls_present, 0, {}, {-1, 0}},
    {release_tables_calls_prepare, 0, {}, {-1, 0}},
    {release_tables_calls_search, 1, {{release_tables_display, 0}}, {-1, 0}},
    {release_tables_calls_profile, 4, {{-1, 93}, {-1, 7}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {release_tables_calls_present, 0, {}, {-1, 0}},
    {release_tables_calls_prepare, 0, {}, {-1, 0}},
    {release_tables_calls_search, 1, {{release_tables_display, 0}}, {-1, 0}},
    {release_tables_calls_shade, 1, {{release_tables_display, 0}}, {-1, 0}},
    {release_tables_calls_profile, 4, {{-1, 93}, {-1, 7}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {release_tables_calls_present, 0, {}, {-1, 0}},
    {release_tables_calls_prepare, 0, {}, {-1, 0}},
    {release_tables_calls_search, 1, {{release_tables_display, 0}}, {-1, 0}},
    {release_tables_calls_alpha, 1, {{release_tables_display, 0}}, {-1, 0}},
    {release_tables_calls_profile, 4, {{-1, 93}, {-1, 7}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {release_tables_calls_present, 0, {}, {-1, 0}},
    {release_tables_calls_prepare, 0, {}, {-1, 0}},
    {release_tables_calls_search, 1, {{release_tables_display, 0}}, {-1, 0}},
    {release_tables_calls_light, 1, {{release_tables_display, 0}}, {-1, 0}},
    {release_tables_calls_profile, 4, {{-1, 93}, {-1, 7}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {release_tables_calls_present, 0, {}, {-1, 0}},
    {release_tables_calls_prepare, 0, {}, {-1, 0}},
    {release_tables_calls_search, 1, {{release_tables_display, 0}}, {-1, 0}},
    {release_tables_calls_gray, 1, {{release_tables_display, 0}}, {-1, 0}},
    {release_tables_calls_profile, 4, {{-1, 93}, {-1, 7}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {release_tables_calls_present, 0, {}, {-1, 0}},
    {release_tables_calls_prepare, 0, {}, {-1, 0}},
    {release_tables_calls_search, 1, {{release_tables_display, 0}}, {-1, 0}},
    {release_tables_calls_blue, 1, {{release_tables_display, 0}}, {-1, 0}},
    {release_tables_calls_profile, 4, {{-1, 93}, {-1, 7}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {release_tables_calls_present, 0, {}, {-1, 0}},
    {release_tables_calls_prepare, 0, {}, {-1, 0}},
    {release_tables_calls_search, 1, {{release_tables_display, 0}}, {-1, 0}},
    {release_tables_calls_shade, 1, {{release_tables_display, 0}}, {-1, 0}},
    {release_tables_calls_alpha, 1, {{release_tables_display, 0}}, {-1, 0}},
    {release_tables_calls_light, 1, {{release_tables_display, 0}}, {-1, 0}},
    {release_tables_calls_gray, 1, {{release_tables_display, 0}}, {-1, 0}},
    {release_tables_calls_blue, 1, {{release_tables_display, 0}}, {-1, 0}},
    {release_tables_calls_profile, 4, {{-1, 93}, {-1, 7}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {release_tables_calls_present, 0, {}, {-1, 0}},
    {release_tables_calls_prepare, 0, {}, {-1, 0}},
    {release_tables_calls_search, 1, {{release_tables_display, 0}}, {-1, 0}},
    {release_tables_calls_shade, 1, {{release_tables_display, 0}}, {-1, 0}},
    {release_tables_calls_blue, 1, {{release_tables_display, 0}}, {-1, 0}},
    {release_tables_calls_profile, 4, {{-1, 93}, {-1, 7}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {release_tables_calls_present, 0, {}, {-1, 0}},
    {release_tables_calls_prepare, 0, {}, {-1, 0}},
    {release_tables_calls_search, 1, {{release_tables_display, 0}}, {-1, 0}},
    {release_tables_calls_profile, 4, {{-1, 93}, {-1, 9}, {-1, 0}, {-1, 1}}, {-1, 0}},
};
// End of reference cases hgmvmjqxkg.

// Five pointers in release order, and nothing else.
struct TightTables {
    uint8_t* shade{};
    uint8_t* alpha{};
    uint8_t* light{};
    uint8_t* gray{};
    uint8_t* blue{};
};

// Pointers split by padding, and a flag word the release must not read.
// The memory order is not the release order.
struct WideTables {
    uint8_t lead[24]{};
    uint8_t* blue{};
    uint8_t gap_after_blue[12]{};
    uint32_t stored_flags{};
    uint8_t gap_after_flags[16]{};
    uint8_t* shade{};
    uint8_t* alpha{};
    uint8_t gap_after_alpha[40]{};
    uint8_t* gray{};
    uint8_t gap_after_gray[8]{};
    uint8_t* light{};
    uint8_t tail[32]{};
};

static_assert(sizeof(WideTables) != sizeof(TightTables));
static_assert(sizeof(WideTables) != 5 * sizeof(uint8_t*));
static_assert(offsetof(WideTables, shade) != offsetof(TightTables, shade));
static_assert(offsetof(WideTables, alpha) != offsetof(TightTables, alpha));
static_assert(offsetof(WideTables, light) != offsetof(TightTables, light));
static_assert(offsetof(WideTables, gray) != offsetof(TightTables, gray));
static_assert(offsetof(WideTables, blue) != offsetof(TightTables, blue));

struct Blocks {
    uint8_t shade{};
    uint8_t alpha{};
    uint8_t light{};
    uint8_t gray{};
    uint8_t blue{};
};

template <typename Record, std::size_t Count>
void assign(
    Record& record,
    const tables::OwnedTable<Record> (&slots)[Count],
    uint8_t* shade,
    uint8_t* alpha,
    uint8_t* light,
    uint8_t* gray,
    uint8_t* blue
) {
    record.*(slots[0].slot) = shade;
    record.*(slots[1].slot) = alpha;
    record.*(slots[2].slot) = light;
    record.*(slots[3].slot) = gray;
    record.*(slots[4].slot) = blue;
}

template <typename Record, std::size_t Count>
int release_seen(
    Record& record,
    uint32_t flags,
    const tables::OwnedTable<Record> (&slots)[Count],
    bool clear_released,
    uint8_t** seen
) {
    int count = 0;
    tables::release_owned_tables(record, flags, slots, clear_released, [&](uint8_t* slot) noexcept {
        seen[count++] = slot;
    });
    return count;
}

template <typename Record>
void check_both_flag_sets(Record& record, const tables::OwnedTable<Record> (&by_name)[5]) {
    Blocks blocks{};
    uint8_t* seen[5]{};

    // Shade, alpha, light, gray, blue. Bits 0x40, 0x20, 0x80, 0x100, 0x200.
    const tables::OwnedTable<Record> wide_bits[5] = {
        {by_name[0].slot, 0x40u},
        {by_name[1].slot, 0x20u},
        {by_name[2].slot, 0x80u},
        {by_name[3].slot, 0x100u},
        {by_name[4].slot, 0x200u},
    };
    assign(
        record, wide_bits, &blocks.shade, &blocks.alpha, &blocks.light, &blocks.gray, &blocks.blue
    );
    int count = release_seen(record, 0x3e0u, wide_bits, true, seen);
    OA_CHECK(count == 5);
    OA_CHECK(seen[0] == &blocks.shade);
    OA_CHECK(seen[1] == &blocks.alpha);
    OA_CHECK(seen[2] == &blocks.light);
    OA_CHECK(seen[3] == &blocks.gray);
    OA_CHECK(seen[4] == &blocks.blue);
    OA_CHECK(record.*(wide_bits[0].slot) == nullptr);
    OA_CHECK(record.*(wide_bits[1].slot) == nullptr);
    OA_CHECK(record.*(wide_bits[2].slot) == nullptr);
    OA_CHECK(record.*(wide_bits[3].slot) == nullptr);
    OA_CHECK(record.*(wide_bits[4].slot) == nullptr);

    // The low bit of that set alone releases shade and leaves the others.
    assign(
        record, wide_bits, &blocks.shade, &blocks.alpha, &blocks.light, &blocks.gray, &blocks.blue
    );
    count = release_seen(record, 0x40u, wide_bits, true, seen);
    OA_CHECK(count == 1);
    OA_CHECK(seen[0] == &blocks.shade);
    OA_CHECK(record.*(wide_bits[0].slot) == nullptr);
    OA_CHECK(record.*(wide_bits[1].slot) == &blocks.alpha);
    OA_CHECK(record.*(wide_bits[2].slot) == &blocks.light);
    OA_CHECK(record.*(wide_bits[3].slot) == &blocks.gray);
    OA_CHECK(record.*(wide_bits[4].slot) == &blocks.blue);

    // Bits 2, 1, 4, 8, 16, and a released slot is not cleared.
    const tables::OwnedTable<Record> narrow_bits[5] = {
        {by_name[0].slot, 2u},
        {by_name[1].slot, 1u},
        {by_name[2].slot, 4u},
        {by_name[3].slot, 8u},
        {by_name[4].slot, 16u},
    };
    assign(
        record, narrow_bits, &blocks.shade, &blocks.alpha, &blocks.light, &blocks.gray, &blocks.blue
    );
    count = release_seen(record, 31u, narrow_bits, false, seen);
    OA_CHECK(count == 5);
    OA_CHECK(seen[0] == &blocks.shade);
    OA_CHECK(seen[1] == &blocks.alpha);
    OA_CHECK(seen[2] == &blocks.light);
    OA_CHECK(seen[3] == &blocks.gray);
    OA_CHECK(seen[4] == &blocks.blue);
    OA_CHECK(record.*(narrow_bits[0].slot) == &blocks.shade);
    OA_CHECK(record.*(narrow_bits[1].slot) == &blocks.alpha);
    OA_CHECK(record.*(narrow_bits[2].slot) == &blocks.light);
    OA_CHECK(record.*(narrow_bits[3].slot) == &blocks.gray);
    OA_CHECK(record.*(narrow_bits[4].slot) == &blocks.blue);

    // A null table whose bit is set is still released. The others stay.
    assign(record, narrow_bits, &blocks.shade, nullptr, &blocks.light, &blocks.gray, &blocks.blue);
    count = release_seen(record, 1u, narrow_bits, false, seen);
    OA_CHECK(count == 1);
    OA_CHECK(seen[0] == nullptr);
    OA_CHECK(record.*(narrow_bits[0].slot) == &blocks.shade);
    OA_CHECK(record.*(narrow_bits[1].slot) == nullptr);

    // Bits of the other set release nothing from this list.
    assign(
        record, narrow_bits, &blocks.shade, &blocks.alpha, &blocks.light, &blocks.gray, &blocks.blue
    );
    count = release_seen(record, 0x3e0u, narrow_bits, true, seen);
    OA_CHECK(count == 0);
    OA_CHECK(record.*(narrow_bits[0].slot) == &blocks.shade);
    OA_CHECK(record.*(narrow_bits[4].slot) == &blocks.blue);
}

void tight_and_wide_take_the_flag_word_as_an_argument() {
    const tables::OwnedTable<TightTables> tight[5] = {
        {&TightTables::shade, 0u},
        {&TightTables::alpha, 0u},
        {&TightTables::light, 0u},
        {&TightTables::gray, 0u},
        {&TightTables::blue, 0u},
    };
    TightTables tight_record{};
    check_both_flag_sets(tight_record, tight);

    const tables::OwnedTable<WideTables> wide[5] = {
        {&WideTables::shade, 0u},
        {&WideTables::alpha, 0u},
        {&WideTables::light, 0u},
        {&WideTables::gray, 0u},
        {&WideTables::blue, 0u},
    };
    WideTables wide_record{};
    wide_record.stored_flags = 0xffffffffu;
    check_both_flag_sets(wide_record, wide);
    OA_CHECK(wide_record.stored_flags == 0xffffffffu);

    // A flag word of zero releases nothing even when the stored word is full.
    Blocks blocks{};
    wide_record.shade = &blocks.shade;
    wide_record.alpha = &blocks.alpha;
    wide_record.light = &blocks.light;
    wide_record.gray = &blocks.gray;
    wide_record.blue = &blocks.blue;
    const tables::OwnedTable<WideTables> made_up[5] = {
        {&WideTables::shade, 0x10000u},
        {&WideTables::alpha, 0x20000u},
        {&WideTables::light, 0x40000u},
        {&WideTables::gray, 0x80000u},
        {&WideTables::blue, 0x100000u},
    };
    uint8_t* seen[5]{};
    int count = release_seen(wide_record, 0u, made_up, true, seen);
    OA_CHECK(count == 0);
    OA_CHECK(wide_record.shade == &blocks.shade);
    OA_CHECK(wide_record.blue == &blocks.blue);

    count = release_seen(wide_record, 0x1f0000u, made_up, false, seen);
    OA_CHECK(count == 5);
    OA_CHECK(seen[0] == &blocks.shade);
    OA_CHECK(seen[1] == &blocks.alpha);
    OA_CHECK(seen[2] == &blocks.light);
    OA_CHECK(seen[3] == &blocks.gray);
    OA_CHECK(seen[4] == &blocks.blue);
    OA_CHECK(wide_record.shade == &blocks.shade);
    OA_CHECK(wide_record.stored_flags == 0xffffffffu);

    // One slot: the fifth of a five-slot list is not invented.
    const tables::OwnedTable<WideTables> only_gray[1] = {{&WideTables::gray, 0x80000u}};
    uint8_t* one[1]{};
    count = release_seen(wide_record, 0x1f0000u, only_gray, true, one);
    OA_CHECK(count == 1);
    OA_CHECK(one[0] == &blocks.gray);
    OA_CHECK(wide_record.gray == nullptr);
    OA_CHECK(wide_record.shade == &blocks.shade);
    OA_CHECK(wide_record.blue == &blocks.blue);
}

void display_record_releases_in_order_and_clears() {
    oa::present::DisplayContext display{};
    Blocks blocks{};
    display.shade_table = &blocks.shade;
    display.alpha_table = &blocks.alpha;
    display.light_table = &blocks.light;
    display.gray_table = &blocks.gray;
    display.blue_table = &blocks.blue;
    display.flags = 0x0001u;
    const tables::OwnedTable<oa::present::DisplayContext> slots[5] = {
        {&oa::present::DisplayContext::shade_table, 0x40u},
        {&oa::present::DisplayContext::alpha_table, 0x20u},
        {&oa::present::DisplayContext::light_table, 0x80u},
        {&oa::present::DisplayContext::gray_table, 0x100u},
        {&oa::present::DisplayContext::blue_table, 0x200u},
    };
    uint8_t* seen[5]{};
    const int count = release_seen(display, 0x3e0u, slots, true, seen);
    OA_CHECK(count == 5);
    OA_CHECK(seen[0] == &blocks.shade);
    OA_CHECK(seen[1] == &blocks.alpha);
    OA_CHECK(seen[2] == &blocks.light);
    OA_CHECK(seen[3] == &blocks.gray);
    OA_CHECK(seen[4] == &blocks.blue);
    OA_CHECK(display.shade_table == nullptr);
    OA_CHECK(display.alpha_table == nullptr);
    OA_CHECK(display.light_table == nullptr);
    OA_CHECK(display.gray_table == nullptr);
    OA_CHECK(display.blue_table == nullptr);
    OA_CHECK(display.flags == 0x0001u);
}

void shutdown_display_frees_owned_tables_and_clears_the_frame() {
    oa::present::DisplayContext display{};
    display.shade_table = new (std::nothrow) uint8_t[8]();
    display.alpha_table = new (std::nothrow) uint8_t[8]();
    display.light_table = new (std::nothrow) uint8_t[8]();
    display.gray_table = new (std::nothrow) uint8_t[8]();
    display.blue_table = new (std::nothrow) uint8_t[8]();
    OA_CHECK(display.shade_table != nullptr);
    display.flags = static_cast<uint16_t>(0x3e0u | 0x0001u);
    display.back_pixels.assign(3, 7);
    display.device_ready = 4;
    display.back_buffer.width = 9;
    oa::present::shutdown_display(display);
    OA_CHECK(display.shade_table == nullptr);
    OA_CHECK(display.alpha_table == nullptr);
    OA_CHECK(display.light_table == nullptr);
    OA_CHECK(display.gray_table == nullptr);
    OA_CHECK(display.blue_table == nullptr);
    OA_CHECK(display.flags == 0x03e1u);
    OA_CHECK(display.back_pixels.empty());
    OA_CHECK(display.device_ready == 0);
    OA_CHECK(display.back_buffer.width == 0);

    auto* shade = new (std::nothrow) uint8_t[4]();
    auto* alpha = new (std::nothrow) uint8_t[4]();
    display = oa::present::DisplayContext{};
    display.shade_table = shade;
    display.alpha_table = alpha;
    display.flags = 0x0040u;
    oa::present::shutdown_display(display);
    OA_CHECK(display.shade_table == nullptr);
    OA_CHECK(display.alpha_table == alpha);
    OA_CHECK(display.flags == 0x0040u);
    delete[] alpha;

    display = oa::present::DisplayContext{};
    display.shade_table = nullptr;
    display.flags = 0x0040u;
    oa::present::shutdown_display(display);
    OA_CHECK(display.shade_table == nullptr);
    OA_CHECK(display.flags == 0x0040u);
}

// The cases name which tables a shutdown releases, and that it writes no
// slot. The five release calls are this routine. The calls around them stay
// with the caller.
void recorded_cases_release_the_same_slots() {
    const tables::OwnedTable<TightTables> slots[5] = {
        {&TightTables::shade, 2u},
        {&TightTables::alpha, 1u},
        {&TightTables::light, 4u},
        {&TightTables::gray, 8u},
        {&TightTables::blue, 16u},
    };
    constexpr ReleaseTablesCalled order[5] = {
        release_tables_calls_shade,
        release_tables_calls_alpha,
        release_tables_calls_light,
        release_tables_calls_gray,
        release_tables_calls_blue,
    };
    for (const ReleaseTablesCase& one : release_tables_cases) {
        OA_CHECK(one.name != nullptr);
        OA_CHECK(one.name[0] != '\0');
        OA_CHECK(one.record.buffer == release_tables_display);
        OA_CHECK(one.record.offset == 0);
        OA_CHECK(!one.system_parameters_written);
        OA_CHECK(one.system_parameters_after == 0u);

        uint8_t bytes[5]{};
        const uint32_t words[5] = {
            one.display_shade,
            one.display_alpha,
            one.display_light,
            one.display_gray,
            one.display_blue,
        };
        uint8_t* pointer[5]{};
        for (int index = 0; index < 5; ++index) {
            pointer[index] = words[index] == 0u ? nullptr : &bytes[index];
        }
        TightTables record{};
        record.shade = pointer[0];
        record.alpha = pointer[1];
        record.light = pointer[2];
        record.gray = pointer[3];
        record.blue = pointer[4];
        uint8_t* seen[5]{};
        const int count = release_seen(record, one.display_flags, slots, false, seen);

        int matched = 0;
        int previous = -1;
        for (uint32_t step = 0; step < one.call_count; ++step) {
            const ReleaseTablesCall& call = release_tables_calls[one.first_call + step];
            int slot = -1;
            for (int index = 0; index < 5; ++index) {
                if (call.called == order[index]) {
                    slot = index;
                }
            }
            if (slot >= 0) {
                OA_CHECK(slot > previous);
                OA_CHECK(call.argument_count == 1u);
                OA_CHECK(call.arguments[0].buffer == release_tables_display);
                OA_CHECK(call.arguments[0].offset == 0);
                OA_CHECK(call.result.buffer == -1);
                OA_CHECK(call.result.offset == 0);
                OA_CHECK(seen[matched] == pointer[slot]);
                previous = slot;
                ++matched;
                continue;
            }
            if (call.called == release_tables_calls_present ||
                call.called == release_tables_calls_prepare) {
                OA_CHECK(call.argument_count == 0u);
            } else if (call.called == release_tables_calls_search) {
                OA_CHECK(call.argument_count == 1u);
                OA_CHECK(call.arguments[0].buffer == release_tables_display);
                OA_CHECK(call.arguments[0].offset == 0);
            } else if (call.called == release_tables_calls_profile) {
                OA_CHECK(call.argument_count == 4u);
                OA_CHECK(call.arguments[0].buffer == -1);
                OA_CHECK(call.arguments[0].offset == 93);
                OA_CHECK(call.arguments[1].buffer == -1);
                OA_CHECK(static_cast<uint32_t>(call.arguments[1].offset) == one.profile_saved);
                OA_CHECK(call.arguments[2].offset == 0);
                OA_CHECK(call.arguments[3].offset == 1);
            } else {
                OA_CHECK(false);
            }
            OA_CHECK(call.result.buffer == -1);
            OA_CHECK(call.result.offset == 0);
        }
        OA_CHECK(count == matched);
        OA_CHECK(record.shade == pointer[0]);
        OA_CHECK(record.alpha == pointer[1]);
        OA_CHECK(record.light == pointer[2]);
        OA_CHECK(record.gray == pointer[3]);
        OA_CHECK(record.blue == pointer[4]);
    }
}

} // namespace

int main() {
    recorded_cases_release_the_same_slots();
    tight_and_wide_take_the_flag_word_as_an_argument();
    display_record_releases_in_order_and_clears();
    shutdown_display_frees_owned_tables_and_clears_the_frame();
    return oa::test::check_exit_status();
}
