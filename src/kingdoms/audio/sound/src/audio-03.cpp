// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Match sound pools, timed warnings and the interface's named sound channels.
#include "oa/kingdoms/audio/sound.hpp"

#include "oa/base/game_math.hpp"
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

/// Adapts KingdomsSoundHandler to the shared named sound-channel operations.
struct SoundHandlerAccess {
    SoundHandler& owner;

    [[nodiscard]] std::size_t capacity() const noexcept { return OA_KINGDOMS_SOUND_CHANNELS; }

    [[nodiscard]] std::string& name(std::size_t slot) noexcept {
        const oa_ref32 key = owner.record.channels[slot].name;
        return owner.names[key];
    }

    [[nodiscard]] const std::string& name(std::size_t slot) const noexcept {
        const oa_ref32 key = owner.record.channels[slot].name;
        return owner.names[key];
    }

    [[nodiscard]] int32_t use_count(std::size_t slot) const noexcept {
        return owner.record.channels[slot].use_count;
    }

    void set_use_count(std::size_t slot, int32_t count) noexcept {
        owner.record.channels[slot].use_count = count;
    }

    [[nodiscard]] int32_t sample(std::size_t slot) const noexcept {
        return owner.record.channels[slot].loaded;
    }

    void set_sample(std::size_t slot, int32_t handle) noexcept {
        owner.record.channels[slot].loaded = handle;
    }

    [[nodiscard]] bool has_loader() const noexcept { return owner.record.loader != 0; }

    [[nodiscard]] std::string_view prefix() const noexcept {
        const oa_ref32 key = owner.record.prefix;
        return owner.names[key];
    }

    [[nodiscard]] int32_t load(const char* path) const {
        const oa_ref32 loader = owner.record.loader;
        return required(owner.hooks.load, "load channel")(owner.hooks.context, loader, path);
    }

    void unload(int32_t handle) const {
        const oa_ref32 loader = owner.record.loader;
        required(owner.hooks.unload, "unload channel")(owner.hooks.context, loader, handle);
    }

    void on_clear_slot(std::size_t slot) noexcept { owner.record.channels[slot].name = 0; }
};

/// Read-only adapter for channel occupancy checks and playback.
struct ConstSoundHandlerAccess {
    const SoundHandler& owner;

    [[nodiscard]] std::size_t capacity() const noexcept { return OA_KINGDOMS_SOUND_CHANNELS; }

    [[nodiscard]] int32_t use_count(std::size_t slot) const noexcept {
        return owner.record.channels[slot].use_count;
    }

    [[nodiscard]] int32_t sample(std::size_t slot) const noexcept {
        return owner.record.channels[slot].loaded;
    }

    [[nodiscard]] bool has_loader() const noexcept { return owner.record.loader != 0; }

    void play(int32_t handle, const oa::audio::game_audio::ChannelPlayParams& params) const {
        const oa_ref32 loader = owner.record.loader;
        required(owner.hooks.play, "play channel")(
            owner.hooks.context,
            loader,
            handle,
            params.level,
            params.priority,
            params.pan,
            params.repeat
        );
    }
};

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
    SoundHandlerAccess access{*this};
    oa::audio::game_audio::clear_channels(access);
    const oa_ref32 prefix_key = record.prefix;
    std::string{}.swap(names[prefix_key]);
    record.calls = base_calls;
}

int32_t SoundHandler::find_or_claim_channel(const char* name) {
    SoundHandlerAccess access{*this};
    return oa::audio::game_audio::find_or_claim_channel(access, name);
}

void SoundHandler::release_channel(int32_t slot) {
    SoundHandlerAccess access{*this};
    oa::audio::game_audio::release_channel(access, slot);
}

void SoundHandler::retain(int32_t slot) {
    SoundHandlerAccess access{*this};
    oa::audio::game_audio::retain_channel(access, slot);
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
    const ConstSoundHandlerAccess access{*this};
    if (oa::audio::game_audio::channel_occupied(access, slot)) {
        const oa_ref32 key = record.channels[slot].name;
        const auto& name = names[key];
        output << name.size() << ' ' << name << ' ';
    } else {
        output << 0 << ' ';
    }
    output.put('\n');
    output.flush();
}

void SoundHandler::play(int32_t slot) const {
    const ConstSoundHandlerAccess access{*this};
    oa::audio::game_audio::play_channel(access, slot, channel_play_params);
}

} // namespace oa::kingdoms::audio::sound
