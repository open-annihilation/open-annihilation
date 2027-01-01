// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The fog of the turned view's ground, drawn again only where the sight the
// ground reads changed: over a battle the match plays, every frame is the one
// drawn with all of the fog taken afresh.
#include "combat_fixture.hpp"
#include "live_scene_test_inputs.hpp"
#include "renderer_live_scene.hpp"
#include "renderer_live_sight.hpp"
#include "saved_game.hpp"
#include "ta_render_profile.hpp"

#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <memory>
#include <random>
#include <span>
#include <string>
#include <vector>

namespace {

using namespace combat_fixture;
namespace live = oa::app::renderer_live_scene;
namespace sight = oa::app::renderer_live_sight;
namespace visibility = oa::sim::visibility_state;
using oa::app::renderer_live_gpu::Vertex;

constexpr uint32_t sight_cells = 48; ///< sight cells on a side of the map
constexpr uint32_t map_cells = sight_cells * 2;
constexpr int32_t cell_edge = 16;
constexpr int32_t tile_edge = 32;
constexpr uint8_t viewer = 0;
constexpr uint8_t enemy = 1;

/// The rules a battle's sight is played by.
struct Rules {
    const char* name{};
    bool mapping{};
    bool line_of_sight{};
    bool terrain{};         ///< hills block the sight
    uint16_t shared_bits{}; ///< players whose mapped ground the view shows too
    uint8_t wall{};         ///< how high a straight wall in the far corner stands
};

/// Reads each cell by fog_at, as the whole grid is read at once.
///
/// @param view the sight
/// @return a Fog for each cell
std::vector<uint8_t> cell_by_cell(const oa::app::full::SightView& view) {
    std::vector<uint8_t> cells;
    for (int32_t row = 0; row < view.height; ++row)
        for (int32_t column = 0; column < view.width; ++column)
            cells.push_back(
                static_cast<uint8_t>(sight::fog_at(view, column * tile_edge, row * tile_edge))
            );
    return cells;
}

/// Reading the grid at once gives each cell what fog_at gives it, under every
/// rule, with other players' ground shown, and where a grid is short.
void grid_reads_as_its_cells() {
    std::minstd_rand random(15);
    for (int trial = 0; trial < 400; ++trial) {
        oa::app::full::SightView view;
        view.width = static_cast<int32_t>(random() % 40);
        view.height = static_cast<int32_t>(random() % 9);
        const auto count = static_cast<std::size_t>(view.width) * view.height;
        std::vector<uint16_t> coverage(count), players(count);
        for (std::size_t cell = 0; cell < count; ++cell) {
            // Counts past a byte, and words of every player.
            coverage[cell] = random() % 2 ? static_cast<uint16_t>(random() % 2 * 256) : 0;
            players[cell] = static_cast<uint16_t>(random() % 8 * (random() % 2 ? 1 : 0x2000));
        }
        view.coverage = coverage;
        view.player_bits = players;
        if (trial % 5 == 0)
            view.coverage = view.coverage.first(count / 2);
        if (trial % 7 == 0)
            view.player_bits = view.player_bits.first(count / 3);
        view.line_of_sight = trial % 2 != 0;
        view.mapping = trial / 2 % 2 != 0;
        view.mapped_bits = static_cast<uint16_t>(random() % 8);
        view.shared_bits = static_cast<uint16_t>(view.mapped_bits & random());
        std::vector<uint8_t> cells(3, 9);
        sight::read_fog_cells(view, cells);
        OA_CHECK(cells == cell_by_cell(view));
    }
}

/// A battle under given sight rules, on gentle hills.
class Battle {
  public:

    /// @param rules how its sight is played
    explicit Battle(const Rules& rules) : fixture_(options()) {
        auto& match = *fixture_.match;
        auto& game = match.state().game;
        game.visibility_flags = static_cast<uint8_t>(
            (rules.mapping ? visibility::terrain_mapping : 0) |
            (rules.line_of_sight ? visibility::update_sight_grid : 0) |
            (rules.terrain ? visibility::altitude_sight_algorithm : 0)
        );
        // Each table sees along rays in eight directions, which a ridge stops.
        for (auto& pattern : fixture_.altitude_patterns)
            for (const auto& [x, z] : std::array<std::array<int16_t, 2>, 8>{
                     {{1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1}}
                 }) {
                visibility::SightRay ray;
                for (int16_t step = 1; step <= 4; ++step)
                    ray.offsets.push_back(
                        {static_cast<int16_t>(x * step), static_cast<int16_t>(z * step)}
                    );
                pattern.rays.push_back(ray);
            }
        for (std::size_t cell = 0; cell < fixture_.altitude_cells.size(); ++cell) {
            const bool ridge = cell % sight_cells % 7 == 3;
            fixture_.altitude_cells[cell] = {
                static_cast<uint8_t>(ridge ? 200 : 20), static_cast<uint8_t>(ridge ? 190 : 10)
            };
        }
        match.reset_sight_buffers(true);
        auto& def = match.state().unit_defs[1];
        def.radar_distance = 400;
        def.radar_distance_jam = 300;
    }

    /// @return the match
    sim::match_runtime::Match& match() { return *fixture_.match; }

    /// @return the match with its units' means
    Fixture& fixture() { return fixture_; }

    /// Creates a unit that holds its fire, its radar and jammer on.
    ///
    /// @param player its owner
    /// @param column the sight cell it stands in
    /// @param row that cell's row
    /// @param finished it is built
    /// @return its slot
    uint16_t place(uint8_t player, uint32_t column, uint32_t row, bool finished = true) {
        auto* slot = match().create(
            {player,
             1,
             {(column * tile_edge + cell_edge) << 16,
              32U << 16,
              (row * tile_edge + cell_edge) << 16},
             finished,
             1,
             0}
        );
        OA_CHECK(slot != nullptr);
        slot->record.flags &= ~OA_UNIT_FLAG_FIRE_ORDER_MASK;
        slot->record.state_flags |= OA_UNIT_STATE_ACTIVE;
        return slot->unit_index;
    }

    /// Moves a unit by whole sight cells.
    ///
    /// @param unit its slot
    /// @param across cells east
    /// @param down cells south
    void move(uint16_t unit, int32_t across, int32_t down) {
        const auto& position = match().state().units[unit].position;
        match().place_unit_at(
            unit,
            static_cast<int32_t>(position.x) + (across * tile_edge << 16),
            static_cast<int32_t>(position.y),
            static_cast<int32_t>(position.z) + (down * tile_edge << 16),
            1
        );
    }

  private:

    /// @return the fixture's map, seen whole
    static Options options() {
        Options options;
        options.map_cells = map_cells;
        options.sight_grid = sight_cells;
        options.sight_cells = 7;
        options.per_player_limit = 12;
        return options;
    }

    Fixture fixture_;
};

/// The same frames drawn three ways: by a scene that goes on from frame to
/// frame, by one that goes on but takes every cell's fog afresh, and by a new
/// scene for each.
class Views {
  public:

    /// @param rules the rules of the sight shown
    explicit Views(const Rules& rules) {
        constexpr uint32_t tiles = sight_cells;
        constexpr uint32_t colours = 250;
        map_.attribute_width = map_.attribute_height = map_cells;
        map_.tile_width = map_.tile_height = tiles;
        map_.tile_count = colours;
        map_.tile_palette_indices.resize(std::size_t{colours} * tile_edge * tile_edge);
        for (std::size_t texel = 0; texel < map_.tile_palette_indices.size(); ++texel)
            map_.tile_palette_indices[texel] =
                static_cast<uint8_t>(1 + (texel / (tile_edge * tile_edge) + texel % 5) % colours);
        map_.tile_indices.resize(std::size_t{tiles} * tiles);
        for (std::size_t tile = 0; tile < map_.tile_indices.size(); ++tile)
            map_.tile_indices[tile] = static_cast<uint16_t>(tile % colours);
        map_.attributes.resize(std::size_t{map_cells} * map_cells);
        for (uint32_t row = 0; row < map_cells; ++row)
            for (uint32_t column = 0; column < map_cells; ++column) {
                auto& height = map_.attributes[std::size_t{row} * map_cells + column].height;
                height = static_cast<uint8_t>((column * 3 + row * 5) % 40);
                // A wall whose face lends its art to those hidden from above.
                if (rules.wall != 0 && column >= 76 && row >= 74)
                    height = row < 84 ? rules.wall : 0;
                // A hill in the picture whose east side shows that art.
                if (rules.wall != 0 && column >= 15 && column < 21 && row >= 15 && row < 27)
                    height = rules.wall / 2;
            }
        for (std::size_t entry = 0; entry < palette_.size(); ++entry)
            palette_[entry] = static_cast<uint8_t>(entry * 37);
        gray_ = oa::app::gray_table(palette_);
        in_.map = &map_;
        in_.palette = &palette_;
        in_.gray_table = gray_;
        in_.draws = &draws_;
        // A turned picture of the map's north-west.
        in_.clip_width = 200;
        in_.clip_height = 150;
        in_.clip_projection = {1, 0, -1, 100, 0.5F, -1, 0.5F, -250, 0, 1, 0, 0};
        in_.left = in_.top = 192;
        in_.right = in_.bottom = 448;
        in_.sight.width = in_.sight.height = sight_cells;
        in_.sight.mapping = rules.mapping;
        in_.sight.line_of_sight = rules.line_of_sight;
        in_.sight.shared_bits = rules.shared_bits;
        in_.sight.mapped_bits = static_cast<uint16_t>(1U << viewer | rules.shared_bits);
    }

    /// Draws a frame of a battle each way and compares them.
    ///
    /// @param battle the battle
    /// @return true when the scene that goes on kept its ground
    bool draw(Battle& battle) {
        in_.sight.coverage = battle.match().player_coverage(viewer);
        in_.sight.player_bits = battle.match().sight().player_bits;
        OA_CHECK(in_.sight.coverage.size() == std::size_t{sight_cells} * sight_cells);
        std::string error;
        OA_CHECK(live::build(in_, kept_, error));
        // No fog held: every cell is new, and so is the ground.
        whole_.ground_source.fog.clear();
        OA_CHECK(live::build(in_, whole_, error));
        live::Scene fresh;
        OA_CHECK(live::build(in_, fresh, error));
        OA_CHECK(error.empty());
        OA_CHECK(kept_.sight_fog == cell_by_cell(in_.sight));
        OA_CHECK(kept_.ground_source.fog == kept_.sight_fog);
        OA_CHECK(!kept_.vertices.empty());
        OA_CHECK(kept_.terrain_vertex_count == whole_.terrain_vertex_count);
        OA_CHECK(
            kept_.vertices.size() == whole_.vertices.size() &&
            std::memcmp(
                kept_.vertices.data(),
                whole_.vertices.data(),
                kept_.vertices.size() * sizeof(Vertex)
            ) == 0
        );
        OA_CHECK(kept_.texture_rgba == whole_.texture_rgba);
        // A new scene packs its tiles elsewhere in its atlas.
        OA_CHECK(
            std::ranges::equal(
                kept_.vertices, fresh.vertices, [](const Vertex& a, const Vertex& b) {
                    return a.x == b.x && a.height == b.height && a.z == b.z &&
                           a.brightness == b.brightness && a.terrain_known == b.terrain_known &&
                           a.terrain_grey == b.terrain_grey && a.water_art == b.water_art &&
                           a.terrain_size == b.terrain_size;
                }
            )
        );
        const bool same = kept_.ground_revision == revision_;
        revision_ = kept_.ground_revision;
        return same;
    }

    /// Goes on with copies of the scenes, as a scene moved elsewhere would.
    void copy() {
        // Both, since a copy may list its tiles in another order.
        for (auto* scene : {&kept_, &whole_}) {
            auto copied = std::make_unique<live::Scene>(*scene);
            *scene = {};
            *scene = *copied;
        }
    }

  private:

    oa::formats::tnt::Map map_{};
    oa::PaletteBytes palette_{};
    std::array<uint8_t, 256> gray_{};
    oa::app::WorldDrawList draws_{};
    live::TestInputs in_{};
    live::Scene kept_{};
    live::Scene whole_{};
    uint64_t revision_{};
};

/// What a scene made of a battle's frames.
struct Outcome {
    int kept{};     ///< frames whose ground was the last frame's
    int far_kept{}; ///< of those, frames the far battle changed
    int drawn{};    ///< frames whose ground was drawn again
    int contacts{}; ///< radar contacts over the frames
    int jammed{};   ///< units jammed over the frames
};

/// Plays a battle, in the picture and far from it, and draws every step.
///
/// @param rules how its sight is played
/// @return what became of its frames
Outcome play(const Rules& rules) {
    auto battle = std::make_unique<Battle>(rules);
    Views views(rules);
    Outcome outcome;
    std::vector<uint8_t> last;
    const auto frame = [&] {
        oa::app::full::SightView view;
        view.coverage = battle->match().player_coverage(viewer);
        view.player_bits = battle->match().sight().player_bits;
        view.width = view.height = sight_cells;
        view.mapping = rules.mapping;
        view.line_of_sight = rules.line_of_sight;
        view.shared_bits = rules.shared_bits;
        view.mapped_bits = static_cast<uint16_t>(1U << viewer | rules.shared_bits);
        auto cells = cell_by_cell(view);
        const bool changed = cells != last;
        last = std::move(cells);
        const bool kept = views.draw(*battle);
        for (const auto& unit :
             std::span(battle->match().state().units, battle->match().state().unit_slot_count)) {
            outcome.contacts += (unit.flags & OA_UNIT_FLAG_RADAR_CONTACT) != 0;
            outcome.jammed += (unit.flags & OA_UNIT_FLAG_JAMMED) != 0;
        }
        outcome.kept += kept;
        outcome.far_kept += kept && changed;
        outcome.drawn += !kept;
    };
    frame();
    frame();
    frame();
    // Units built: one in the picture, others far from it.
    const auto near_unit = battle->place(viewer, 8, 10);
    frame();
    const auto far_unit = battle->place(viewer, 38, 36);
    frame();
    const auto far_enemy = battle->place(enemy, 36, 40);
    const auto near_enemy = battle->place(enemy, 11, 12);
    frame();
    // They move, by one cell and by less, the far ones mostly alone.
    for (int step = 0; step < 24; ++step) {
        battle->move(far_unit, step % 4 < 2 ? 1 : -1, step % 8 < 4 ? 0 : step % 2 ? 1 : -1);
        battle->move(far_enemy, 0, step % 4 < 2 ? 1 : -1);
        if (step % 6 == 5) {
            battle->move(near_unit, step % 12 < 6 ? 1 : -1, step % 12 < 6 ? 1 : 0);
            battle->move(near_enemy, step % 12 < 6 ? -1 : 1, 0);
        }
        // Radar and jammers scan as the match ticks.
        battle->fixture().run(1);
        frame();
    }
    // Ground crossed on the way to the picture and its edges.
    const auto runner = battle->place(viewer, 40, 12);
    for (int step = 0; step < 34; ++step) {
        battle->move(runner, -1, step % 9 == 0 ? 1 : 0);
        frame();
    }
    // One is begun and then finished.
    const auto begun = battle->place(viewer, 30, 42, false);
    frame();
    battle->match().state().units[begun].build_remaining = 0;
    battle->move(begun, 1, 0);
    frame();
    // Owners change, both ways, near and far.
    battle->match().transfer_unit(near_enemy, viewer);
    frame();
    battle->match().transfer_unit(far_unit, enemy);
    frame();
    battle->match().transfer_unit(far_enemy, viewer);
    frame();
    // Units die in the picture and out of it.
    const auto weapon = static_cast<uint8_t>(sim::match_runtime::DeathKind::weapon);
    battle->match().kill_unit(near_unit, weapon);
    frame();
    battle->match().kill_unit(far_enemy, weapon);
    frame();
    battle->fixture().run(2);
    frame();
    // The scene is copied, and goes on.
    views.copy();
    frame();
    battle->move(runner, 1, 1);
    frame();
    // A saved game: the ground mapped is read back into another match, its
    // units are made again, and the battle goes on in the same scenes.
    const auto& saved_sight = battle->match().sight();
    oa::data::persist::SaveContext save{};
    save.world = &battle->match().state();
    save.world->game.map_width = save.world->game.map_height = map_cells;
    std::vector<uint16_t> saved_words(saved_sight.player_bits);
    save.mapping = reinterpret_cast<uint8_t*>(saved_words.data());
    saved_game::ScopedBank bank;
    oa::data::persist::save_write_terrain_mapping(&save, bank.get());
    oa::data::persist::ByteImage image{};
    OA_CHECK(
        oa::data::persist::bank_write_image(
            bank.get(), oa::data::persist::savegame_description, true, &image
        )
    );
    saved_game::ScopedBank read;
    oa::data::persist::BankError error{};
    OA_CHECK(
        oa::data::persist::bank_read_image(
            read.get(),
            image.data,
            image.size,
            oa::data::persist::savegame_description,
            nullptr,
            &error
        )
    );
    oa::data::persist::byte_image_free(&image);
    auto loaded = std::make_unique<Battle>(rules);
    oa::data::persist::SaveContext load{};
    load.world = &loaded->match().state();
    load.world->game.map_width = load.world->game.map_height = map_cells;
    auto& words = loaded->match().sight_mutable().player_bits;
    OA_CHECK(words.size() == saved_words.size());
    load.mapping = reinterpret_cast<uint8_t*>(words.data());
    oa::data::persist::save_read_terrain_mapping(&load, read.get());
    OA_CHECK(words == saved_words);
    // The old battle goes before the next frame: what the loaded one holds
    // may lie where it lay.
    battle.reset();
    battle = std::move(loaded);
    frame();
    const auto again = battle->place(viewer, 12, 9);
    const auto away = battle->place(viewer, 37, 38);
    frame();
    for (int step = 0; step < 8; ++step) {
        battle->move(away, step % 2 ? 1 : -1, 0);
        if (step == 4)
            battle->move(again, 1, 1);
        frame();
    }
    // Restarted, the map is unknown again.
    battle = std::make_unique<Battle>(rules);
    frame();
    frame();
    return outcome;
}

/// Plays the battle under each kind of sight.
void battles() {
    constexpr uint16_t ally = 1U << enemy;
    const std::array kinds{
        Rules{"line of sight over mapped ground", true, true, false, 0, 0},
        Rules{"sight stopped by hills", true, true, true, 0, 0},
        Rules{"line of sight alone", false, true, false, 0, 0},
        Rules{"mapping alone, an ally's shown", true, false, false, ally, 0},
        Rules{"a wall that lends its art", true, true, false, 0, 200},
    };
    for (const auto& rules : kinds) {
        const auto outcome = play(rules);
        std::cout << rules.name << ": " << outcome.kept << " grounds kept, " << outcome.far_kept
                  << " of them while the fog changed elsewhere, " << outcome.drawn
                  << " drawn again, " << outcome.contacts << " radar contacts, " << outcome.jammed
                  << " jammed\n";
        // Both ways are taken.
        OA_CHECK(outcome.far_kept > 8);
        OA_CHECK(outcome.drawn > 8);
    }
}

} // namespace

/// Runs every case.
///
/// @return 0 when every check passed, 1 otherwise
int main() {
    grid_reads_as_its_cells();
    battles();
    return oa::test::check_exit_status();
}
