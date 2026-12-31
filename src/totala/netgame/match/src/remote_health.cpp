// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/netgame/match/remote_health.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>

namespace oa::netgame::match {
namespace {

constexpr uint8_t paralyzer_kind = 2;
constexpr uint8_t healing_kind = 10;

constexpr uint32_t look_interval_ms = 200;
constexpr uint32_t message_interval_ms = 50;
constexpr uint32_t recipient_interval_ms = 200;
constexpr uint32_t settled_ms = 400; // a small change goes out once nothing followed it
constexpr uint32_t quiet_ms = 1000;  // without a hit, before the owner's health is taken as it is
constexpr uint32_t quiet_ticks = 30; // the same in a replay
constexpr std::size_t units_per_look = 64;
constexpr int32_t health_limit = std::numeric_limits<int16_t>::max();
constexpr int32_t most_lost = health_limit * 4;
constexpr uint32_t smoke_percent = 66;

int32_t most_health(const World& world, const Unit& unit) {
    const auto* def = world_unit_def_of(&world, &unit);
    return def == nullptr ? 0
                          : static_cast<int32_t>(
                                std::min(def->max_damage, static_cast<uint32_t>(health_limit))
                            );
}

/// Returns a unit that can be shown: created, not dying, and live or being built.
const Unit* showable(const World& world, uint32_t slot) {
    if (slot == 0 || slot >= world.unit_slot_count)
        return nullptr;
    const Unit& unit = world.units[slot];
    const bool there =
        unit.type_index != 0 && unit.id == slot && unit.owner_index < OA_PLAYER_COUNT;
    const bool shown = (unit.flags & OA_UNIT_FLAG_DEATH_PENDING) == 0 &&
                       ((unit.flags & OA_UNIT_FLAG_LIVE) != 0 || unit.build_remaining > 0.0F);
    return there && shown ? &unit : nullptr;
}

int16_t change_word(int32_t change) {
    return static_cast<int16_t>(std::clamp(change, -health_limit, health_limit));
}

uint8_t percent_of(float remaining) {
    return static_cast<uint8_t>((build_word(remaining) * 100u + 0x7fffu) / 0xffffu);
}

} // namespace

int32_t
finished_health(int32_t health, float build_remaining, int32_t lost, int32_t maximum) noexcept {
    const float remaining = std::clamp(build_remaining, 0.0F, 1.0F);
    const auto gained = static_cast<int32_t>(std::lround(remaining * static_cast<float>(maximum)));
    return std::min(std::max(health, 0) + gained - std::max(lost, 0), maximum);
}

void RemoteHealth::start(const World& world, const Host& host) {
    *this = RemoteHealth{};
    host_ = host;
    told_.resize(world.unit_slot_count);
    shown_.resize(world.unit_slot_count);
    next_unit_.fill(1);
}

void RemoteHealth::forget(uint16_t unit) noexcept {
    if (unit >= told_.size())
        return;
    told_[unit] = {};
    shown_[unit] = {};
}

void RemoteHealth::meet(Told& told, const Unit& unit, bool as_created) noexcept {
    told = {};
    told.known = true;
    told.type = unit.type_index;
    told.finished = unit.build_remaining <= 0.0F;
    // The other machines have a unit just begun with no health and all of it to build.
    const bool begun = as_created && !told.finished;
    told.health = begun ? 0 : unit.health;
    told.percent.fill(begun ? uint8_t{100} : percent_of(unit.build_remaining));
}

void RemoteHealth::meet(Shown& shown, const Unit& unit) noexcept {
    if (shown.known && shown.type == unit.type_index && shown.owner == unit.owner_index)
        return;
    // A full record or a hit noted before the unit was first shown still counts.
    const bool keep = !shown.known && shown.owner == unit.owner_index;
    Shown fresh{};
    if (keep) {
        fresh.full_record_tick = shown.full_record_tick;
        fresh.hit = shown.hit;
        fresh.hit_at_ms = shown.hit_at_ms;
        fresh.hit_at_tick = shown.hit_at_tick;
    }
    fresh.known = true;
    fresh.type = unit.type_index;
    fresh.owner = unit.owner_index;
    shown = fresh;
}

void RemoteHealth::finish(Told& told, const Unit& unit, uint32_t now_ms) noexcept {
    // The others add what the building still owed as they hear of the end, so
    // only the changes that were not building are left to tell.
    const int16_t left = change_word(told.building_change);
    meet(told, unit, false);
    told.finished = true;
    told.percent.fill(0);
    told.change.fill(left);
    if (left != 0)
        told.changed_at = now_ms;
}

void RemoteHealth::health_changing(
    const World& world, uint16_t slot, uint16_t amount, uint8_t kind, bool heard, uint32_t now_ms
) noexcept {
    const Unit* unit = slot < told_.size() ? showable(world, slot) : nullptr;
    if (unit == nullptr || (unit->flags & OA_UNIT_FLAG_LIVE) == 0 || kind == paralyzer_kind)
        return;
    const int32_t most = most_health(world, *unit);
    const bool healing = kind == healing_kind;
    if (most == 0 || (!healing && amount == 0))
        return;
    const int32_t health = unit->health;
    const auto status = world.game.players[unit->owner_index].status;
    if (status == OA_PLAYER_STATUS_LOCAL) {
        Told& told = told_[slot];
        if (!told.known || told.type != unit->type_index)
            meet(told, *unit, true);
        const int32_t change =
            healing ? std::min(std::max(health, 0) + amount, most) - health : -int32_t{amount};
        if (heard) {
            told.health += change;
            return;
        }
        told.changed_at = now_ms;
        if (!told.finished && unit->build_remaining > 0.0F)
            told.building_change = change_word(
                told.building_change + (!healing && health > 0 ? std::max(change, -health) : change)
            );
        return;
    }
    if (status != OA_PLAYER_STATUS_MIRRORED)
        return;
    Shown& shown = shown_[slot];
    meet(shown, *unit);
    if (healing) {
        if (shown.health)
            *shown.health += amount;
        return;
    }
    shown.hit = true;
    shown.hit_at_ms = now_ms;
    shown.hit_at_tick = static_cast<uint32_t>(world.game.tick);
    if (shown.health)
        *shown.health -= amount;
    else
        shown.lost =
            std::min(most_lost, shown.lost + std::max(0, int32_t{amount} - std::max(health, 0)));
}

void RemoteHealth::finishing(const World& world, uint16_t slot) noexcept {
    const Unit* unit = slot < told_.size() ? showable(world, slot) : nullptr;
    if (unit == nullptr)
        return;
    const auto status = world.game.players[unit->owner_index].status;
    const int32_t most = most_health(world, *unit);
    if (status != OA_PLAYER_STATUS_MIRRORED || most == 0 || !(unit->build_remaining > 0.0F))
        return;
    Shown& shown = shown_[slot];
    meet(shown, *unit);
    if (!shown.finished)
        shown.health = finished_health(unit->health, unit->build_remaining, shown.lost, most);
    shown.finished = true;
    shown.build_remaining.reset();
    shown.lost = 0;
}

void RemoteHealth::full_record_sent(const World& world, uint16_t slot) noexcept {
    if (slot >= told_.size())
        return;
    if (const Unit* unit = showable(world, slot))
        meet(told_[slot], *unit, false);
    else
        told_[slot] = {};
}

void RemoteHealth::full_record_read(
    const World& world, uint16_t slot, uint32_t owner_tick
) noexcept {
    if (slot >= shown_.size())
        return;
    const uint8_t owner = world.units[slot].owner_index;
    const Shown before = shown_[slot];
    Shown& shown = shown_[slot];
    shown = {};
    shown.owner = owner;
    shown.full_record_tick = owner_tick;
    if (before.owner == owner && before.hit) {
        shown.hit = true;
        shown.hit_at_ms = before.hit_at_ms;
        shown.hit_at_tick = before.hit_at_tick;
    }
}

bool RemoteHealth::in_sight(uint8_t player, uint16_t unit) const {
    return host_.in_sight != nullptr && host_.in_sight(host_.context, player, unit);
}

void RemoteHealth::look(const World& world, uint8_t self, uint16_t recipients, uint32_t now_ms) {
    waiting_.clear();
    const auto slots = std::min<std::size_t>(told_.size(), world.unit_slot_count);
    for (std::size_t slot = 1; slot < slots; ++slot) {
        Told& told = told_[slot];
        const Unit* unit = showable(world, static_cast<uint32_t>(slot));
        // Written so that a build fraction that is not a number fails too.
        const bool counted = unit != nullptr && unit->owner_index == self && unit->health > 0 &&
                             unit->build_remaining >= 0.0F && unit->build_remaining <= 1.0F &&
                             most_health(world, *unit) != 0;
        if (!counted) {
            told = {};
            continue;
        }
        if (!told.known || told.type != unit->type_index)
            meet(told, *unit, true);
        if (!told.finished && unit->build_remaining <= 0.0F) {
            finish(told, *unit, now_ms);
        } else if (const int32_t change = unit->health - told.health; change != 0) {
            told.health = unit->health;
            told.changed_at = now_ms;
            for (int16_t& waiting : told.change)
                waiting = change_word(waiting + change);
        }
        const int32_t most = most_health(world, *unit);
        const bool settled = unit->health >= most || now_ms - told.changed_at >= settled_ms;
        const uint8_t percent = percent_of(unit->build_remaining);
        told.due = 0;
        for (uint8_t player = 0; player < OA_PLAYER_COUNT; ++player) {
            const auto bit = static_cast<uint16_t>(1u << player);
            if ((recipients & bit) == 0) {
                told.change[player] = 0;
                told.percent[player] = percent;
                continue;
            }
            const int32_t change = std::abs(int32_t{told.change[player]});
            if ((change != 0 && (settled || change >= std::max(1, most / 100))) ||
                (!told.finished && percent != told.percent[player]))
                told.due |= bit;
        }
        if (told.due != 0)
            waiting_.push_back(static_cast<uint16_t>(slot));
    }
}

std::optional<RemoteHealth::Outgoing>
RemoteHealth::next(const World& world, uint8_t self, uint16_t recipients, uint32_t now_ms) {
    // A player who joins the recipients is told from the first unit on.
    for (uint8_t player = 0; player < OA_PLAYER_COUNT; ++player)
        if (((recipients ^ recipients_) & (1u << player)) != 0) {
            recipient_pace_[player] = {};
            next_unit_[player] = 1;
        }
    recipients_ = recipients;
    if (recipients == 0 || !message_pace_.due(now_ms, message_interval_ms))
        return std::nullopt;
    message_pace_.mark(now_ms);
    if (look_pace_.due(now_ms, look_interval_ms)) {
        look(world, self, recipients, now_ms);
        look_pace_.mark(now_ms);
    }
    uint8_t player = OA_PLAYER_COUNT;
    for (uint8_t tried = 0; tried < OA_PLAYER_COUNT && player == OA_PLAYER_COUNT; ++tried) {
        const uint8_t candidate = next_recipient_;
        next_recipient_ = static_cast<uint8_t>((next_recipient_ + 1) % OA_PLAYER_COUNT);
        if ((recipients & (1u << candidate)) != 0 &&
            recipient_pace_[candidate].due(now_ms, recipient_interval_ms))
            player = candidate;
    }
    if (player == OA_PLAYER_COUNT || waiting_.empty())
        return std::nullopt;
    Outgoing out{};
    out.recipient = player;
    out.message.tick = static_cast<uint32_t>(world.game.tick);
    const auto bit = static_cast<uint16_t>(1u << player);
    const auto from = static_cast<std::size_t>(
        std::lower_bound(waiting_.begin(), waiting_.end(), next_unit_[player]) - waiting_.begin()
    );
    const std::size_t looks = std::min(waiting_.size(), units_per_look);
    for (std::size_t i = 0; i < looks && out.message.count < remote_health_records; ++i) {
        const uint16_t slot = waiting_[(from + i) % waiting_.size()];
        next_unit_[player] = uint32_t{slot} + 1;
        const Told& told = told_[slot];
        const Unit* unit = showable(world, slot);
        // A unit out of the player's sight keeps its change until it is seen.
        if ((told.due & bit) == 0 || unit == nullptr || unit->owner_index != self ||
            unit->type_index != told.type || unit->health <= 0 || !in_sight(player, slot))
            continue;
        auto& record = out.message.records[out.message.count++];
        record.unit_index = slot;
        record.type_index = told.type;
        record.change = told.change[player];
        record.health =
            static_cast<uint16_t>(std::min(int32_t{unit->health}, most_health(world, *unit)));
        record.build_remaining = build_word(unit->build_remaining);
        record.finished = told.finished;
    }
    if (out.message.count == 0)
        return std::nullopt;
    return out;
}

void RemoteHealth::sent(const Outgoing& out, uint32_t now_ms) noexcept {
    recipient_pace_[out.recipient].mark(now_ms);
    for (std::size_t i = 0; i < out.message.count; ++i) {
        const auto& record = out.message.records[i];
        Told& told = told_[record.unit_index];
        told.change[out.recipient] = 0;
        told.percent[out.recipient] =
            static_cast<uint8_t>((record.build_remaining * 100u + 0x7fffu) / 0xffffu);
        told.due &= static_cast<uint16_t>(~(1u << out.recipient));
    }
}

uint32_t RemoteHealth::apply(
    const World& world,
    uint8_t sender,
    uint8_t viewer,
    const RemoteHealthMessage& message,
    uint32_t now_ms,
    bool replay
) noexcept {
    uint32_t taken = 0;
    const auto tick = static_cast<uint32_t>(world.game.tick);
    for (std::size_t i = 0; i < message.count; ++i) {
        const auto& record = message.records[i];
        const Unit* unit =
            record.unit_index < shown_.size() ? showable(world, record.unit_index) : nullptr;
        if (unit == nullptr || unit->owner_index != sender ||
            unit->type_index != record.type_index || !in_sight(viewer, record.unit_index))
            continue;
        const int32_t most = most_health(world, *unit);
        if (most == 0 || record.health > most)
            continue;
        Shown& shown = shown_[record.unit_index];
        meet(shown, *unit);
        // The full record already held what a message sent no later tells.
        if (shown.full_record_tick &&
            static_cast<int32_t>(message.tick - *shown.full_record_tick) <= 0)
            continue;
        const bool finished = shown.finished || unit->build_remaining <= 0.0F;
        if (!record.finished && finished)
            continue;
        const bool fighting = shown.hit && (replay ? tick - shown.hit_at_tick < quiet_ticks
                                                   : now_ms - shown.hit_at_ms < quiet_ms);
        if (!fighting) {
            shown.health = record.health;
            shown.lost = 0;
        } else if (record.finished && !finished) {
            // The change came ahead of the record that ends the building.
            shown.health = finished_health(unit->health, unit->build_remaining, shown.lost, most) +
                           record.change;
            shown.lost = 0;
        } else if (record.change != 0) {
            shown.health = shown.health.value_or(std::max(int32_t{unit->health}, 0) - shown.lost) +
                           record.change;
            shown.lost = 0;
        }
        if (record.finished) {
            shown.finished = true;
            shown.build_remaining.reset();
        } else {
            shown.build_remaining = static_cast<float>(record.build_remaining) / 65535.0F;
        }
        ++taken;
    }
    return taken;
}

const RemoteHealth::Shown*
RemoteHealth::correction(const World& world, uint16_t slot, uint8_t viewer) const noexcept {
    if (slot >= shown_.size())
        return nullptr;
    const Shown& shown = shown_[slot];
    if (!shown.known || (!shown.health && !shown.build_remaining))
        return nullptr;
    const Unit* unit = showable(world, slot);
    if (unit == nullptr || unit->type_index != shown.type || unit->owner_index != shown.owner ||
        !in_sight(viewer, slot))
        return nullptr;
    return &shown;
}

std::optional<int16_t>
RemoteHealth::shown_health(const World& world, uint16_t unit, uint8_t viewer) const noexcept {
    const Shown* shown = correction(world, unit, viewer);
    if (shown == nullptr || !shown->health)
        return std::nullopt;
    return static_cast<int16_t>(
        std::clamp(*shown->health, 0, most_health(world, world.units[unit]))
    );
}

std::optional<float> RemoteHealth::shown_build_remaining(
    const World& world, uint16_t unit, uint8_t viewer
) const noexcept {
    const Shown* shown = correction(world, unit, viewer);
    if (shown == nullptr || !shown->build_remaining ||
        *shown->build_remaining >= world.units[unit].build_remaining)
        return std::nullopt;
    return shown->build_remaining;
}

bool RemoteHealth::hides_damage_smoke(
    const World& world, uint16_t unit, uint8_t viewer
) const noexcept {
    const auto health = shown_health(world, unit, viewer);
    if (!health)
        return false;
    const auto most = static_cast<uint32_t>(most_health(world, world.units[unit]));
    return most != 0 && static_cast<uint32_t>(*health) * 100u >= most * smoke_percent;
}

} // namespace oa::netgame::match
