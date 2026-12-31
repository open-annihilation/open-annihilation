// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The marks drawn over the battle for orders: the building to place and the
// queued orders shown while Shift is held.

#include "match_setup.hpp"

#include "match_display.hpp"
#include "match_radar.hpp"

#include "oa/formats/gaf.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/combat/model.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/present/core/drawing_lock.hpp"
#include "oa/kingdoms/present/core/interface_drawing.hpp"
#include "oa/kingdoms/present/effects/world_effects.hpp"
#include "oa/kingdoms/present/scene/frame.hpp"
#include "oa/kingdoms/present/view/camera.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/kingdoms/sim/script/binding.hpp"
#include "oa/kingdoms/ui/console/labels.hpp"
#include "oa/kingdoms/ui/gui/text_handler.hpp"
#include "oa/kingdoms/ui/hud/desktop.hpp"
#include "oa/kingdoms/ui/hud/order_marks.hpp"
#include "oa/kingdoms/ui/hud/readout.hpp"
#include "oa/kingdoms/ui/text/startup.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace oa::kingdoms::app {

namespace {

/// Resolves the owner of the HUD's selection and placement drawing services.
Setup& preview_match(void* context) {
    return display_match(static_cast<ui::hud::BattleView*>(context)->hooks.context);
}

/// Tests a map point against the view that is drawn, turned or from above.
int32_t mark_in_view(void* owner, const sim::map::CellPoint& point) {
    auto& state = match(owner);
    present::core::PicturePoint at{};
    return state.turned_reach ? turned_place(state, point, at)
                              : present::view::console_test_point_in_view(state.game, point);
}

} // namespace

namespace match_calls {

ui::hud::MarkView order_mark_view(Setup& active) {
    const auto& box = drawn_area(active);
    // The ShowRanges command has no handler yet, so the range display stays off.
    ui::hud::MarkView view{active.game, active.battle.plots, {box.x1, box.y1, box.x2, box.y2}};
    auto& hooks = view.hooks;
    hooks.context = &active;
    hooks.visible = mark_in_view;
    hooks.kind_flags = [](void* owner, uint8_t kind) {
        return ui::console::sim_named_record_at(match(owner).labels, kind).options;
    };
    hooks.kind_cursor = [](void* owner, uint8_t kind) {
        return ui::console::sim_named_record_at(match(owner).labels, kind).script.code;
    };
    hooks.unit = [](void* owner, oa_ref32 ref) -> const KingdomsUnit& {
        return *match(owner).pieces.hooks.unit_for_ref(owner, ref);
    };
    hooks.definition = [](void* owner, oa_ref32 ref) -> const KingdomsUnitDef& {
        return match(owner).definitions.at(ref);
    };
    hooks.weapon = [](void* owner, oa_ref32 ref) -> const KingdomsWeapon& {
        const auto& weapons = match(owner).weapons;
        if (!ref || ref >= weapons.size())
            records::not_implemented("order mark weapon");
        return weapons[ref];
    };
    hooks.in_sight = [](void* owner, oa_ref32 seat, const KingdomsUnit& target) {
        const auto* viewer = match(owner).activity.player_from_ref(owner, seat);
        if (!viewer)
            records::not_implemented("order mark seat");
        return unit_in_sight(owner, *viewer, target);
    };
    hooks.label =
        [](void* owner, int32_t x, int32_t y, const char* text, int32_t slot, int32_t limit) {
            auto& state = match(owner);
            const auto& h = state.battle.hooks;
            const auto lock = h.text_lock(h.context);
            const auto& ui = h.enter(h.context, lock);
            ui::text::startup::text_draw_glyphs(ui, x, y, text, slot, limit, state.battle.text);
            h.leave(h.context, lock);
        };
    hooks.draw = active.software->drawing();
    hooks.state = [](void* owner, oa_ref32 device, uint32_t mode, uint32_t value) {
        software_render_property(
            display_backend(match(owner), device).record,
            static_cast<int32_t>(mode),
            static_cast<int32_t>(value)
        );
    };
    hooks.submit = [](void* owner,
                      oa_ref32 device,
                      uint32_t primitive,
                      std::span<const present::core::HandlerVertex> vertices) {
        auto& state = match(owner);
        const auto kind = static_cast<int32_t>(primitive);
        // The marks submit only the lines of range rings and target rings, so
        // a batch of lines joins the frame's record as rings.
        auto& display = *state.software;
        if (display.recording &&
            present::scene::record_ring(
                display.world, kind, vertices, display.places_of(vertices.size())
            )) {
            display.placed.clear();
            return;
        }
        const auto& draw = state.order_marks.draw.device;
        draw.lines(draw.context, device, kind, vertices);
    };
    hooks.sprites = active.world_effects.pictures;
    if (active.camera && active.camera->places_points())
        hooks.screen =
            [](void* owner, const sim::map::CellPoint& point, present::core::PicturePoint& at) {
                return turned_place(match(owner), point, at);
            };
    return view;
}

ui::hud::DragHooks placement_drawing(ui::hud::BattleView& view) {
    auto draw = selection_drawing(view);
    draw.definition = [](void* context, oa_ref32 ref) -> KingdomsUnitDef& {
        auto& state = preview_match(context);
        return state.definitions.at((ref - state.game.unit_defs) / sizeof(KingdomsUnitDef));
    };
    draw.clear = [](void* context) {
        auto& hooks = preview_match(context).scripts.hooks;
        hooks.unlock(hooks.context);
    };
    draw.object_name = [](void* context, KingdomsUnitDef& def) {
        return preview_match(context).types.units.at(def.id).assets.object_name.c_str();
    };
    draw.load = [](void* context, const char* name) {
        auto& hooks = preview_match(context).scripts.hooks;
        return hooks.geometry(hooks.context, name);
    };
    draw.model = [](void* context, KingdomsUnitDef& def) {
        return sim::script::unit_model(def, def.unitname, preview_match(context).scripts.hooks);
    };
    draw.height = [](void* context, oa_ref32 root) {
        auto& hooks = preview_match(context).scripts.hooks;
        return hooks.height(hooks.context, root);
    };
    draw.make = [](void* context, oa_ref32 root, oa_ref32 palette) {
        auto& hooks = preview_match(context).scripts.hooks;
        return hooks.allocate_object(hooks.context, root, palette);
    };
    draw.machine = [](void* context, oa_ref32 model) -> KingdomsModelObject& {
        return sim::script::model_object(preview_match(context).scripts, model);
    };
    draw.state = [](void* context, oa_ref32 device, uint32_t mode) {
        const auto& hooks = static_cast<ui::hud::BattleView*>(context)->hooks;
        hooks.state(hooks.context, device, static_cast<int32_t>(mode));
    };
    draw.draw_model = [](void* context, KingdomsUnit& unit) {
        const auto& hooks = static_cast<ui::hud::BattleView*>(context)->hooks;
        hooks.model(hooks.context, unit);
    };
    draw.frame = [](void* context, oa_ref32 sequence, int32_t index) {
        auto& state = preview_match(context);
        const auto* frame = formats::gaf::frame_at(state.animations.sequence(sequence), index);
        const auto pixels = state.radar_images.access();
        return pixels.refer(pixels.context, frame);
    };
    draw.picture = [](void* context,
                      oa_ref32 frame,
                      int32_t x,
                      int32_t y,
                      uint8_t shadow,
                      int32_t fade,
                      uint32_t alpha) {
        auto& state = preview_match(context);
        const auto pixels = state.radar_images.access();
        const auto* picture =
            reinterpret_cast<const formats::gaf::Frame*>(pixels.resolve(pixels.context, frame));
        const auto& images = state.world_effects.pictures;
        images.draw(images.context, picture, x, y, shadow, fade, alpha);
    };
    draw.place = [](void* context, const sim::map::CellPoint& point) {
        const auto& images = preview_match(context).world_effects.pictures;
        images.place(images.context, point);
    };
    if (view.hooks.screen)
        draw.screen =
            [](void* context, const sim::map::CellPoint& point, present::core::PicturePoint& at) {
                const auto& hooks = static_cast<ui::hud::BattleView*>(context)->hooks;
                return hooks.screen(hooks.context, point, at);
            };
    return draw;
}

void draw_overlay(
    Setup& active, std::span<const OverlayLine> lines, std::span<const OverlayLabel> labels
) {
    constexpr uint32_t line_list = 2;
    constexpr uint32_t line_state = 1;
    constexpr int32_t selected_font = -1;
    constexpr int32_t most_bytes = 0x200;
    const auto view = order_mark_view(active);
    const auto& hooks = view.hooks;
    const present::view::OrderFrame frame{{}, active.game.view_x, active.game.view_y};
    std::vector<present::core::HandlerVertex> vertices;
    std::vector<sim::map::CellPoint> places;
    const auto add = [&](const sim::map::CellPoint& point, uint32_t colour) {
        const auto at = present::view::project_order_point(point, frame);
        vertices.push_back(
            {static_cast<float>(at.x), static_cast<float>(at.y), 0.0F, 1.0F, colour, 0, 0.0F, 0.0F}
        );
        places.push_back(point);
    };
    for (const auto& line : lines) {
        if (!mark_in_view(&active, line.from) && !mark_in_view(&active, line.to))
            continue;
        add(line.from, line.colour);
        add(line.to, line.colour);
    }
    if (!vertices.empty()) {
        const present::core::DrawingLock lock(hooks.draw, records::not_implemented);
        hooks.state(hooks.context, lock.device, line_state, 0);
        if (hooks.draw.places)
            hooks.draw.places(hooks.draw.context, places);
        hooks.submit(hooks.context, lock.device, line_list, vertices);
    }
    for (const auto& label : labels) {
        if (!mark_in_view(&active, label.at))
            continue;
        auto pen = present::view::project_order_point(label.at, frame);
        if (hooks.screen && !hooks.screen(hooks.context, label.at, pen))
            continue;
        hooks.label(
            hooks.context,
            pen.x + label.right,
            pen.y + label.down,
            label.text.c_str(),
            selected_font,
            most_bytes
        );
    }
}

std::array<int32_t, 2> overlay_text_size(Setup& active, const std::string& text) {
    constexpr int32_t selected_font = -1;
    int32_t width = 0;
    int32_t height = 0;
    auto& view = active.battle;
    if (view.text_handler)
        ui::gui::measure_text(
            *view.text_handler, selected_font, &width, &height, text.c_str(), view.text_hooks
        );
    return {width, height};
}

void bind_order_marks(Setup& active) {
    auto& scene = active.order_marks;
    scene.definitions.base = active.game.unit_defs;
    scene.definitions.context = &active;
    // A unit names its type by index, the preview by a packed reference past the types.
    scene.definitions.resolve = [](void* owner, oa_ref32 ref) -> KingdomsUnitDef& {
        auto& state = match(owner);
        auto& types = state.definitions;
        if (ref < types.size())
            return types[ref];
        const auto offset = ref - state.game.unit_defs;
        if (offset % sizeof(KingdomsUnitDef) != 0)
            records::not_implemented("order mark type");
        return types.at(offset / sizeof(KingdomsUnitDef));
    };
    scene.models.context = &active;
    scene.models.resolve = [](void* owner, oa_ref32 ref) -> KingdomsModelObject& {
        return sim::script::model_object(match(owner).scripts, ref);
    };
    scene.orders.context = &active;
    scene.orders.resolve = [](void* owner, oa_ref32 slot) -> sim::orders::KingdomsOrder& {
        auto* order = sim::orders::order_from_slot(match(owner).order_queue, slot);
        if (!order)
            records::not_implemented("order mark order");
        return *order;
    };
    // The range the type shows is the marked unit's own adjustment.
    scene.other_ranges.context = &active;
    scene.other_ranges.resolve = [](void* owner, oa_ref32 ref) -> const KingdomsAdjust& {
        auto& state = match(owner);
        if (!state.marked)
            records::not_implemented("order mark unit");
        const auto& type = state.definitions.at(state.marked->def);
        if (ref == offsetof(KingdomsUnitDef, adjust_joy))
            return type.adjust_joy;
        if (ref == offsetof(KingdomsUnitDef, adjust_armor))
            return type.adjust_armor;
        if (ref == offsetof(KingdomsUnitDef, adjust_attack))
            return type.adjust_attack;
        records::not_implemented("order mark range");
    };
    const auto& box = active.play_area;
    const auto& reach = drawn_area(active);
    scene.clip = {reach.x1, reach.y1, reach.x2, reach.y2};
    scene.plots = active.battle.plots;
    scene.width = box.x2;
    scene.height = box.y2;
    // The scene draws pictures only for the ring of an aura, which reaches
    // the frame as the effects do.
    scene.pictures = effect_pictures(active);
    scene.draw.context = &active;
    // The software display keeps its own blending; the two factors leave it as it is.
    scene.draw.source = [](void* owner, oa_ref32 device, int32_t factor) {
        software_render_property(display_backend(match(owner), device).record, 0, factor);
    };
    scene.draw.destination = scene.draw.source;
    scene.draw.device = active.software->drawing();

    auto& pieces = scene.hooks;
    pieces.context = &active;
    pieces.prepare = [](void* owner) {
        const auto& hooks = match(owner).scripts.hooks;
        hooks.unlock(hooks.context);
    };
    pieces.object_name = [](void* owner, const KingdomsUnitDef& def) {
        return match(owner).types.units.at(def.id).assets.object_name.c_str();
    };
    pieces.load = [](void* owner, const char* name) {
        const auto& hooks = match(owner).scripts.hooks;
        return hooks.geometry(hooks.context, name);
    };
    pieces.extent = [](void* owner, oa_ref32 root) {
        const auto& hooks = match(owner).scripts.hooks;
        return hooks.height(hooks.context, root);
    };
    pieces.allocate = [](void* owner, oa_ref32 root, oa_ref32 palette) {
        const auto& hooks = match(owner).scripts.hooks;
        return hooks.allocate_object(hooks.context, root, palette);
    };
    pieces.paint = [](void* owner, KingdomsUnit& unit) {
        const auto& hooks = match(owner).battle.hooks;
        hooks.model(hooks.context, unit);
    };
    pieces.flags = [](void* owner, uint8_t kind) {
        return ui::console::sim_named_record_at(match(owner).labels, kind).options;
    };
    pieces.path = [](void* owner,
                     const present::view::OrderFrame& frame,
                     sim::orders::KingdomsOrder& order,
                     sim::map::CellPoint& point,
                     uint32_t style) {
        ui::hud::render_draw_cursor_path(order_mark_view(match(owner)), frame, order, point, style);
    };
    pieces.target = [](void* owner,
                       const present::view::OrderFrame& frame,
                       sim::orders::KingdomsOrder& order,
                       sim::map::CellPoint& point,
                       uint32_t) {
        ui::hud::render_draw_target_ring(order_mark_view(match(owner)), frame, order, point);
    };
    pieces.weapon = [](void* owner,
                       const present::view::OrderFrame& frame,
                       sim::orders::KingdomsOrder& order,
                       sim::map::CellPoint& point,
                       uint32_t) {
        ui::hud::render_draw_weapon_overlay(order_mark_view(match(owner)), frame, order, point);
    };
    pieces.circles = [](void* owner,
                        const present::view::OrderFrame& frame,
                        const sim::orders::KingdomsOrder& order) {
        ui::hud::render_draw_range_rings(order_mark_view(match(owner)), frame, order);
    };
    pieces.labels =
        [](void* owner, const present::view::OrderFrame& frame, const KingdomsUnit& unit) {
            ui::hud::sim_load_unit_ranges(order_mark_view(match(owner)), frame, unit);
        };

    auto& outline = scene.outline;
    outline.context = &active;
    outline.visible = mark_in_view;
    outline.whole = active.turned_reach.has_value();
    outline.unit = [](void* owner, oa_ref32 ref) -> const KingdomsUnit& {
        return *match(owner).pieces.hooks.unit_for_ref(owner, ref);
    };
    outline.draw = active.software->drawing();
    outline.state = [](void* owner, oa_ref32 device, uint32_t mode, uint32_t value) {
        software_render_property(
            display_backend(match(owner), device).record,
            static_cast<int32_t>(mode),
            static_cast<int32_t>(value)
        );
    };
    outline.submit = [](void* owner,
                        oa_ref32 device,
                        uint32_t primitive,
                        std::span<const present::core::HandlerVertex> vertices) {
        const auto& draw = match(owner).order_marks.outline.draw;
        draw.lines(draw.context, device, static_cast<int32_t>(primitive), vertices);
    };

    // The local seat's window holds slots, and a unit's machine is its model's.
    auto& tables = active.battle.tables;
    tables.seat_slots = true;
    tables.machine_context = &active;
    tables.machine = [](void* owner, oa_ref32 ref) -> KingdomsModelObject& {
        return sim::script::model_object(match(owner).scripts, ref);
    };
    auto& orders = active.battle.orders;
    orders.context = &active;
    orders.battle_slot = [](void* owner) -> uint32_t {
        const auto& selected = match(owner).panel_selection;
        return selected.count == 1 ? selected.last_slot : 0;
    };
    orders.hover_unit = [](void* owner, KingdomsGame& current) {
        return ui::hud::hovered_unit({current, match(owner).slots});
    };
    orders.mark_order = [](void* owner,
                           KingdomsUnit* unit,
                           uint32_t mask,
                           KingdomsUnit**,
                           int32_t style,
                           int32_t extra) {
        auto& state = match(owner);
        // The marks are drawn in view pixels: the camera origin is the frame's.
        const present::view::OrderFrame frame{{}, state.game.view_x, state.game.view_y};
        state.marked = unit;
        effects::render_draw_effect_pieces(
            state.order_marks, *unit, mask, frame, static_cast<uint32_t>(style), extra
        );
        state.marked = nullptr;
    };
}

} // namespace match_calls

} // namespace oa::kingdoms::app
