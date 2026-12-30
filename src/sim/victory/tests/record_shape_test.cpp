// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The shared checks take the record and the condition table as parameters.
// This shape is not either game's: the fields sit in another order, with an
// extra tag, and the table uses other account names and other kind numbers.
#include "oa/sim/scenario/conditions.hpp"
#include "oa/sim/scenario/outcome.hpp"
#include "oa/sim/victory/apply.hpp"
#include "oa/sim/victory/bind.hpp"

#include "oa/test/check.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <limits>
#include <optional>
#include <string_view>

namespace {

using oa::sim::victory::AccountRow;
using oa::sim::victory::BindError;

struct Shape {
    int32_t tag{};
    int32_t satisfied{};
    int32_t celebrated{};
    int32_t pad{};
    char type_name[32]{};
    uint16_t type_index{};
    int32_t units_counted{};
    int32_t kills_left{};
    int32_t line{};
    uint32_t deadline{};

    struct Point {
        int32_t x{};
        int32_t y{};
        int32_t z{};
    } point{};

    int32_t radius{};
    int kind{};
};

struct ToyUnit {
    int32_t tag{};
    uint8_t owner_index{};
    uint16_t type_index{};
    float build_remaining{};
    int16_t cell_x{};
    int16_t cell_z{};
    bool mobile{};
    bool selectable{};
    bool commander{};
    bool allowed{true};
    const char* name{};
};

struct ToyWorld {
    ToyUnit units[4]{};
    int count{};
    uint8_t scanned_player{};
};

struct ToyHost {
    int cues{};
    void* context{this};

    static void cue(void* pointer) { static_cast<ToyHost*>(pointer)->cues += 1; }

    void (*victory_cue)(void*){&ToyHost::cue};
    bool (*has_movement)(void*, const ToyUnit&){};
};

struct ToyRules {
    static constexpr int32_t counted_limit = 0;
    static constexpr int32_t pass_reach = 2;
    static constexpr uint8_t enemy_player = 7;
    static constexpr uint8_t local_player = 3;

    static uint8_t owner(const ToyUnit& unit) { return unit.owner_index; }

    static uint16_t type_index(const ToyUnit& unit) { return unit.type_index; }

    static float build_remaining(const ToyUnit& unit) { return unit.build_remaining; }

    static int16_t cell_x(const ToyUnit& unit) { return unit.cell_x; }

    static int16_t cell_z(const ToyUnit& unit) { return unit.cell_z; }

    static bool mobile(const ToyHost&, const ToyUnit& unit) { return unit.mobile; }

    static bool selectable(const ToyWorld&, const ToyUnit& unit) { return unit.selectable; }

    static bool named(const ToyWorld&, const ToyUnit& unit, const char* name) {
        return unit.name != nullptr && name != nullptr && std::strcmp(unit.name, name) == 0;
    }

    static bool side_commander(const ToyWorld&, const ToyUnit& unit) { return unit.commander; }

    static uint16_t lookup_type(const ToyWorld&, const char*) { return 9; }

    static void resolve_type(Shape& condition, const ToyWorld& world) {
        condition.units_counted = 0;
        condition.type_index = lookup_type(world, condition.type_name);
    }

    template <typename Matcher>
    static void scan(ToyWorld& world, uint8_t player, Matcher&& matcher) {
        world.scanned_player = player;
        for (int i = 0; i < world.count; ++i)
            if (world.units[i].type_index != 0 && !matcher(world.units[i]))
                return;
    }
};

constexpr bool admit(const ToyUnit& unit) {
    return unit.allowed;
}

void check_counts_and_line() {
    OA_CHECK(ToyRules::local_player == 3);
    const int32_t lowest = static_cast<int32_t>(0x80000000u);
    OA_CHECK(oa::sim::victory::cell_on_line(0, lowest, 2));
    OA_CHECK(oa::sim::victory::cell_on_line(5, 3, 2));
    OA_CHECK(!oa::sim::victory::cell_on_line(5, 2, 2));

    ToyHost host;
    ToyWorld world;
    world.count = 1;
    world.units[0].type_index = 1;
    world.units[0].owner_index = 7;
    world.units[0].mobile = true;
    Shape condition{};
    oa::sim::victory::kill_all_mobile<ToyRules>(condition, world, world.units[0], host);
    OA_CHECK(condition.satisfied == 0);
    OA_CHECK(condition.units_counted == 1);
    OA_CHECK(world.scanned_player == 7);

    world.count = 0;
    ToyUnit destroyed{};
    destroyed.owner_index = 7;
    destroyed.mobile = true;
    destroyed.type_index = 1;
    Shape empty{};
    oa::sim::victory::kill_all_mobile<ToyRules>(empty, world, destroyed, host);
    OA_CHECK(empty.satisfied == 1);
    OA_CHECK(empty.celebrated == 1);
    OA_CHECK(host.cues == 1);

    Shape negative{};
    negative.type_index = 4;
    ToyUnit partial{};
    partial.type_index = 4;
    partial.build_remaining = -1.0F;
    OA_CHECK(oa::sim::victory::finished_unit<ToyRules>(negative, partial, host, admit));
    OA_CHECK(negative.satisfied == 0);

    Shape refused{};
    refused.type_index = 4;
    ToyUnit blocked{};
    blocked.type_index = 4;
    blocked.build_remaining = 0.0F;
    blocked.allowed = false;
    OA_CHECK(oa::sim::victory::finished_unit<ToyRules>(refused, blocked, host, admit));
    OA_CHECK(refused.satisfied == 0);

    Shape built{};
    built.type_index = 4;
    ToyUnit nan_unit{};
    nan_unit.type_index = 4;
    nan_unit.build_remaining = std::numeric_limits<float>::quiet_NaN();
    OA_CHECK(!oa::sim::victory::finished_unit<ToyRules>(built, nan_unit, host, admit));
    OA_CHECK(built.satisfied == 1);

    Shape counted{};
    counted.type_index = 4;
    ToyUnit skipped{};
    skipped.type_index = 4;
    skipped.allowed = false;
    OA_CHECK(oa::sim::victory::count_type_match<ToyRules>(counted, skipped, 0, admit));
    OA_CHECK(counted.units_counted == 0);
    ToyUnit matched{};
    matched.type_index = 4;
    OA_CHECK(!oa::sim::victory::count_type_match<ToyRules>(counted, matched, 0, admit));
    OA_CHECK(counted.units_counted == 1);

    Shape line{};
    line.line = lowest;
    ToyUnit standing{};
    standing.type_index = 1;
    OA_CHECK(!oa::sim::victory::unit_on_line<ToyRules>(
        line, world, static_cast<int16_t>(0), standing, host, admit
    ));
    OA_CHECK(line.satisfied == 1);

    Shape gated{};
    gated.line = 10;
    ToyUnit on_line{};
    on_line.type_index = 1;
    OA_CHECK(
        oa::sim::victory::unit_on_line<ToyRules>(
            gated, world, static_cast<int16_t>(10), on_line, host, [](const ToyUnit&) {
                return false;
            }
        )
    );
    OA_CHECK(gated.satisfied == 0);

    Shape done{};
    done.type_index = 4;
    ToyUnit complete{};
    complete.type_index = 4;
    complete.build_remaining = 0.0F;
    OA_CHECK(!oa::sim::victory::finished_unit<ToyRules>(done, complete, host, admit));
    OA_CHECK(done.satisfied == 1);

    Shape building{};
    building.type_index = 4;
    ToyUnit half{};
    half.type_index = 4;
    half.build_remaining = 1.0F;
    OA_CHECK(oa::sim::victory::finished_unit<ToyRules>(building, half, host, admit));
    OA_CHECK(building.satisfied == 0);

    // A line at the low end of a 32-bit cell and the cell one past it: swapping the
    // two arguments truncates the line into the cell and the unit would count.
    Shape aside{};
    aside.line = lowest;
    ToyUnit beside{};
    beside.type_index = 1;
    OA_CHECK(
        oa::sim::victory::unit_on_line<ToyRules>(
            aside, world, static_cast<int16_t>(1), beside, host, admit
        )
    );
    OA_CHECK(aside.satisfied == 0);

    Shape origin{};
    OA_CHECK(!oa::sim::victory::satisfy_on_line(origin, static_cast<int16_t>(0), 2));
    OA_CHECK(origin.satisfied == 1);
    Shape overflow_line{};
    overflow_line.line = lowest;
    OA_CHECK(oa::sim::victory::satisfy_on_line(overflow_line, static_cast<int16_t>(1), 2));
    OA_CHECK(overflow_line.satisfied == 0);

    OA_CHECK(!oa::sim::scenario::cell_on_line(1, lowest));
    OA_CHECK(oa::sim::scenario::cell_on_line(0, 0));
    oa::sim::scenario::Condition far{};
    far.line = lowest;
    OA_CHECK(oa::sim::scenario::any_unit_passes_x_unit(far, 1));
    OA_CHECK(far.satisfied == 0);
    oa::sim::scenario::Condition near{};
    OA_CHECK(!oa::sim::scenario::any_unit_passes_x_unit(near, 0));
    OA_CHECK(near.satisfied == 1);
    oa::Unit walked{};
    walked.cell_z = 1;
    oa::sim::scenario::Condition far_row{};
    far_row.line = lowest;
    OA_CHECK(oa::sim::scenario::any_unit_passes_z_unit(far_row, walked));
    OA_CHECK(far_row.satisfied == 0);
    walked.cell_z = 0;
    oa::sim::scenario::Condition near_row{};
    OA_CHECK(!oa::sim::scenario::any_unit_passes_z_unit(near_row, walked));
    OA_CHECK(near_row.satisfied == 1);
}

struct End {
    uint32_t enabled{1};
    int arm{};
};

void check_end() {
    End end;
    const auto campaign = [](End& controller) {
        controller.arm = 4;
        return true;
    };
    const auto offline = [](End& controller) {
        controller.arm = 5;
        return false;
    };
    const auto multiplayer = [](End& controller) {
        controller.arm = 9;
        return true;
    };
    OA_CHECK(oa::sim::victory::end_check(end, 1, true, 4, 5, 9, campaign, offline, multiplayer));
    OA_CHECK(end.arm == 0);
    end.enabled = 0;
    OA_CHECK(!oa::sim::victory::end_check(end, 9, true, 4, 5, 9, campaign, offline, multiplayer));
    OA_CHECK(end.arm == 0);
    end.enabled = 1;
    OA_CHECK(oa::sim::victory::end_check(end, 9, false, 4, 5, 9, campaign, offline, multiplayer));
    OA_CHECK(end.arm == 9);
    OA_CHECK(!oa::sim::victory::end_check(end, 1, false, 4, 5, 9, campaign, offline, multiplayer));
}

struct Field {
    const char* name{};
    int32_t value{};
    bool set{};
};

struct Bank {
    const char* account{};
    Field fields[8]{};
    int count{};
};

void open_account(Bank* bank, const char* name) {
    bank->account = name;
}

void store_int(Bank* bank, const char* name, int32_t value) {
    for (int i = 0; i < bank->count; ++i) {
        if (std::strcmp(bank->fields[i].name, name) == 0) {
            bank->fields[i].value = value;
            bank->fields[i].set = true;
            return;
        }
    }
    bank->fields[bank->count++] = Field{name, value, true};
}

int32_t fetch_int(Bank* bank, const char* name, int32_t fallback) {
    for (int i = 0; i < bank->count; ++i)
        if (bank->fields[i].set && std::strcmp(bank->fields[i].name, name) == 0)
            return bank->fields[i].value;
    return fallback;
}

bool has_field(const Bank& bank, const char* name) {
    for (int i = 0; i < bank.count; ++i)
        if (std::strcmp(bank.fields[i].name, name) == 0)
            return true;
    return false;
}

void check_accounts() {
    using Row = AccountRow<Shape, int>;
    const Row rows[] = {
        {1, "Hold", "Left", &Shape::kills_left},
        {2, "Sweep", nullptr, nullptr},
    };
    Shape held{};
    held.kind = 1;
    held.kills_left = 4;
    held.satisfied = 1;
    held.celebrated = 0;
    Bank bank;
    oa::sim::victory::save_condition(held, rows, 2, &bank, open_account, store_int);
    OA_CHECK(std::strcmp(bank.account, "Hold") == 0);
    OA_CHECK(fetch_int(&bank, "Left", -1) == 4);
    OA_CHECK(fetch_int(&bank, "Satisfied", -1) == 1);
    OA_CHECK(!has_field(bank, "NumUnits"));

    Bank bare;
    Shape sweep{};
    sweep.kind = 2;
    sweep.satisfied = 1;
    sweep.celebrated = 1;
    oa::sim::victory::save_condition(sweep, rows, 2, &bare, open_account, store_int);
    OA_CHECK(std::strcmp(bare.account, "Sweep") == 0);
    OA_CHECK(!has_field(bare, "Left"));
    OA_CHECK(!has_field(bare, "NumUnits"));
    OA_CHECK(fetch_int(&bare, "Celebrated", -1) == 1);

    Shape loaded{};
    loaded.kind = 1;
    loaded.kills_left = 99;
    loaded.satisfied = 99;
    Bank empty;
    oa::sim::victory::load_condition(loaded, rows, 2, &empty, open_account, fetch_int);
    OA_CHECK(loaded.kills_left == 0);
    OA_CHECK(loaded.satisfied == 0);
    OA_CHECK(loaded.celebrated == 0);
}

struct Box {
    std::array<std::optional<Shape>, 4> victory{};
    std::array<std::optional<Shape>, 4> defeat{};
    int32_t victory_count{};
    int32_t defeat_count{};
    bool registration_complete{};
};

struct Key {
    int kind{};
    int group{};
    std::string_view key{};
};

struct TextRow {
    const char* key{};
    const char* text{};
    std::size_t length{};
    bool has_text{};
    bool has_number{};
    int32_t number{};
};

struct Header {
    TextRow rows[8]{};
    int count{};

    int32_t integer(std::string_view key, int32_t fallback) const {
        for (int i = 0; i < count; ++i)
            if (key == rows[i].key && rows[i].has_number)
                return rows[i].number;
        return fallback;
    }

    std::optional<std::string_view> text(std::string_view key) const {
        for (int i = 0; i < count; ++i) {
            if (key == rows[i].key && rows[i].has_text) {
                const std::size_t length =
                    rows[i].length != 0 ? rows[i].length : std::strlen(rows[i].text);
                return std::string_view(rows[i].text, length);
            }
        }
        return std::nullopt;
    }
};

struct BindRules {
    using Condition = Shape;
    static constexpr int victory = 0;
    static constexpr int defeat = 1;
    static constexpr int empty_victory = 7;
    static constexpr int empty_defeat = 8;
    static constexpr int build_unit_type = 20;
    static constexpr int kill_all_of_type = 21;
    static constexpr int all_units_killed_of_type = 22;
    static constexpr int capture_unit_type = 23;
    static constexpr int kill_unit_type = 2;
    static constexpr int unit_type_killed = 24;
    static constexpr int move_unit_to_radius = 3;
    static constexpr int unit_type_passes_x = 5;
    static constexpr int unit_type_passes_z = 25;
    static constexpr int victory_timer = 4;
    static constexpr int death_timer = 26;
    static constexpr int any_unit_passes_x = 27;
    static constexpr int any_unit_passes_z = 28;
    static constexpr uint32_t ticks_per_second = 10;
    static constexpr unsigned line_shift = 4;
    static constexpr unsigned position_shift = 4;
    static constexpr unsigned radius_shift = 8;
    static constexpr int32_t unplaced_height = 0;
    static constexpr bool letters_only = false;
    static constexpr bool stop_on_bad_text = false;
    static constexpr std::size_t name_capacity = 32;
};

struct StrictRules : BindRules {
    static constexpr bool letters_only = true;
    static constexpr bool stop_on_bad_text = true;
};

void check_binding() {
    const Key keys[] = {
        {BindRules::kill_unit_type, BindRules::victory, "KillCount"},
        {BindRules::move_unit_to_radius, BindRules::victory, "Move"},
        {BindRules::victory_timer, BindRules::defeat, "Timer"},
        {BindRules::unit_type_passes_x, BindRules::victory, "Pass"},
    };
    Header header;
    header.rows[0] = {"KillCount", "arm_1,2", 0, true, false, 0};
    header.rows[1] = {"Move", "ARM,2,3,4", 0, true, false, 0};
    header.rows[2] = {"Timer", nullptr, 0, false, true, 3};
    header.rows[3] = {"Pass", "ANYTYPE,32", 0, true, false, 0};
    header.count = 4;
    Box box;
    const BindError bound =
        oa::sim::victory::register_conditions<BindRules>(box, header, keys, 4, false, false);
    OA_CHECK(bound == BindError::none);
    OA_CHECK(box.registration_complete);
    OA_CHECK(box.victory_count == 3);
    OA_CHECK(box.defeat_count == 1);
    OA_CHECK(box.victory[0]->kills_left == 2);
    OA_CHECK(std::strcmp(box.victory[0]->type_name, "arm_1") == 0);
    OA_CHECK(box.victory[1]->point.x == (2 << 4));
    OA_CHECK(box.victory[1]->point.z == (3 << 4));
    OA_CHECK(box.victory[1]->point.y == 0);
    OA_CHECK(box.victory[1]->radius == (4 << 8));
    OA_CHECK(box.defeat[0]->deadline == 30);
    OA_CHECK(box.victory[2]->type_name[0] == '\0');
    OA_CHECK(box.victory[2]->line == 2);

    Header bad;
    bad.rows[0] = {"KillCount", "arm_1,2", 0, true, false, 0};
    bad.count = 1;
    Box rejected;
    const Key one[] = {{BindRules::kill_unit_type, BindRules::victory, "KillCount"}};
    const BindError error =
        oa::sim::victory::register_conditions<StrictRules>(rejected, bad, one, 1, true, true);
    OA_CHECK(error == BindError::missing_comma);
    OA_CHECK(!rejected.registration_complete);
    OA_CHECK(rejected.victory_count == 0);

    Header skip;
    skip.rows[0] = {"KillCount", "9", 0, true, false, 0};
    skip.rows[1] = {"Flag", nullptr, 0, false, true, 1};
    skip.count = 2;
    const Key pair[] = {
        {BindRules::kill_unit_type, BindRules::victory, "KillCount"},
        {6, BindRules::victory, "Flag"},
    };
    Box kept;
    OA_CHECK(
        oa::sim::victory::register_conditions<BindRules>(kept, skip, pair, 2, false, false) ==
        BindError::none
    );
    OA_CHECK(kept.registration_complete);
    OA_CHECK(kept.victory_count == 1);
    OA_CHECK(kept.defeat_count == 0);
    OA_CHECK(kept.victory[0]->kind == 6);

    Header none;
    Box filled;
    OA_CHECK(
        oa::sim::victory::register_conditions<StrictRules>(filled, none, one, 0, true, true) ==
        BindError::none
    );
    OA_CHECK(filled.victory_count == 1);
    OA_CHECK(filled.defeat_count == 1);
    OA_CHECK(filled.victory[0]->kind == BindRules::empty_victory);
    OA_CHECK(filled.defeat[0]->kind == BindRules::empty_defeat);

    Box campaign_only;
    OA_CHECK(
        oa::sim::victory::register_conditions<BindRules>(
            campaign_only, none, one, 0, false, true
        ) == BindError::none
    );
    OA_CHECK(campaign_only.victory_count == 0);
    OA_CHECK(campaign_only.defeat_count == 1);
    OA_CHECK(campaign_only.defeat[0]->kind == BindRules::empty_defeat);

    Header octal;
    octal.rows[0] = {"KillCount", "arm,010", 0, true, false, 0};
    octal.count = 1;
    Box octal_box;
    OA_CHECK(
        oa::sim::victory::register_conditions<BindRules>(octal_box, octal, one, 1, false, false) ==
        BindError::none
    );
    OA_CHECK(octal_box.victory[0]->kills_left == 8);

    Header widest;
    widest.rows[0] = {"KillCount", "arm,2147483647", 0, true, false, 0};
    widest.count = 1;
    Box widest_box;
    OA_CHECK(
        oa::sim::victory::register_conditions<BindRules>(
            widest_box, widest, one, 1, false, false
        ) == BindError::none
    );
    OA_CHECK(widest_box.victory[0]->kills_left == 2147483647);

    Header narrowest;
    narrowest.rows[0] = {"KillCount", "arm,-2147483648", 0, true, false, 0};
    narrowest.count = 1;
    Box narrowest_box;
    OA_CHECK(
        oa::sim::victory::register_conditions<BindRules>(
            narrowest_box, narrowest, one, 1, false, false
        ) == BindError::none
    );
    OA_CHECK(narrowest_box.victory[0]->kills_left == -2147483648);

    Header overflow;
    overflow.rows[0] = {"KillCount", "arm,2147483648", 0, true, false, 0};
    overflow.count = 1;
    Box overflow_box;
    OA_CHECK(
        oa::sim::victory::register_conditions<StrictRules>(
            overflow_box, overflow, one, 1, false, false
        ) == BindError::integer_out_of_range
    );

    const Key flags[] = {
        {6, BindRules::victory, "A"},
        {6, BindRules::victory, "B"},
        {6, BindRules::victory, "C"},
        {6, BindRules::victory, "D"},
        {6, BindRules::victory, "E"},
    };
    Header full;
    full.rows[0] = {"A", nullptr, 0, false, true, 1};
    full.rows[1] = {"B", nullptr, 0, false, true, 1};
    full.rows[2] = {"C", nullptr, 0, false, true, 1};
    full.rows[3] = {"D", nullptr, 0, false, true, 1};
    full.rows[4] = {"E", nullptr, 0, false, true, 1};
    full.count = 5;
    Box full_box;
    OA_CHECK(
        oa::sim::victory::register_conditions<BindRules>(full_box, full, flags, 5, false, false) ==
        BindError::group_full
    );
    OA_CHECK(full_box.victory_count == 4);
    OA_CHECK(!full_box.registration_complete);

    char wide_text[256];
    std::memset(wide_text, ' ', sizeof(wide_text));
    std::memcpy(wide_text, "ARM,1", 5);
    wide_text[254] = '\0';
    Header cut;
    cut.rows[0] = {"KillCount", wide_text, 255, true, false, 0};
    cut.count = 1;
    Box cut_box;
    OA_CHECK(
        oa::sim::victory::register_conditions<StrictRules>(cut_box, cut, one, 1, false, false) ==
        BindError::embedded_nul
    );
    OA_CHECK(cut_box.victory_count == 0);

    const char embedded[] = {'A', 'R', 'M', '\0', ',', '1'};
    Header nulled;
    nulled.rows[0] = {"KillCount", embedded, sizeof(embedded), true, false, 0};
    nulled.count = 1;
    Box nulled_box;
    OA_CHECK(
        oa::sim::victory::register_conditions<StrictRules>(
            nulled_box, nulled, one, 1, false, false
        ) == BindError::embedded_nul
    );
    OA_CHECK(nulled_box.victory_count == 0);

    const Key line_key[] = {{BindRules::any_unit_passes_x, BindRules::victory, "Line"}};
    Header zero_line;
    zero_line.rows[0] = {"Line", nullptr, 0, false, true, 0};
    zero_line.count = 1;
    Box zero_box;
    OA_CHECK(
        oa::sim::victory::register_conditions<BindRules>(
            zero_box, zero_line, line_key, 1, false, false
        ) == BindError::none
    );
    OA_CHECK(zero_box.victory_count == 1);
    OA_CHECK(zero_box.victory[0]->line == 0);
}

} // namespace

int main() {
    check_counts_and_line();
    check_end();
    check_accounts();
    check_binding();
    return oa::test::check_exit_status();
}
