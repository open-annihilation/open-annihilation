// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Sound table cleanup, warnings, weighted choices and interface channel lifetimes.
#include "oa/kingdoms/audio/sound.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <bit>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::audio::sound;
namespace defs = oa::kingdoms::data::defs_sounds;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/audio/sound/tests/cases/channels_test.txt"
};

enum AlarmBuffer : int8_t { alarm_clock };

struct AlarmCase {
    int32_t unused{};
    uint32_t clock_ticks{};
    uint32_t clock_high{};
    uint32_t frequency_slot{};
    uint32_t counter_slot{};
    int32_t deadline{};
    bool deadline_written{};
    int32_t deadline_after{};
    /// Index into alarm_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AlarmCalled : uint8_t { alarm_calls_frequency, alarm_calls_counter, alarm_calls_play };

inline const auto& alarm_cases = reference_file.cases<AlarmCase, 7>("alarm");
inline const auto& alarm_calls = reference_file.calls<AlarmCalled, 4, 20>("alarm");

enum CategoryBuffer : int8_t { category_names, category_table };

struct CategoryCase {
    oa::test::Ref key{};
    oa::test::Ref table_first{};
    oa::test::Ref table_second{};
    int32_t stored{};
    int32_t count{};
    oa::test::Ref classes{};
    bool stored_written{};
    int32_t stored_after{};
};

inline const auto& category_cases = reference_file.cases<CategoryCase, 4>("category");

enum FreeHandlesBuffer : int8_t { free_handles_game };

struct FreeHandlesCase {
    const char* name{};
    int32_t game_count{};
    uint32_t game_slots[4]{};
    oa::test::Ref match_ref{};
    /// Index into free_handles_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into free_handles_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FreeHandlesCalled : uint8_t { free_handles_calls_free };

inline const auto& free_handles_cases = reference_file.cases<FreeHandlesCase, 6>("free_handles");
inline const auto& free_handles_changes = reference_file.changes<8>("free_handles");
inline const auto& free_handles_calls =
    reference_file.calls<FreeHandlesCalled, 1, 9>("free_handles");

enum StopAllBuffer : int8_t { stop_all_game };

struct StopAllCase {
    uint32_t game_device{};
    oa::test::Ref match_ref{};
    uint8_t failed{};
    /// Index into stop_all_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum StopAllCalled : uint8_t { stop_all_calls_stop };

inline const auto& stop_all_cases = reference_file.cases<StopAllCase, 3>("stop_all");
inline const auto& stop_all_calls = reference_file.calls<StopAllCalled, 1, 1>("stop_all");

enum UnitAlertBuffer : int8_t {
    unit_alert_unit,
    unit_alert_definition,
    unit_alert_side,
    unit_alert_clock
};

struct UnitAlertCase {
    oa::test::Ref actor{};
    oa::test::Ref unit_definition{};
    oa::test::Ref definition_side{};
    /// Bit pattern.
    uint32_t side_delay{};
    uint8_t side_initial{};
    uint32_t clock_ticks{};
    uint32_t clock_high{};
    uint32_t frequency_slot{};
    uint32_t counter_slot{};
    int32_t deadline{};
    bool deadline_written{};
    int32_t deadline_after{};
    /// Index into unit_alert_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum UnitAlertCalled : uint8_t {
    unit_alert_calls_frequency,
    unit_alert_calls_counter,
    unit_alert_calls_play
};

inline const auto& unit_alert_cases = reference_file.cases<UnitAlertCase, 7>("unit_alert");
inline const auto& unit_alert_calls = reference_file.calls<UnitAlertCalled, 4, 19>("unit_alert");

enum WeightedBuffer : int8_t {
    weighted_classes,
    weighted_names,
    weighted_pools,
    weighted_weights,
    weighted_choices,
    weighted_thread
};

struct WeightedCase {
    int32_t group{};
    oa::test::Ref event{};
    int32_t priority{};
    int32_t volume{};
    int32_t classes_count{};
    oa::test::Ref classes_pools{};
    int32_t pools_count{};
    oa::test::Ref pools_first_name{};
    /// Bit pattern.
    uint32_t weights_first{};
    /// Bit pattern.
    uint32_t weights_second{};
    oa::test::Ref choices_lazy{};
    uint32_t choices_index{};
    uint32_t thread_seed{};
    oa::test::Ref bank{};
    /// Index into weighted_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into weighted_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WeightedCalled : uint8_t {
    weighted_calls_runtime,
    weighted_calls_resolve,
    weighted_calls_release,
    weighted_calls_play
};

inline const auto& weighted_cases = reference_file.cases<WeightedCase, 13>("weighted");
inline const auto& weighted_changes = reference_file.changes<46>("weighted");
inline const auto& weighted_calls = reference_file.calls<WeightedCalled, 4, 26>("weighted");

template <class Case, class Change, size_t N>
auto changes(const Case& c, const Change (&rows)[N]) {
    return std::span<const Change>(rows).subspan(c.first_change, c.change_count);
}

template <class Case, class Call, size_t N>
auto calls(const Case& c, const Call (&rows)[N]) {
    return std::span<const Call>(rows).subspan(c.first_call, c.call_count);
}

// Apply the changed bytes to a copy of the input, leaving every other byte intact.
template <class T, class Changes>
void apply_changes(T& expected, Changes rows, int buffer) {
    auto bytes = std::as_writable_bytes(std::span<T>(&expected, 1));
    for (const auto& change : rows) {
        if (change.buffer == buffer) {
            OA_CHECK(change.offset < bytes.size());
            if (change.offset < bytes.size())
                bytes[change.offset] = std::byte{change.value};
        }
    }
}

struct Device {
    std::vector<uint32_t> freed;
    std::vector<uint32_t> stopped;
    std::vector<std::string> keys;
    std::vector<std::array<int64_t, 4>> sounds;
    std::vector<std::string> registered;
    KingdomsGame* shrink{};
    KingdomsUnitDef definition{};
    KingdomsSide side{};
    int lookups{};
    uint32_t index{81};
    defs::SoundChoice* deferred{};

    SoundHooks services() {
        SoundHooks h{};
        h.context = this;
        h.free_sample = [](void* p, uint32_t sample) {
            auto& d = *static_cast<Device*>(p);
            d.freed.push_back(sample);
            if (d.shrink)
                d.shrink->sound_count = 1;
        };
        h.stop = [](void* p, uint32_t device) {
            static_cast<Device*>(p)->stopped.push_back(device);
        };
        h.definition = [](void* p, uint32_t def) -> const KingdomsUnitDef& {
            OA_CHECK(def == 11);
            auto& d = *static_cast<Device*>(p);
            ++d.lookups;
            return d.definition;
        };
        h.side = [](void* p, uint32_t side) -> const KingdomsSide& {
            OA_CHECK(side == 15);
            auto& d = *static_cast<Device*>(p);
            ++d.lookups;
            return d.side;
        };
        h.named = [](void* p, const char* key, int32_t priority, uint8_t repeat, int32_t volume) {
            auto& d = *static_cast<Device*>(p);
            d.keys.emplace_back(key);
            d.sounds.push_back({0, priority, repeat, volume});
        };
        h.register_file = [](void* p, const char* file) {
            auto& d = *static_cast<Device*>(p);
            d.registered.emplace_back(file);
            return d.index;
        };
        h.world = [](
                      void* p, uint32_t index, int32_t priority, uint8_t repeat, int32_t volume
                  ) -> int32_t {
            auto& d = *static_cast<Device*>(p);
            if (!d.registered.empty()) {
                OA_CHECK(d.deferred->deferred_name == nullptr);
                OA_CHECK(d.deferred->sound_id == index);
            }
            d.sounds.push_back({index, priority, repeat, volume});
            return 1;
        };
        return h;
    }
};

void test_handles() {
    for (const auto& c : free_handles_cases) {
        auto game = std::make_unique<KingdomsGame>();
        game->sound_count = c.game_count;
        for (size_t i = 0; i < 4; ++i)
            game->sound_handle[i] = c.game_slots[i];
        auto expected = std::make_unique<KingdomsGame>(*game);
        apply_changes(*expected, changes(c, free_handles_changes), free_handles_game);
        Device d;
        if (std::string_view(c.name) == "shrink during release")
            d.shrink = game.get();
        audio_free_sound_handles(*game, d.services());
        OA_CHECK(std::memcmp(game.get(), expected.get(), sizeof(*game)) == 0);
        std::vector<uint32_t> wanted;
        for (const auto& call : calls(c, free_handles_calls))
            wanted.push_back(static_cast<uint32_t>(call.arguments[0].offset));
        OA_CHECK(d.freed == wanted);
    }
    for (const auto& c : stop_all_cases) {
        Device d;
        auto game = std::make_unique<KingdomsGame>();
        game->mission_object = c.game_device;
        audio_stop_all_samples(*game, {c.failed}, d.services());
        std::vector<uint32_t> wanted;
        for (const auto& call : calls(c, stop_all_calls))
            wanted.push_back(static_cast<uint32_t>(call.arguments[0].offset));
        OA_CHECK(d.stopped == wanted);
    }
}

template <class Case>
double seconds(const Case& c) {
    const uint64_t ticks = (uint64_t{c.clock_high} << 32) | c.clock_ticks;
    return static_cast<double>(ticks) / 10000.0;
}

template <class Case, class Calls>
void check_alert(const Device& d, const Case& c, int32_t deadline, Calls trace, const char* key) {
    OA_CHECK(deadline == (c.deadline_written ? c.deadline_after : c.deadline));
    OA_CHECK(trace.size() >= 2);
    OA_CHECK(trace[0].result.offset == 1 && trace[1].result.offset == 1);
    OA_CHECK(d.keys.size() == trace.size() - 2);
    OA_CHECK(d.sounds.size() == trace.size() - 2);
    if (trace.size() == 3 && !d.sounds.empty()) {
        OA_CHECK(d.keys.front() == key);
        for (size_t i = 1; i < 4; ++i)
            OA_CHECK(d.sounds.front()[i] == trace[2].arguments[i].offset);
    }
}

void test_alerts() {
    for (const auto& c : alarm_cases) {
        Device d;
        int32_t deadline = c.deadline;
        audio_alarm_monitor(seconds(c), deadline, d.services());
        check_alert(d, c, deadline, calls(c, alarm_calls), "AlarmMon");
    }
    for (const auto& c : unit_alert_cases) {
        Device d;
        KingdomsUnit unit{};
        unit.def = 11;
        d.definition.side = 15;
        d.side.underattack_delay = std::bit_cast<float>(c.side_delay);
        d.side.underattack_sound[0] = static_cast<char>(c.side_initial);
        int32_t deadline = c.deadline;
        audio_play_unit_sound(unit, seconds(c), deadline, d.services());
        OA_CHECK(d.lookups == (c.side_initial == 0 || c.deadline_written ? 2 : 0));
        check_alert(d, c, deadline, calls(c, unit_alert_calls), d.side.underattack_sound);
    }
}

void test_categories() {
    char names[] = "Wind\0RAIN\0rAiN\0x\0wind";
    for (const auto& c : category_cases) {
        defs::SoundClass classes[2]{};
        classes[0].name = names + c.table_first.offset;
        classes[1].name = names + c.table_second.offset;
        int32_t selected = c.stored;
        audio_store_sound_category(
            {classes, c.count},
            c.key.buffer == category_names ? names + c.key.offset : nullptr,
            selected
        );
        OA_CHECK(selected == c.stored_after);
    }
}

void test_weighted() {
    char names[] = "Wind\0Rain\0rain\0Horn";
    for (const auto& c : weighted_cases) {
        Device d;
        if (c.thread_seed == 5500)
            d.index = 0;
        defs::SoundChoice choices[] = {
            {std::bit_cast<float>(c.weights_first), 11, nullptr},
            {std::bit_cast<float>(c.weights_first), 71, nullptr},
            {std::bit_cast<float>(c.weights_second), c.choices_index, nullptr}
        };
        d.deferred = &choices[2];
        if (c.choices_lazy.buffer == weighted_names) {
            choices[2].deferred_name = static_cast<char*>(std::malloc(5));
            std::memcpy(choices[2].deferred_name, names + c.choices_lazy.offset, 5);
        }
        defs::SoundPool pools[] = {
            {names + c.pools_first_name.offset, 1, 1.0f, choices},
            {names + 5, c.pools_count, static_cast<float>(c.pools_count), choices + 1}
        };
        defs::SoundClass classes[] = {
            {nullptr, c.classes_count, pools}, {nullptr, c.classes_count, pools}
        };
        defs::SoundClassTable table{classes, 2};
        uint32_t seed = c.thread_seed;
        float weights[3]{-1.0f, -1.0f, -1.0f};
        audio_play_weighted_category_sound(
            table,
            c.group,
            c.event.buffer == weighted_names ? names + c.event.offset : nullptr,
            c.priority,
            c.volume,
            seed,
            std::span<float>(weights, 2),
            d.services()
        );
        if (c.call_count > 0) {
            OA_CHECK(weights[0] == std::bit_cast<float>(c.weights_first));
            if (c.event.offset == 5 && c.pools_first_name.offset == 0 && c.pools_count == 2)
                OA_CHECK(weights[1] == std::bit_cast<float>(c.weights_second));
            else
                OA_CHECK(weights[1] == -1.0f);
        }
        OA_CHECK(weights[2] == -1.0f);
        std::array<uint32_t, 6> thread{};
        thread.back() = c.thread_seed;
        apply_changes(thread, changes(c, weighted_changes), weighted_thread);
        OA_CHECK(seed == thread.back());
        std::array<uint32_t, 6> slots{0, 11, 0, 71, 0, c.choices_index};
        apply_changes(slots, changes(c, weighted_changes), weighted_choices);
        for (size_t i = 0; i < 3; ++i)
            OA_CHECK(choices[i].sound_id == slots[i * 2 + 1]);
        bool released = false;
        std::vector<std::array<int64_t, 4>> expected;
        std::vector<std::string> registered;
        for (const auto& call : calls(c, weighted_calls)) {
            const auto& a = call.arguments;
            switch (call.called) {
            case weighted_calls_runtime:
                OA_CHECK(seed != c.thread_seed);
                break;
            case weighted_calls_resolve:
                OA_CHECK(a[0].offset == 0 && call.result.offset == d.index);
                registered.emplace_back(names + a[1].offset);
                break;
            case weighted_calls_release:
                OA_CHECK(a[0].offset == c.choices_lazy.offset);
                released = true;
                break;
            case weighted_calls_play:
                expected.push_back({a[0].offset, a[1].offset, a[2].offset, a[3].offset});
                break;
            }
        }
        OA_CHECK(d.sounds == expected);
        OA_CHECK(d.registered == registered);
        OA_CHECK((choices[2].deferred_name == nullptr) == (released || c.choices_lazy.buffer < 0));
        if (choices[2].deferred_name)
            OA_CHECK(std::strcmp(choices[2].deferred_name, "Horn") == 0);
        std::free(choices[2].deferred_name);
    }
}

void test_storage_limits() {
    Device d;
    auto game = std::make_unique<KingdomsGame>();
    game->sound_count = 1025;
    oa::test::expect_abort([&] { audio_free_sound_handles(*game, d.services()); });
    defs::SoundClass groups[2]{};
    defs::SoundClassTable table{groups, 1};
    uint32_t seed = 1;
    oa::test::expect_abort([&] {
        audio_play_weighted_category_sound(table, 1, nullptr, 4, 127, seed, {}, d.services());
    });
    defs::SoundPool pool{};
    pool.count = 1;
    groups[0].pools = &pool;
    groups[0].pool_count = 1;
    oa::test::expect_abort([&] {
        audio_play_weighted_category_sound(table, 0, nullptr, 4, 127, seed, {}, d.services());
    });
}

} // namespace

int main() {
    test_storage_limits();
    test_handles();
    test_alerts();
    test_categories();
    test_weighted();
    return oa::test::check_exit_status();
}
