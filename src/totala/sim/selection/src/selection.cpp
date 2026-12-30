// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/selection.hpp"
#include "oa/base/game_math/wrap.hpp"
#include "oa/base/geometry/camera.hpp"
#include "oa/sim/selection_shared.hpp"

#include "oa/sim/simulation_state.hpp"

#include <cstring>

namespace oa::sim::selection {
namespace {

namespace shared = oa::sim::selection_shared;

inline constexpr uint32_t occupancy_air = 1;

// High word of a 16.16 value, sign-extended.
using oa::base::game_math::signed_high_word;

// Inclusive point-in-rectangle test.
bool contains(const Rect32& rect, int32_t x, int32_t y) noexcept {
    return rect.x1 <= x && x <= rect.x2 && rect.y1 <= y && y <= rect.y2;
}

bool selectable(const World& world, const Unit& unit) {
    return oa::sim::simulation_state::unit_selectable(world, unit);
}

Player* local_player(World& world) noexcept {
    return world_player(&world, world.game.local_player_index);
}

// Inclusive unit range of a player as a [first, first + count) slice.
template <typename W, typename F>
void for_player_units(W& world, const Player& player, F&& visit) {
    uint32_t count = 0;
    Unit* first = world_player_units(const_cast<World*>(&world), &player, &count);
    for (uint32_t i = 0; i < count; ++i)
        if (!visit(first[i]))
            return;
}

void mark_selection_changed(World& world) noexcept {
    world.game.frame_flags =
        static_cast<uint16_t>(world.game.frame_flags | frame_flag_selection_changed);
}

void reset_command(const Hooks& hooks) {
    if (hooks.reset_command != nullptr)
        hooks.reset_command(hooks.context);
}

void speak(const Hooks& hooks, const Unit& unit) {
    if (hooks.speak != nullptr)
        hooks.speak(hooks.context, unit, speech_selected);
}

void center_camera(const Hooks& hooks, const FixedVec3& position) {
    if (hooks.center_camera != nullptr)
        hooks.center_camera(hooks.context, position, true);
}

bool is_unmarked_live(const Unit& unit) noexcept {
    return unit.type_index != 0 && (unit.flags & cycle_marks) == 0;
}

void set_squad(const Hooks& hooks, Unit& unit, int32_t squad) {
    if (hooks.set_squad != nullptr)
        hooks.set_squad(hooks.context, unit, squad);
}

// The unit an id names when it carries the selection bit. Id 0 names no unit.
Unit* selected_unit_at(World& world, uint16_t id) noexcept {
    Unit* unit = id != 0 ? world_unit_at(&world, id) : nullptr;
    return unit != nullptr && (unit->flags & OA_UNIT_FLAG_SELECTED) != 0 ? unit : nullptr;
}

// The game unit record, read by field name. Map coordinates are the whole
// numbers the box test and the squad average already use.
struct TaAccess {
    static uint32_t type_id(const Unit& unit) noexcept { return unit.type_index; }

    static uint32_t flags(const Unit& unit) noexcept { return unit.flags; }

    static void set_flags(Unit& unit, uint32_t value) noexcept { unit.flags = value; }

    static int32_t squad(const Unit& unit) noexcept { return unit.squad; }

    static int32_t map_x(const Unit& unit) noexcept { return signed_high_word(unit.position.x); }

    static int32_t map_y(const Unit& unit) noexcept { return signed_high_word(unit.position.y); }

    static int32_t map_z(const Unit& unit) noexcept { return signed_high_word(unit.position.z); }
};

// The same fields, with the row a unit is drawn at, its ground row less half
// its height, as its place down the map.
struct TaDrawnAccess : TaAccess {
    static int32_t map_z(const Unit& unit) noexcept {
        return base::geometry::view_row(unit.position.y, unit.position.z);
    }
};

shared::TypeBits type_bits_of(const TypeMask& mask) noexcept {
    return {mask.words, mask.word_count * 32u};
}

struct UnitSpan {
    Unit* first{};
    uint32_t count{};
};

UnitSpan units_of(World& world, const Player* player) noexcept {
    UnitSpan span;
    if (player != nullptr)
        span.first = world_player_units(&world, player, &span.count);
    return span;
}

struct ConstUnitSpan {
    const Unit* first{};
    uint32_t count{};
};

ConstUnitSpan units_of(const World& world) noexcept {
    ConstUnitSpan span;
    const Player* player = world_player(&world, world.game.local_player_index);
    if (player != nullptr)
        span.first = world_player_units(const_cast<World*>(&world), player, &span.count);
    return span;
}

} // namespace

Rect32 game_view_rect(const World& world) noexcept {
    return world.game.battlefield_rect;
}

void collect_visible_units(World& world, const VisibleLists& lists, const Hooks& hooks) {
    const Game& game = world.game;
    const Rect32 view = game_view_rect(world);
    const Player* viewer = world_player(&world, game.viewpoint_player);
    const auto camera_x = static_cast<int32_t>(game.camera_x);
    const auto camera_y = static_cast<int32_t>(game.camera_y);
    world.game.hot_unit_count = shared::collect_visible_units(
        world.units,
        world.unit_slot_count,
        view,
        camera_x - view_origin_x,
        camera_y - view_origin_y,
        [&](const Unit& unit, const auto& inside) {
            if (unit.type_index == 0)
                return false;
            const UnitDef* def = world_unit_def_of(&world, &unit);
            if (!def)
                return false;
            const MapPlot* plot = nullptr;
            if ((unit.flags & OA_UNIT_FLAG_OCCUPANCY_MASK) != occupancy_air)
                plot = world_plot(&world, unit.position.x >> 20, unit.position.z >> 20);
            if (!inside(
                    signed_high_word(unit.position.x),
                    signed_high_word(unit.position.y),
                    signed_high_word(unit.position.z),
                    signed_high_word(def->bounds_min_x),
                    signed_high_word(def->bounds_min_y),
                    signed_high_word(def->bounds_min_z),
                    signed_high_word(def->bounds_max_x),
                    signed_high_word(def->model_height),
                    signed_high_word(def->bounds_max_z),
                    plot
                ))
                return false;
            return unit.owner_index == game.viewpoint_player ||
                   (viewer && hooks.player_sees_unit &&
                    hooks.player_sees_unit(hooks.context, world, *viewer, unit));
        },
        [&](const Unit& unit, uint32_t index) {
            if (index < lists.unit_capacity)
                lists.units[index] = unit.id;
        }
    );
}

bool unit_listed(const World& world, const VisibleLists& lists, uint16_t unit) noexcept {
    return shared::id_listed(lists.units, world.game.hot_unit_count, lists.unit_capacity, unit);
}

void clear_selection(World& world, const Hooks& hooks) {
    shared::clear_flag_bits<Unit, TaAccess>(
        world.units,
        world.unit_slot_count,
        OA_UNIT_FLAG_SELECTED | OA_UNIT_FLAG_CYCLE_VISITED | OA_UNIT_FLAG_CYCLE_SKIP,
        [](const Unit&) noexcept { return true; }
    );
    if (hooks.selection_cleared != nullptr)
        hooks.selection_cleared(hooks.context);
}

void select_all(World& world, const Hooks& hooks) {
    if (const Player* player = local_player(world)) {
        for_player_units(world, *player, [&](Unit& unit) {
            if (selectable(world, unit)) {
                unit.flags |= OA_UNIT_FLAG_SELECTED;
                world.game.panel_unit_id = 0;
            }
            return true;
        });
    }
    reset_command(hooks);
    mark_selection_changed(world);
}

void select_matching_types(World& world, const Hooks& hooks, uint32_t type_bits) {
    data::defs::CategoryMaskStorage storage;
    TypeMask mask = data::defs::category_mask_over(storage, type_bits);
    const UnitSpan span = units_of(world, local_player(world));
    shared::select_matching<Unit, TaAccess>(
        span.first,
        span.count,
        type_bits_of(mask),
        OA_UNIT_FLAG_SELECTED,
        [](const Unit& unit) noexcept { return (unit.flags & OA_UNIT_FLAG_SELECTED) != 0; },
        [&](const Unit& unit) noexcept { return selectable(world, unit); },
        [](const Unit&) noexcept { return true; }
    );
    world.game.panel_unit_id = 0;
    reset_command(hooks);
    mark_selection_changed(world);
}

void apply_type_mask_selection(
    World& world, const TypeMask& mask, bool additive, const Hooks& hooks
) {
    const UnitSpan span = units_of(world, local_player(world));
    shared::apply_type_mask<Unit, TaAccess>(
        span.first,
        span.count,
        type_bits_of(mask),
        additive,
        OA_UNIT_FLAG_SELECTED,
        [&](const Unit& unit) noexcept { return selectable(world, unit); },
        [](const Unit&) noexcept { return true; }
    );
    world.game.panel_unit_id = 0;
    reset_command(hooks);
    mark_selection_changed(world);
}

void select_type_mask_on_screen(
    World& world, const VisibleLists& lists, const TypeMask& mask, bool additive, const Hooks& hooks
) {
    const UnitSpan span = units_of(world, local_player(world));
    shared::apply_type_mask<Unit, TaAccess>(
        span.first,
        span.count,
        type_bits_of(mask),
        additive,
        OA_UNIT_FLAG_SELECTED,
        [&](const Unit& unit) noexcept { return selectable(world, unit); },
        [&](const Unit& unit) noexcept { return unit_listed(world, lists, unit.id); }
    );
    world.game.panel_unit_id = 0;
    reset_command(hooks);
    mark_selection_changed(world);
}

void select_visible_units(World& world, const VisibleLists& lists, const Hooks& hooks) {
    clear_selection(world, hooks);
    const int32_t count = world.game.hot_unit_count;
    if (count <= 0)
        return;
    const int32_t selected = shared::select_listed<Unit, TaAccess>(
        lists.units,
        count,
        lists.unit_capacity,
        OA_UNIT_FLAG_SELECTED,
        [&](uint16_t id) noexcept { return world_unit_at(&world, id); },
        [&](const Unit& unit) noexcept {
            return selectable(world, unit) && unit.owner_index == world.game.local_player_index;
        }
    );
    if (selected > 0) {
        reset_command(hooks);
        world.game.panel_unit_id = 0;
        mark_selection_changed(world);
    }
}

void clear_cycle_marks(World& world) noexcept {
    shared::clear_flag_bits<Unit, TaAccess>(
        world.units, world.unit_slot_count, cycle_marks, [](const Unit&) noexcept { return true; }
    );
}

Unit* next_selected_unit(World& world, const Unit* from, bool backward) noexcept {
    const Player* player = local_player(world);
    if (player == nullptr)
        return nullptr;
    const uint16_t first = player->base_unit_id;
    const uint16_t last = player->last_unit_id;
    uint16_t start = from != nullptr ? from->id : 0;
    if (start < first || start > last)
        start = first;
    return shared::next_selected<Unit>(first, last, start, backward, [&](uint16_t id) noexcept {
        return selected_unit_at(world, id);
    });
}

void mark_visible_local(World& world, const VisibleLists& lists) noexcept {
    const auto count = static_cast<uint32_t>(world.game.hot_unit_count);
    shared::mark_listed<Unit, TaAccess>(
        lists.units,
        count,
        lists.unit_capacity,
        OA_UNIT_FLAG_CYCLE_SKIP,
        OA_UNIT_FLAG_CYCLE_VISITED,
        [&](uint16_t id) noexcept { return world_unit_at(&world, id); },
        [&](const Unit& unit) noexcept { return unit.owner_index == world.game.local_player_index; }
    );
}

namespace {

/// Selects the local player's selectable units a test takes
/// (select_units_where).
template <typename InBox>
bool select_units_taken(
    World& world, const VisibleLists& lists, bool toggle, const Hooks& hooks, InBox&& in_box
) {
    if (!toggle)
        clear_selection(world, hooks);
    const UnitSpan span = units_of(world, local_player(world));
    const shared::PickResult<Unit> picked = shared::select_where<Unit, TaAccess>(
        span.first,
        span.count,
        toggle,
        OA_UNIT_FLAG_SELECTED,
        [&](const Unit& unit) noexcept { return selectable(world, unit); },
        [&](const Unit& unit) noexcept { return in_box(unit); }
    );
    world.game.panel_unit_id = 0;
    clear_cycle_marks(world);
    mark_visible_local(world, lists);
    if (picked.changed)
        mark_selection_changed(world);
    if (picked.selected == 0)
        return false;
    if (picked.selected == 1)
        speak(hooks, *picked.last);
    else if (hooks.play_sound != nullptr)
        hooks.play_sound(hooks.context, sound_select_multiple);
    return true;
}

} // namespace

bool select_units_where(
    World& world,
    const VisibleLists& lists,
    bool toggle,
    const Hooks& hooks,
    bool (*in_box)(void* context, const Unit& unit),
    void* context
) {
    return select_units_taken(world, lists, toggle, hooks, [&](const Unit& unit) {
        return in_box != nullptr && in_box(context, unit);
    });
}

bool select_units_in_box(World& world, const VisibleLists& lists, bool toggle, const Hooks& hooks) {
    const Game& game = world.game;
    const auto camera_x = static_cast<int32_t>(game.camera_x);
    const auto camera_y = static_cast<int32_t>(game.camera_y);
    const shared::ScreenBox box = shared::screen_box(
        game.drag_start[0],
        game.drag_start[1],
        game.drag_start[2],
        game.drag_end[0],
        game.drag_end[1],
        game.drag_end[2],
        camera_x,
        camera_y,
        view_origin_x,
        view_origin_y
    );
    return select_units_taken(world, lists, toggle, hooks, [&](const Unit& unit) {
        return shared::unit_in_screen_box<Unit, TaAccess>(
            unit, box, camera_x, camera_y, view_origin_x, view_origin_y
        );
    });
}

void select_cursor_unit(World& world, const VisibleLists& lists, bool toggle, const Hooks& hooks) {
    const uint16_t id = world.game.cursor_unit_id;
    if (id == 0)
        return;
    Unit* unit = world_unit_at(&world, id);
    if (unit == nullptr || unit->owner_index != world.game.local_player_index ||
        !oa::sim::simulation_state::unit_selectable(world, *unit, hooks.unfinished_factories))
        return;
    if (!toggle) {
        clear_selection(world, hooks);
        mark_visible_local(world, lists);
        unit->flags |= OA_UNIT_FLAG_SELECTED;
        speak(hooks, *unit);
    } else {
        unit->flags ^= OA_UNIT_FLAG_SELECTED;
        if ((unit->flags & OA_UNIT_FLAG_SELECTED) != 0)
            speak(hooks, *unit);
        world.game.panel_unit_id = 0;
    }
    mark_selection_changed(world);
}

uint16_t unit_under_pointer(const World& world, const VisibleLists& lists, const Hooks& hooks) {
    const Game& game = world.game;
    const auto pointer_x = static_cast<int32_t>(game.pointer_state[0]);
    const auto pointer_y = static_cast<int32_t>(game.pointer_state[1]);
    const Rect32 view = game_view_rect(world);
    uint16_t picked = 0;
    if (contains(view, pointer_x, pointer_y)) {
        if (lists.units == nullptr)
            return 0;
        int32_t best = pick_no_score;
        for (int32_t i = 0;
             i < game.hot_unit_count && static_cast<uint32_t>(i) < lists.unit_capacity;
             ++i) {
            const Unit* unit = world_unit_at(&world, lists.units[i]);
            if (unit == nullptr || unit->type_index == 0 || hooks.pointer_hits_unit == nullptr ||
                !hooks.pointer_hits_unit(hooks.context, world, *unit, pointer_x, pointer_y))
                continue;
            const UnitDef* def = world_unit_def_of(&world, unit);
            if (def == nullptr)
                continue;
            const auto half_height =
                static_cast<int32_t>((static_cast<int64_t>(def->size_y) * 0x8000) >> 16);
            const auto score = static_cast<int32_t>(
                (static_cast<int64_t>(def->size_x) *
                 static_cast<int64_t>(def->size_z + half_height)) >>
                16
            );
            if (score < best) {
                best = score;
                picked = unit->id;
            }
        }
    } else if (contains(lists.radar_picture, pointer_x, pointer_y)) {
        int32_t best = radar_pick_no_score;
        if (lists.radar == nullptr)
            return 0;
        for (int32_t i = 0;
             i < lists.radar_count && static_cast<uint32_t>(i) < lists.radar_capacity;
             ++i) {
            const RadarHotUnit& blip = lists.radar[i];
            const int32_t dx = blip.x - pointer_x;
            const int32_t dy = blip.y - pointer_y;
            const int32_t distance = dx * dx + dy * dy;
            if (distance < radar_pick_radius_sq && distance < best) {
                best = distance;
                picked = blip.unit_id;
            }
        }
    }
    return picked;
}

Unit* next_unmarked_unit(World& world) {
    Player* player = local_player(world);
    if (player == nullptr)
        return nullptr;
    Unit* found = nullptr;
    const auto scan = [&](Unit& unit) {
        if (is_unmarked_live(unit)) {
            found = &unit;
            return false;
        }
        return true;
    };
    for_player_units(world, *player, scan);
    if (found != nullptr)
        return found;
    clear_cycle_marks(world);
    for_player_units(world, *player, scan);
    return found;
}

void cycle_next_unit(World& world, const VisibleLists& lists, const Hooks& hooks) {
    Unit* unit = next_unmarked_unit(world);
    if (unit == nullptr)
        return;
    world.game.cycle_unit_id = unit->id;
    center_camera(hooks, unit->position);
    collect_visible_units(world, lists, hooks);
    mark_visible_local(world, lists);
    unit->flags = (unit->flags & ~OA_UNIT_FLAG_CYCLE_SKIP) | OA_UNIT_FLAG_CYCLE_VISITED;
}

void find_commander(World& world, bool select, const Hooks& hooks) {
    Player* player = world_player(&world, world.game.viewpoint_player);
    if (player == nullptr)
        return;
    const PlayerSetupInfo* info = world_player_info(&world, player);
    const Side* side_record = info != nullptr ? world_side(&world, info->side) : nullptr;
    const char* commander = side_record != nullptr ? side_record->commander : "";
    Unit* found = nullptr;
    for_player_units(world, *player, [&](Unit& unit) {
        const UnitDef* def = world_unit_def_of(&world, &unit);
        if (selectable(world, unit) && def != nullptr &&
            std::strcmp(def->unit_name, commander) == 0) {
            found = &unit;
            return false;
        }
        return true;
    });
    if (found == nullptr)
        return;
    if (hooks.stop_follow != nullptr)
        hooks.stop_follow(hooks.context);
    center_camera(hooks, found->position);
    if (!select)
        return;
    reset_command(hooks);
    clear_selection(world, hooks);
    found->flags |= OA_UNIT_FLAG_SELECTED;
    mark_selection_changed(world);
}

void follow_commander(World& world, data::defs::CategoryRegistry& categories) {
    const TypeMask* commanders =
        data::defs::category_registry_find_or_add(&categories, commander_category);
    const Player* player = local_player(world);
    if (commanders == nullptr || player == nullptr)
        return;
    for_player_units(world, *player, [&](Unit& unit) {
        if (data::defs::category_mask_contains(commanders, unit.type_index))
            world.game.follow_unit = world_unit_ref(&world, &unit);
        return true;
    });
}

void follow_next_selected(World& world, bool backward) noexcept {
    const Unit* followed = world_unit(&world, world.game.follow_unit);
    world.game.follow_unit = world_unit_ref(&world, next_selected_unit(world, followed, backward));
}

void select_next_viewpoint_unit(World& world, const Hooks& hooks) {
    uint32_t count = 0;
    Player* player = world_player(&world, world.game.viewpoint_player);
    Unit* units = player != nullptr ? world_player_units(&world, player, &count) : nullptr;
    Unit* first = nullptr;
    uint32_t at = 0;
    for (; at < count; ++at) {
        if (!selectable(world, units[at]))
            continue;
        if (first == nullptr)
            first = &units[at];
        if ((units[at].flags & OA_UNIT_FLAG_SELECTED) != 0) {
            clear_selection(world, hooks);
            break;
        }
    }
    if (first != nullptr) {
        do
            ++at;
        while (at < count && !selectable(world, units[at]));
        if (at < count) {
            units[at].flags |= OA_UNIT_FLAG_SELECTED;
            world.game.panel_unit_id = 0;
        } else
            first->flags |= OA_UNIT_FLAG_SELECTED;
    }
    mark_selection_changed(world);
}

void assign_squad(World& world, int32_t squad, const Hooks& hooks) {
    const Player* player = local_player(world);
    if (player == nullptr)
        return;
    const UnitSpan span = units_of(world, player);
    shared::assign_squad<Unit, TaAccess>(
        span.first,
        span.count,
        squad,
        OA_UNIT_FLAG_SELECTED,
        [](const Unit& unit) noexcept { return unit.type_index != 0; },
        [&](Unit& unit, int32_t number) { set_squad(hooks, unit, number); }
    );
}

bool select_squad(World& world, int32_t squad, bool add, const TypeMask& skip, const Hooks& hooks) {
    const bool skip_types =
        squad_has_type(world, squad, skip) && squad_has_armed_unit(world, squad);
    // A recall of a squad that is already exactly the selection centres the
    // view on the average of the places the units are drawn (whole map pixels,
    // divided as integers), however long after the first press, and stops
    // following a unit. 3.1c's recall leaves the camera alone; this is OA's.
    shared::SquadRecall<Unit> recall;
    recall.already = false;
    if (const Player* player = local_player(world)) {
        const UnitSpan span = units_of(world, player);
        recall = shared::recall_squad<Unit, TaDrawnAccess>(
            span.first,
            span.count,
            squad,
            add,
            OA_UNIT_FLAG_SELECTED,
            [&](const Unit& unit) noexcept { return selectable(world, unit); },
            [&](const Unit& unit) noexcept {
                return skip_types && unit.squad == squad &&
                       data::defs::category_mask_contains(&skip, unit.type_index);
            }
        );
    }
    reset_command(hooks);
    world.game.panel_unit_id = 0;
    mark_selection_changed(world);
    if (recall.already && recall.members > 0) {
        if (hooks.stop_follow != nullptr)
            hooks.stop_follow(hooks.context);
        const auto pack = [](int32_t total, int32_t count) {
            return static_cast<int32_t>(static_cast<uint32_t>(total / count) << 16);
        };
        center_camera(
            hooks,
            FixedVec3{pack(recall.sum_x, recall.members), 0, pack(recall.sum_z, recall.members)}
        );
    }
    return recall.selected > 0;
}

bool squad_has_type(const World& world, int32_t squad, const TypeMask& mask) {
    const ConstUnitSpan span = units_of(world);
    return shared::any_where(span.first, span.count, [&](const Unit& unit) noexcept {
        return selectable(world, unit) && unit.squad == squad &&
               data::defs::category_mask_contains(&mask, unit.type_index);
    });
}

bool squad_has_armed_unit(const World& world, int32_t squad) {
    const ConstUnitSpan span = units_of(world);
    return shared::any_where(span.first, span.count, [&](const Unit& unit) noexcept {
        return selectable(world, unit) && unit.squad == squad &&
               (unit.flags & OA_UNIT_FLAG_HAS_WEAPONS) != 0;
    });
}

} // namespace oa::sim::selection
