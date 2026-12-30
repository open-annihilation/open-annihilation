// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/hud/radar.hpp"

#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <span>

namespace {
namespace hud = oa::kingdoms::ui::hud;
namespace core = oa::kingdoms::present::core;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::oa_ref32;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/ui/hud/tests/cases/radar_test.txt"};

enum RadarViewBuffer : int8_t { radar_view_game, radar_view_radar };

struct RadarViewCase {
    oa::test::Ref widget{};
    int32_t game_scale_x{};
    int32_t game_scale_y{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    int32_t radar_x{};
    int32_t radar_y{};
    int32_t radar_left{};
    int32_t radar_top{};
    int32_t radar_width{};
    int32_t radar_height{};
    int32_t radar_camera_x{};
    int32_t radar_camera_y{};
    oa::test::Ref match{};
    /// Index into radar_view_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& radar_view_cases = reference_file.cases<RadarViewCase, 12>("radar_view");
inline const auto& radar_view_changes = reference_file.changes<95>("radar_view");

enum RadarMapBuffer : int8_t { radar_map_game, radar_map_radar, radar_map_target, radar_map_source, radar_map_mapped, radar_map_picture, radar_map_coverage, radar_map_words, radar_map_tiles, radar_map_grey, radar_map_host, radar_map_device, radar_map_dispatch };

struct RadarMapCase {
    oa::test::Ref widget{};
    uint8_t game_seat{};
    oa::test::Ref game_words{};
    oa::test::Ref game_seat0{};
    oa::test::Ref game_seat1{};
    oa::test::Ref game_seat2{};
    oa::test::Ref game_seat3{};
    oa::test::Ref game_seat4{};
    oa::test::Ref game_seat5{};
    oa::test::Ref game_seat6{};
    oa::test::Ref game_seat7{};
    oa::test::Ref game_seat8{};
    oa::test::Ref game_seat9{};
    int32_t game_columns{};
    int32_t game_rows{};
    oa::test::Ref game_tiles{};
    int32_t radar_left{};
    int32_t radar_top{};
    int32_t radar_width{};
    int32_t radar_height{};
    uint8_t radar_mark{};
    uint32_t radar_texture{};
    oa::test::Ref radar_target{};
    oa::test::Ref radar_source{};
    int32_t target_width{};
    oa::test::Ref target_pixels{};
    int32_t source_width{};
    oa::test::Ref source_pixels{};
    uint8_t picture_colour[54]{};
    uint8_t coverage_visible[12]{};
    uint16_t words_mapped[12]{};
    oa::test::Ref tiles_grey{};
    uint8_t grey_colour[16]{};
    oa::test::Ref device_table{};
    oa::test::Ref match{};
    /// Index into radar_map_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into radar_map_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RadarMapCalled : uint8_t { radar_map_calls_get_host, radar_map_calls_get_device, radar_map_calls_upload, radar_map_calls_release };
using RadarMapCall = oa::test::Call<RadarMapCalled, 2>;

inline const auto& radar_map_cases = reference_file.cases<RadarMapCase, 12>("radar_map");
inline const auto& radar_map_changes = reference_file.changes<208>("radar_map");
inline const auto& radar_map_calls = reference_file.calls<RadarMapCalled, 2, 50>("radar_map");

// clang-format on

// clang-format off
enum RadarWorldBuffer : int8_t { radar_world_game, radar_world_radar, radar_world_cursor, radar_world_world };

struct RadarWorldCase {
    const char* name{};
    oa::test::Ref widget{};
    oa::test::Ref mouse{};
    oa::test::Ref out_x{};
    oa::test::Ref out_y{};
    int32_t game_scale_x{};
    int32_t game_scale_y{};
    int32_t radar_x{};
    int32_t radar_y{};
    int32_t radar_left{};
    int32_t radar_top{};
    int32_t radar_width{};
    int32_t radar_height{};
    int32_t cursor_x{};
    int32_t cursor_y{};
    oa::test::Ref match{};
    /// Index into radar_world_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& radar_world_cases = reference_file.cases<RadarWorldCase, 10>("radar_world");
inline const auto& radar_world_changes = reference_file.changes<47>("radar_world");

// clang-format on

/// Applies a recorded change to the expected copy only.
template <class Record, class Change>
void apply(Record& record, const Change& change) {
    auto bytes = std::as_writable_bytes(std::span{&record, 1});
    OA_CHECK(change.offset < bytes.size());
    if (change.offset < bytes.size())
        bytes[change.offset] = static_cast<std::byte>(change.value);
}

template <class Case>
hud::Radar widget(const Case& sample) {
    hud::Radar radar{};
    auto& panel = radar.blink.panel;
    panel.inset_x = sample.radar_left;
    panel.inset_y = sample.radar_top;
    panel.map_width = sample.radar_width;
    panel.map_height = sample.radar_height;
    return radar;
}

void view_cases() {
    for (const auto& c : radar_view_cases) {
        KingdomsGame game{};
        game.screen_div_x = c.game_scale_x;
        game.screen_div_y = c.game_scale_y;
        game.view_x = c.game_view_x;
        game.view_y = c.game_view_y;
        auto radar = widget(c);
        auto& panel = radar.blink.panel;
        panel.x = c.radar_x;
        panel.y = c.radar_y;
        panel.camera_x = c.radar_camera_x;
        panel.camera_y = c.radar_camera_y;
        auto expected = radar;
        for (const auto& change :
             std::span{radar_view_changes}.subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == radar_view_radar);
            apply(expected, change);
        }
        hud::render_project_view_to_widget(game, radar);
        OA_CHECK(std::memcmp(&expected, &radar, sizeof radar) == 0);
    }
}

void pointer_cases() {
    for (const auto& c : radar_world_cases) {
        KingdomsGame game{};
        game.screen_div_x = c.game_scale_x;
        game.screen_div_y = c.game_scale_y;
        auto radar = widget(c);
        auto& panel = radar.blink.panel;
        panel.x = c.radar_x;
        panel.y = c.radar_y;
        core::PicturePoint expected{};
        for (const auto& change :
             std::span{radar_world_changes}.subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == radar_world_world);
            apply(expected, change);
        }
        const auto point =
            hud::render_project_widget_to_world(game, panel, {c.cursor_x, c.cursor_y});
        OA_CHECK(point.x == expected.x);
        OA_CHECK(point.y == expected.y);
    }
}

struct Pictures {
    core::PictureSurface target{};
    core::PictureSurface source{};
    std::array<uint8_t, 48> mapped{};
    std::array<uint8_t, 54> picture{};
    std::span<const RadarMapCall> calls{};

    static core::PictureSurface& surface(void* context, oa_ref32 slot) {
        auto& p = *static_cast<Pictures*>(context);
        OA_CHECK(slot == radar_map_target || slot == radar_map_source);
        return slot == radar_map_target ? p.target : p.source;
    }

    static uint8_t* resolve(void* context, oa_ref32 slot) {
        auto& p = *static_cast<Pictures*>(context);
        OA_CHECK(slot == radar_map_mapped || slot == radar_map_picture);
        return slot == radar_map_mapped ? p.mapped.data() : p.picture.data();
    }

    static void upload(void* context, oa_ref32 texture) {
        auto& p = *static_cast<Pictures*>(context);
        const auto trace = p.calls;
        OA_CHECK(trace.size() == 5);
        if (trace.size() != 5)
            return;
        OA_CHECK(trace[0].called == radar_map_calls_get_host);
        OA_CHECK(trace[1].called == radar_map_calls_get_device);
        OA_CHECK(trace[1].arguments[0].buffer == trace[0].result.buffer);
        OA_CHECK(trace[2].called == radar_map_calls_upload);
        OA_CHECK(trace[2].arguments[0].buffer == trace[1].result.buffer);
        OA_CHECK(trace[2].arguments[1].offset == texture);
        OA_CHECK(trace[3].called == radar_map_calls_get_host);
        OA_CHECK(trace[4].called == radar_map_calls_release);
        OA_CHECK(trace[4].arguments[0].buffer == trace[3].result.buffer);
        p.calls = {};
    }
};

void map_cases() {
    for (auto c : radar_map_cases) {
        KingdomsGame game{};
        game.map_tiles_x = c.game_columns;
        game.map_tiles_y = c.game_rows;
        game.periodic_seat = c.game_seat;
        auto radar = widget(c);
        radar.blink.mark = c.radar_mark;
        radar.mapped_texture = c.radar_texture;
        radar.mapped_surface = static_cast<oa_ref32>(c.radar_target.buffer);
        radar.picture_surface = static_cast<oa_ref32>(c.radar_source.buffer);
        oa::kingdoms::sim::visibility::SightBuffers sight{};
        sight.grid = c.words_mapped;
        sight.los[game.periodic_seat] = c.coverage_visible;
        Pictures images{};
        images.target.width = c.target_width;
        images.target.height = 6;
        images.target.pixels = static_cast<oa_ref32>(c.target_pixels.buffer);
        images.source.width = c.source_width;
        images.source.height = 6;
        images.source.pixels = static_cast<oa_ref32>(c.source_pixels.buffer);
        images.calls = std::span{radar_map_calls}.subspan(c.first_call, c.call_count);
        images.mapped.fill(0xc5);
        std::copy_n(c.picture_colour, images.picture.size(), images.picture.begin());
        auto expected = radar;
        auto pixels = images.mapped;
        for (const auto& change :
             std::span{radar_map_changes}.subspan(c.first_change, c.change_count)) {
            if (change.buffer == radar_map_radar)
                apply(expected, change);
            else {
                OA_CHECK(change.buffer == radar_map_mapped);
                apply(pixels, change);
            }
        }
        const hud::RadarDisplay display{
            {&images, Pictures::resolve, nullptr}, &images, Pictures::surface, Pictures::upload
        };
        hud::radar_fill_mapped(game, radar, sight, c.grey_colour, display);
        OA_CHECK(images.calls.empty());
        OA_CHECK(images.mapped == pixels);
        OA_CHECK(std::memcmp(&expected, &radar, sizeof radar) == 0);
    }
}

// clang-format off
enum RadarPlotBuffer : int8_t { radar_plot_game, radar_plot_radar, radar_plot_options, radar_plot_prefs, radar_plot_settings, radar_plot_words, radar_plot_coverage, radar_plot_blue, radar_plot_red, radar_plot_units, radar_plot_traits, radar_plot_plots, radar_plot_shots, radar_plot_types, radar_plot_surface, radar_plot_pixels, radar_plot_sprite, radar_plot_ink, radar_plot_host, radar_plot_device, radar_plot_dispatch };

struct RadarPlotCase {
    oa::test::Ref widget{};
    int32_t game_scale_x{};
    int32_t game_scale_y{};
    uint8_t game_seat{};
    oa::test::Ref game_words{};
    oa::test::Ref game_los{};
    uint32_t game_pitch{};
    uint32_t game_rows{};
    oa::test::Ref game_blue{};
    oa::test::Ref game_red{};
    oa::test::Ref game_begin{};
    oa::test::Ref game_end{};
    oa::test::Ref game_plots{};
    int32_t game_count{};
    uint16_t game_hover{};
    int32_t radar_x{};
    int32_t radar_y{};
    int32_t radar_left{};
    int32_t radar_top{};
    int32_t radar_width{};
    int32_t radar_height{};
    uint8_t radar_blink{};
    uint8_t radar_expanded{};
    uint32_t radar_texture{};
    oa::test::Ref radar_surface{};
    uint32_t radar_blips[5]{};
    uint32_t radar_highlights[5]{};
    oa::test::Ref options_prefs{};
    oa::test::Ref options_settings{};
    uint8_t prefs_reveal{};
    uint8_t settings_los{};
    uint8_t settings_mapping{};
    uint16_t words_bits[12]{};
    uint8_t coverage_value[12]{};
    uint8_t blue_index{};
    uint8_t red_index{};
    uint16_t units_slot0{};
    uint32_t units_carrier0{};
    oa::test::Ref units_def0{};
    uint8_t units_seat0{};
    uint8_t units_hit0{};
    uint32_t units_flags0{};
    int32_t units_x0{};
    int32_t units_y0{};
    int32_t units_z0{};
    uint16_t units_slot1{};
    uint32_t units_carrier1{};
    oa::test::Ref units_def1{};
    uint8_t units_seat1{};
    uint8_t units_hit1{};
    uint32_t units_flags1{};
    int32_t units_x1{};
    int32_t units_y1{};
    int32_t units_z1{};
    uint16_t units_slot2{};
    uint32_t units_carrier2{};
    oa::test::Ref units_def2{};
    uint8_t units_seat2{};
    uint8_t units_hit2{};
    uint32_t units_flags2{};
    int32_t units_x2{};
    int32_t units_y2{};
    int32_t units_z2{};
    uint32_t traits_flags0{};
    uint32_t traits_flags1{};
    uint32_t traits_flags2{};
    oa::test::Ref shots_type0{};
    uint8_t shots_owner0{};
    int32_t shots_x0{};
    int32_t shots_y0{};
    int32_t shots_z0{};
    oa::test::Ref shots_type1{};
    uint8_t shots_owner1{};
    int32_t shots_x1{};
    int32_t shots_y1{};
    int32_t shots_z1{};
    uint32_t types_flags0{};
    uint32_t types_flags1{};
    int32_t surface_dims[3]{};
    oa::test::Ref surface_plane{};
    int32_t surface_clip[4]{};
    uint32_t surface_flags{};
    uint16_t sprite_w{};
    uint16_t sprite_h{};
    oa::test::Ref sprite_data{};
    uint8_t ink_colour{};
    oa::test::Ref device_table{};
    oa::test::Ref match{};
    oa::test::Ref session{};
    int32_t count{};
    oa::test::Ref list{};
    bool count_written{};
    int32_t count_after{};
    /// Index into radar_plot_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into radar_plot_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RadarPlotCalled : uint8_t { radar_plot_calls_get_host, radar_plot_calls_get_device, radar_plot_calls_upload, radar_plot_calls_release, radar_plot_calls_frame };
using RadarPlotCall = oa::test::Call<RadarPlotCalled, 2>;

inline const auto& radar_plot_cases = reference_file.cases<RadarPlotCase, 20>("radar_plot");
inline const auto& radar_plot_changes = reference_file.changes<1430>("radar_plot");
inline const auto& radar_plot_calls = reference_file.calls<RadarPlotCalled, 2, 142>("radar_plot");

// clang-format on

struct Markers {
    std::span<const RadarPlotCall> calls{};
    core::PictureSurface target{};
    core::Picture sprite{};
    uint8_t ink{};
    std::array<uint8_t, 48> pixels{};

    static core::PictureSurface& surface(void* context, oa_ref32 slot) {
        OA_CHECK(slot == radar_plot_surface);
        return static_cast<Markers*>(context)->target;
    }

    static uint8_t* resolve(void* context, oa_ref32 slot) {
        auto& images = *static_cast<Markers*>(context);
        OA_CHECK(slot == radar_plot_pixels || slot == radar_plot_ink);
        return slot == radar_plot_pixels ? images.pixels.data() : &images.ink;
    }

    static const core::Picture* frame(void* context, oa_ref32 sequence, int32_t index) {
        auto& images = *static_cast<Markers*>(context);
        OA_CHECK(!images.calls.empty());
        if (images.calls.empty())
            return nullptr;
        const auto& call = images.calls.front();
        images.calls = images.calls.subspan(1);
        OA_CHECK(call.called == radar_plot_calls_frame);
        OA_CHECK(call.arguments[0].offset == sequence);
        OA_CHECK(call.arguments[1].offset == index);
        return call.result.buffer == radar_plot_sprite ? &images.sprite : nullptr;
    }

    static void upload(void* context, oa_ref32 texture) {
        auto& images = *static_cast<Markers*>(context);
        const auto calls = images.calls;
        OA_CHECK(calls.size() == 5);
        if (calls.size() != 5)
            return;
        OA_CHECK(calls[0].called == radar_plot_calls_get_host);
        OA_CHECK(calls[1].called == radar_plot_calls_get_device);
        OA_CHECK(calls[2].called == radar_plot_calls_upload);
        OA_CHECK(calls[2].arguments[0].buffer == calls[1].result.buffer);
        OA_CHECK(calls[2].arguments[1].offset == texture);
        OA_CHECK(calls[3].called == radar_plot_calls_get_host);
        OA_CHECK(calls[4].called == radar_plot_calls_release);
        images.calls = {};
    }
};

void plot_cases() {
    using namespace oa::kingdoms;
    for (auto c : radar_plot_cases) {
        KingdomsGame game{};
        game.screen_div_x = c.game_scale_x;
        game.screen_div_y = c.game_scale_y;
        game.periodic_seat = c.game_seat;
        game.players[game.periodic_seat].los_pitch = c.game_pitch;
        game.players[game.periodic_seat].los_rows = c.game_rows;
        game.plot_count = c.game_count;
        game.hover_unit = c.game_hover;
        auto radar = widget(c);
        radar.blink.panel.x = c.radar_x;
        radar.blink.panel.y = c.radar_y;
        radar.blink.toggle = c.radar_blink;
        radar.expanded = c.radar_expanded;
        radar.final_texture = c.radar_texture;
        radar.final_surface = static_cast<oa_ref32>(c.radar_surface.buffer);
        std::copy_n(c.radar_blips, 5, radar.blips);
        std::copy_n(c.radar_highlights, 5, radar.highlights);
        KingdomsMatchSettings settings{};
        settings.los_on = c.settings_los;
        settings.mapping_on = c.settings_mapping;
        sim::visibility::SightBuffers sight{};
        sight.grid = c.words_bits;
        sight.los[game.periodic_seat] = c.coverage_value;
        std::array<KingdomsPlayerInfo, 2> players{};
        players[0].colour = c.blue_index;
        players[1].colour = c.red_index;
        std::array<KingdomsUnitDef, 4> defs{};
        std::array<KingdomsUnit, 3> units{};
        std::array<KingdomsShot, 2> shots{};
        std::array<KingdomsWeapon, 3> weapons{};
        units[0].slot_index = c.units_slot0;
        units[0].carrier = c.units_carrier0;
        units[0].seat_byte = c.units_seat0;
        units[0].attach_extra = c.units_hit0;
        units[0].flags = c.units_flags0;
        units[0].pos_x = c.units_x0;
        units[0].pos_y = c.units_y0;
        units[0].pos_z = c.units_z0;
        units[0].def = 1;
        defs[1].trait_flags = c.traits_flags0;
        units[1].slot_index = c.units_slot1;
        units[1].carrier = c.units_carrier1;
        units[1].seat_byte = c.units_seat1;
        units[1].attach_extra = c.units_hit1;
        units[1].flags = c.units_flags1;
        units[1].pos_x = c.units_x1;
        units[1].pos_y = c.units_y1;
        units[1].pos_z = c.units_z1;
        units[1].def = 2;
        defs[2].trait_flags = c.traits_flags1;
        units[2].slot_index = c.units_slot2;
        units[2].carrier = c.units_carrier2;
        units[2].seat_byte = c.units_seat2;
        units[2].attach_extra = c.units_hit2;
        units[2].flags = c.units_flags2;
        units[2].pos_x = c.units_x2;
        units[2].pos_y = c.units_y2;
        units[2].pos_z = c.units_z2;
        units[2].def = 3;
        defs[3].trait_flags = c.traits_flags2;
        shots[0].owner_byte = c.shots_owner0;
        shots[0].live_x = c.shots_x0;
        shots[0].live_y = c.shots_y0;
        shots[0].live_z = c.shots_z0;
        shots[0].weapon = 1;
        weapons[1].flags = c.types_flags0;
        shots[1].owner_byte = c.shots_owner1;
        shots[1].live_x = c.shots_x1;
        shots[1].live_y = c.shots_y1;
        shots[1].live_z = c.shots_z1;
        shots[1].weapon = 2;
        weapons[2].flags = c.types_flags1;
        Markers images{};
        images.target.width = c.surface_dims[0];
        images.target.height = c.surface_dims[1];
        images.target.pitch = c.surface_dims[2];
        images.target.clip = {
            c.surface_clip[0], c.surface_clip[1], c.surface_clip[2], c.surface_clip[3]
        };
        images.target.pixels = static_cast<oa_ref32>(c.surface_plane.buffer);
        images.target.flags = c.surface_flags;
        images.sprite.width = c.sprite_w;
        images.sprite.height = c.sprite_h;
        images.sprite.data = static_cast<oa_ref32>(c.sprite_data.buffer);
        images.ink = c.ink_colour;
        images.calls = std::span{radar_plot_calls}.subspan(c.first_call, c.call_count);
        std::array<sim::orders::PlotMark, 3> plots{};
        auto bytes = std::as_writable_bytes(std::span{plots});
        std::fill(bytes.begin(), bytes.end(), std::byte{0x5a});
        auto picks = plots;
        auto expected = game;
        auto pixels = images.pixels;
        for (const auto& change :
             std::span{radar_plot_changes}.subspan(c.first_change, c.change_count)) {
            if (change.buffer == radar_plot_game)
                apply(expected, change);
            else if (change.buffer == radar_plot_plots)
                apply(picks, change);
            else {
                OA_CHECK(change.buffer == radar_plot_pixels);
                apply(pixels, change);
            }
        }
        const hud::RadarContacts contacts{
            units,
            defs,
            players,
            std::span{shots}.first(static_cast<std::size_t>(c.count)),
            weapons,
            plots,
            sight,
            settings,
            c.prefs_reveal != 0
        };
        const core::CursorDisplay display{};
        const core::CursorHooks hooks{};
        const hud::RadarMarkers markers{
            {{&images, Markers::resolve, nullptr}, &images, Markers::surface, Markers::upload},
            display,
            hooks,
            Markers::frame
        };
        hud::match_plot_visible_units(game, radar, contacts, markers);
        OA_CHECK(images.calls.empty());
        OA_CHECK(images.pixels == pixels);
        OA_CHECK(std::memcmp(&expected, &game, sizeof game) == 0);
        OA_CHECK(std::memcmp(&picks, &plots, sizeof plots) == 0);
    }
}
} // namespace

int main() {
    view_cases();
    pointer_cases();
    map_cases();
    plot_cases();
    return oa::test::check_exit_status();
}
