// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Every model of the installed game, drawn by the battle's own renderer: the
// colour that stands for clear is never shown, on a unit or on a shot; a
// panel in the player's colour shows that player's picture, on a unit and on
// a feature such as a finished wall; and one in stone or ice shows only the
// picture its side names for it. The models of shots are loaded with the match.

#include "match_setup.hpp"
#include "match_state.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/data/defs_sides.hpp"
#include "oa/kingdoms/present/core/packed_models.hpp"
#include "oa/kingdoms/present/model.hpp"
#include "oa/kingdoms/present/scene/render_profile.hpp"
#include "oa/present/colour_vision/colour_vision.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::app;
using match_calls::Setup;
namespace model = present::model;

constexpr int32_t window_columns = 640, window_rows = 480;
constexpr int32_t map_pixel = 1 << 16;
constexpr KingdomsPoint middle{320 * map_pixel, 0, 300 * map_pixel};
constexpr uint32_t face_solid = 1, face_running = 2, face_team = 4;
/// Two players and their colours. The game's own first picture is neither's.
constexpr std::size_t first_seat = 0, other_seat = 3;
constexpr std::array<uint8_t, 2> player_colours{1, 5};
/// What the picture is filled with. A palette's sample never has this bit.
constexpr uint16_t bare = 0x8000;

/// What the faces of one model may show.
struct Faces {
    std::size_t team{};                        ///< faces in the player's colour
    std::array<std::set<uint8_t>, 2> panels{}; ///< indices of each player's pictures
    bool solid_clear{};                        ///< a plain face of the clear index
    bool holds_clear{};                        ///< a picture has clear texels
    bool wide{};                               ///< a face of more than four corners
    int32_t reach{};                           ///< the root's furthest point
};

/// How one picture of a model is drawn.
struct Look {
    bool feature{}; ///< a map feature, which has no owner
    uint8_t colour{};
    uint16_t heading{};
    oa_ref32 stone{};
    oa_ref32 frozen{};
};

/// A match with its models' pictures loaded and nothing on its map.
struct Battle {
    std::unique_ptr<MatchState> state = std::make_unique<MatchState>();
    std::unique_ptr<Setup> setup;
    uint8_t clear{};

    explicit Battle(oa::AssetStore& store) : setup(std::make_unique<Setup>(store, *state)) {
        auto& match = *setup;
        auto& game = match.game;
        match.catalogue.files = &store;
        OA_CHECK(
            match_calls::read_table(
                store, "gamedata/sidedata.tdf", match.sides, data::defs_sides::load_text
            )
        );
        data::defs_sides::store(&game, &match.sides);
        present::core::PictureFileHooks files{};
        files.path = [](void*, const char* directory, const char* stem, const char* extension) {
            return std::string(directory) + "/" + stem + "." + extension;
        };
        present::core::render_read_renderinfo(store, match.texture_key, files);
        clear = static_cast<uint8_t>(match.texture_key);
        OA_CHECK(clear != 0);
        match.scripts.hooks.context = &match;
        match_calls::bind_models(match);
        match_calls::bind_services(match);
        match.load.services.load_textures(&match);
        match.load.services.create_manager(&match);
        match_calls::bind_model_scene(match);
        match.snapshot_tick = 1; // Never reached: nothing here is reported.
        match.window_width = window_columns;
        match.window_height = window_rows;
        match.software.emplace(window_columns, window_rows, match.radar_images.access());
        match.software->owner = &match;
        auto& pictures = match.active_types.pictures;
        model::initialize_object_pictures(pictures.record);
        OA_CHECK(
            model::resize_object_pictures(pictures, window_columns * 2, window_rows * 2, 1.0F)
        );
        match.visual.shading = match.visual.draw_shadows = match.visual.anti_alias = 0;
        match.models.resize(1);
        match.build_slots.resize(1);
        match.slots.resize(1);
        match.slots[0].seat_byte = other_seat;
        match.slots[0].def = 1;
        match.definitions.resize(2);
        match.definitions[1].experience = 1;
        game.feature_unit = static_cast<oa_ref32>(match.slots.size() + 1);
        for (const auto seat : {first_seat, other_seat})
            game.players[seat].player_info = static_cast<oa_ref32>(seat + 1);
    }

    /// Loads a model as a unit's or a feature's is loaded.
    oa_ref32 load(const std::string& name) const {
        return setup->scripts.hooks.geometry(setup.get(), name);
    }

    /// The display's picture, row by row.
    std::span<uint16_t> picture() const {
        auto& frame = setup->software->frame;
        return {frame.pixels(), static_cast<std::size_t>(frame.pixel_count())};
    }

    /// Draws a loaded model on a bare picture and returns the picture.
    std::vector<uint16_t> draw(oa_ref32 root, int32_t side, const Look& look) {
        auto& match = *setup;
        auto& game = match.game;
        const auto palette = static_cast<oa_ref32>(side + 1) +
                             static_cast<oa_ref32>(offsetof(KingdomsSide, palette));
        const auto slot = match.scripts.hooks.allocate_object(&match, root, palette);
        auto& live = match_calls::match_model(&match, slot);
        auto& object = live.state->object;
        auto& unit = look.feature ? match.map_features.feature_unit.unit : match.slots[0];
        object.unit = look.feature ? game.feature_unit : 1;
        object.is_stone = look.stone != 0;
        object.stone = look.stone;
        object.is_frozen = look.frozen != 0;
        object.frozen = look.frozen;
        unit.script_machine = slot;
        unit.pos_x = middle.x;
        unit.pos_y = middle.y;
        unit.pos_z = middle.z;
        unit.heading = look.heading;
        // The other player's colour is never the one asked for.
        for (const auto seat : {first_seat, other_seat}) {
            const bool owns = (seat == first_seat) == look.feature;
            match.info[seat].colour = owns ? look.colour : static_cast<uint8_t>(look.colour + 1);
        }
        std::ranges::fill(picture(), bare);
        match.scene.draw(&match, model::ModelView(*live.state));
        const auto pixels = picture();
        std::vector<uint16_t> shown(pixels.begin(), pixels.end());
        match.env.calls.release_script_machine(&match, slot);
        return shown;
    }

    /// The colours a set of indices takes in a side's palette.
    std::set<uint16_t> samples(int32_t side, const std::set<uint8_t>& indices) const {
        std::set<uint16_t> result;
        const auto& ramp = setup->model_colours.at(static_cast<std::size_t>(side)).ramp;
        for (const auto index : indices)
            result.insert(ramp.samples[index]);
        return result;
    }

    /// The indices a texture's frame holds, without the clear one.
    std::set<uint8_t> indices(oa_ref32 link, std::size_t frame) const {
        const auto& cel = setup->geometry.textures.at(link - 1)->frames.at(frame);
        std::set<uint8_t> result(cel.pixels.begin(), cel.pixels.end());
        result.erase(clear);
        return result;
    }

    /// Reads what a model's faces name.
    Faces faces(oa_ref32 root) const {
        Faces found;
        auto& geometry = setup->geometry.models.at(root);
        const auto hooks = geometry.pieces();
        const auto& top = hooks.node(hooks.context, root);
        const auto* points = hooks.vertices(hooks.context, top.vertices);
        for (int32_t i = 0; i < top.vertex_count; ++i)
            for (const auto at : {points[i].x, points[i].y, points[i].z})
                found.reach = std::max(found.reach, std::abs(at / map_pixel));
        const auto visit = [&](const auto& self, oa_ref32 link) -> void {
            for (; link; link = hooks.node(hooks.context, link).sibling) {
                const auto& node = hooks.node(hooks.context, link);
                for (const auto& face : geometry.faces(node)) {
                    found.wide |= face.index_count > 4;
                    if (face.flags & face_solid) {
                        found.solid_clear |= face.colour_index == clear;
                        continue;
                    }
                    const bool runs = face.flags & face_running;
                    const auto texture = runs ? face.texture.animation.sequence
                                              : face.texture.source.name_or_picture;
                    if (!texture)
                        continue;
                    const auto& frames = setup->geometry.textures.at(texture - 1)->frames;
                    for (const auto& cel : frames)
                        found.holds_clear |=
                            std::ranges::find(cel.pixels, clear) != cel.pixels.end();
                    if (!runs || !(face.flags & face_team))
                        continue;
                    ++found.team;
                    for (std::size_t i = 0; i < player_colours.size(); ++i)
                        found.panels[i].merge(indices(texture, player_colours[i]));
                }
                if (node.child)
                    self(self, node.child);
            }
        };
        visit(visit, root);
        return found;
    }
};

/// Tells whether every pixel of a picture is bare or one of some colours.
bool only(const std::vector<uint16_t>& shown, const std::set<uint16_t>& colours) {
    return std::ranges::all_of(shown, [&](uint16_t pixel) {
        return pixel == bare || colours.contains(pixel);
    });
}

/// How many pixels a model covers.
std::size_t covered(const std::vector<uint16_t>& shown) {
    return shown.size() - static_cast<std::size_t>(std::ranges::count(shown, bare));
}

/// The side whose units' models start with a model's first three letters, as
/// a feature finds it, or the first side.
int32_t side_of(const KingdomsGame& game, std::string_view name) {
    for (int32_t i = 0; i < game.side_count; ++i) {
        std::string prefix(game.sides[i].nameprefix);
        std::ranges::transform(prefix, prefix.begin(), [](char c) {
            return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 'a' - 'A') : c;
        });
        if (name.substr(0, 3) == prefix)
            return i;
    }
    return 0;
}

void check_every_model(oa::AssetStore& store) {
    Battle battle(store);
    auto& match = *battle.setup;
    std::size_t models = 0, hollow = 0, panelled = 0, painted = 0, shots = 0, covers = 0, wide = 0;
    std::vector<std::string> wrong;
    const auto expect = [&](bool right, const std::string& name, const char* what) {
        if (!right)
            wrong.push_back(name + ": " + what);
    };
    for (const auto& path : store.list_effective("objects3d", ".3do")) {
        const auto stem = path.substr(path.find_last_of('/') + 1);
        const auto name = stem.substr(0, stem.size() - 4);
        const auto root = battle.load(name);
        if (!root)
            continue;
        const auto side = side_of(match.game, name);
        const auto faces = battle.faces(root);
        bool shows_panel = false, shown = false;
        for (const uint16_t heading : {uint16_t{0x2000}, uint16_t{0xa000}}) {
            std::array<std::vector<uint16_t>, 2> own;
            for (std::size_t i = 0; i < own.size(); ++i) {
                own[i] = battle.draw(root, side, {false, player_colours[i], heading});
                const auto feature = battle.draw(root, side, {true, player_colours[i], heading});
                expect(feature == own[i], name, "a feature is not in the first player's colour");
            }
            shown |= covered(own[0]) != 0;
            const auto clear = battle.samples(side, {battle.clear});
            expect(
                faces.solid_clear || std::ranges::count(own[0], *clear.begin()) == 0,
                name,
                "the clear colour shows"
            );
            const std::array panels{
                battle.samples(side, faces.panels[0]), battle.samples(side, faces.panels[1])
            };
            for (std::size_t at = 0; at < own[0].size(); ++at) {
                if (own[0][at] == own[1][at])
                    continue;
                shows_panel = true;
                // Where one player's picture is clear, what lies behind shows.
                const std::array held{
                    panels[0].contains(own[0][at]), panels[1].contains(own[1][at])
                };
                const std::array swapped{
                    panels[1].contains(own[0][at]), panels[0].contains(own[1][at])
                };
                if (!(held[0] || held[1]) || (!held[0] && swapped[0]) || (!held[1] && swapped[1])) {
                    expect(false, name, "a panel shows another player's picture");
                    break;
                }
            }
            // The pictures that stone and ice cover it with. A picture fits no
            // face of more than four corners. Three fallen gods, an egg and a
            // flag have one, and no feature of the game's shows those covered.
            if (faces.wide) {
                ++wide;
                continue;
            }
            const auto& owner = match.game.sides[side];
            for (const auto cover : {owner.stone, owner.frozen}) {
                const bool stone = cover == owner.stone;
                Look look{true, player_colours[0], heading};
                (stone ? look.stone : look.frozen) = cover;
                const auto worn = battle.draw(root, side, look);
                expect(
                    only(worn, battle.samples(side, battle.indices(cover, 0))),
                    name,
                    stone ? "stone shows another picture" : "ice shows another picture"
                );
                expect(covered(worn) >= covered(own[0]), name, "a cover leaves a hole");
                covers += covered(worn) != 0;
            }
        }
        // As a shot, which is its root piece, on a picture of 256 pixels.
        if (faces.reach < 64) {
            constexpr std::array<int16_t, 4> turn{0x0a00, 0x2300, 0x1100, 0};
            std::ranges::fill(battle.picture(), bare);
            match_calls::draw_shot_model(
                &match,
                {middle.x, middle.y, middle.z},
                root,
                std::as_bytes(std::span(turn)),
                static_cast<uint32_t>(side + 1 + offsetof(KingdomsSide, palette))
            );
            const auto pixels = battle.picture();
            const auto clear = *battle.samples(side, {battle.clear}).begin();
            expect(
                faces.solid_clear || std::ranges::count(pixels, clear) == 0,
                name,
                "the clear colour shows on a shot"
            );
            ++shots;
        }
        ++models;
        painted += shown;
        hollow += faces.holds_clear;
        panelled += shows_panel;
        expect(!shows_panel || faces.team != 0, name, "changes colour without a panel");
    }
    std::cout << models << " models, " << painted << " drawn, " << hollow << " with clear texels, "
              << panelled << " with a player's panels in view, " << shots << " as shots, " << covers
              << " covers\n";
    for (const auto& line : wrong)
        std::cout << line << '\n';
    OA_CHECK(wrong.empty());
    // The installed game has 447, and most of each kind are in view.
    OA_CHECK(models > 400 && painted > 400 && hollow > 300 && panelled > 100 && shots > 100);
    OA_CHECK(covers > 4 * 400 && wide == 2 * 5);
}

/// The covers are the pictures each side names, beside the models' own.
void check_covers(oa::AssetStore& store) {
    Battle battle(store);
    const auto& match = *battle.setup;
    for (int32_t i = 0; i < match.game.side_count; ++i) {
        const auto& side = match.game.sides[i];
        const auto& assets = match.sides.assets[i];
        const auto& textures = match.geometry.textures;
        const auto named = match.geometry.texture_index.sequences.size();
        for (const auto& [link, picture] :
             {std::pair(side.stone, &assets.stone), std::pair(side.frozen, &assets.frozen)}) {
            const bool own = link > named && link <= textures.size();
            OA_CHECK(own);
            OA_CHECK(!own || textures[link - 1]->name == picture->frame);
        }
    }
}

/// In a colour-vision mode the team textures of each player show that player's
/// colour of the mode, and not another's. Total colour blindness has four
/// levels for the ten players, so it is not asked.
void check_colour_vision(oa::AssetStore& store) {
    namespace vision = oa::present::colour_vision;
    Battle battle(store);
    auto& match = *battle.setup;
    oa::present::ModelPolicy policy{};
    policy.texture_key = policy.image_key = battle.clear;
    // Any unit's model opens its side's palette.
    battle.draw(battle.load("araarch"), 0, {false, player_colours[0], 0});
    const auto& palette = match.model_colours[0].colours;
    const auto channels = [&](std::size_t index) {
        return std::array<int64_t, 3>{
            palette[index * 4], palette[index * 4 + 1], palette[index * 4 + 2]
        };
    };
    for (const auto mode :
         {vision::Mode::protanopia, vision::Mode::deuteranopia, vision::Mode::tritanopia}) {
        const auto files = match.textures.archives;
        vision::set_active(mode, false);
        present::scene::paint_team_frames(match.textures.archives, palette, policy, true);
        for (std::size_t player = 0; player < present::scene::team_colour_count; ++player) {
            std::array<int64_t, 3> sum{};
            int64_t count = 0;
            for (std::size_t a = 0; a < files.size(); ++a)
                for (std::size_t s = 0; s < files[a].sequences.size(); ++s) {
                    const auto& before = files[a].sequences[s].frames;
                    const auto& after = match.textures.archives[a].sequences[s].frames;
                    if (before.size() != present::scene::team_colour_count)
                        continue;
                    const auto& was = before[player].pixels;
                    const auto& is = after[player].pixels;
                    for (std::size_t at = 0; at < was.size(); ++at) {
                        if (was[at] == is[at])
                            continue;
                        const auto colour = channels(is[at]);
                        for (std::size_t c = 0; c < sum.size(); ++c)
                            sum[c] += colour[c];
                        ++count;
                    }
                }
            OA_CHECK(count > 0);
            const auto away = [&](std::size_t other) {
                const auto wanted = vision::anchor_srgb(mode, static_cast<int>(other));
                const std::array<int64_t, 3> want{wanted.red, wanted.green, wanted.blue};
                int64_t far = 0;
                for (std::size_t c = 0; c < sum.size(); ++c) {
                    const auto step = sum[c] / std::max<int64_t>(count, 1) - want[c];
                    far += step * step;
                }
                return far;
            };
            std::size_t nearest = 0;
            for (std::size_t other = 1; other < present::scene::team_colour_count; ++other)
                if (away(other) < away(nearest))
                    nearest = other;
            if (nearest != player)
                std::cout << "mode " << static_cast<int>(mode) << ": player " << player
                          << " shows the colour of " << nearest << '\n';
            OA_CHECK(nearest == player);
        }
        vision::set_active(vision::Mode::off, false);
        present::scene::paint_team_frames(match.textures.archives, palette, policy, false);
    }
}

/// What weapons throw is loaded with the match: the flame of a lighthouse runs
/// from the first tick. A model no file holds is passed over.
void check_shots_run_from_the_start(oa::AssetStore& store) {
    Battle battle(store);
    auto& match = *battle.setup;
    match.types.weapons.resize(3);
    match.types.weapons[0].assets.model = "verlight2";
    match.types.weapons[1].assets.model = "no such model";
    match.types.weapons[2].assets.veteran_model = "araarrow2";
    match_calls::load_shot_models(match);
    const auto& cache = match.geometry;
    OA_CHECK(cache.names.contains("verlight2") && cache.names.contains("araarrow2"));
    OA_CHECK(cache.models.size() == 2 && cache.animations.size() >= 5);
}

} // namespace

int main() {
    oa::AssetStore store{oa::test::require_kingdoms_game_directory("the colours of models")};
    store.discover(oa::kingdoms_discovery_plan());
    check_covers(store);
    check_colour_vision(store);
    check_shots_run_from_the_start(store);
    check_every_model(store);
    return oa::test::check_exit_status();
}
