// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The game's own models drawn both ways: by the layers the 16-bit device
// shows, and from the same pose by the shared card scene. Then a model as a
// graphics pack gives it, in the turned view: turned to stone, dying, across
// the water line and under water.

#include "match_setup.hpp"
#include "match_turned.hpp"
#include "renderer_live_frame.hpp"
#include "renderer_live_scene.hpp"

#include "oa/kingdoms/present/model/shot.hpp"
#include "oa/present/model_binding/replacements.hpp"
#include "oa/present/scene/frame.hpp"
#include "oa/present/scene/terrain_source.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/scene_card.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <tuple>
#include <vector>

namespace {

using namespace oa::kingdoms;
namespace core = present::core;
namespace model = present::model;
namespace scene = present::scene;
namespace shared = oa::present::scene;
namespace live = oa::app::renderer_live_scene;
using oa::test::CardColour;

/// The frame's size, and the pixel a model stands on.
constexpr int32_t side = 320;
constexpr int32_t stand_x = 160;
constexpr int32_t stand_y = 200;
constexpr int32_t map_pixel = 65536;
constexpr CardColour ground{96, 128, 64};
/// The mark of a piece that casts a shadow.
constexpr uint16_t piece_casts = 8;
/// How far east of a model its shadow's picture is laid.
constexpr int32_t shadow_east = 5;

/// The installed game's models, textures and one side's colours.
struct Game {
    oa::AssetStore store{oa::test::require_kingdoms_game_directory("models on a card")};
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    scene::KingdomsRenderProfile profile;
    model::TextureFiles files;
    model::ModelCache cache;
    app::MatchPalette colours;
    std::vector<const uint8_t*> addresses;
    core::PictureAccess pixels{};

    Game() {
        store.discover(oa::kingdoms_discovery_plan());
        model::render_load_logo_textures(*game, files, store);
        int32_t key = 0;
        core::PictureFileHooks paths{};
        paths.path = [](void*, const char* directory, const char* stem, const char* extension) {
            return std::string(directory) + "/" + stem + "." + extension;
        };
        core::render_read_renderinfo(store, key, paths);
        OA_CHECK(key != 0);
        profile.rules.model.texture_key = static_cast<uint8_t>(key);
        OA_CHECK(colours.open(store, "ara_textures", 1) == 1);
        const auto table = [&](const char* extension, auto file, auto field) {
            OA_CHECK(colours.open_table(store, "ara_textures", extension, file, field) == 1);
        };
        using app::palettes::TableFiles;
        using app::palettes::TableSet;
        table(".shd", &TableFiles::shade, &TableSet::shade);
        table(".blu", &TableFiles::blue, &TableSet::blue);
        table(".alp", &TableFiles::alpha, &TableSet::alpha);
        profile.units[0] = &colours.set;
        // A reference is the place of an address in the list, from one.
        pixels.context = this;
        pixels.refer = [](void* owner, const void* address) -> core::PictureReference {
            auto& seen = static_cast<Game*>(owner)->addresses;
            seen.push_back(static_cast<const uint8_t*>(address));
            return static_cast<core::PictureReference>(seen.size());
        };
        pixels.resolve = [](void* owner, core::PictureReference reference) {
            return const_cast<uint8_t*>(static_cast<Game*>(owner)->addresses.at(reference - 1));
        };
    }

    model::LoadedGeometry& load(const std::string& name) {
        const auto root = model::load_unit_geometry(
            *game, cache, files, store, profile.rules, name, "objects3d/" + name + ".3do"
        );
        OA_CHECK(root != 0);
        auto& geometry = cache.models.at(root);
        if (!geometry.mesh.model.model) {
            model::load_source_model(store, geometry);
            model::prepare_mesh_model(cache, root);
        }
        return geometry;
    }

    /// Returns a frame of a bound texture, as the match gives it to the painter.
    static core::Picture texture(void* owner, oa_ref32 slot, uint16_t frame) {
        auto& game = *static_cast<Game*>(owner);
        const auto& cel = game.cache.textures.at(slot - 1)->frames.at(frame);
        core::Picture image{};
        image.width = cel.width;
        image.height = cel.height;
        image.origin_x = cel.origin_x;
        image.origin_y = cel.origin_y;
        image.key = cel.transparency_index;
        image.data = game.pixels.refer(owner, cel.pixels.data());
        return image;
    }
};

/// A picture of indices, some of them not drawn.
struct Layer {
    std::vector<std::optional<uint8_t>> shown =
        std::vector<std::optional<uint8_t>>(std::size_t{side} * side);

    [[nodiscard]] std::optional<uint8_t>& at(int32_t x, int32_t y) {
        return shown.at(static_cast<std::size_t>(y * side + x));
    }
};

/// How a model is drawn.
struct Shot {
    std::string name{};
    std::vector<std::string> moving{}; ///< its pieces drawn after the others
    std::vector<std::string> hidden{}; ///< its pieces its script hides
    int32_t height{};                  ///< map pixels
    int32_t sunk{};                    ///< how far its script lowers it, map pixels
    uint8_t sea{};
    int16_t heading{};
    uint32_t traits{};
    bool structure{};
    bool lit{};
    bool half{};
    bool dies{};
    bool shadow{};
    std::optional<uint8_t> opacity{};
};

/// What a turned frame draws a posed model as, where it is not the game's
/// own model as it stands.
struct Worn {
    const shared::MeshModel* model{};   ///< a pack's model in its place
    const shared::FacePicture* cover{}; ///< the stone or ice over it
};

/// A model posed for both.
struct Posed {
    Game& game;
    const Shot& shot;
    model::LoadedGeometry& geometry;
    std::unique_ptr<model::ModelState> live;
    KingdomsUnit unit{};
    model::ObjectPictures pictures;
    std::vector<uint8_t> tile = std::vector<uint8_t>(std::size_t{512} * 512);
    KingdomsDrawHolder holder{0, 1, 1};

    Posed(Game& from, const Shot& drawn)
        : game(from), shot(drawn), geometry(from.load(drawn.name)) {
        const auto hooks = geometry.pieces();
        live = model::render_alloc_model_object_state(1, geometry.root, 1, hooks);
        for (auto& piece : live->pieces) {
            const auto& node = hooks.node(hooks.context, piece.model);
            const auto name = hooks.name(hooks.context, node.name);
            const bool moves = std::ranges::find(shot.moving, name) != shot.moving.end();
            const bool hides = std::ranges::find(shot.hidden, name) != shot.hidden.end();
            piece.flags = static_cast<uint16_t>(
                (hides ? 0 : oa::present::scene::piece_visible) | oa::present::scene::piece_lit |
                (moves ? 0 : oa::present::scene::piece_cached) | piece_casts
            );
        }
        live->piece(live->object.root_piece).offset.y = -shot.sunk * map_pixel;
        unit.pos_x = stand_x * map_pixel;
        unit.pos_y = shot.height * map_pixel;
        unit.pos_z = (stand_y + shot.height / 2) * map_pixel;
        unit.heading = static_cast<uint16_t>(shot.heading);
        unit.flags = shot.structure ? OA_KINGDOMS_UNIT_STRUCTURE : 0;
        live->object.silhouette = shot.dies;
        for (auto* layer :
             {&live->object.first_surface, &live->object.second_surface, &live->object.shadow})
            layer->detail_divisor = 1;
        model::render_build_object_rotation(model::ModelView(*live), unit, hooks);
        model::initialize_object_pictures(pictures.record);
        OA_CHECK(model::resize_object_pictures(pictures, side * 2, side * 2, 1.0F));
        pictures.memory.context = this;
        pictures.memory.resolve_slot = [](void* owner, oa_ref32 name) noexcept -> oa_ref32* {
            auto& object = static_cast<Posed*>(owner)->live->object;
            return reinterpret_cast<oa_ref32*>(reinterpret_cast<uint8_t*>(&object) + name - 1);
        };
    }

    [[nodiscard]] bool lights() const { return shot.lit && shot.structure; }

    /// Draws the layers as the match does and hands each finished one over.
    template <class Take>
    void software(Take&& take) {
        core::HandlerDrawHooks draw{};
        draw.context = this;
        draw.holder = [](void* owner) -> KingdomsDrawHolder& {
            return static_cast<Posed*>(owner)->holder;
        };
        draw.acquire = [](void*, KingdomsDrawHolder&) -> oa_ref32 { return 1; };
        draw.leave = [](void*, KingdomsDrawHolder&) {};
        // No scaling limits; a layer is kept as indices, not packed.
        draw.query_value = [](void*, oa_ref32, int32_t selector) -> int32_t {
            constexpr int32_t scales = 4;
            return selector == scales;
        };
        model::ModelOverlay overlay{
            {live->object, unit, shot.traits, 1, shot.sea, shot.lit}, {stand_x, stand_y}
        };
        model::ModelMesh mesh{
            model::ModelView(*live),
            geometry,
            game.pixels,
            shot.traits,
            0,
            game.profile.rules.model.texture_key,
            game.profile.rules.model,
            game.colours.tables.shade,
            &game,
            Game::texture,
            false
        };
        core::PictureTiles tiles{};
        tiles.tile = tile;
        const auto blue = game.pixels.refer(&game, game.colours.tables.blue.data());
        model::IndexedLayers painter{overlay, mesh, pictures, draw, tiles, blue, 1, this};
        painter.upload = [](void*, KingdomsModelLayer&, oa_ref32, uint8_t packed) {
            OA_CHECK(!packed);
        };
        const auto hand_over = [&](const KingdomsModelLayer& layer, int32_t x, int32_t y) {
            if (!layer.picture)
                return;
            const auto image = painter.picture(layer);
            const auto* shown = game.pixels.pixels(image);
            Layer whole;
            for (int32_t row = 0; row < layer.height; ++row)
                for (int32_t column = 0; column < layer.width; ++column) {
                    const auto index = shown[row * image.width + column];
                    const int32_t across = x - image.origin_x + column;
                    const int32_t down = y - image.origin_y + row;
                    if (index != image.key && across >= 0 && down >= 0 && across < side &&
                        down < side)
                        whole.at(across, down) = index;
                }
            take(layer, whole);
        };
        if (shot.shadow) {
            painter.shadow();
            const auto land = std::max<int32_t>(shot.sea, 0);
            hand_over(live->object.shadow, stand_x + shadow_east, (unit.pos_z >> 16) - (land >> 1));
        }
        painter.bounds(1);
        painter.layer(true, 1);
        painter.layer(false, 1);
        hand_over(live->object.first_surface, stand_x, stand_y);
        hand_over(live->object.second_surface, stand_x, stand_y);
    }

    /// Records the model as the match does.
    ///
    /// @param frame the frame
    /// @param worn what it is drawn as, for a turned frame
    /// @param id the slot it is found by among a turned frame's corners
    void record(scene::KingdomsFrame& frame, const Worn& worn = {}, uint32_t id = 0) {
        frame.view.sea_level = shot.sea;
        frame.view.clip = {0, 0, side, side};
        std::optional<uint32_t> reserved;
        if (shot.shadow) {
            const auto& layer = live->object.shadow;
            const auto& image =
                *reinterpret_cast<const core::Picture*>(pictures.memory.base + layer.picture);
            reserved = scene::record_shadow(
                frame,
                {{pictures.memory.base + image.data, std::size_t{image.width} * image.height},
                 image.width,
                 layer.width,
                 layer.height,
                 image.origin_x,
                 image.origin_y,
                 image.key},
                std::max<int32_t>(shot.sea, 0),
                std::nullopt
            );
        }
        model::pose_mesh(
            model::ModelView(*live), geometry, frame.mesh_pieces, frame.points.emplace_back()
        );
        scene::MeshRequest request{};
        request.model = worn.model != nullptr ? worn.model : &geometry.mesh.model;
        request.pose = &live->object;
        request.id = id;
        request.cover = worn.cover;
        request.position = {unit.pos_x, unit.pos_y, unit.pos_z};
        request.turn.xz = static_cast<int16_t>(unit.heading);
        request.traits = shot.traits;
        request.lit = lights();
        request.structure = shot.structure;
        request.translucent = shot.half;
        request.opacity = shot.opacity;
        request.silhouette = shot.dies;
        scene::record_mesh(frame, request, 0, reserved);
    }
};

/// The picture the device makes of the layers, in 8 bits a channel, and
/// which of its pixels hold any of them.
struct Picture {
    std::vector<CardColour> pixels = std::vector<CardColour>(std::size_t{side} * side, ground);
    std::vector<uint8_t> mixes = std::vector<uint8_t>(pixels.size());
    std::size_t covered{};

    /// Lays a layer over it.
    ///
    /// @param layer the layer
    /// @param palette its colours, four bytes each
    /// @param share how much of it covers what is under it, of 255
    void lay(const Layer& layer, std::span<const uint8_t> palette, std::optional<uint8_t> share) {
        constexpr int32_t whole = 255;
        for (std::size_t i = 0; i < pixels.size(); ++i) {
            if (!layer.shown[i])
                continue;
            ++covered;
            mixes[i] = share ? static_cast<uint8_t>(mixes[i] + 1) : 0;
            for (std::size_t channel = 0; channel < 3; ++channel) {
                const int32_t ink = palette[std::size_t{*layer.shown[i]} * 4 + channel];
                const int32_t part = share.value_or(whole);
                pixels[i][channel] = static_cast<uint8_t>(
                    (ink * part + pixels[i][channel] * (whole - part) + whole / 2) / whole
                );
            }
        }
    }
};

/// Along a few edges the card fills a pixel more or less than the game does:
/// no more than one of this many.
constexpr std::size_t edges = 25;

/// Returns how many of a card's pixels are further from a picture than two
/// levels for each mix, and two more.
std::size_t far_pixels(const oa::test::SceneCard& card, const Picture& picture) {
    std::size_t far = 0;
    for (int32_t y = 0; y < side; ++y)
        for (int32_t x = 0; x < side; ++x) {
            const auto shown = card.at(x, y);
            const auto i = static_cast<std::size_t>(y * side + x);
            int32_t off = 0;
            for (std::size_t channel = 0; channel < 3; ++channel)
                off = std::max(off, std::abs(shown[channel] - picture.pixels[i][channel]));
            far += off > 2 + 2 * picture.mixes[i];
        }
    return far;
}

/// Draws one model both ways and holds them against each other.
///
/// @return the device's layers
std::vector<Layer> compare(Game& game, oa::test::SceneCard& card, const Shot& shot) {
    Posed posed(game, shot);
    const auto tables = game.profile.colours(oa::present::PictureUse::unit, 0);
    Picture picture;
    std::vector<Layer> layers;
    constexpr uint8_t half = 128;
    posed.software([&](const KingdomsModelLayer& layer, const Layer& shown) {
        const bool shadow = &layer == &posed.live->object.shadow;
        picture.lay(
            shown, tables.palette, shadow || shot.half ? std::optional(half) : shot.opacity
        );
        layers.push_back(shown);
    });
    scene::KingdomsFrame frame;
    card.fit(frame);
    posed.record(frame);
    auto inputs = card.inputs(frame, game.profile.rules);
    inputs.sprites.view.keeps_fractions = true;
    card.draw(inputs, ground);
    const auto far = far_pixels(card, picture);
    std::cout << shot.name << ": " << layers.size() << " layers, " << far << " of "
              << picture.covered << " pixels differ\n";
    OA_CHECK(picture.covered > 1000 && far * edges <= picture.covered);
    return layers;
}

/// Returns how many pixels a layer shows.
std::size_t covered(const Layer& layer) {
    return static_cast<std::size_t>(std::ranges::count_if(layer.shown, [](const auto& index) {
        return index.has_value();
    }));
}

/// Holds what a model drawn in place of a unit's own covers against the
/// game's own layers of the unit, with every piece shown and then with some
/// hidden by its script: its shadow and its body are those of the pieces
/// shown, whole. The model is the unit's own again, so that the layers are
/// its too.
void check_drawn_cover(Game& game, const Shot& whole, const std::vector<std::string>& hidden) {
    oa::present::model_binding::Replacements none;
    // One pose, as a unit keeps one: hiding a piece has to change it.
    std::unique_ptr<model::DrawnPose> pose;
    std::array<std::size_t, 2> shadows{};
    Shot shot = whole;
    shot.shadow = true;
    std::shared_ptr<const oa::formats::objects3d::Model> own;
    for (std::size_t& shadow : shadows) {
        Posed posed(game, shot);
        if (!own) {
            // No pack's model has the plate a unit is picked by, which the
            // game never draws.
            auto plain =
                std::make_shared<oa::formats::objects3d::Model>(*posed.geometry.source.model);
            for (std::size_t at = 0; at < plain->objects.size(); ++at)
                if (const auto& loaded = posed.geometry.mesh.objects[at]; loaded.skips_first)
                    plain->objects[at].primitives.erase(
                        plain->objects[at].primitives.begin() + loaded.faces.front().primitive
                    );
            own = plain;
        }
        auto& drawn = model::prepare_mesh_model(game.cache, posed.geometry.root, own, 0, none);
        posed.software([&](const KingdomsModelLayer& layer, const Layer& shown) {
            const bool leans = &layer == &posed.live->object.shadow;
            if (!leans && &layer != &posed.live->object.first_surface)
                return;
            const auto& cover = model::cover_drawn_model(*posed.live, drawn, pose, leans);
            const int32_t left = stand_x + (leans ? shadow_east : 0) - cover.origin_x;
            const int32_t top = (leans ? posed.unit.pos_z >> 16 : stand_y) - cover.origin_y;
            std::size_t missed = 0;
            std::size_t more = 0;
            for (int32_t y = 0; y < side; ++y)
                for (int32_t x = 0; x < side; ++x) {
                    const int32_t column = x - left;
                    const int32_t row = y - top;
                    const bool covers =
                        column >= 0 && row >= 0 && column < cover.width && row < cover.height &&
                        cover.pixels[static_cast<std::size_t>(row * cover.width + column)] != 0;
                    const bool shows =
                        shown.shown[static_cast<std::size_t>(y * side + x)].has_value();
                    missed += shows && !covers;
                    more += covers && !shows;
                }
            const auto wanted = covered(shown);
            std::cout << shot.name << (leans ? " shadow: " : " body: ") << wanted << " pixels, "
                      << missed << " missed and " << more << " more covered\n";
            // The game leaves out a face turned away. The cover holds it, so
            // that a face of one side only adds a few pixels at an edge.
            constexpr std::size_t turned_away = 20;
            OA_CHECK(wanted > 100 && missed == 0 && more * turned_away <= wanted);
            if (leans)
                shadow = wanted;
        });
        shot.hidden = hidden;
    }
    OA_CHECK(shadows[1] < shadows[0]);
}

/// Under water a pixel shows what the side's table gives for its index.
void check_water(const Game& game, const Layer& dry, const Layer& wet) {
    std::size_t under = 0;
    std::size_t above = 0;
    for (std::size_t i = 0; i < dry.shown.size(); ++i) {
        OA_CHECK(dry.shown[i].has_value() == wet.shown[i].has_value());
        if (!dry.shown[i] || !wet.shown[i])
            continue;
        const auto tinted = game.colours.tables.blue[*dry.shown[i]];
        OA_CHECK(*wet.shown[i] == *dry.shown[i] || *wet.shown[i] == tinted);
        under += *wet.shown[i] != *dry.shown[i];
        above += *wet.shown[i] == *dry.shown[i] && tinted != *dry.shown[i];
    }
    OA_CHECK(under > 100 && above > 100);
}

/// What the game's drawing of a shot needs.
struct ShotPaint {
    Game& game;
    uint8_t key{}; ///< the index its textures leave out
    std::vector<uint8_t> plane = std::vector<uint8_t>(std::size_t{256} * 256);
    std::array<core::PolygonSpanRow, 256> rows{};
    KingdomsDrawHolder holder{0, 1, 1};
    Layer shown{};

    void face(
        const core::PictureSurface& surface,
        std::span<const core::PicturePoint> outline,
        oa_ref32 texture,
        uint8_t colour
    ) {
        core::Picture image{};
        image.data = surface.pixels;
        image.width = static_cast<uint16_t>(surface.width);
        image.height = static_cast<uint16_t>(surface.height);
        std::vector<core::DepthVertex> points;
        for (const auto& corner : outline)
            points.push_back({corner.x, corner.y, 0});
        const core::FaceTarget target{image, game.pixels, rows, {}, 0, false, false};
        if (texture)
            core::ui_hud_build_overlay_span(
                target, Game::texture(&game, texture, 0), points, {}, key
            );
        else
            core::ui_hud_project_overlay_span(target, points, colour);
    }

    /// Keeps the picture the game lays over its rectangle.
    void lay(const core::HandlerQuad& quad) {
        for (auto y = static_cast<int32_t>(quad[0].y); y < static_cast<int32_t>(quad[2].y); ++y)
            for (auto x = static_cast<int32_t>(quad[0].x); x < static_cast<int32_t>(quad[2].x);
                 ++x) {
                const auto index = plane.at(
                    static_cast<std::size_t>(
                        (y - static_cast<int32_t>(quad[0].y)) * 256 + x -
                        static_cast<int32_t>(quad[0].x)
                    )
                );
                if (index != model::model_image_key)
                    shown.at(x, y) = index;
            }
    }
};

/// Draws one shot both ways and holds them against each other.
///
/// @return how many pixels its textures leave out
std::ptrdiff_t compare_shot(
    Game& game,
    oa::test::SceneCard& card,
    const std::string& name,
    const sim::core::battle::AxisAngles& angles
) {
    auto& geometry = game.load(name);
    ShotPaint paint{game};
    model::ShotDisplay display{};
    display.draw.context = display.context = &paint;
    display.draw.holder = [](void* owner) -> KingdomsDrawHolder& {
        return static_cast<ShotPaint*>(owner)->holder;
    };
    display.draw.acquire = [](void*, KingdomsDrawHolder&) -> oa_ref32 { return 1; };
    display.draw.leave = [](void*, KingdomsDrawHolder&) {};
    display.draw.set_state = [](void*, oa_ref32, int32_t) {};
    display.draw.blit_sprite = [](void* owner, oa_ref32, oa_ref32, const core::HandlerQuad& quad) {
        static_cast<ShotPaint*>(owner)->lay(quad);
    };
    display.clear = [](void* owner, core::PictureSurface&, uint8_t key) {
        std::ranges::fill(static_cast<ShotPaint*>(owner)->plane, key);
    };
    display.solid = [](void* owner,
                       const core::PictureSurface& surface,
                       std::span<const core::PicturePoint> outline,
                       uint8_t colour) {
        static_cast<ShotPaint*>(owner)->face(surface, outline, 0, colour);
    };
    display.textured = [](void* owner,
                          const core::PictureSurface& surface,
                          std::span<const core::PicturePoint> outline,
                          oa_ref32 texture) {
        static_cast<ShotPaint*>(owner)->face(surface, outline, texture, 0);
    };
    display.palette = [](void*, oa_ref32, oa_ref32) {};
    display.changed = [](void*, oa_ref32) {};
    model::ShotPicture picture{};
    picture.texture = 1;
    picture.surface.pixels = game.pixels.refer(&game, paint.plane.data());
    const KingdomsPoint point{stand_x * map_pixel, 40 * map_pixel, stand_y * map_pixel};
    const KingdomsGame& origin = *game.game;
    model::render_project_shot(origin, point, geometry, angles, 1, picture, display);
    ShotPaint whole{game, game.profile.rules.model.texture_key};
    display.draw.context = display.context = &whole;
    picture.surface.pixels = game.pixels.refer(&game, whole.plane.data());
    model::render_project_shot(origin, point, geometry, angles, 1, picture, display);

    Picture wanted;
    const auto tables = game.profile.colours(oa::present::PictureUse::unit, 0);
    wanted.lay(paint.shown, tables.palette, std::nullopt);
    scene::KingdomsFrame frame;
    card.fit(frame);
    const oa::present::scene::Turn turn{angles.xy, angles.xz, angles.yz};
    scene::record_shot(frame, geometry.mesh.model, point, turn, 0);
    auto inputs = card.inputs(frame, game.profile.rules);
    inputs.sprites.view.keeps_fractions = true;
    card.draw(inputs, ground);
    const auto far = far_pixels(card, wanted);
    std::cout << name << ": " << far << " of " << wanted.covered << " pixels differ\n";
    OA_CHECK(wanted.covered > 10 && far * edges <= wanted.covered);
    return static_cast<std::ptrdiff_t>(covered(whole.shown)) -
           static_cast<std::ptrdiff_t>(wanted.covered);
}

/// The colour a graphics pack's picture gives the faces it covers, and the
/// one beside it on the picture, which no face reaches.
constexpr std::array<uint8_t, 4> pack_colour{208, 48, 160, 255};
constexpr std::array<uint8_t, 4> pack_margin{16, 16, 16, 255};

/// A model as a graphics pack gives it: the game's own shape, each face that
/// shows a picture given corners of its own on one picture in the pack's
/// colours. The corners keep the whole face inside one texel of it.
struct Pack {
    static constexpr int32_t edge = 4;
    std::array<uint8_t, std::size_t{edge} * edge * 4> texels{};
    shared::ColourPicture picture{"pack-test-body", texels.data(), edge, edge};
    std::array<shared::PicturePoint, 4> corners{
        {{0x5000, 0x5000}, {0x7000, 0x5000}, {0x7000, 0x7000}, {0x5000, 0x7000}}
    };
    std::vector<std::vector<shared::MeshFace>> faces{};
    std::vector<shared::MeshObject> objects{};
    shared::MeshModel model{};
    std::size_t dressed{};

    explicit Pack(const shared::MeshModel& own) {
        for (std::size_t texel = 0; texel < std::size_t{edge} * edge; ++texel)
            std::ranges::copy(
                texel == std::size_t{edge} + 1 ? pack_colour : pack_margin,
                texels.begin() + static_cast<std::ptrdiff_t>(texel * 4)
            );
        faces.reserve(own.objects.size());
        for (std::size_t object = 0; object < own.objects.size(); ++object) {
            auto& covered = faces.emplace_back(
                own.objects[object].faces.begin(), own.objects[object].faces.end()
            );
            for (auto& face : covered) {
                const auto named = own.model->objects.at(object)
                                       .primitives.at(face.primitive)
                                       .vertex_indices.size();
                if ((face.flags & shared::face_colored) != 0 || named < 3 || named > corners.size())
                    continue;
                face.corners = std::span(corners).first(named);
                face.colours = &picture;
                face.picture = nullptr;
                face.sequence = {};
                face.cursor = nullptr;
                face.flags &= ~(shared::face_animated | shared::face_team);
                ++dressed;
            }
            objects.push_back({covered, own.objects[object].skips_first});
        }
        model = {own.model, own.owner, objects, true};
    }
};

/// A level map of one picture, for a turned frame to stand a model on.
struct Level {
    std::vector<uint8_t> picture =
        std::vector<uint8_t>(std::size_t{shared::terrain_cell_edge} * shared::terrain_cell_edge);
    shared::TerrainSource source{};

    Level() {
        source.context = this;
        source.revision = shared::new_terrain_revision();
        source.cells_x = source.cells_y = side / shared::terrain_cell_edge;
        source.pictures = 1;
        source.picture_side = shared::terrain_cell_edge;
        source.cell = [](void*, int32_t, int32_t) { return shared::TerrainCell{}; };
        source.indices = [](void* owner, uint32_t) -> const uint8_t* {
            return static_cast<Level*>(owner)->picture.data();
        };
        source.height = [](void*, int32_t, int32_t) -> int32_t { return 0; };
    }
};

/// One corner of a model in a turned frame: where it stands, where it lies
/// on the frame's pictures, and the colour it shows there.
struct TurnedCorner {
    std::array<float, 3> place{}; ///< across, up and down the map
    std::array<float, 2> lies{};
    CardColour colour{};

    [[nodiscard]] bool operator==(const TurnedCorner&) const = default;
};

/// The slot a turned frame's model is found by.
constexpr uint32_t turned_slot = 7;

/// Returns the corners the turned view's builder makes of one model, turned
/// as a check turns the view.
///
/// @param game the installed game
/// @param shot how the model is drawn
/// @param worn what it is drawn as
/// @return its corners, three a triangle, in the order they draw
std::vector<TurnedCorner> turned(Game& game, const Shot& shot, const Worn& worn = {}) {
    static Level level;
    Posed posed(game, shot);
    scene::KingdomsFrame frame;
    posed.record(frame, worn, turned_slot);
    const auto& rules = game.profile.rules;
    const auto camera = oa::app::renderer_live_frame::prepare(
        level.source,
        {app::check_yaw, app::check_pitch, true},
        {0, 0},
        1,
        side,
        side,
        true,
        false,
        0
    );
    OA_CHECK(camera.projected);
    const auto ground_colours = rules.colours(rules.context, oa::present::PictureUse::terrain, 0);
    oa::PaletteBytes palette{};
    if (ground_colours.palette.size() >= palette.size())
        std::copy_n(ground_colours.palette.begin(), palette.size(), palette.begin());
    live::Inputs inputs;
    inputs.terrain = &level.source;
    inputs.palette = &palette;
    inputs.gray_table = ground_colours.gray;
    inputs.profile = &rules;
    inputs.frame = &frame;
    inputs.policy = rules.model;
    inputs.blend_steps = rules.blend_steps;
    inputs.fog = rules.fog;
    inputs.sight.mapping = false;
    inputs.nanolathe_lighting = false;
    inputs.new_unit_shadows = false;
    inputs.models_placed_on_card = false;
    inputs.view_direction = {camera.projection[8], camera.projection[9], camera.projection[10]};
    inputs.clip_projection = camera.projection;
    inputs.clip_width = side;
    inputs.clip_height = side;
    inputs.left = camera.crop[0];
    inputs.top = camera.crop[1];
    inputs.right = camera.crop[2];
    inputs.bottom = camera.crop[3];
    live::Scene built;
    std::string error;
    std::vector<TurnedCorner> corners;
    if (!live::build(inputs, built, error)) {
        std::cout << shot.name << ": no turned frame: " << error << "\n";
        OA_CHECK(false);
        return corners;
    }
    const auto across = built.texture_width;
    const auto down = built.texture_height;
    OA_CHECK(built.texture_rgba.size() == std::size_t{across} * down * 4);
    for (const auto& range : built.unit_ranges) {
        if (range.unit_id != turned_slot)
            continue;
        OA_CHECK(range.first_vertex + range.vertex_count <= built.vertices.size());
        for (std::size_t at = range.first_vertex; at < range.first_vertex + range.vertex_count;
             ++at) {
            const auto& vertex = built.vertices.at(at);
            const auto x = std::min(across - 1, static_cast<uint32_t>(vertex.u * float(across)));
            const auto y = std::min(down - 1, static_cast<uint32_t>(vertex.v * float(down)));
            const auto* texel = &built.texture_rgba.at((std::size_t{y} * across + x) * 4);
            const std::array tint{vertex.red, vertex.green, vertex.blue};
            TurnedCorner corner{{vertex.x, vertex.height, vertex.z}, {vertex.u, vertex.v}, {}};
            for (std::size_t channel = 0; channel < 3; ++channel)
                corner.colour[channel] = static_cast<uint8_t>(
                    float(texel[channel]) * tint[channel] * vertex.brightness + 0.5F
                );
            corners.push_back(corner);
        }
    }
    return corners;
}

/// Returns how many corners show a colour.
std::size_t showing(std::span<const TurnedCorner> corners, std::span<const uint8_t> colour) {
    return static_cast<std::size_t>(std::ranges::count_if(corners, [&](const auto& corner) {
        return std::ranges::equal(corner.colour, colour.first(3));
    }));
}

/// Returns one of the game's own pictures large enough to tell its corners
/// apart, to cover a model as the side's stone does.
const shared::FacePicture* cover_picture(const shared::MeshModel& model) {
    constexpr int32_t least = 8;
    for (const auto& object : model.objects)
        for (const auto& face : object.faces)
            if (face.picture != nullptr && face.picture->indices != nullptr &&
                face.picture->width >= least && face.picture->height >= least)
                return face.picture;
    return nullptr;
}

/// A pack's model in the turned view, by the three rules the default view
/// draws it by: stone or ice is stretched over the corners as over the game's
/// own face, a face keeps its own place on its picture on both sides of the
/// water line, and the water's light is no matter of the face's picture. A
/// dying one shows the one index over every face.
void check_turned(Game& game) {
    const auto tables = game.profile.colours(oa::present::PictureUse::unit, 0);
    const auto palette_colour = [&](uint8_t index) {
        return CardColour{
            tables.palette[std::size_t{index} * 4],
            tables.palette[std::size_t{index} * 4 + 1],
            tables.palette[std::size_t{index} * 4 + 2]
        };
    };
    constexpr std::size_t many = 60;

    Shot rider{"araknigh"};
    rider.heading = 0x2800;
    Pack pack(game.load(rider.name).mesh.model);
    OA_CHECK(pack.dressed > 20);
    const auto own = turned(game, rider);
    const auto worn = turned(game, rider, {&pack.model, nullptr});
    std::cout << "turned " << rider.name << ": " << own.size() << " corners of its own, "
              << worn.size() << " of a pack's, " << showing(worn, pack_colour)
              << " in the pack's colour\n";
    OA_CHECK(showing(own, pack_colour) == 0 && showing(worn, pack_margin) == 0);
    OA_CHECK(showing(worn, pack_colour) > many);

    // Turned to stone, the pack's model is the game's own to the corner: the
    // stone lies on each face from corner to corner of its picture, and none
    // of the pack's picture shows.
    const auto* stone = cover_picture(game.load("arakeep").mesh.model);
    OA_CHECK(stone != nullptr);
    if (stone != nullptr) {
        const auto own_stone = turned(game, rider, {nullptr, stone});
        const auto worn_stone = turned(game, rider, {&pack.model, stone});
        OA_CHECK(worn_stone.size() > many && worn_stone == own_stone);
        OA_CHECK(showing(worn_stone, pack_colour) == 0);
        std::set<std::array<float, 2>> places;
        std::set<CardColour> shown;
        for (const auto& corner : worn_stone) {
            places.insert(corner.lies);
            shown.insert(corner.colour);
        }
        const auto at = [&](int32_t x, int32_t y) {
            return palette_colour(stone->indices[y * stone->width + x]);
        };
        const int32_t right = stone->width - 1;
        const int32_t foot = stone->height - 1;
        const std::set<CardColour> wanted{at(0, 0), at(right, 0), at(right, foot), at(0, foot)};
        std::cout << "turned " << rider.name << " in stone: " << worn_stone.size() << " corners at "
                  << places.size() << " places of a picture " << stone->width << " by "
                  << stone->height << "\n";
        OA_CHECK(places.size() == 4 && shown == wanted);
    }

    // Dying, every face shows the one index, a face of the pack's picture
    // from edge to edge.
    Shot dying = rider;
    dying.dies = true;
    const auto worn_dying = turned(game, dying, {&pack.model, nullptr});
    OA_CHECK(worn_dying.size() == worn.size());
    OA_CHECK(showing(worn_dying, palette_colour(255)) == worn_dying.size());
    for (std::size_t at = 0; at < std::min(worn.size(), worn_dying.size()); ++at)
        OA_CHECK(worn_dying[at].place == worn[at].place);

    // A ship whose keel is under water, then one on the sea bed: the faces
    // of the pack's picture show its colour above the line and below it, and
    // every corner lies where it lies with no sea, as the game's own do. The
    // water's light is the card's, by each point's height, whatever picture
    // the face shows.
    Shot ship{"aratrans"};
    ship.heading = 0x1800;
    ship.height = 60;
    Pack hull(game.load(ship.name).mesh.model);
    OA_CHECK(hull.dressed > 20);
    const auto own_dry = turned(game, ship);
    const auto worn_dry = turned(game, ship, {&hull.model, nullptr});
    constexpr std::array<std::pair<uint8_t, int32_t>, 2> seas{{{75, 60}, {200, 0}}};
    for (const auto& [sea, height] : seas) {
        Shot wet = ship;
        wet.sea = sea;
        wet.height = height;
        Shot level = ship;
        level.height = height;
        const auto own_wet = turned(game, wet);
        const auto worn_wet = turned(game, wet, {&hull.model, nullptr});
        std::size_t above = 0;
        std::size_t below = 0;
        for (const auto& corner : worn_wet) {
            if (!std::ranges::equal(corner.colour, std::span(pack_colour).first(3)))
                continue;
            (corner.place[1] < float(sea) ? below : above) += 1;
        }
        std::cout << "turned " << ship.name << " at " << height << " in a sea of " << int(sea)
                  << ": the pack's colour at " << above << " corners above the line and " << below
                  << " below\n";
        OA_CHECK(below > many && (height == 0 ? above == 0 : above > many));
        OA_CHECK(showing(worn_wet, pack_margin) == 0);
        if (height == ship.height) {
            OA_CHECK(worn_wet == worn_dry && own_wet == own_dry);
        } else {
            OA_CHECK(worn_wet == turned(game, level, {&hull.model, nullptr}));
            OA_CHECK(own_wet == turned(game, level));
        }
    }
}

/// Holds the ramps a pack's owner-coloured parts are drawn in against the
/// installed game's own files. The four colours are those
/// check_native_pack_models.py requires of the first two owners' squares: one
/// row of the installed shade table lights the shades the square's two greys
/// take of each owner's ramp to them.
void check_team_ramps(Game& game) {
    std::ignore = game.load("araknigh"); // The first model indexes the textures.
    game.profile.textures = &game.cache.texture_index;
    const auto tables = game.profile.colours(oa::present::PictureUse::unit, 0);
    const auto& policy = game.profile.rules.model;
    for (uint8_t team = 0; team < scene::team_colour_count; ++team) {
        const auto ramp = game.profile.team_ramp(0, team);
        OA_CHECK(!ramp.empty());
        OA_CHECK(std::ranges::find(ramp, policy.texture_key) == ramp.end());
        OA_CHECK(std::ranges::find(ramp, policy.image_key) == ramp.end());
    }
    const std::array ramps{game.profile.team_ramp(0, 0), game.profile.team_ramp(0, 1)};
    if (ramps[0].empty() || ramps[1].empty())
        return;
    // No shade is both owners'.
    OA_CHECK(std::ranges::find_first_of(ramps[0], ramps[1]) == ramps[0].end());
    constexpr std::size_t indices = 256;
    constexpr std::array<std::size_t, 2> greys{224, 96};
    constexpr std::array<std::array<CardColour, 2>, 2> lit{
        {{{{165, 195, 255}, {57, 81, 132}}}, {{{255, 73, 0}, {148, 0, 0}}}}
    };
    std::size_t rows = 0;
    for (std::size_t row = 0; (row + 1) * indices <= tables.shade.size(); ++row) {
        bool lights = true;
        for (std::size_t owner = 0; owner < ramps.size(); ++owner)
            for (std::size_t block = 0; block < greys.size(); ++block) {
                const uint8_t shade = ramps[owner][greys[block] * ramps[owner].size() / indices];
                const std::size_t shown = tables.shade[row * indices + shade];
                lights =
                    lights &&
                    std::ranges::equal(tables.palette.subspan(shown * 4, 3), lit[owner][block]);
            }
        rows += lights;
    }
    OA_CHECK(rows != 0);
}

} // namespace

int main(int argc, char** argv) {
    if (!oa::test::game_data_requested(argc, argv))
        return oa::test::check_exit_status();
    Game game;
    oa::test::SceneCard card(side, side);
    // A lit keep, its doors and flag drawn after its walls.
    Shot keep{"arakeep"};
    keep.moving = {"Door1", "Door2", "TopDoor", "Pole"};
    keep.structure = keep.lit = true;
    OA_CHECK(compare(game, card, keep).size() == 2);
    // The same with the shadow it casts, which leans away from it.
    keep.shadow = true;
    OA_CHECK(compare(game, card, keep).size() == 3);

    // A ship whose keel is under water: what lies below the line takes the
    // colours of the side's table, the rest its own.
    Shot ship{"aratrans"};
    ship.heading = 0x1800;
    ship.height = 60;
    const auto dry = compare(game, card, ship);
    ship.sea = 75;
    const auto wet = compare(game, card, ship);
    check_water(game, dry.front(), wet.front());

    // A dying rider is one index wherever Software shows any of it.
    Shot rider{"araknigh"};
    rider.heading = 0x2800;
    rider.moving = {"RiderBody", "Torso", "ArmUL", "ArmLL", "ArmUR", "ArmLR", "LegFUL", "LegFLL"};
    const auto living = compare(game, card, rider);
    rider.dies = true;
    for (const auto opacity : {std::optional<uint8_t>(), std::optional<uint8_t>(90)}) {
        rider.opacity = opacity;
        const auto dying = compare(game, card, rider);
        OA_CHECK(dying.size() == living.size());
        for (std::size_t i = 0; i < std::min(dying.size(), living.size()); ++i)
            for (std::size_t at = 0; at < dying[i].shown.size(); ++at) {
                OA_CHECK(dying[i].shown[at].has_value() == living[i].shown[at].has_value());
                OA_CHECK(!dying[i].shown[at] || *dying[i].shown[at] == 255);
            }
    }
    // Half of a hidden one shows through, its moving pieces over its body.
    rider.dies = false;
    rider.opacity.reset();
    rider.half = true;
    const auto hidden = compare(game, card, rider);
    std::size_t over = 0;
    for (std::size_t at = 0; at < hidden.front().shown.size(); ++at)
        over += hidden.front().shown[at] && hidden.back().shown[at];
    OA_CHECK(hidden.size() == 2 && over > 50);

    // A creature that rises out of the ground: what is still below is left out.
    Shot digger{"tardung"};
    const auto risen = compare(game, card, digger);
    digger.traits = OA_KINGDOMS_TRAIT_DIGGER;
    digger.sunk = 12;
    const auto rising = compare(game, card, digger);
    OA_CHECK(covered(rising.front()) != 0 && covered(rising.front()) < covered(risen.front()));

    // A rider drawn from another model casts that model's shadow, without
    // the pieces its script hides.
    check_drawn_cover(game, Shot{"araknigh"}, {"RiderBody", "Torso"});
    check_team_ramps(game);

    // A dragon with 81 textured faces of three corners.
    Shot dragon{"aradrag"};
    dragon.heading = 0x4000;
    std::ignore = compare(game, card, dragon);

    // A thrown hammer, and a ballista's bolt whose textures leave out an
    // index of their own, which a unit's do not.
    std::ignore = compare_shot(game, card, "araham", {0x0a00, 0x2300, 0x1100});
    OA_CHECK(compare_shot(game, card, "verbal1", {-0x6000, -0x5800, 0x6000}) > 10);

    check_turned(game);
    return oa::test::check_exit_status();
}
