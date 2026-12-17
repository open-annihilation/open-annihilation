// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A unit under attack plays its side's sound once the deadline has passed.
#include "oa/kingdoms/audio/sound.hpp"
#include "oa/kingdoms/data/defs_sides.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::audio::sound;
namespace sides = oa::kingdoms::data::defs_sides;

// Reference cases, generated: set zyjtnnpqmt, 4 cases. Do not edit by hand.
enum SideAlertBuffer : int8_t {
    side_alert_unit,
    side_alert_definition,
    side_alert_side,
    side_alert_clock
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SideAlertRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SideAlertCase {
    const char* name{};
    SideAlertRef actor{};
    SideAlertRef unit_definition{};
    SideAlertRef definition_side{};
    /// Bit pattern.
    uint32_t side_delay{};
    uint8_t side_sound[32]{};
    uint32_t clock_ticks{};
    uint32_t clock_high{};
    uint32_t frequency_slot{};
    uint32_t counter_slot{};
    int32_t deadline{};
    bool deadline_written{};
    int32_t deadline_after{};
    /// Index into side_alert_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SideAlertCase side_alert_cases[] = {
    {"before the deadline",
     {side_alert_unit, 0},
     {side_alert_definition, 0},
     {side_alert_side, 0},
     0x41f00000u,
     {65u, 108u, 97u, 114u, 109u, 65u, 114u, 97u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,  0u,   0u,   0u,  0u,   0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     100000u,
     0u,
     196864u,
     197120u,
     10001,
     false,
     0,
     0,
     2},
    {"installed alarm",
     {side_alert_unit, 0},
     {side_alert_definition, 0},
     {side_alert_side, 0},
     0x41f00000u,
     {65u, 108u, 97u, 114u, 109u, 65u, 114u, 97u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,  0u,   0u,   0u,  0u,   0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     100000u,
     0u,
     196864u,
     197120u,
     0,
     true,
     40000,
     2,
     3},
    {"empty name",
     {side_alert_unit, 0},
     {side_alert_definition, 0},
     {side_alert_side, 0},
     0x41f00000u,
     {0u, 65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u,  0u,  0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     100000u,
     0u,
     196864u,
     197120u,
     0,
     false,
     0,
     5,
     2},
    {"other name",
     {side_alert_unit, 0},
     {side_alert_definition, 0},
     {side_alert_side, 0},
     0x41f00000u,
     {77u, 101u, 115u, 115u, 97u, 103u, 101u, 65u, 114u, 114u, 105u, 118u, 101u, 100u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,  0u,   0u,   0u,  0u,   0u,   0u,   0u,   0u,   0u,   0u, 0u},
     100000u,
     0u,
     196864u,
     197120u,
     0,
     true,
     40000,
     7,
     3},
};

enum SideAlertCalled : uint8_t {
    side_alert_calls_frequency,
    side_alert_calls_counter,
    side_alert_calls_play
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SideAlertCall {
    SideAlertCalled called{};
    uint8_t argument_count{};
    SideAlertRef arguments[4]{};
    SideAlertRef result{};
};

inline constexpr SideAlertCall side_alert_calls[] = {
    {side_alert_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {side_alert_calls_counter, 1, {{-2, 0}}, {-1, 1}},
    {side_alert_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {side_alert_calls_counter, 1, {{-2, 0}}, {-1, 1}},
    {side_alert_calls_play, 4, {{side_alert_side, 132}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {side_alert_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {side_alert_calls_counter, 1, {{-2, 0}}, {-1, 1}},
    {side_alert_calls_frequency, 1, {{-2, 0}}, {-1, 1}},
    {side_alert_calls_counter, 1, {{-2, 0}}, {-1, 1}},
    {side_alert_calls_play, 4, {{side_alert_side, 132}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
};
// End of reference cases zyjtnnpqmt.

template <class Case, class Call, size_t N>
auto calls(const Case& one, const Call (&rows)[N]) {
    return std::span<const Call>(rows).subspan(one.first_call, one.call_count);
}

// The recorded clock is a counter divided by the fixed rate those cases used.
template <class Case>
double seconds(const Case& one) {
    const uint64_t ticks = (uint64_t{one.clock_high} << 32) | one.clock_ticks;
    return static_cast<double>(ticks) / 10000.0;
}

struct Alert {
    KingdomsUnitDef definition{};
    KingdomsSide side{};
    int lookups{};
    oa_ref32 def_ref{11};
    oa_ref32 side_ref{15};
    std::vector<std::string> keys;
    std::vector<std::array<int64_t, 3>> sounds;

    SoundHooks services() {
        SoundHooks hooks{};
        hooks.context = this;
        hooks.definition = [](void* owner, oa_ref32 def) -> const KingdomsUnitDef& {
            auto& alert = *static_cast<Alert*>(owner);
            OA_CHECK(def == alert.def_ref);
            ++alert.lookups;
            return alert.definition;
        };
        hooks.side = [](void* owner, oa_ref32 side) -> const KingdomsSide& {
            auto& alert = *static_cast<Alert*>(owner);
            OA_CHECK(side == alert.side_ref);
            ++alert.lookups;
            return alert.side;
        };
        hooks.named =
            [](void* owner, const char* key, int32_t priority, uint8_t repeat, int32_t volume) {
                auto& alert = *static_cast<Alert*>(owner);
                alert.keys.emplace_back(key ? key : "");
                alert.sounds.push_back({priority, repeat, volume});
            };
        return hooks;
    }
};

void check_played(const Alert& alert, const SideAlertCase& one) {
    int played = 0;
    for (const auto& call : calls(one, side_alert_calls)) {
        if (call.called != side_alert_calls_play)
            continue;
        OA_CHECK(played < static_cast<int>(alert.keys.size()));
        if (played < static_cast<int>(alert.keys.size())) {
            char expected[33]{};
            for (size_t index = 0; index < sizeof one.side_sound; ++index)
                expected[index] = static_cast<char>(one.side_sound[index]);
            OA_CHECK(alert.keys[static_cast<size_t>(played)] == expected);
            OA_CHECK(alert.sounds[static_cast<size_t>(played)][0] == call.arguments[1].offset);
            OA_CHECK(alert.sounds[static_cast<size_t>(played)][1] == call.arguments[2].offset);
            OA_CHECK(alert.sounds[static_cast<size_t>(played)][2] == call.arguments[3].offset);
        }
        ++played;
    }
    OA_CHECK(static_cast<int>(alert.keys.size()) == played);
    OA_CHECK(alert.sounds.size() == alert.keys.size());
}

void test_side_alerts() {
    for (const auto& one : side_alert_cases) {
        Alert alert;
        KingdomsUnit unit{};
        unit.def = alert.def_ref;
        alert.definition.side = alert.side_ref;
        alert.side.underattack_delay = std::bit_cast<float>(one.side_delay);
        for (size_t index = 0; index < sizeof one.side_sound; ++index)
            alert.side.underattack_sound[index] = static_cast<char>(one.side_sound[index]);
        int32_t deadline = one.deadline;
        audio_play_unit_sound(unit, seconds(one), deadline, alert.services());
        // Played cases move the deadline to the recorded instant. Others leave it.
        OA_CHECK(deadline == (one.deadline_written ? one.deadline_after : one.deadline));
        const bool reached = one.deadline_written || one.side_sound[0] == 0;
        OA_CHECK(alert.lookups == (reached ? 2 : 0));
        check_played(alert, one);
    }
}

bool ends_with(const std::filesystem::path& path, const char* name) {
    const std::string file = path.filename().string();
    const std::string wanted(name);
    if (file.size() != wanted.size())
        return false;
    for (std::size_t index = 0; index < file.size(); ++index) {
        const char left = file[index] >= 'A' && file[index] <= 'Z'
                              ? static_cast<char>(file[index] - 'A' + 'a')
                              : file[index];
        const char right = wanted[index] >= 'A' && wanted[index] <= 'Z'
                               ? static_cast<char>(wanted[index] - 'A' + 'a')
                               : wanted[index];
        if (left != right)
            return false;
    }
    return true;
}

const SideAlertCase* installed_case() {
    const SideAlertCase* found = nullptr;
    for (const auto& one : side_alert_cases) {
        if (std::string_view(one.name) == "installed alarm")
            found = &one;
    }
    OA_CHECK(found != nullptr);
    return found;
}

void test_installed_sides() {
    const SideAlertCase* recorded = installed_case();
    if (!recorded)
        return;
    const auto folder =
        oa::test::require_kingdoms_game_directory("the installed under-attack sounds");
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());
    const oa::AssetData file = store.read("gamedata/sidedata.tdf");
    OA_CHECK(file.archived);
    OA_CHECK(ends_with(file.source, "IPData.hpi"));

    sides::SideTable table;
    OA_CHECK(
        sides::load_text(
            reinterpret_cast<const char*>(file.bytes.data()),
            static_cast<uint32_t>(file.bytes.size()),
            &table,
            nullptr
        )
    );
    OA_CHECK(table.count == 8);
    char expected[sizeof recorded->side_sound]{};
    for (size_t index = 0; index < sizeof expected; ++index)
        expected[index] = static_cast<char>(recorded->side_sound[index]);
    for (int32_t index = 0; index < table.count; ++index) {
        const KingdomsSide& side = table.sides[index];
        OA_CHECK(sizeof side.underattack_sound == sizeof expected);
        OA_CHECK(std::memcmp(side.underattack_sound, expected, sizeof expected) == 0);
        OA_CHECK(std::bit_cast<uint32_t>(side.underattack_delay) == recorded->side_delay);
    }
}

} // namespace

int main(int argc, char** argv) {
    test_side_alerts();
    if (oa::test::game_data_requested(argc, argv))
        test_installed_sides();
    return oa::test::check_exit_status();
}
