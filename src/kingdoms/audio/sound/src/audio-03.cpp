// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Match sound pools, timed warnings and the interface's named sound channels.
#include "oa/kingdoms/audio/sound.hpp"

#include "oa/base/game_math.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/sim/core/phases.hpp"

#include <cstdlib>
#include <cstring>
#include <istream>
#include <ostream>

namespace oa::kingdoms::audio::sound {
namespace {

constexpr int32_t no_sound = -1;
constexpr int32_t alert_priority = 7;
constexpr int32_t alert_volume = 127;
constexpr double milliseconds_per_second = 1000.0;
constexpr uint32_t alarm_interval_ms = 15000;
constexpr int32_t channel_level = 85;
constexpr int32_t channel_priority = 4;
constexpr int32_t channel_pan = 64;
constexpr oa_ref32 prefix_slot = 1;
constexpr oa_ref32 first_name = 2;
constexpr int32_t sound_version = 1;
constexpr int32_t name_capacity = 256;

/// Requires a service on the path that uses it.
template <class Fn>
Fn* required(Fn* service, const char* name) {
    if (!service)
        not_implemented(name);
    return service;
}

/// Checks both signed bounds before reading the count.
bool occupied(const KingdomsSoundHandler& handler, int32_t slot) {
    return slot >= 0 && slot < OA_KINGDOMS_SOUND_CHANNELS && handler.channels[slot].use_count != 0;
}

/// Adds one use with 32-bit wraparound.
void add_use(KingdomsSoundChannel& channel) {
    channel.use_count = static_cast<int32_t>(static_cast<uint32_t>(channel.use_count) + 1u);
}

} // namespace

void audio_free_sound_handles(KingdomsGame& game, const SoundHooks& hooks) {
    for (int32_t i = 0; i < game.sound_count; ++i) {
        if (i >= OA_KINGDOMS_SOUND_SLOT_COUNT)
            not_implemented("sound handle count");
        required(hooks.free_sample, "audio_free_sample_record")(
            hooks.context, game.sound_handle[i]
        );
    }
    game.sound_count = 0;
}

void audio_stop_all_samples(
    const KingdomsGame& game, const PlaybackState& state, const SoundHooks& hooks
) {
    if (state.sound_failed == 0)
        required(hooks.stop, "stop all samples")(hooks.context, game.mission_object);
}

void audio_store_sound_category(
    const data::defs_sounds::SoundClassTable& table, const char* name, int32_t& category
) {
    category = name ? data::defs_sounds::find_class(&table, name) : no_sound;
}

void audio_play_unit_sound(
    const KingdomsUnit& unit, double seconds, int32_t& deadline, const SoundHooks& hooks
) {
    const int32_t now = base::game_math::truncate_low32(seconds * milliseconds_per_second);
    if (now < deadline)
        return;
    const auto& def = required(hooks.definition, "alert definition")(hooks.context, unit.def);
    const auto& side = required(hooks.side, "alert side")(hooks.context, def.side);
    if (side.underattack_sound[0] == '\0')
        return;
    required(hooks.named, "audio_play_named_sound")(
        hooks.context, side.underattack_sound, alert_priority, play_once, alert_volume
    );
    const double delay = static_cast<double>(side.underattack_delay) * milliseconds_per_second;
    deadline = base::game_math::truncate_low32(delay + now);
}

void audio_alarm_monitor(double seconds, int32_t& deadline, const SoundHooks& hooks) {
    const int32_t now = base::game_math::truncate_low32(seconds * milliseconds_per_second);
    if (now < deadline)
        return;
    required(hooks.named, "audio_play_named_sound")(
        hooks.context, "AlarmMon", alert_priority, play_once, alert_volume
    );
    deadline = static_cast<int32_t>(static_cast<uint32_t>(now) + alarm_interval_ms);
}

void audio_play_weighted_category_sound(
    data::defs_sounds::SoundClassTable& table,
    int32_t category,
    const char* event,
    int32_t priority,
    int32_t volume,
    uint32_t& random_state,
    std::span<float> weights,
    const SoundHooks& hooks
) {
    if (category == no_sound)
        return;
    if (category < 0 || category >= table.count)
        not_implemented("sound category index");
    const auto& group = table.classes[category];
    if (!group.pools)
        return;
    int32_t selected = 0;
    if (event) {
        for (int32_t i = 0; i < group.pool_count; ++i) {
            if (std::strcmp(event, group.pools[i].name) == 0) {
                selected = i;
                break;
            }
        }
    }
    const auto& pool = group.pools[selected];
    if (pool.count == 0)
        return;
    if (static_cast<size_t>(pool.count) > weights.size())
        not_implemented("sound pool weights");
    for (int32_t i = 0; i < pool.count; ++i)
        weights[static_cast<size_t>(i)] = pool.choices[i].weight;
    const int32_t pick = sim::core::phases::sim_pick_by_weight(
        {pool.count, pool.weight_total}, weights.data(), random_state
    );
    auto& choice = pool.choices[pick];
    if (choice.deferred_name) {
        choice.sound_id = required(hooks.register_file, "register sound file")(
            hooks.context, choice.deferred_name
        );
        std::free(choice.deferred_name);
        choice.deferred_name = nullptr;
    }
    required(hooks.world, "audio_play_world_sound")(
        hooks.context, choice.sound_id, priority, play_once, volume
    );
}

KingdomsSoundHandler& SoundHandler::construct(oa_ref32 calls) {
    record.loader = 0;
    record.calls = calls;
    record.prefix = prefix_slot;
    names[prefix_slot].clear();
    oa_ref32 next = first_name;
    for (auto& channel : record.channels) {
        channel.name = next++;
        names[channel.name].clear();
        channel.use_count = 0;
        channel.loaded = 0;
    }
    return record;
}

void SoundHandler::destroy(oa_ref32 base_calls) {
    for (auto& channel : record.channels) {
        if (channel.use_count != 0 && record.loader != 0)
            required(hooks.unload, "unload channel")(hooks.context, record.loader, channel.loaded);
        std::string{}.swap(names[channel.name]);
        channel.name = 0;
    }
    std::string{}.swap(names[record.prefix]);
    record.calls = base_calls;
}

int32_t SoundHandler::find_or_claim_channel(const char* name) {
    for (int32_t i = 0; i < OA_KINGDOMS_SOUND_CHANNELS; ++i) {
        auto& channel = record.channels[i];
        if (formats::tdf::compare_nocase(names[channel.name].c_str(), name) == 0) {
            add_use(channel);
            return i;
        }
    }
    for (int32_t i = 0; i < OA_KINGDOMS_SOUND_CHANNELS; ++i) {
        auto& channel = record.channels[i];
        if (channel.use_count != 0)
            continue;
        channel.loaded = 0;
        if (record.loader != 0) {
            const std::string path = names[record.prefix] + name;
            channel.loaded =
                required(hooks.load, "load channel")(hooks.context, record.loader, path.c_str());
        }
        names[channel.name] = name;
        add_use(channel);
        return i;
    }
    return no_sound;
}

void SoundHandler::release_channel(int32_t slot) {
    if (!occupied(record, slot))
        return;
    auto& channel = record.channels[slot];
    channel.use_count = static_cast<int32_t>(static_cast<uint32_t>(channel.use_count) - 1u);
    if (channel.use_count != 0)
        return;
    std::string{}.swap(names[channel.name]);
    if (record.loader != 0)
        required(hooks.unload, "unload channel")(hooks.context, record.loader, channel.loaded);
    channel.loaded = 0;
}

void SoundHandler::retain(int32_t slot) {
    if (occupied(record, slot))
        add_use(record.channels[slot]);
}

int32_t SoundHandler::load_from_stream(std::istream& input) {
    int32_t version{};
    int32_t length{};
    if (!(input >> version >> length) || length < 0 || length >= name_capacity) {
        input.setstate(std::ios::failbit);
        return no_sound;
    }
    input.ignore(INT32_MAX, ' ');
    char name[name_capacity];
    if (!input.read(name, length))
        return no_sound;
    name[length] = '\0';
    return name[0] == '\0' ? no_sound : find_or_claim_channel(name);
}

void SoundHandler::write(std::ostream& output, int32_t slot) const {
    output << sound_version << ' ';
    if (occupied(record, slot)) {
        const auto& name = names[record.channels[slot].name];
        output << name.size() << ' ' << name << ' ';
    } else {
        output << 0 << ' ';
    }
    output.put('\n');
    output.flush();
}

void SoundHandler::play(int32_t slot) const {
    if (occupied(record, slot) && record.loader != 0)
        required(hooks.play, "play channel")(
            hooks.context,
            record.loader,
            record.channels[slot].loaded,
            channel_level,
            channel_priority,
            channel_pan,
            play_once
        );
}

} // namespace oa::kingdoms::audio::sound
