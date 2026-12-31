// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Path searches for whole groups: a tick serves every unit that waits, up to
// a bound on the work, where 3.1c's scan (scan_player_jobs) advances one
// search on a budget the players share.
//
// A tick has three steps. choose() picks the units and brings the movement
// maps up to date; search() finds their routes; finish() hands the routes to
// the navigators. search() writes only what this object and the search worker
// own, so it gives the same routes on whichever thread it runs, as long as
// the match holds still meanwhile. Each search pays for the routes booked by
// the ones before it, so they run one after another.
#pragma once

#include "oa/sim/ground_orders/crowd_routes.hpp"
#include "oa/sim/ground_orders/movement_map.hpp"
#include "oa/sim/ground_orders/search_worker.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <span>

namespace oa::sim::ground_orders {

/// The most searches begun in a tick.
inline constexpr uint32_t group_search_limit = 64;

/// No search begins once those before it in the tick expanded this many cells.
inline constexpr uint32_t group_expansion_limit = 64000;

/// More units than this waiting at once are searched for with a raised distance weight.
inline constexpr uint32_t group_quiet_units = 64;

/// The most cells one search holds open.
inline constexpr uint32_t group_open_limit = 65536;

/// The most bytes all players' booking counts take.
inline constexpr uint64_t group_crowd_byte_limit = 96ull << 20;

/// What the match tells of one unit with a ground navigator of its own.
struct GroupSearchUnit {
    sim::simulation_state::Unit* unit{};
    Navigation* navigation{};
    MovementMap* map{};       ///< its movement class's map
    uint32_t* changed_tick{}; ///< the tick it last changed cell
    uint32_t generation{};    ///< tells a slot's units apart
    int32_t speed{};          ///< its type's top speed, 16.16 world units a tick
    uint8_t player{};
    bool blocked{};  ///< another unit is in its way
    bool searches{}; ///< its player is in the game, so its searches are served
};

/// How the searches reach the match's units.
struct GroupSearchAccess {
    void* context{};
    /// Describes the unit in a slot.
    ///
    /// @param context GroupSearchAccess::context
    /// @param slot unit slot
    /// @param[out] unit the unit
    /// @return false when the slot holds no unit with a ground navigator of its own
    bool (*unit)(void* context, uint32_t slot, GroupSearchUnit& unit){};
    /// Lists every unit with a movement object but one, for a map whose projection moves.
    ///
    /// @param context GroupSearchAccess::context
    /// @param slot the unit left out
    /// @param map the map the list is for
    /// @return the units; read before the next call
    std::span<const OccupancyChange> (*others)(
        void* context, uint32_t slot, const MovementMap& map
    ){};
    /// Gives a unit's navigator its route, or none.
    ///
    /// @param context GroupSearchAccess::context
    /// @param slot unit slot
    /// @param route the route, empty when no way was found
    void (*publish)(void* context, uint32_t slot, std::span<const RoutePoint> route){};
};

/// What the last tick's searches did.
struct GroupSearchCounts {
    uint32_t waiting{};  ///< units that waited for a search
    uint32_t begun{};    ///< searches begun
    uint32_t found{};    ///< searches that found a route
    uint32_t expanded{}; ///< cells expanded
};

/// The group searches of a match.
class GroupSearches {
  public:

    /// Sizes the state for a match and empties it.
    ///
    /// @param slots unit slots, slot 0 included; at most 65536
    /// @param width map width in cells
    /// @param height map height in cells
    /// @param own_ground_cells the most cells a searching unit's rectangle covers: its footprint
    ///        with its class's and one more, on each axis
    void allocate(uint32_t slots, uint32_t width, uint32_t height, uint32_t own_ground_cells);

    /// Picks the units to search for and brings their movement maps up to date.
    ///
    /// @param access the match's units
    /// @param tick current game tick
    /// @param weight the base distance weight, 16.16
    /// @param viewer the player at this machine, whose booking counts are made first
    void choose(const GroupSearchAccess& access, uint32_t tick, int32_t weight, uint8_t viewer);

    /// Searches for the chosen units, one after another.
    ///
    /// @param worker the search worker
    /// @param sight_grid one bit a player for each 32-unit cell the player has seen
    /// @param width world width in cells
    /// @param height world height in cells
    void search(
        SearchWorker& worker, std::span<const uint16_t> sight_grid, uint32_t width, uint32_t height
    );

    /// Gives the units their routes, in the order they were chosen.
    ///
    /// A unit that is gone, or that has another goal or search since, gets none.
    ///
    /// @param access the match's units
    void finish(const GroupSearchAccess& access);

    /// Prepares a unit's navigator for a new goal.
    ///
    /// A route still held back is delivered first. A unit on its way is then
    /// searched for on the next tick, not after 3.1c's wait.
    ///
    /// @param access the match's units
    /// @param slot the unit's slot
    /// @param[in,out] navigation its navigator
    /// @param next the new goal, or null
    /// @param tick current game tick
    void goal_changes(
        const GroupSearchAccess& access,
        uint32_t slot,
        Navigation& navigation,
        const Goal* next,
        uint32_t tick
    );

    /// Returns what the last tick's searches did.
    [[nodiscard]] const GroupSearchCounts& counts() const noexcept { return counts_; }

    /// Returns a player's booking counts; no counts before the player's first search.
    ///
    /// @param player the player
    /// @return the counts
    [[nodiscard]] CrowdCounts crowd(uint8_t player) const noexcept;

    /// Returns the bytes of the turns a save keeps: the slot each list of units was served up to.
    [[nodiscard]] std::span<const uint8_t> turn_bytes() const noexcept;
    /// Replaces the turns with those of a save.
    ///
    /// @param bytes the saved bytes
    /// @return false, changing nothing, when they do not fit
    [[nodiscard]] bool restore_turns(std::span<const uint8_t> bytes) noexcept;
    /// Returns the bytes of the units' state a save keeps: their found routes' ticks and bookings.
    [[nodiscard]] std::span<const uint8_t> route_bytes() const noexcept;
    /// Replaces the units' state with that of a save, and counts its bookings afresh.
    ///
    /// @param bytes the saved bytes
    /// @return false, changing nothing, when they do not fit
    [[nodiscard]] bool restore_routes(std::span<const uint8_t> bytes);

  private:

    /// Units waiting for the first time, or whose route ran out, come before
    /// those that ask again.
    static constexpr std::size_t list_count = 2;

    /// What a slot keeps between ticks. Saved as it is, so without padding.
    struct SlotState {
        uint32_t found_tick{}; ///< the tick of the last search when it found a route, else 0
        BookedRoute route{};
    };

    static_assert(sizeof(SlotState) == 92);

    /// One unit chosen this tick.
    struct Job {
        sim::simulation_state::Unit* unit{};
        Navigation* navigation{};
        MovementMap* map{};
        Goal* goal{};    ///< the unit's goal, compared when the route is delivered
        Goal searched{}; ///< its copy, which raises no event on the order
        OwnGround own{};
        OwnGroundSource source{};
        uint32_t slot{}, generation{};
        uint32_t tick{};         ///< the search tick the job gave the navigator
        uint32_t earlier_tick{}; ///< the one it had
        int32_t speed{};
        uint32_t order_events{};
        uint32_t point_count{};
        std::array<RoutePoint, navigation_capacity> points{};
        BookedRoute route{};
        uint8_t player{}, list{};
        bool begun{}, waiting{}; ///< searched for; not delivered yet
    };

    /// Lists the waiting units and gives back what every unit passed of its booking.
    ///
    /// @param access the match's units
    /// @param tick current game tick
    void list_units(const GroupSearchAccess& access, uint32_t tick);
    /// Turns a waiting unit into the next job.
    ///
    /// @param access the match's units
    /// @param slot the unit's slot
    /// @param list the list it waited in
    /// @param tick current game tick
    void add_job(const GroupSearchAccess& access, uint32_t slot, uint8_t list, uint32_t tick);
    /// Makes a player's booking counts, unless they exist or no memory is left for them.
    ///
    /// @param player the player
    void make_crowd(uint8_t player);
    /// Runs one search and books its route.
    ///
    /// @param[in,out] job the job
    /// @param worker the search worker
    /// @param sight_grid the players' seen cells
    /// @param width world width in cells
    /// @param height world height in cells
    /// @return cells expanded
    uint32_t run_job(
        Job& job,
        SearchWorker& worker,
        std::span<const uint16_t> sight_grid,
        uint32_t width,
        uint32_t height
    );
    /// Delivers one job's route when its unit still waits for it.
    ///
    /// @param access the match's units
    /// @param[in,out] job the job
    void deliver(const GroupSearchAccess& access, Job& job);
    /// Gives back a route's booking.
    ///
    /// @param[in,out] route the route
    void release(BookedRoute& route) noexcept;

    uint32_t slot_count_{}, columns_{}, rows_{}, job_count_{};
    int32_t weight_{};
    uint32_t own_ground_cells_{};
    std::unique_ptr<SlotState[]> slots_;
    std::unique_ptr<uint8_t[]> own_ground_;
    std::unique_ptr<Job[]> jobs_;
    std::array<std::unique_ptr<uint16_t[]>, OA_PLAYER_COUNT> crowds_{};
    std::array<std::unique_ptr<uint16_t[]>, list_count> lists_{};
    std::array<uint32_t, list_count> list_sizes_{};
    std::array<uint32_t, list_count> turns_{};
    GroupSearchCounts counts_{};
};

} // namespace oa::sim::ground_orders
