// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/ground_orders/group_searches.hpp"

#include <algorithm>
#include <cstring>
#include <utility>

namespace oa::sim::ground_orders {
namespace {

// Which of a waiting unit's two lists it stands in.
constexpr uint8_t first_list = 0, again_list = 1;

// A slot's booking is compared with its unit once in this many ticks.
constexpr uint32_t follow_period = 4;

// Above group_quiet_units the distance weight is five quarters of the base.
constexpr int32_t busy_weight_quarters = 5;

// A unit that searched this recently does not search again for a new goal in 3.1c.
constexpr uint32_t recent_search_ticks = 10;

constexpr uint32_t highest_slot_count = 65536;

int32_t middle(int32_t low, int32_t high) noexcept {
    return (low + high) / 2;
}

// The cell the crowd on the way to a goal is measured towards.
std::array<int32_t, 2> goal_middle(const Goal& goal) noexcept {
    if (goal.shape == GoalShape::outline)
        return {middle(goal.left, goal.right), middle(goal.top, goal.bottom)};
    return {goal.cell[0], goal.cell[1]};
}

} // namespace

void GroupSearches::allocate(
    uint32_t slots, uint32_t width, uint32_t height, uint32_t own_ground_cells
) {
    slot_count_ = std::min(slots, highest_slot_count);
    columns_ = (width + 1) / 2;
    rows_ = (height + 1) / 2;
    own_ground_cells_ = own_ground_cells;
    slots_ = std::make_unique<SlotState[]>(slot_count_);
    own_ground_ = std::make_unique<uint8_t[]>(std::size_t{group_search_limit} * own_ground_cells);
    jobs_ = std::make_unique<Job[]>(group_search_limit);
    for (auto& list : lists_)
        list = std::make_unique<uint16_t[]>(slot_count_);
    for (auto& crowd : crowds_)
        crowd.reset();
    list_sizes_ = {};
    turns_ = {};
    job_count_ = 0;
    counts_ = {};
}

CrowdCounts GroupSearches::crowd(uint8_t player) const noexcept {
    if (player >= crowds_.size() || !crowds_[player])
        return {};
    return {crowds_[player].get(), static_cast<int32_t>(columns_), static_cast<int32_t>(rows_)};
}

void GroupSearches::make_crowd(uint8_t player) {
    if (player >= crowds_.size() || crowds_[player])
        return;
    const auto counts = uint64_t{columns_} * rows_ * crowd_directions;
    const auto held = static_cast<uint64_t>(
        std::count_if(crowds_.begin(), crowds_.end(), [](const auto& crowd) { return !!crowd; })
    );
    if ((held + 1) * counts * sizeof(uint16_t) > group_crowd_byte_limit)
        return;
    crowds_[player] = std::make_unique<uint16_t[]>(static_cast<std::size_t>(counts));
}

void GroupSearches::release(BookedRoute& route) noexcept {
    if (route.count != 0)
        give_back_route(crowd(route.player), route);
}

void GroupSearches::list_units(const GroupSearchAccess& access, uint32_t tick) {
    list_sizes_ = {};
    for (uint32_t slot = 1; slot < slot_count_; ++slot) {
        auto& state = slots_[slot];
        const bool follow = state.route.count != 0 && ((slot ^ tick) % follow_period) == 0;
        GroupSearchUnit unit;
        const bool present = access.unit(access.context, slot, unit);
        if (follow) {
            std::array<int32_t, 2> cell{};
            if (present)
                cell = {unit.unit->record.cell_x, unit.unit->record.cell_z};
            follow_route(
                crowd(state.route.player), state.route, present ? unit.navigation : nullptr, cell
            );
        }
        if (!present || !unit.searches || !unit.navigation->needs_search())
            continue;
        const auto& navigation = *unit.navigation;
        const auto searched = navigation.last_search_tick;
        const bool ran_out = !unit.blocked && navigation.count < 2 && state.found_tick == searched;
        uint8_t list = first_list;
        if (searched != 0 && !ran_out) {
            if (tick < searched + search_retry_ticks)
                continue;
            list = again_list;
        }
        lists_[list][list_sizes_[list]++] = static_cast<uint16_t>(slot);
    }
}

void GroupSearches::add_job(
    const GroupSearchAccess& access, uint32_t slot, uint8_t list, uint32_t tick
) {
    GroupSearchUnit unit;
    if (!access.unit(access.context, slot, unit))
        return;
    const auto index = job_count_++;
    auto& job = jobs_[index];
    job = {};
    job.unit = unit.unit;
    job.navigation = unit.navigation;
    job.slot = slot;
    job.generation = unit.generation;
    job.player = unit.player;
    job.speed = unit.speed;
    job.list = list;
    job.waiting = true;
    job.earlier_tick = unit.navigation->last_search_tick;
    job.tick = std::max(tick, 1u); // tick 0 means never searched
    unit.navigation->last_search_tick = job.tick;
    job.goal = unit.navigation->goal;
    // A unit without a goal or a map is not searched for; it gets no route.
    if (job.goal == nullptr || unit.map == nullptr)
        return;
    job.map = unit.map;
    job.searched = *job.goal;
    job.searched.order = nullptr;
    job.own.classes = own_ground_.get() + std::size_t{index} * own_ground_cells_;
    job.own.capacity = own_ground_cells_;
    std::span<const OccupancyChange> others;
    if (unit.map->projection_moves(tick))
        others = access.others(access.context, slot, *unit.map);
    job.source = unit.map->prepare_group_search(
        occupancy_rectangle(unit.unit->record), *unit.changed_tick, others, tick, job.own
    );
}

void GroupSearches::choose(
    const GroupSearchAccess& access, uint32_t tick, int32_t weight, uint8_t viewer
) {
    // Routes nobody collected are collected now.
    finish(access);
    list_units(access, tick);
    counts_ = {};
    counts_.waiting = list_sizes_[first_list] + list_sizes_[again_list];
    weight_ = counts_.waiting > group_quiet_units ? weight / 4 * busy_weight_quarters : weight;
    for (uint8_t list = 0; list < list_count; ++list) {
        const auto size = list_sizes_[list];
        const auto* units = lists_[list].get();
        // The first unit past the slot this list was served up to.
        const auto from =
            static_cast<uint32_t>(std::upper_bound(units, units + size, turns_[list]) - units);
        for (uint32_t at = 0; at < size && job_count_ < group_search_limit; ++at)
            add_job(access, units[(from + at) % size], list, tick);
    }
    for (uint32_t at = 0; at < job_count_; ++at) {
        auto& job = jobs_[at];
        if (job.map == nullptr)
            continue;
        make_crowd(viewer);
        make_crowd(job.player);
        // Read once every job has written, so it holds the units they turned
        // into walls.
        GroupSearchUnit unit;
        if (job.source == OwnGroundSource::sampled && access.unit(access.context, job.slot, unit))
            job.map->sample_own_ground(
                occupancy_rectangle(job.unit->record), *unit.changed_tick, tick, job.own
            );
    }
}

uint32_t GroupSearches::run_job(
    Job& job,
    SearchWorker& worker,
    std::span<const uint16_t> sight_grid,
    uint32_t width,
    uint32_t height
) {
    const auto counts = crowd(job.player);
    const int32_t footprint_x = job.map->footprint_x(), footprint_z = job.map->footprint_z();
    const CrowdView view{
        counts.counts, counts.columns, counts.rows, footprint_x, footprint_z, crowd_care(job.speed)
    };
    const auto& record = job.unit->record;
    SearchBegin begin;
    begin.current_tick = job.tick;
    begin.mask_bit = job.player;
    begin.world_width = width;
    begin.world_height = height;
    begin.heuristic_scale =
        crowd_weight(view, weight_, {record.cell_x, record.cell_z}, goal_middle(job.searched));
    begin.additions = {
        .own = &job.own,
        .crowd = counts.counts ? &view : nullptr,
        .open_limit = group_open_limit,
        .map_ready = true,
        .straighten = true,
    };
    uint32_t expanded = 0;
    bool found = false;
    if (worker.begin({job.unit, job.navigation, &job.searched, job.map}, begin, sight_grid) ==
        SearchAdvance::in_progress)
        while (!found && !worker.exhausted() && !worker.over_open_limit()) {
            ++expanded;
            found = worker.expand_best() != 0;
            worker.set_fan(search_continue_fan);
        }
    job.order_events = worker.order_flags();
    if (!found)
        return expanded;
    worker.publish_route();
    const auto& route = worker.route();
    job.point_count = static_cast<uint32_t>(std::min<std::size_t>(route.size(), job.points.size()));
    std::copy_n(route.begin(), job.point_count, job.points.begin());
    if (counts.counts && job.point_count >= 2) {
        job.route = booked_route(
            std::span{job.points}.first(job.point_count),
            footprint_x,
            footprint_z,
            crowd_amount(job.speed),
            job.player
        );
        book_route(counts, job.route);
    }
    return expanded;
}

void GroupSearches::search(
    SearchWorker& worker, std::span<const uint16_t> sight_grid, uint32_t width, uint32_t height
) {
    for (uint32_t at = 0; at < job_count_; ++at) {
        auto& job = jobs_[at];
        // Those left are put back when the routes are delivered.
        if (counts_.expanded >= group_expansion_limit)
            return;
        job.begun = true;
        turns_[job.list] = job.slot;
        ++counts_.begun;
        // The unit no longer pays for the route it is about to replace.
        release(slots_[job.slot].route);
        if (job.map != nullptr)
            counts_.expanded += run_job(job, worker, sight_grid, width, height);
        counts_.found += job.point_count != 0;
    }
}

void GroupSearches::deliver(const GroupSearchAccess& access, Job& job) {
    if (!job.waiting)
        return;
    job.waiting = false;
    // The unit has to stand as it did when it was chosen.
    GroupSearchUnit unit;
    if (!access.unit(access.context, job.slot, unit) || unit.generation != job.generation ||
        unit.navigation != job.navigation || unit.navigation->goal != job.goal ||
        unit.navigation->last_search_tick != job.tick) {
        release(job.route);
        return;
    }
    if (!job.begun) {
        // Chosen again later, as if it had not been this time.
        unit.navigation->last_search_tick = job.earlier_tick;
        return;
    }
    if (job.goal != nullptr && job.goal->order != nullptr)
        job.goal->order->raised_events |= job.order_events;
    auto& state = slots_[job.slot];
    state.found_tick = job.point_count != 0 ? job.tick : 0;
    if (job.route.count != 0) {
        release(state.route);
        state.route = job.route;
        job.route.count = 0;
    }
    access.publish(access.context, job.slot, std::span{job.points}.first(job.point_count));
}

void GroupSearches::finish(const GroupSearchAccess& access) {
    for (uint32_t at = 0; at < job_count_; ++at)
        deliver(access, jobs_[at]);
    job_count_ = 0;
}

void GroupSearches::goal_changes(
    const GroupSearchAccess& access,
    uint32_t slot,
    Navigation& navigation,
    const Goal* next,
    uint32_t tick
) {
    if (slot >= slot_count_)
        return;
    for (uint32_t at = 0; at < job_count_; ++at)
        if (jobs_[at].slot == slot && jobs_[at].navigation == &navigation)
            deliver(access, jobs_[at]);
    if (next == nullptr || navigation.last_search_tick <= tick - recent_search_ticks)
        return;
    if (slots_[slot].found_tick == navigation.last_search_tick)
        navigation.last_search_tick = 0;
}

std::span<const uint8_t> GroupSearches::turn_bytes() const noexcept {
    return {reinterpret_cast<const uint8_t*>(turns_.data()), sizeof turns_};
}

bool GroupSearches::restore_turns(std::span<const uint8_t> bytes) noexcept {
    if (bytes.size() != sizeof turns_)
        return false;
    std::memcpy(turns_.data(), bytes.data(), bytes.size());
    return true;
}

std::span<const uint8_t> GroupSearches::route_bytes() const noexcept {
    return {
        reinterpret_cast<const uint8_t*>(slots_.get()), std::size_t{slot_count_} * sizeof(SlotState)
    };
}

bool GroupSearches::restore_routes(std::span<const uint8_t> bytes) {
    if (bytes.size() != std::size_t{slot_count_} * sizeof(SlotState))
        return false;
    auto restored = std::make_unique<SlotState[]>(slot_count_);
    std::memcpy(restored.get(), bytes.data(), bytes.size());
    for (uint32_t slot = 0; slot < slot_count_; ++slot)
        if (!booked_route_valid(restored[slot].route))
            return false;
    slots_ = std::move(restored);
    job_count_ = 0;
    const auto counts = std::size_t{columns_} * rows_ * crowd_directions;
    for (auto& crowd : crowds_)
        if (crowd)
            std::fill_n(crowd.get(), counts, uint16_t{0});
    for (uint32_t slot = 0; slot < slot_count_; ++slot) {
        auto& route = slots_[slot].route;
        if (route.count == 0)
            continue;
        make_crowd(route.player);
        if (crowds_[route.player])
            book_route(crowd(route.player), route);
        else
            route.count = 0;
    }
    return true;
}

} // namespace oa::sim::ground_orders
