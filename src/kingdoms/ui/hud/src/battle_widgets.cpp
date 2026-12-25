// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Build options, radar previews and the battle desktop's end text.
#include "oa/kingdoms/present/core/require_hook.hpp"
#include "oa/kingdoms/ui/hud/battle_widgets.hpp"

#include "oa/base/bytes.hpp"
#include "oa/base/game_math.hpp"
#include "oa/base/text.hpp"
#include "oa/kingdoms/present/core/picture_records.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/gui/window_record.hpp"
#include "oa/kingdoms/ui/hud.hpp"
#include "oa/kingdoms/ui/hud/unit_card.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <memory>
#include <string>

namespace oa::kingdoms::ui::hud {
namespace {

namespace ops = gui::toolkit_ops;
namespace bank = oa::data::save_bank;
namespace profiles = frontend::profiles;
constexpr uint8_t placement = 14;
constexpr uint32_t pending_command = 8;
constexpr uint32_t multi_placement = 0x100;
constexpr uint32_t selected_unit = 0x10;
constexpr uint32_t large_change = 8;
constexpr uint32_t small_change = 4;
constexpr int32_t small_step = 5;
constexpr int32_t resting = 2;
constexpr int32_t preview = 1;
constexpr uint32_t radar_format = 0x12;
constexpr uint8_t frozen = 255;
constexpr uint32_t short_capacity = 31;
constexpr uint32_t delete_storage = 1;

using present::core::require_hook;

/// Uses the desktop's own store for every window reference.
gui::ToolkitAccess access(const BattleDisplay& display) {
    const auto& r = display.records;
    return gui::ToolkitAccess(r.store, r.hooks, r.desktop);
}

/// Reserves a block in the screen's store.
oa_ref32 allocate(const BattleDisplay& display, uint32_t size) {
    const auto& store = display.records.store;
    return require_hook(store.allocate, "allocate", not_implemented)(store.context, size);
}

/// Releases storage through its owner.
void release(const BattleDisplay& display, oa_ref32 block) {
    const auto& store = display.records.store;
    require_hook(store.release, "release", not_implemented)(store.context, block);
}

/// Clears the storage fields of a new or released string without changing its leading byte.
void clear_name_fields(KingdomsStringObject& text) {
    text.characters = 0;
    text.length = 0;
    text.capacity = 0;
}

/// Drops a counted name. Its share count precedes the first character.
void drop_name(KingdomsStringObject& text, const BattleDisplay& display) {
    if (text.characters) {
        const auto block = text.characters - 1;
        auto* count = access(display).resolve<uint8_t>(block);
        if (*count == 0 || *count == frozen)
            release(display, block);
        else
            --*count;
    }
    clear_name_fields(text);
}

/// Reuses only a short, private name. Longer strings get a new block even when they fit.
void assign_name(KingdomsStringObject& text, std::string_view name, const BattleDisplay& display) {
    constexpr uint32_t overhead = 2; // share count and terminating zero
    constexpr uint32_t max_length = UINT32_MAX - overhead;
    if (name.size() > max_length)
        not_implemented("mission name length");
    const auto length = static_cast<uint32_t>(name.size());
    const auto a = access(display);
    const auto count = text.characters ? *a.resolve<uint8_t>(text.characters - 1) : 0;
    const bool shared = count != 0 && count != frozen;
    if (length == 0) {
        drop_name(text, display);
        return;
    }
    if (shared || text.capacity > short_capacity || length > text.capacity) {
        if (!shared)
            drop_name(text, display);
        const uint32_t rounded = length | short_capacity;
        const uint32_t capacity = rounded > max_length ? length : rounded;
        const auto block = allocate(display, capacity + overhead);
        if (!block)
            not_implemented("mission name storage");
        // A shared name is copied before its share count is dropped. A shorter
        // replacement leaves the rest of that copy after its terminator.
        const uint32_t previous = text.length;
        const auto kept = std::min(previous, capacity);
        auto* bytes = a.resolve<uint8_t>(block);
        if (kept)
            std::memcpy(bytes + 1, a.resolve<char>(text.characters), kept);
        if (shared)
            drop_name(text, display);
        text.characters = block + 1;
        bytes[0] = 0;
        text.capacity = capacity;
        text.length = kept;
        bytes[kept + 1] = 0;
    }
    auto* dest = a.resolve<char>(text.characters);
    std::memcpy(dest, name.data(), length);
    text.length = length;
    dest[length] = 0;
}

/// Holds the screen interface while changing pictures or windows.
class ScreenLock {
    const profiles::InterfaceHooks& hooks_;

  public:

    KingdomsUi& ui;

    explicit ScreenLock(const BattleDisplay& display)
        : hooks_(display.screens.cursor.interface),
          ui(require_hook(hooks_.acquire, "acquire interface", not_implemented)(hooks_.context)) {}

    ~ScreenLock() {
        require_hook(hooks_.release, "release interface", not_implemented)(hooks_.context);
    }
};

/// Checks the selected slot against both the match interval and the live pool.
bool live_builder(const Desktop& desktop, uint16_t slot) {
    const auto& game = desktop.game;
    const uint32_t ref = game.unit_array_begin + uint32_t(slot) * uint32_t(sizeof(KingdomsUnit));
    return slot && ref && ref >= game.unit_array_begin && ref <= game.unit_array_end &&
           slot < desktop.units.size() && (desktop.units[slot].flags & OA_KINGDOMS_UNIT_ALIVE);
}

/// Releases a captured button before testing its state and the release point.
bool finish_button(
    BuildButton& button, const gui::WindowMessage* message, BuildControls& controls, uint8_t add
) {
    const auto& records = controls.display.records;
    auto& window = button.window;
    if (!message || controls.desktop.game.order_mode == placement ||
        gui::desktop_captured(records) != &window)
        return false;
    gui::desktop_capture(records, nullptr);
    if (window.state_index != 0) {
        const auto a = access(controls.display);
        ops::window_set_state(&window, resting, a);
        if (a.contains(&window, message->x, message->y))
            ui_hud_build_action(button, add, controls);
    }
    return true;
}

/// Holds the cursor once for both end panels.
void show_result(BattleDisplay& display, const char* filename) {
    constexpr uint32_t end_cursor = 20;
    const ScreenLock lock(display);
    auto& screens = display.screens;
    const auto& windows = screens.windows;
    auto* desktop = require_hook(windows.panel, "find desktop", not_implemented)(
        windows.context, "InGameDesktop", nullptr
    );
    if (!desktop)
        return;
    if (!display.saved_cursor) {
        const auto hold = allocate(display, sizeof(int32_t));
        if (hold) {
            const auto cursors =
                require_hook(screens.cursors, "cursors", not_implemented)(screens.context);
            if (cursors.size() <= end_cursor)
                not_implemented("end cursor");
            int32_t saved{};
            profiles::ui_hold_cursor(saved, cursors, end_cursor, screens.cursor);
            std::memcpy(access(display).resolve<uint8_t>(hold), &saved, sizeof saved);
            display.saved_cursor = hold;
        }
    }
    oa_ref32 panel{};
    frontend::screens::open_widget_file(panel, filename, screens);
    auto& text =
        *require_hook(access(display).resolve<KingdomsWindow>(panel), "end panel", not_implemented);
    gui::util_set_active_child(display.records, text, desktop);
    profiles::ui_center_in_play_area(
        text,
        require_hook(screens.view_size, "view size", not_implemented)(screens.context),
        windows
    );
}

} // namespace

std::span<const std::string_view> not_implemented_battle_widgets() noexcept {
    return {};
}

void ui_hud_draw_world_line(
    const sim::map::CellPoint& start,
    int16_t dx,
    int16_t dz,
    uint32_t colour,
    const KingdomsGame& game,
    std::span<const sim::map::MapPlot> plots,
    const OverlayHooks& hooks
) {
    constexpr int fraction_bits = 16;
    sim::map::CellPoint end{};
    end.x = static_cast<int32_t>(uint32_t(start.x) + (uint32_t(dx) << fraction_bits));
    end.z = static_cast<int32_t>(uint32_t(start.z) + (uint32_t(dz) << fraction_bits));
    const auto first = ui_hud_project_ground(game, plots, start);
    const auto last = ui_hud_project_ground(game, plots, end);
    require_hook(hooks.line, "line", not_implemented)(hooks.context, first, last, colour);
}

void ui_hud_store_shade_pair(sim::core::cache::ObjectCache& cache, const BattleHooks& hooks) {
    constexpr int32_t first_token = 1;
    constexpr int32_t second_token = 2;
    auto token = require_hook(hooks.token, "token", not_implemented);
    const auto second = token(hooks.context, second_token, 0);
    const auto first = token(hooks.context, first_token, 0);
    require_hook(hooks.shades, "shades", not_implemented)(hooks.context, first, second);
    sim::core::cache::sim_rebuild_object_cache(cache);
}

void ui_hud_copy_hover_unit_name(
    std::span<char, 32> name, const Desktop& desktop, const BattleHooks& hooks
) {
    if (const auto* unit = hovered_unit(desktop)) {
        const auto& def =
            require_hook(hooks.definition, "definition", not_implemented)(hooks.context, unit->def);
        const auto& text = def.unitname;
        const auto* end = std::find(std::begin(text), std::end(text), '\0');
        base::text::copy_terminated(name, {text, static_cast<size_t>(end - text)});
    }
}

BuildButton& BuildButton::construct(const KingdomsUnitDef& unit, BattleDisplay& display) {
    (void)gui::construct(window, display.text);
    window.calls = display.button_calls;
    definition = access(display).reference(&unit);
    const auto cost = base::game_math::truncate_low32(unit.build_cost);
    const auto& h = display.hooks;
    const char* label =
        require_hook(h.label, "label", not_implemented)(h.context, "UNIT_COST_HELPTEXT");
    std::string caption(unit.name, std::find(std::begin(unit.name), std::end(unit.name), '\0'));
    caption += '\n';
    caption += label;
    caption += ' ';
    caption += std::to_string(cost);
    gui::gui_set_widget_text(window, caption.c_str(), display.records);
    return *this;
}

void BuildButton::update_quantity(
    const HudSelection& selection,
    const Desktop& desktop,
    const gui::UnitLinkReader& links,
    const gui::DesktopRecords& records
) {
    const gui::ToolkitAccess a(records.store, records.hooks, records.desktop);
    if (!ops::window_is_shown(&window, a))
        return;
    std::string label;
    if (selection.count == 1 && live_builder(desktop, selection.last_slot) && definition) {
        const auto& builder = desktop.units[selection.last_slot];
        const auto id = a.resolve<KingdomsUnitDef>(definition)->id;
        const auto amount = gui::gui_sum_flagged_links(builder, links, id);
        if (amount >= sim::orders::k_amount_cap)
            label = "+++";
        else if (amount && !builder.motion)
            label = "+" + std::to_string(amount);
    }
    a.button_set_caption(&window, label.empty() ? nullptr : label.c_str(), 0);
}

bool BuildButton::faded(
    const HudSelection& selection, const Desktop& desktop, bool dialog
) noexcept {
    return !dialog && desktop.game.order_mode == placement && selection.count == 1 &&
           live_builder(desktop, selection.last_slot) && desktop.units[selection.last_slot].motion;
}

bool BuildButton::class_name_is(const char* name) noexcept {
    return name && ops::names_equal("BuildButton", name);
}

bool ui_hud_build_button_press(
    BuildButton& button, const KingdomsGame& game, const gui::DesktopRecords& records
) {
    return game.order_mode != placement && gui::press_button(records, button.window);
}

bool ui_hud_build_button_add(
    BuildButton& button, const gui::WindowMessage* message, BuildControls& controls
) {
    return finish_button(button, message, controls, 1);
}

bool ui_hud_build_button_subtract(
    BuildButton& button, const gui::WindowMessage* message, BuildControls& controls
) {
    return finish_button(button, message, controls, 0);
}

void ui_hud_build_action(const BuildButton& button, uint8_t add, BuildControls& controls) {
    auto& desktop = controls.desktop;
    auto& game = desktop.game;
    const auto& h = controls.display.hooks;
    if (game.command_flags & pending_command) {
        cancel_hud_drag(&game, controls.drag_latch, desktop.hooks);
        return;
    }

    const int32_t step = add ? 1 : -1;
    const auto a = access(controls.display);
    const auto& orders = controls.orders;
    const uint16_t id = require_hook(orders.type_id, "type_id", not_implemented)(
        orders.context, a.name(button.window)
    );
    const auto slot = require_hook(h.selected, "selected", not_implemented)(h.context);
    if (!live_builder(desktop, slot))
        return;
    auto& unit = desktop.units[slot];
    if (!(unit.flags & selected_unit))
        return;
    if (id && id >= desktop.definitions.size())
        not_implemented("build definition");
    const auto queue = [&](int32_t amount) {
        sim::orders::sim_issue_build_by_name(
            a.name(button.window), unit, amount, game, controls.pieces, orders
        );
    };
    if (!id || (desktop.definitions[id].bmcode && (unit.flags & OA_KINGDOMS_UNIT_STRUCTURE))) {
        if (game.mouse_keys & large_change)
            queue(step * sim::orders::k_amount_cap);
        else if (game.mouse_keys & small_change)
            queue(step * small_step);
        else
            queue(step);
        return;
    }
    if (!add) {
        queue(sim::orders::k_amount_force);
        cancel_hud_drag(&game, controls.drag_latch, desktop.hooks);
        reset_order(desktop);
        return;
    }
    if (desktop.order_object && id != game.order_def) {
        require_hook(desktop.hooks.release_order, "release_order", not_implemented)(
            desktop.hooks.context, desktop.order_object
        );
        desktop.order_object = 0;
    }
    game.order_mode = placement;
    if ((game.mouse_keys & large_change) && desktop.definitions[id].bmcode == 1)
        game.command_flags |= multi_placement;
    else
        game.command_flags &= ~multi_placement;
    game.order_def = id;
    constexpr int32_t build_group = 7;
    constexpr int32_t volume = 127;
    require_hook(h.play, "play", not_implemented)(h.context, "addbuild", build_group, 0, volume);
}

RadarImage& RadarImage::construct(KingdomsWindow& source, BattleDisplay& display) {
    const auto a = access(display);
    a.static_create(&window);
    custom = 0;
    constexpr int top_byte = 24;
    mission.lead = static_cast<uint8_t>(a.reference(&source) >> top_byte);
    clear_name_fields(mission);
    assign_name(mission, "EMPTY", display);
    window.calls = display.radar_calls;
    gui::gui_load_console_static(window, source, display.stream);
    gui::util_set_active_child(display.records, window, a.resolve<KingdomsWindow>(source.parent));
    source.close = 1;
    return *this;
}

bool RadarImage::class_name_is(const char* name) noexcept {
    return ops::names_equal("RadarImage", name);
}

oa_ref32 RadarImage::destroy(uint8_t flags, BattleDisplay& display) {
    const auto self = access(display).reference(this);
    drop_name(mission, display);
    require_hook(display.hooks.release_window, "release_window", not_implemented)(
        display.hooks.context, window
    );
    if (flags & delete_storage)
        release(display, self);
    return self;
}

void ui_hud_load_mission_radar(
    RadarImage& radar, const KingdomsGame& game, BattleDisplay& display
) {
    const auto& h = display.hooks;
    if (radar.custom ||
        !require_hook(h.has_mission, "has_mission", not_implemented)(h.context, game.mission))
        return;
    const auto name = require_hook(h.mission_name, "mission_name", not_implemented);
    const std::string_view current(name(h.context, game.mission));
    const auto a = access(display);
    const auto& cached = radar.mission;
    if (current.size() == cached.length &&
        (current.empty() ||
         std::memcmp(a.resolve<char>(cached.characters), current.data(), current.size()) == 0))
        return;

    constexpr int32_t map_path = 1;
    constexpr int32_t load_preview = 1;
    const char* path =
        require_hook(h.path, "path", not_implemented)(h.context, game.mission, map_path);
    int32_t width{}, height{};
    const auto source =
        require_hook(h.load, "load", not_implemented)(h.context, path, width, height, load_preview);
    auto& window = radar.window;
    if (!source) {
        ops::window_set_state_image(&window, preview, -1, a);
    } else {
        constexpr int tile_shift = 4;
        const auto renderer = require_hook(h.renderer, "renderer", not_implemented)(h.context);
        const auto frame = require_hook(h.scale, "scale", not_implemented)(
            h.context,
            renderer,
            source,
            window.width,
            window.height,
            static_cast<int32_t>(uint32_t(width) << tile_shift),
            static_cast<int32_t>(uint32_t(height) << tile_shift)
        );
        const auto* kingdom =
            require_hook(h.kingdom, "kingdom", not_implemented)(h.context, game.mission);
        const auto palette =
            require_hook(h.palette, "palette", not_implemented)(h.context, kingdom);
        constexpr uint8_t transparent = 9;
        require_hook(a.resolve<present::core::Picture>(frame), "radar picture", not_implemented)
            ->key = transparent;
        const ScreenLock lock(display);
        const auto image = present::core::render_claim_image_slot(
            lock.ui, frame, radar_format, palette, display.images
        );
        ops::window_set_state_image(&window, preview, image, a);
        a.release_image(image);
        release(display, frame);
        release(display, palette);
    }
    assign_name(radar.mission, name(h.context, game.mission), display);
}

void ui_hud_load_saved_radar_image(
    RadarImage& radar, const char* path, const bank::FileSource& files, BattleDisplay& display
) {
    radar.custom = path ? 1 : 0;
    if (!path)
        return;
    auto save = ingame_menus::ui_read_saved_game_header(path, files);
    if (!save || !bank::bank_open_blob_name(save.get(), "Radar Image"))
        return;
    bank::bank_blob_seek(save.get(), 0);
    constexpr uint32_t dimension_bytes = sizeof(uint32_t);
    constexpr uint32_t bytes_per_pixel = 2;
    std::array<uint8_t, dimension_bytes> word{};
    if (bank::bank_blob_read(save.get(), word.data(), dimension_bytes) != dimension_bytes)
        return;
    const uint32_t width = base::bytes::load_le32(word.data());
    if (bank::bank_blob_read(save.get(), word.data(), dimension_bytes) != dimension_bytes)
        return;
    const uint32_t height = base::bytes::load_le32(word.data());
    const auto available = uint32_t(bank::bank_blob_size(save.get())) - dimension_bytes * 2;
    if (!width || !height || width > available / bytes_per_pixel / height)
        return;
    const uint32_t length = width * height * bytes_per_pixel;
    const auto pixels = allocate(display, length);
    if (!pixels)
        return;
    const auto a = access(display);
    if (bank::bank_blob_read(save.get(), a.resolve<uint8_t>(pixels), length) != length) {
        release(display, pixels);
        return;
    }
    const ScreenLock lock(display);
    const auto image = present::core::render_claim_image_slot_from_lookup(
        lock.ui, width, height, pixels, radar_format, display.images
    );
    ops::window_set_state_image(&radar.window, preview, image, a);
    ops::window_set_state(&radar.window, preview, a);
    save.reset();
    release(display, pixels);
    a.release_image(image);
}

void ui_hud_close_overlay(BattleBanner& banner, BattleDisplay& display) {
    const auto saved = display.saved_cursor;
    if (saved) {
        require_hook(display.screens.apply_cursor, "apply_cursor", not_implemented)(
            display.screens.context, saved
        );
        release(display, saved);
        display.saved_cursor = 0;
    }
    const auto a = access(display);
    a.destroy_window(a.resolve<KingdomsWindow>(banner.window));
    if (auto* text = a.resolve<KingdomsWindow>(banner.window))
        require_hook(display.hooks.delete_window, "delete_window", not_implemented)(
            display.hooks.context, *text, delete_storage
        );
}

void ui_hud_show_victory_text(BattleDisplay& display) {
    show_result(display, victory_file);
}

void ui_hud_show_defeat_text(BattleDisplay& display) {
    show_result(display, defeat_file);
}

void ui_hud_destroy_desktop(
    ingame_menus::BattleDesktop& desktop, ingame_menus::DesktopState& state, BattleDisplay& display
) {
    auto& panel = desktop.panel;
    panel.window.calls = display.desktop_calls;
    const auto& h = display.hooks;
    {
        const ScreenLock lock(display);
        require_hook(h.release_cursor, "release_cursor", not_implemented)(
            h.context, display.desktop_cursor
        );
        access(display).release_font(state.chat_font);
        state.chat_font = -1;
    }
    // The window can clear its own reference while detaching from the desktop.
    BattleBanner banner{};
    std::memcpy(&banner, desktop.banner, sizeof banner);
    auto* live = std::construct_at(reinterpret_cast<BattleBanner*>(desktop.banner), banner);
    ui_hud_close_overlay(*live, display);
    drop_name(desktop.third_line, display);
    drop_name(desktop.second_line, display);
    drop_name(desktop.first_line, display);
    BattleControls controls{};
    std::memcpy(&controls, desktop.controls, sizeof controls);
    require_hook(h.release_picture, "release_picture", not_implemented)(
        h.context, controls.picture
    );
    std::memcpy(desktop.controls, &controls, sizeof controls);
    drop_name(panel.escape, display);
    drop_name(panel.enter, display);
    require_hook(h.release_window, "release_window", not_implemented)(h.context, panel.window);
}

bool ui_hud_clear_low_byte(const gui::WindowMessage*) noexcept {
    return false;
}

} // namespace oa::kingdoms::ui::hud
