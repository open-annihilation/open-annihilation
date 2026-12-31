// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Load and Unload clicks shared out among several selected transports
// (orders.group-transport).

#include "oa/app/runtime.hpp"
#include "oa/sim/gameplay_input/order_cursor.hpp"
#include "oa/sim/transport_groups.hpp"

#include <exception>
#include <iostream>
#include <span>
#include <string>

namespace oa::app {
namespace input = oa::sim::gameplay_input;
namespace groups = oa::sim::transport_groups;

namespace {
constexpr std::size_t fewest_shared = 2; // one transport takes every click itself
constexpr uint32_t place_shift = 8;      // 16.16 to the 1/256 world units transports are placed in

bool is_pickup(input::UnitOrder order) {
    return order == input::UnitOrder::ground_pickup || order == input::UnitOrder::vtol_pickup;
}

bool in_play(const oa::Unit& unit) {
    return (unit.flags & OA_UNIT_FLAG_LIVE) != 0 && (unit.flags & OA_UNIT_FLAG_DEATH_PENDING) == 0;
}

// The unit a click would load, or null when there is none to load.
const oa::Unit* cargo_under(const oa::World& world, uint16_t target) {
    const auto* unit = target != 0 ? oa::world_unit_at(&world, target) : nullptr;
    return unit != nullptr && in_play(*unit) ? unit : nullptr;
}

groups::Choice loader_for(
    std::span<const groups::Transport> transports,
    const oa::Unit& cargo,
    bool queue,
    const groups::Shares& shares
) {
    return groups::choose_loader(
        transports,
        cargo.id,
        int32_t{cargo.position.x} >> place_shift,
        int32_t{cargo.position.z} >> place_shift,
        queue,
        shares
    );
}
} // namespace

Runtime::TransportSelection Runtime::selected_transports(uint16_t cargo, bool queue) {
    TransportSelection selection;
    if (!match_ || local_player_watches() ||
        (current_extension_state() & extension_state::replay) != 0)
        return selection;
    const auto& world = match_->state();
    const auto* aimed = cargo_under(world, cargo);
    const auto hooks = order_cursor_hooks();
    auto& log = match_->transport_orders().log;
    for_each_selected([&](uint16_t id) {
        const auto* unit = oa::world_unit_at(&world, id);
        const auto* def = unit != nullptr ? oa::world_unit_def_of(&world, unit) : nullptr;
        if (def == nullptr || !in_play(*unit))
            return;
        if ((def->abilities & OA_UNIT_DEF_ABILITY_CAN_LOAD) == 0 ||
            static_cast<uint8_t>(def->transport_capacity) == 0 || unit->build_remaining != 0.0F) {
            selection.only_transports = false;
            return;
        }
        auto transport = match_->describe_transport(id, queue);
        if (!transport.loading) {
            log.forget_load_given(match_->runtime_state(id).transport_log);
            transport.load_given = 0;
        }
        transport.can_take =
            aimed != nullptr && aimed != unit && input::can_load_unit(world, *unit, *aimed, hooks);
        selection.transports.push_back(transport);
        selection.slots.push_back(id);
    });
    return selection;
}

bool Runtime::transports_would_load(
    const TransportSelection& selection, input::OrderCommand command, uint16_t cargo
) {
    const auto& world = match_->state();
    const auto* aimed = cargo_under(world, cargo);
    if (aimed == nullptr)
        return false;
    const auto hooks = order_cursor_hooks();
    const auto position = input::pointer_position(world.game);
    for (const auto slot : selection.slots) {
        const auto* unit = oa::world_unit_at(&world, slot);
        if (unit != aimed &&
            is_pickup(input::unit_order(world, command, *unit, aimed, &position, hooks)))
            return true;
    }
    return false;
}

bool Runtime::transport_cargo_taken(const TransportSelection& selection, uint16_t cargo) {
    const auto* aimed = oa::world_unit_at(&match_->state(), cargo);
    if (aimed != nullptr && aimed->attach_parent != 0)
        return true;
    for (const auto slot : selection.slots)
        if (match_->pickup_queued(slot, cargo))
            return true;
    return false;
}

std::optional<std::string_view> Runtime::share_transport_order(
    input::OrderCommand command,
    uint16_t target,
    const std::optional<oa::sim::ground_orders::Point>& ground,
    bool queue
) {
    if (!match_ || !match_->rules().orders.group_transport.enabled)
        return std::nullopt;
    auto& shares = match_->transport_orders().shares;
    const auto selection = selected_transports(target, queue);
    const bool unload = command == input::OrderCommand::unload;
    const bool load = command == input::OrderCommand::load;
    const bool pick_up =
        (command == input::OrderCommand::default_order || command == input::OrderCommand::move) &&
        selection.only_transports && transports_would_load(selection, command, target);
    if (selection.transports.size() < fewest_shared || (!load && !unload && !pick_up)) {
        shares.reset();
        return std::nullopt;
    }
    // Only a queued pickup without a Load command goes on from the one before.
    if (pick_up && !queue)
        shares.reset();
    shares.follow(
        unload ? groups::Command::unload
        : load ? groups::Command::load
               : groups::Command::pick_up,
        selection.slots
    );
    bool over = false;
    try {
        if (unload) {
            const auto choice = groups::choose_unloader(selection.transports, queue, shares);
            if (choice.unit == 0 || !ground)
                return std::string_view{};
            match_->issue_unload(choice.unit, *ground, queue);
            shares.note_given(choice, 0);
            over = shares.finish_unload(selected_transports(0, queue).transports, queue);
        } else {
            const auto& world = match_->state();
            const auto* cargo = cargo_under(world, target);
            if (cargo == nullptr || transport_cargo_taken(selection, target))
                return std::string_view{};
            const auto choice = loader_for(selection.transports, *cargo, queue, shares);
            if (choice.unit == 0)
                return std::string_view{};
            const auto position = input::pointer_position(world.game);
            const auto* chosen = oa::world_unit_at(&world, choice.unit);
            if (!is_pickup(
                    input::unit_order(
                        world, command, *chosen, cargo, &position, order_cursor_hooks()
                    )
                ))
                return std::nullopt;
            const bool loading = match_->describe_transport(choice.unit, queue).loading;
            match_->issue_load(choice.unit, target, queue);
            match_->transport_orders().log.note_load_given(
                match_->runtime_state(choice.unit).transport_log,
                chosen->type_index,
                queue && loading
            );
            shares.note_given(choice, target);
            over = shares.finish_load(selected_transports(target, queue).transports, queue);
        }
    } catch (const std::exception& error) {
        status_ = std::string("pointer order: ") + error.what();
        std::cerr << "unsupported operation: " << status_ << '\n';
        return std::string_view{};
    }
    if (over)
        reset_match_command();
    return unload ? "Unload" : "Load";
}

bool Runtime::no_transport_takes(input::OrderCommand command, uint16_t target) {
    if (!match_ || !match_->rules().orders.group_transport.enabled)
        return false;
    auto& shares = match_->transport_orders().shares;
    const bool unload = command == input::OrderCommand::unload;
    const bool load = command == input::OrderCommand::load;
    if (!load && !unload) {
        if (shares.command() == groups::Command::load ||
            shares.command() == groups::Command::unload)
            shares.reset();
        if (command != input::OrderCommand::move || target == 0)
            return false;
    }
    const bool queue = queueing();
    const auto selection = selected_transports(target, queue);
    if (selection.transports.size() < fewest_shared)
        return false;
    if (unload) {
        shares.follow(groups::Command::unload, selection.slots);
        return groups::choose_unloader(selection.transports, queue, shares).unit == 0;
    }
    if (load)
        shares.follow(groups::Command::load, selection.slots);
    else if (!selection.only_transports || !transports_would_load(selection, command, target))
        return false;
    const auto* cargo = cargo_under(match_->state(), target);
    if (cargo == nullptr)
        return false;
    // A Move click that is not queued shares nothing with the one before.
    const groups::Shares fresh;
    const bool goes_on = load || (queue && shares.command() == groups::Command::pick_up);
    return transport_cargo_taken(selection, target) ||
           loader_for(selection.transports, *cargo, queue, goes_on ? shares : fresh).unit == 0;
}

} // namespace oa::app
