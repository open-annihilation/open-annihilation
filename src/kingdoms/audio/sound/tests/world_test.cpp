// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// World sounds and match sounds requested by unit scripts.

#include "oa/kingdoms/audio/sound.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>

namespace {
using namespace oa::kingdoms::audio::sound;
using oa::audio::Mixer;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsMatchSettings;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/audio/sound/tests/cases/world_test.txt"
};

enum VoicesBuffer : int8_t { voices_mixer };

struct VoicesCase {
    const char* name{};
    oa::test::Ref device{};
    int32_t mixer_limit{};
    int32_t mixer_count{};
    int32_t result{};
};

inline const auto& voices_cases = reference_file.cases<VoicesCase, 7>("voices");

enum WorldBuffer : int8_t { world_game, world_root, world_gate };

struct WorldCase {
    int32_t index{};
    int32_t priority{};
    uint32_t repeat{};
    int32_t volume{};
    uint32_t game_device{};
    uint32_t game_first{};
    uint32_t game_sample{};
    uint32_t game_other{};
    uint32_t game_last{};
    oa::test::Ref root_gate{};
    oa::test::Ref root_settings{};
    int32_t gate_armed{};
    uint8_t gate_mark{};
    oa::test::Ref match{};
    oa::test::Ref owner{};
    uint8_t failed{};
    int32_t result{};
    /// Index into world_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WorldCalled : uint8_t { world_calls_play };

inline const auto& world_cases = reference_file.cases<WorldCase, 11>("world");
inline const auto& world_calls = reference_file.calls<WorldCalled, 6, 7>("world");

enum NamedBuffer : int8_t { named_game, named_root, named_gate, named_text };

struct NamedCase {
    oa::test::Ref key{};
    int32_t priority{};
    uint32_t repeat{};
    int32_t volume{};
    uint32_t game_device{};
    uint32_t game_first{};
    uint32_t game_sample{};
    uint32_t game_other{};
    uint32_t game_last{};
    oa::test::Ref root_gate{};
    oa::test::Ref root_settings{};
    int32_t gate_armed{};
    uint8_t gate_mark{};
    uint8_t text_key[3]{};
    oa::test::Ref match{};
    oa::test::Ref owner{};
    uint8_t failed{};
    int32_t result{};
    /// Index into named_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum NamedCalled : uint8_t { named_calls_find, named_calls_register_name, named_calls_play };

using NamedCall = oa::test::Call<NamedCalled, 6>;

inline const auto& named_cases = reference_file.cases<NamedCase, 5>("named");
inline const auto& named_calls = reference_file.calls<NamedCalled, 6, 11>("named");

enum UnitSoundBuffer : int8_t {
    unit_sound_script,
    unit_sound_link,
    unit_sound_unit,
    unit_sound_game,
    unit_sound_mixer,
    unit_sound_ids,
    unit_sound_root,
    unit_sound_gate,
    unit_sound_settings,
    unit_sound_grid,
    unit_sound_text
};

struct UnitSoundCase {
    oa::test::Ref self{};
    oa::test::Ref key{};
    uint32_t flags{};
    oa::test::Ref script_owner{};
    oa::test::Ref link_unit{};
    uint16_t unit_slot{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    uint8_t game_seat{};
    int32_t game_pitch{};
    int32_t game_rows{};
    oa::test::Ref game_ids{};
    int32_t game_used{};
    oa::test::Ref game_device{};
    uint32_t game_sample{};
    int32_t game_width{};
    int32_t game_height{};
    oa::test::Ref game_sight{};
    int32_t mixer_limit{};
    int32_t mixer_count{};
    uint16_t ids_slots[3]{};
    oa::test::Ref root_gate{};
    oa::test::Ref root_settings{};
    int32_t gate_armed{};
    uint8_t gate_mark{};
    uint16_t grid_near{};
    uint16_t grid_far{};
    uint8_t text_key[3]{};
    oa::test::Ref match{};
    oa::test::Ref owner{};
    uint8_t failed{};
    int32_t result{};
    /// Index into unit_sound_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum UnitSoundCalled : uint8_t {
    unit_sound_calls_sees,
    unit_sound_calls_find,
    unit_sound_calls_cell,
    unit_sound_calls_play
};

using UnitSoundCall = oa::test::Call<UnitSoundCalled, 6>;

inline const auto& unit_sound_cases = reference_file.cases<UnitSoundCase, 17>("unit_sound");
inline const auto& unit_sound_calls = reference_file.calls<UnitSoundCalled, 6, 39>("unit_sound");

/// Checks the requests at the registry, sight and playback boundaries.
template <class Call>
struct Requests {
    std::span<const Call> calls;
    const KingdomsGame& game;
    const KingdomsUnit* unit{};
    std::string key{};

    Call next() {
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return {};
        const Call call = calls.front();
        calls = calls.subspan(1);
        return call;
    }

    static int32_t find(void* context, const char* name) {
        auto& self = *static_cast<Requests*>(context);
        const auto call = self.next();
        OA_CHECK(call.argument_count == 1);
        OA_CHECK(self.key == name);
        if constexpr (std::is_same_v<Call, NamedCall>) {
            OA_CHECK(call.called == named_calls_find && call.arguments[0].buffer == named_text);
        } else {
            OA_CHECK(
                call.called == unit_sound_calls_find && call.arguments[0].buffer == unit_sound_text
            );
        }
        return static_cast<int32_t>(call.result.offset);
    }

    static int32_t register_name(void* context, const char* name) {
        auto& self = *static_cast<Requests*>(context);
        const auto call = self.next();
        OA_CHECK(call.called == named_calls_register_name);
        OA_CHECK(call.arguments[0].offset == 0 && call.arguments[1].buffer == named_text);
        OA_CHECK(self.key == name);
        return static_cast<int32_t>(call.result.offset);
    }

    static int32_t sees(void* context, const KingdomsPlayer& player, const KingdomsUnit& unit) {
        auto& self = *static_cast<Requests*>(context);
        const auto call = self.next();
        OA_CHECK(call.called == unit_sound_calls_sees);
        OA_CHECK(call.arguments[0].buffer == unit_sound_game);
        OA_CHECK(
            reinterpret_cast<const uint8_t*>(&player) ==
            reinterpret_cast<const uint8_t*>(&self.game) + call.arguments[0].offset
        );
        OA_CHECK(call.arguments[1].buffer == unit_sound_unit && self.unit == &unit);
        return static_cast<int32_t>(call.result.offset);
    }

    static int32_t play(
        void* context,
        uint32_t sample,
        int32_t volume,
        int32_t priority,
        int32_t pan,
        uint8_t repeat
    ) {
        auto& self = *static_cast<Requests*>(context);
        const auto call = self.next();
        OA_CHECK(call.argument_count == 6);
        if constexpr (std::is_same_v<Call, UnitSoundCall>) {
            OA_CHECK(call.called == unit_sound_calls_play);
            OA_CHECK(call.arguments[0].buffer == unit_sound_mixer);
        } else {
            OA_CHECK(call.arguments[0].offset == self.game.mission_object);
        }
        OA_CHECK(call.arguments[1].offset == sample);
        OA_CHECK(call.arguments[2].offset == volume);
        OA_CHECK(call.arguments[3].offset == static_cast<uint32_t>(priority));
        OA_CHECK(call.arguments[4].offset == pan);
        OA_CHECK(static_cast<uint8_t>(call.arguments[5].offset) == repeat);
        return static_cast<int32_t>(call.result.offset);
    }
};

/// Builds the registry and device inputs for a direct or named request.
template <class Case, class Call>
void check_world(const Case& row, const Call* calls) {
    auto game = std::make_unique<KingdomsGame>();
    game->mission_object = row.game_device;
    game->sound_handle[0] = row.game_first;
    game->sound_handle[2] = row.game_sample;
    game->sound_handle[3] = row.game_other;
    game->sound_handle[1023] = row.game_last;
    Requests<Call> requests{{calls + row.first_call, row.call_count}, *game};
    PlaybackHooks hooks{};
    hooks.context = &requests;
    hooks.play_sample = Requests<Call>::play;
    const KingdomsMatchSettings settings{};
    const SoundGate gate{row.gate_armed, row.gate_mark};
    const PlaybackState state{row.failed};
    const SoundPlayback playback{*game, settings, gate, state, {}, {}, nullptr, nullptr, hooks};
    if constexpr (std::is_same_v<Case, NamedCase>) {
        hooks.find_sound = Requests<Call>::find;
        hooks.register_sound = Requests<Call>::register_name;
        requests.key = "abc";
        const std::string key(std::begin(row.text_key), std::end(row.text_key));
        OA_CHECK(
            audio_play_named_sound(playback, key.c_str(), row.priority, row.repeat, row.volume) ==
            row.result
        );
    } else {
        OA_CHECK(
            audio_play_world_sound(playback, row.index, row.priority, row.repeat, row.volume) ==
            row.result
        );
    }
    OA_CHECK(requests.calls.empty());
}

/// Gives the real plot lookup a map ending at the requested cell.
void check_script(const UnitSoundCase& row) {
    auto game = std::make_unique<KingdomsGame>();
    game->periodic_seat = row.game_seat;
    game->players[row.game_seat].los_pitch = row.game_pitch;
    game->players[row.game_seat].los_rows = row.game_rows;
    game->hot_index = row.game_used;
    game->sound_handle[2] = row.game_sample;
    KingdomsUnit unit{};
    unit.slot_index = row.unit_slot;
    unit.pos_x = row.unit_x;
    unit.pos_y = row.unit_y;
    unit.pos_z = row.unit_z;
    Mixer mixer{};
    mixer.voice_limit = row.mixer_limit;
    mixer.voice_count = row.mixer_count;
    std::array<uint16_t, 64> grid{};
    grid[0] = row.grid_near;
    grid[9] = row.grid_far;
    std::vector<UnitSoundCall> calls;
    std::vector<oa::kingdoms::sim::map::MapPlot> plots;
    for (auto call : std::span(unit_sound_calls + row.first_call, row.call_count)) {
        if (call.called == unit_sound_calls_cell) {
            game->map_tiles_x = static_cast<int32_t>(call.arguments[0].offset + 1);
            game->map_tiles_y = static_cast<int32_t>(call.arguments[1].offset + 1);
            plots.resize(static_cast<size_t>(game->map_tiles_x * game->map_tiles_y));
        } else {
            calls.push_back(call);
        }
    }
    using ScriptRequests = Requests<UnitSoundCall>;
    ScriptRequests requests{calls, *game, &unit, "abc"};
    PlaybackHooks hooks{};
    hooks.context = &requests;
    hooks.find_sound = ScriptRequests::find;
    hooks.play_sample = ScriptRequests::play;
    const KingdomsMatchSettings settings{};
    const SoundGate gate{row.gate_armed, row.gate_mark};
    const PlaybackState state{row.failed};
    const SoundPlayback playback{
        *game,
        settings,
        gate,
        state,
        {row.game_width, row.game_height},
        plots,
        grid.data(),
        nullptr,
        hooks
    };
    const UnitSoundHooks sight{&requests, ScriptRequests::sees};
    const KingdomsUnit* source = row.script_owner.buffer == unit_sound_link ? &unit : nullptr;
    const std::string key(std::begin(row.text_key), std::end(row.text_key));
    OA_CHECK(
        audio_play_positional_sound(
            playback, source, key.c_str(), row.flags, row.ids_slots, mixer, sight
        ) == row.result
    );
    OA_CHECK(requests.calls.empty());
}

void check_boundaries() {
    Mixer mixer{};
    auto game = std::make_unique<KingdomsGame>();
    const KingdomsMatchSettings settings{};
    const SoundGate gate{1, 1};
    const PlaybackState state{};
    PlaybackHooks hooks{};
    const SoundPlayback playback{*game, settings, gate, state, {}, {}, nullptr, nullptr, hooks};
    oa::test::expect_not_implemented("audio_play_world_sound: sound table index", [&] {
        (void)audio_play_world_sound(playback, 1024, 1, 0, 54);
    });
    oa::test::expect_not_implemented("play_sample", [&] {
        (void)audio_play_world_sound(playback, 0, 1, 0, 54);
    });
    oa::test::expect_not_implemented("sound name", [&] {
        (void)audio_play_named_sound(playback, nullptr, 1, 0, 54);
    });
    oa::test::expect_not_implemented("find_sound", [&] {
        (void)audio_play_named_sound(playback, "abc", 1, 0, 54);
    });
    hooks.find_sound = [](void*, const char*) { return 65535; };
    oa::test::expect_not_implemented("register_sound", [&] {
        (void)audio_play_named_sound(playback, "abc", 1, 0, 54);
    });
    const KingdomsUnit unit{};
    oa::test::expect_not_implemented("sound unit", [&] {
        (void)audio_play_positional_sound(playback, nullptr, "abc", 0, {}, mixer, {});
    });
    game->periodic_seat = 10;
    oa::test::expect_not_implemented("unit_in_sight", [&] {
        (void)audio_play_positional_sound(playback, &unit, "abc", 0, {}, mixer, {});
    });
    game->periodic_seat = 11;
    oa::test::expect_not_implemented("periodic seat", [&] {
        (void)audio_play_positional_sound(playback, &unit, "abc", 0, {}, mixer, {});
    });
}

} // namespace

int main() {
    check_boundaries();
    auto mixer = std::make_unique<Mixer>();
    for (const auto& row : voices_cases) {
        oa::audio::mixer_set_voice_limit(*mixer, row.mixer_limit);
        mixer->voice_count = row.mixer_count;
        OA_CHECK(audio_available_voices(*mixer) == row.result);
    }
    for (const auto& row : world_cases)
        check_world(row, world_calls);
    for (const auto& row : named_cases)
        check_world(row, named_calls);
    for (const auto& row : unit_sound_cases)
        check_script(row);
    return oa::test::check_exit_status();
}
