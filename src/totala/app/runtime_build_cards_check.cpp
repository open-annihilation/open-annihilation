// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// --check-build-cards: a skirmish with the commander's build page open and the
// pointer over its pictures. Build cards is Off until the player turns it on,
// and Off draws no card. On shows the unit's name, its description, its costs
// and its build time, at 640x480, 1024x768,
// 1920x1080 and 3840x2160: inside the battlefield, clear of the picture under
// the pointer, and with the bottom bar's own line as it was. The card goes
// with the pointer, and is drawn in the modern fonts and in French. At last
// the commander builds a solar collector, which takes the time its card gave.
// --snapshot writes build-card-<off|on>-<w>x<h>.ppm at each size,
// build-card-french-1024x768.ppm, and build-card-move-<nn>.ppm, the pointer
// going down the page's pictures.

#include "oa/app/runtime.hpp"
#include "oa_layer.hpp"
#include "oa_layer_check.hpp"

#include "oa/platform/files.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/first_run/first_run.hpp"
#include "oa/ui/gui_layout.hpp"
#include "oa/ui/hud/unit_panel.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app {
namespace {

namespace fs = std::filesystem;
namespace settings = oa::ui::engine_settings;
namespace layout = oa::ui::display_layout;
namespace first_run = oa::ui::first_run;

/// Window sizes the card is drawn at: the smallest, the previews' two and 4K.
constexpr std::array<layout::Point, 4> kSizes{
    {{640, 480}, {1024, 768}, {1920, 1080}, {3840, 2160}}
};
/// Simulation ticks a second.
constexpr int32_t kTicksASecond = 30;

/// Stops the check.
///
/// @param ok the step held
/// @param what what failed
void require(bool ok, std::string_view what) {
    if (!ok)
        throw std::runtime_error("build cards: " + std::string(what));
}

/// Names one step on standard output.
void say_step(std::string_view what) {
    std::cout << "build cards: " << what << std::endl;
}

/// Tells whether two rectangles share a pixel.
bool overlap(const layout::Rect& a, const layout::Rect& b) {
    return a.x < b.x + b.width && b.x < a.x + a.width && a.y < b.y + b.height &&
           b.y < a.y + a.height;
}

} // namespace

void Runtime::check_build_cards() {
    require(sdl_.window != nullptr && sdl_.renderer != nullptr, "needs the SDL presenter");
    preference_values_[std::string(first_run::preference_key)] =
        std::string(first_run::preference_done);
    preference_values_[std::string(settings::key::language)] = "en";
    preferences_dirty_ = true;
    save_preferences();
    set_language_choice("en");
    require(!engine_settings().build_cards, "Build cards is not Off by default");

    bool running = true;
    const auto frames = [&](int32_t count) {
        for (int32_t frame = 0; frame < count; ++frame) {
            run_frame(running);
            require(running, "a frame ended the run");
        }
    };
    const auto resize = [&](layout::Point size) {
        require(
            SDL_SetWindowSize(sdl_.window, size.x, size.y) && SDL_SyncWindow(sdl_.window),
            "the window did not take the size"
        );
        apply_output_mode();
        frames(2);
    };
    const auto pointer_at = [&](layout::Point pixel, SDL_EventType type, uint8_t button) {
        SDL_Event event = window_pointer_event(sdl_.window, sdl_.renderer, type, pixel, button);
        dispatch_event(event, running);
        require(running, "a pointer event ended the run");
    };
    const auto window_pixel = [&](int32_t x, int32_t y) {
        float window_x = 0;
        float window_y = 0;
        require(
            frame_to_window(
                sdl_.renderer, static_cast<float>(x), static_cast<float>(y), &window_x, &window_y
            ),
            "a place did not map into the window"
        );
        return layout::Point{static_cast<int32_t>(window_x), static_cast<int32_t>(window_y)};
    };
    const auto picture_of = [&](std::size_t index) {
        const auto& common = match_hud_->layout.gadgets[index].common;
        return layout::source_rect_to_canvas(
            match_layout_, common.x, common.y, common.width, common.height
        );
    };
    const auto hover = [&](std::size_t index) {
        const auto picture = picture_of(index);
        pointer_at(
            window_pixel(picture.x + picture.width / 2, picture.y + picture.height / 2),
            SDL_EVENT_MOUSE_MOTION,
            0
        );
        require(hovered_ == index, "the pointer is not over a build picture");
    };
    const auto choose = [&](bool on) {
        auto chosen = engine_settings();
        chosen.build_cards = on;
        apply_engine_settings(chosen);
    };
    const auto snapshot = [&](const std::string& name) {
        if (options_.snapshot.empty())
            return;
        oa_layer().read_whole_window(true);
        renderer::Surface presented;
        capture_frame_ = &presented;
        render();
        capture_frame_ = nullptr;
        oa_layer().read_whole_window(false);
        const fs::path path = options_.snapshot.parent_path() / (name + ".ppm");
        write_ppm(path, presented);
        require(fs::is_regular_file(path), "did not write " + oa::platform::path_to_utf8(path));
    };
    const auto size_text = [](layout::Point size) {
        return std::to_string(size.x) + 'x' + std::to_string(size.y);
    };

    resize(kSizes[1]);
    if (screen_ != Screen::main_menu)
        load(Screen::main_menu);
    frames(2);
    if (LayerScreen* welcome = oa_layer().find("first-run")) {
        oa_layer().close(welcome);
        frames(1);
    }
    start_benchmark_skirmish();
    require(screen_ == Screen::match && match_ != nullptr, "the skirmish did not start");
    uint16_t commander = 0;
    for (const auto& slot : match_->world().slots) {
        if (slot.unit_index == 0 || slot.unit == nullptr || slot.record.type_index == 0 ||
            slot.record.owner_index != match_local_player_)
            continue;
        if (const auto* def = definition_for(slot.unit_index); def != nullptr && def->can_dgun) {
            commander = slot.unit_index;
            break;
        }
    }
    require(commander != 0, "found no local commander");
    const auto select_commander = [&] {
        match_command_ = MatchCommand::none;
        pending_build_type_ = 0;
        clear_local_selection();
        adopt_selection(commander);
        selected_match_unit_ = commander;
        center_camera_on_unit(commander);
        apply_match_hud_for_selection();
        frames(1);
        if (build_cell_gadgets().empty())
            for (std::size_t index = 0; index < match_hud_->layout.gadgets.size(); ++index)
                if (match_hud_action(match_hud_->layout.gadgets[index].common.name) == "BUILD") {
                    const auto button = picture_of(index);
                    const auto pixel =
                        window_pixel(button.x + button.width / 2, button.y + button.height / 2);
                    pointer_at(pixel, SDL_EVENT_MOUSE_MOTION, 0);
                    pointer_at(pixel, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT);
                    pointer_at(pixel, SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT);
                    frames(1);
                    break;
                }
        require(!build_cell_gadgets().empty(), "the commander's build page has no picture");
    };

    select_commander();
    for (const layout::Point size : kSizes) {
        say_step(size_text(size) + ": off and on, over each picture");
        resize(size);
        select_commander();
        const std::vector<std::size_t> cells = build_cell_gadgets();
        for (const std::size_t cell : cells) {
            hover(cell);
            choose(false);
            render_match_surface();
            require(!build_card_place_ && build_card_texts_.empty(), "Off drew a card");
            const std::string line = unit_panel_hover_name_;
            const std::string description = unit_panel_hover_description_;
            require(!line.empty(), "the bottom bar has no line for the picture");
            if (cell == cells.front())
                snapshot("build-card-off-" + size_text(size));
            choose(true);
            render_match_surface();
            require(build_card_place_.has_value(), "no card was drawn");
            const layout::Rect place = *build_card_place_;
            const layout::Rect area = overlay_area();
            require(
                place.x >= area.x && place.y >= area.y &&
                    place.x + place.width <= area.x + area.width &&
                    place.y + place.height <= area.y + area.height,
                "the card leaves the battlefield"
            );
            require(!overlap(place, picture_of(cell)), "the card covers its picture");
            // Beside its picture, or moved up to stay over the battlefield.
            require(
                place.y == picture_of(cell).y || place.y + place.height == area.y + area.height,
                "the card is not beside its picture"
            );
            require(
                build_card_texts_.size() >= 5 && line.starts_with(build_card_texts_.front()),
                "the card does not begin with the unit's name"
            );
            require(
                std::ranges::find(build_card_texts_, "Build time") != build_card_texts_.end(),
                "the card gives no build time"
            );
            require(
                unit_panel_hover_name_ == line && unit_panel_hover_description_ == description,
                "the card changed the bottom bar's line"
            );
            if (cell == cells.front())
                snapshot("build-card-on-" + size_text(size));
        }
    }

    say_step("the card goes with the pointer and comes from picture to picture");
    resize(kSizes[1]);
    select_commander();
    choose(true);
    const std::vector<std::size_t> cells = build_cell_gadgets();
    // The pointer stays this many pictures of the move on each build picture.
    constexpr int32_t still = 5;
    int32_t picture_number = 0;
    // And takes this many on its way to the next.
    constexpr int32_t travel = 5;
    const auto moved = [&] {
        frames(1);
        ++picture_number;
        snapshot(
            "build-card-move-" + std::string(picture_number < 10 ? "0" : "") +
            std::to_string(picture_number)
        );
    };
    const auto centre_of = [&](std::size_t cell) {
        const auto picture = picture_of(cell);
        return layout::Point{picture.x + picture.width / 2, picture.y + picture.height / 2};
    };
    std::optional<layout::Point> from;
    for (const std::size_t cell : cells) {
        const layout::Point to = centre_of(cell);
        for (int32_t step = 1; from && step < travel; ++step) {
            pointer_at(
                window_pixel(
                    from->x + (to.x - from->x) * step / travel,
                    from->y + (to.y - from->y) * step / travel
                ),
                SDL_EVENT_MOUSE_MOTION,
                0
            );
            moved();
        }
        hover(cell);
        for (int32_t at = 0; at < still; ++at)
            moved();
        from = to;
    }
    const layout::Rect area = overlay_area();
    pointer_at(
        window_pixel(area.x + area.width / 2, area.y + area.height / 2), SDL_EVENT_MOUSE_MOTION, 0
    );
    render_match_surface();
    require(!build_card_place_, "the card stayed after the pointer left");

    say_step("in the modern fonts, and in French");
    {
        auto chosen = engine_settings();
        const auto kept = chosen;
        chosen.modern_fonts = true;
        apply_engine_settings(chosen);
        set_language_choice("fr");
        frames(1);
        hover(cells.front());
        render_match_surface();
        const layout::Rect ground = overlay_area();
        require(
            build_card_place_ &&
                build_card_place_->x + build_card_place_->width <= ground.x + ground.width,
            "no card was drawn in the modern fonts"
        );
        require(
            std::ranges::find(build_card_texts_, "Build time") == build_card_texts_.end(),
            "the build time's label stayed in English"
        );
        snapshot("build-card-french-1024x768");
        set_language_choice("en");
        apply_engine_settings(kept);
        frames(1);
    }

    say_step("a solar collector takes the time its card gives");
    const auto solar = oa::sim::unit_spawn::find_type_index(spawn_type_names_, "ARMSOLAR");
    require(solar != 0 && solar < spawn_types_.size(), "the game has no solar collector");
    const int32_t promised = oa::ui::hud::build_seconds(
        match_->state().unit_defs[match_->world().record.units[commander].type_index],
        match_->state().unit_defs[solar]
    );
    const auto position = match_->world().record.units[commander].position;
    std::optional<PendingBuildSite> site;
    pending_build_type_ = solar;
    constexpr int nearest_site = 4;
    constexpr int farthest_site = 14;
    for (int ring = nearest_site; ring < farthest_site && !site; ++ring)
        for (int dz = -ring; dz <= ring && !site; dz += 2)
            for (int dx = -ring; dx <= ring && !site; dx += 2) {
                if (std::abs(dx) != ring && std::abs(dz) != ring)
                    continue;
                const auto& type = spawn_types_[solar];
                const oa::sim::ground_orders::Point point{
                    (((position.x >> 20) + dx) * 16 + type.footprint_x * 8) * 65536,
                    0,
                    (((position.z >> 20) + dz) * 16 + type.footprint_z * 8) * 65536
                };
                if (auto candidate = pending_build_site(point); candidate && candidate->legal)
                    site = candidate;
            }
    pending_build_type_ = 0;
    require(site.has_value(), "no legal site near the commander");
    (void)match_->issue_mobile_build(commander, solar, site->world, false);
    int32_t building_ticks = 0;
    bool built = false;
    constexpr int32_t most_ticks = 3600;
    for (int32_t tick = 0; tick < most_ticks && !built; ++tick) {
        auto& player = match_->world().players[match_local_player_];
        player.metal = player.metal_cap;
        player.energy = player.energy_cap;
        step_match_simulation();
        for (const auto& slot : match_->world().slots) {
            if (slot.unit == nullptr || slot.record.type_index != solar ||
                slot.record.owner_index != match_local_player_)
                continue;
            built = slot.record.build_remaining <= 0.0F;
            building_ticks += slot.record.build_remaining < 1.0F && !built ? 1 : 0;
        }
    }
    require(built, "the solar collector was not finished");
    std::cout << "build cards: the card gives " << promised << " s, the building took "
              << building_ticks << " ticks" << std::endl;
    require(
        std::abs(building_ticks - promised * kTicksASecond) <= kTicksASecond,
        "the solar collector did not take the time its card gives"
    );
    say_step("done");
}

} // namespace oa::app
