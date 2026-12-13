// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The meteor storm over two records whose fields sit at different offsets,
// and over a record that holds only the storm switch.
#include "oa/sim/meteor.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

namespace meteor = oa::sim::meteor;

int failures = 0;

void require(bool condition, const char* message) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        ++failures;
    }
}

/// A packed storm record.
struct Packed {
    uint32_t next_strike_tick{};
    char weapon_name[meteor::weapon_name_bytes]{};
    int32_t radius{};
    int32_t hit_interval{};
    uint32_t active{};
    uint32_t strike_end_tick{};
    int16_t origin_x{};
    int16_t origin_z{};
    int32_t duration{};
    uint32_t weapon{};
    uint32_t enabled{};
    uint32_t next_hit_tick{};
    int16_t target_x{};
    int16_t target_z{};
    int32_t strike_interval{};
};

/// The same storm fields in another order, with gaps, so the stride and the
/// field placement differ from Packed.
struct Spread {
    int32_t strike_interval{};
    uint8_t before_target_z[7]{};
    int16_t target_z{};
    int16_t target_x{};
    uint8_t before_next_hit[5]{};
    uint32_t next_hit_tick{};
    uint32_t enabled{};
    uint8_t before_weapon[3]{};
    uint32_t weapon{};
    int32_t duration{};
    int16_t origin_z{};
    int16_t origin_x{};
    uint8_t before_end[9]{};
    uint32_t strike_end_tick{};
    uint32_t active{};
    int32_t hit_interval{};
    int32_t radius{};
    uint8_t before_name[4]{};
    char weapon_name[meteor::weapon_name_bytes]{};
    uint32_t next_strike_tick{};
};

/// Settings whose fields are not in the order a mission file lists them.
struct OddSettings {
    float interval{};
    uint8_t before_weapon[3]{};
    char weapon[meteor::weapon_name_bytes]{};
    float density{};
    int32_t radius{};
    uint8_t before_duration[6]{};
    float duration{};
};

/// A record that holds only the storm switch.
struct FlagOnly {
    uint32_t enabled{};
};

/// The storm switch after a gap, beside a value the switch must leave alone.
struct FlagLater {
    uint8_t before[11]{};
    uint32_t enabled{};
    uint32_t kept{};
};

template <class State>
meteor::StormFields<State> fields_of() {
    return {
        .next_strike_tick = &State::next_strike_tick,
        .weapon_name = &State::weapon_name,
        .radius = &State::radius,
        .hit_interval = &State::hit_interval,
        .active = &State::active,
        .strike_end_tick = &State::strike_end_tick,
        .origin_x = &State::origin_x,
        .origin_z = &State::origin_z,
        .duration = &State::duration,
        .weapon = &State::weapon,
        .enabled = &State::enabled,
        .next_hit_tick = &State::next_hit_tick,
        .target_x = &State::target_x,
        .target_z = &State::target_z,
        .strike_interval = &State::strike_interval,
    };
}

meteor::StormSettings<OddSettings> odd_keys() {
    return {
        .weapon = &OddSettings::weapon,
        .radius = &OddSettings::radius,
        .density = &OddSettings::density,
        .duration = &OddSettings::duration,
        .interval = &OddSettings::interval,
    };
}

struct Rolls {
    const int32_t* values{};
    std::size_t count{};
    std::size_t next{};
    uint32_t found{};
    bool meteor{};
    uint32_t fired{};
    meteor::MeteorVec3 positions[4]{};
    meteor::MeteorVec3 velocities[4]{};
    int shots{};
};

int32_t draw_roll(void* context) {
    auto* rolls = static_cast<Rolls*>(context);
    if (rolls->next >= rolls->count)
        return 0;
    return rolls->values[rolls->next++];
}

uint32_t find_named(void* context, const char*) {
    return static_cast<Rolls*>(context)->found;
}

bool accept_meteor(void* context, uint32_t weapon) {
    auto* rolls = static_cast<Rolls*>(context);
    return rolls->meteor && weapon == rolls->found && weapon != 0;
}

void remember_shot(
    void* context,
    uint32_t weapon,
    const meteor::MeteorVec3* position,
    const meteor::MeteorVec3* velocity
) {
    auto* rolls = static_cast<Rolls*>(context);
    rolls->fired = weapon;
    if (rolls->shots < 4 && position != nullptr && velocity != nullptr) {
        rolls->positions[rolls->shots] = *position;
        rolls->velocities[rolls->shots] = *velocity;
    }
    ++rolls->shots;
}

meteor::MeteorServices services_for(Rolls& rolls) {
    meteor::MeteorServices services{};
    services.context = &rolls;
    services.random = draw_roll;
    services.find_weapon = find_named;
    services.weapon_is_meteor = accept_meteor;
    services.missing_weapon = 1;
    services.spawn = remember_shot;
    return services;
}

void fill_name(char* destination, const char* text) {
    std::memset(destination, 0, meteor::weapon_name_bytes);
    for (std::size_t index = 0; text[index] != '\0' && index + 1 < meteor::weapon_name_bytes;
         ++index)
        destination[index] = text[index];
}

template <class State>
void check_configure(const char* label) {
    OddSettings settings{};
    fill_name(settings.weapon, "METEOR");
    settings.radius = 200;
    settings.density = 4.0f;
    settings.duration = 10.0f;
    settings.interval = 60.5f;
    State state{};
    meteor::configure_meteors(state, fields_of<State>(), settings, odd_keys());
    require(
        state.hit_interval == 7 && state.duration == 300 && state.strike_interval == 1815 &&
            state.radius == 200,
        label
    );
    require(std::strcmp(state.weapon_name, "METEOR") == 0, label);

    OddSettings blank{};
    State empty{};
    meteor::configure_meteors(empty, fields_of<State>(), blank, odd_keys());
    require(empty.hit_interval == 0 && empty.duration == 0 && empty.strike_interval == 0, label);

    char stuffed[meteor::weapon_name_bytes];
    std::memset(stuffed, 'A', sizeof stuffed);
    std::memcpy(blank.weapon, stuffed, meteor::weapon_name_bytes);
    State truncated{};
    meteor::configure_meteors(truncated, fields_of<State>(), blank, odd_keys());
    require(
        truncated.weapon_name[meteor::weapon_name_bytes - 1] == '\0' &&
            truncated.weapon_name[0] == 'A',
        label
    );
}

template <class State>
void check_reset(const char* label) {
    State state{};
    state.hit_interval = 7;
    Rolls rolls{};
    rolls.found = 3;
    const auto services = services_for(rolls);
    meteor::reset_meteors(state, fields_of<State>(), services);
    require(state.weapon == 1 && state.next_strike_tick == 7 && state.active == 0, label);
    rolls.meteor = true;
    meteor::reset_meteors(state, fields_of<State>(), services);
    require(state.weapon == 3 && state.active == 0, label);
}

template <class State>
void check_strike(const char* label) {
    const int32_t rolls_values[] = {0x4000, 0x4000, 0x4000, 0x4000, 0, 0};
    State state{};
    state.enabled = 1;
    state.hit_interval = 5;
    state.duration = 12;
    state.strike_interval = 50;
    state.radius = 0;
    state.weapon = 9;
    state.next_strike_tick = 100;
    Rolls rolls{};
    rolls.values = rolls_values;
    rolls.count = sizeof rolls_values / sizeof rolls_values[0];
    const auto services = services_for(rolls);
    meteor::step_meteors(state, fields_of<State>(), 100, 64, 32, services);
    require(state.target_z == 16 && state.target_x == 32, label);
    require(state.origin_z == 6 && state.origin_x == 32, label);
    require(state.strike_end_tick == 112 && state.next_strike_tick == 162, label);
    require(rolls.shots == 1 && rolls.fired == 9, label);
    require(state.next_hit_tick == 105, label);
    const auto& velocity = rolls.velocities[0];
    require(
        velocity.x == 0 && velocity.z == (10 << 20) / 90 && velocity.y == meteor::fall_speed, label
    );
    const auto& position = rolls.positions[0];
    require(
        position.x == (32 << 20) && position.z == (6 << 20) && position.y == (1350 << 16), label
    );
    meteor::step_meteors(state, fields_of<State>(), 104, 64, 32, services);
    require(rolls.shots == 1, label);
    meteor::step_meteors(state, fields_of<State>(), 112, 64, 32, services);
    require(rolls.shots == 2 && state.active == 0, label);

    State disabled{};
    disabled.next_strike_tick = 0;
    meteor::step_meteors(disabled, fields_of<State>(), 112, 64, 32, services);
    require(disabled.active == 0 && rolls.shots == 2, label);
}

void check_switch() {
    FlagOnly only{};
    meteor::enable_meteors(only, &FlagOnly::enabled);
    require(only.enabled == 1, "flag record storms on");
    meteor::disable_meteors(only, &FlagOnly::enabled);
    require(only.enabled == 0, "flag record storms off");

    FlagLater later{};
    later.kept = 9;
    later.enabled = 4;
    meteor::enable_meteors(later, &FlagLater::enabled);
    require(later.enabled == 1 && later.kept == 9, "later switch storms on");
    meteor::enable_meteors(later, &FlagLater::enabled);
    require(later.enabled == 1 && later.kept == 9, "later switch stays on");
    meteor::disable_meteors(later, &FlagLater::enabled);
    require(later.enabled == 0 && later.kept == 9, "later switch storms off");
}

} // namespace

int main() {
    static_assert(sizeof(Packed) != sizeof(Spread));
    static_assert(offsetof(Packed, next_strike_tick) != offsetof(Spread, next_strike_tick));
    static_assert(offsetof(Packed, weapon_name) != offsetof(Spread, weapon_name));
    static_assert(offsetof(Packed, enabled) != offsetof(Spread, enabled));
    static_assert(offsetof(Packed, origin_x) != offsetof(Spread, origin_x));
    static_assert(offsetof(Packed, origin_z) != offsetof(Spread, origin_z));
    static_assert(offsetof(Packed, target_x) != offsetof(Spread, target_x));
    static_assert(offsetof(Packed, target_z) != offsetof(Spread, target_z));
    static_assert(offsetof(Packed, weapon) != offsetof(Spread, weapon));
    static_assert(sizeof(FlagOnly) != sizeof(FlagLater));
    static_assert(offsetof(FlagOnly, enabled) != offsetof(FlagLater, enabled));

    check_configure<Packed>("packed settings");
    check_configure<Spread>("spread settings");
    check_reset<Packed>("packed weapon");
    check_reset<Spread>("spread weapon");
    check_strike<Packed>("packed strike");
    check_strike<Spread>("spread strike");
    check_switch();
    if (failures != 0)
        return EXIT_FAILURE;
    std::puts("meteor shapes: ok");
    return EXIT_SUCCESS;
}
