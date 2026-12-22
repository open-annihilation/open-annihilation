// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "match_display.hpp"
#include "oa/base/geometry.hpp"
#include "terrain.hpp"
#include "runtime_camera.hpp"
#include "oa/kingdoms/present/live.hpp"
#include "oa/kingdoms/present/model/mesh.hpp"
#include "oa/app/shell/structure_ground.hpp"

#include "oa/kingdoms/present/output.hpp"
#include "oa/kingdoms/present/palette.hpp"
#include "oa/kingdoms/present/terrain_cache.hpp"
#include "oa/kingdoms/ui/hud.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <tuple>

namespace oa::kingdoms::app {
namespace {

constexpr auto edge = present::terrain_cache::graphic_unit_pixels;
using Tile = std::array<uint16_t, present::terrain_cache::samples_per_unit>;

/// Reads one aligned tile from the match's palette-bound texture section.
void read_tile(
    MatchSoftware& display, const ui::hud::BattleView& view, uint32_t x, uint32_t y, Tile& tile
) {
    const auto index = static_cast<std::size_t>(y) * (view.game.map_tiles_x / 2) + x;
    if (index >= view.texels.size() || view.texels[index].tile >= view.tiles.size())
        ui::hud::not_implemented("battle tile outside the map");
    const auto cell = view.texels[index];
    auto& ground = const_cast<KingdomsTerrainTile&>(view.tiles[cell.tile]);
    if (ground.texture == 0 && display.owner)
        retain_ground_section(display.owner, ground);
    const auto& texture = display.texture(ground.texture);
    const auto left = cell.u * edge, top = cell.v * edge;
    if (!texture.indices || !texture.palette || left + edge > texture.width ||
        top + edge > texture.height)
        ui::hud::not_implemented("battle tile section");
    const auto& access = display.backend.hooks.pixels;
    const auto* indices = access.resolve(access.context, texture.indices);
    const auto* ramp =
        reinterpret_cast<const uint16_t*>(access.resolve(access.context, texture.palette));
    for (uint32_t row = 0; row < edge; ++row) {
        const auto* source = indices + (top + row) * texture.width + left;
        std::transform(source, source + edge, tile.data() + row * edge, [ramp](uint8_t index) {
            return ramp[index];
        });
    }
}

/// Returns a display sample to the packed plane for destination-dependent blends.
uint16_t packed(uint32_t colour) {
    return present::palette::pack_opaque(
        static_cast<uint8_t>(colour >> 16),
        static_cast<uint8_t>(colour >> 8),
        static_cast<uint8_t>(colour)
    );
}

/// Expand a packed desktop or a completed world pass to the same display colours.
void expand_frame(const present::surface::Frame& frame, std::span<uint32_t> pixels) {
    present::output::convert_xrgb(
        frame,
        0,
        0,
        frame.width(),
        frame.height(),
        reinterpret_cast<uint8_t*>(pixels.data()),
        static_cast<std::size_t>(frame.width()) * sizeof(uint32_t),
        present::output::display_rgb565
    );
}

/// Collect one layer while the match still owns its piece and animation data.
struct PosedLayer {
    const present::model::ModelMesh& model;
    present::core::PicturePoint at;
    int32_t height{};
    const uint16_t* ramp{};
    std::span<const uint8_t> shades{};
    MatchSoftware::Body body{};
    std::vector<present::core::DepthVertex> projected{};
    std::map<std::tuple<oa_ref32, uint8_t, uint8_t>, std::size_t> bindings{};

    void append(
        std::span<const KingdomsPoint> points,
        const present::core::Picture* image,
        uint8_t colour,
        uint8_t level
    ) {
        // Test the posed faces against sight, excluding the layer's unused corners.
        projected.clear();
        for (const auto& point : points)
            projected.push_back(present::model::project_model_vertex(point, 1, false, false));
        const auto first = projected.front();
        const auto box = oa::present::drawing::polygon_bounds(
            projected.data(),
            static_cast<int32_t>(projected.size()),
            {first.x, first.x, first.y, first.y}
        );
        body.faces.push_back(
            {at.x + box.min_x, at.y + box.min_y, at.x + box.max_x, at.y + box.max_y}
        );
        auto& materials = body.materials;
        const auto key = std::tuple{image ? image->data : oa_ref32{}, colour, level};
        const auto [entry, fresh] = bindings.try_emplace(key, materials.size());
        if (fresh) {
            auto& material = materials.emplace_back();
            material.width = image ? image->width : 1;
            material.height = image ? image->height : 1;
            const auto* samples = image ? model.pixels.pixels(*image) : &colour;
            const auto count = static_cast<std::size_t>(material.width) * material.height;
            material.pixels.reserve(count);
            for (std::size_t i = 0; i < count; ++i) {
                const auto value = samples[i];
                const auto index = present::core::face_shade(shades, level, value);
                material.pixels.push_back(
                    image && value == model.key ? 0 : present::output::display_rgb565(ramp[index])
                );
            }
        }
        auto& triangles = materials[entry->second].triangles;
        const auto uv =
            image ? present::core::face_corners(*image) : std::array<present::core::FaceUV, 4>{};
        if (image && points.size() > uv.size())
            ui::hud::not_implemented("posed texture coordinates");
        const auto emit = [&](std::size_t i) {
            constexpr float fixed = 65536.0F;
            const auto& point = points[i];
            triangles.push_back(
                {static_cast<float>(at.x) + static_cast<float>(point.x) / fixed,
                 static_cast<float>(height) + static_cast<float>(point.y) / fixed,
                 static_cast<float>(at.y + (height >> 1)) - static_cast<float>(point.z) / fixed,
                 image ? static_cast<float>(uv[i].u) / fixed : 0.5F,
                 image ? static_cast<float>(uv[i].v) / fixed : 0.5F}
            );
        };
        for (std::size_t i = 2; i < points.size(); ++i) {
            emit(0);
            emit(i - 1);
            emit(i);
        }
    }
};

/// What the picture's passes need to know of one of the frame's draws.
struct Piece {
    oa::Rect32 area{}; ///< frame pixels, up to but not including the right and bottom
    int32_t foot{};
    int32_t elevation{};
    uint16_t key{}; ///< the sample its texture leaves out
    bool keyed{};
    bool blend{};
    bool textured{};
    bool upright{};
    std::optional<KingdomsPoint> anchor{};
    std::size_t pose{};
};

/// Replays the frame's draws without re-entering the match or advancing effects.
struct BattlePicture {
    MatchSoftware& source;
    const oa::app::GroundWindow& window;
    /// Packed words of the last completed pass, kept before the display
    /// expansion discards bit 15 so present can put it back.
    mutable std::vector<uint16_t> words;

    using Cutouts = std::vector<oa::app::GroundMaterial>;

    /// Describes one of the frame's draws. Lines and points are never cut out.
    Piece piece(std::size_t index) const {
        using oa::present::scene::DrawKind;
        const auto& world = source.world;
        const auto& draw = world.draws[index];
        Piece piece{};
        if (draw.kind == DrawKind::commit) {
            const auto& quad = world.layers[draw.index];
            const auto& corners = quad.vertices;
            piece.area = {
                static_cast<int32_t>(corners[0].x),
                static_cast<int32_t>(corners[0].y),
                static_cast<int32_t>(corners[2].x),
                static_cast<int32_t>(corners[2].y)
            };
            piece.foot = quad.foot;
            piece.elevation = quad.elevation;
            piece.textured = quad.texture != 0;
            piece.key = quad.texture && source.texture(quad.texture).indices
                            ? present::scene::uncovered_sample
                            : quad.sample_key;
            piece.keyed = quad.keyed != 0;
            piece.blend = quad.blend != 0;
            piece.upright = quad.upright;
            piece.anchor = quad.anchor;
            piece.pose = quad.pose;
        } else if (draw.kind == DrawKind::sprite || draw.kind == DrawKind::blended_sprite) {
            const auto& sprite = world.sprites[draw.index];
            const auto& bound = *present::scene::leaf_of(sprite).bound;
            const auto left = sprite.place.x - bound.origin_x;
            const auto top = sprite.place.y - bound.origin_y;
            piece.area = {left, top, left + bound.width, top + bound.height};
            // The device draws nothing for a picture of alpha samples.
            const bool drawn = !sprite.packed ||
                               sprite.packed->format != oa::present::scene::PackedFormat::argb4444;
            piece.textured = piece.keyed = drawn;
            piece.key = sprite.frame ? present::scene::uncovered_sample : uint16_t{};
            piece.blend = draw.kind == DrawKind::blended_sprite || sprite.opacity.has_value();
            piece.upright = !sprite.terrain_decal;
            if (piece.upright && sprite.world_position) {
                const auto& at = *sprite.world_position;
                piece.foot = sprite.place.y;
                piece.elevation = at.y >> 16;
                if (std::ranges::binary_search(world.labels, draw.index))
                    piece.anchor = KingdomsPoint{at.x >> 16, at.y >> 16, at.z >> 16};
            }
        }
        return piece;
    }

    /// Draws one of the frame's draws on the picture's own device.
    void draw(MatchSoftware& target, std::size_t index, bool isolate = false) const {
        present::scene::replay_draws(
            source.world, index, index + 1, target.backend, source.device_pictures(), isolate
        );
    }

    /// Shades what is under the fog.
    void shade(MatchSoftware& target) const {
        present::scene::replay_quads(source.world.shroud, target.backend, source.device_pictures());
    }

    /// Decode coverage with the game's own sampler. Borrow just the destination
    /// rectangle as scratch. On the card its previous colours remain underneath.
    oa::app::GroundMaterial material(
        MatchSoftware& target,
        std::size_t index,
        const Piece& command,
        std::span<uint32_t> background,
        std::span<const uint16_t> sight = {}
    ) const {
        auto& frame = target.frame;
        auto* samples = frame.pixels();
        const auto left = std::max(0, command.area.x1);
        const auto top = std::max(0, command.area.y1);
        const auto right = std::min(frame.clip_right(), command.area.x2);
        const auto bottom = std::min(frame.clip_bottom(), command.area.y2);
        if (right <= left || bottom <= top)
            return {};
        oa::app::GroundMaterial sprite{
            left,
            top,
            command.foot,
            command.elevation,
            static_cast<uint32_t>(right - left),
            static_cast<uint32_t>(bottom - top)
        };
        const auto key = command.key;
        for (int y = top; y < bottom; ++y) {
            for (int x = left; x < right; ++x) {
                const auto i = y * frame.stride() + x;
                if (!background.empty())
                    background[i] = present::output::display_rgb565(samples[i]);
                samples[i] = key;
            }
        }
        // A standing flame blends against the turned scene, never the scratch key.
        draw(target, index, !sight.empty());
        sprite.pixels.reserve(static_cast<std::size_t>(sprite.width) * sprite.height);
        for (int y = top; y < bottom; ++y)
            for (int x = left; x < right; ++x) {
                const auto i = y * frame.stride() + x;
                const bool visible = sight.empty() || (sight[i] & 0x7fff);
                sprite.pixels.push_back(
                    visible && (!command.keyed || samples[i] != key)
                        ? present::output::display_rgb565(samples[i])
                        : 0
                );
            }
        return sprite;
    }

    /// Project a shot or health plate from its world point after the depth pass.
    static void place(
        std::vector<oa::app::GroundLabel>& labels,
        KingdomsPoint point,
        oa::app::GroundMaterial picture
    ) {
        labels.push_back({point.x, point.y, point.z, std::move(picture)});
    }

    /// Shade through the same clipped, paired spans as the ground. A white plane
    /// measures coverage independently of the picture colour, including black.
    void standing(MatchSoftware& target, oa::app::GroundLayers layers) const {
        auto& frame = target.frame;
        auto* samples = frame.pixels();
        const auto count = frame.pixel_count();
        std::fill_n(samples, count, uint16_t{0x7fff});
        shade(target);
        const std::vector<uint16_t> sight(samples, samples + count);
        for (std::size_t i = 0; i < source.world.draws.size(); ++i) {
            const auto command = piece(i);
            if (!command.upright)
                continue;
            auto sprite = material(target, i, command, {}, sight);
            if (std::none_of(sprite.pixels.begin(), sprite.pixels.end(), [](auto x) {
                    return x != 0;
                }))
                continue;
            shade(target);
            std::size_t offset = 0;
            for (uint32_t y = 0; y < sprite.height; ++y)
                for (uint32_t x = 0; x < sprite.width; ++x) {
                    auto& pixel = sprite.pixels[offset++];
                    if (!pixel)
                        continue;
                    pixel = present::output::display_rgb565(
                        samples[(sprite.top + y) * frame.stride() + sprite.left + x]
                    );
                    if (command.blend)
                        pixel = (pixel & 0x00ffffffu) | 0x80000000u;
                }
            if (layers.labels && command.anchor)
                place(*layers.labels, *command.anchor, std::move(sprite));
            else
                layers.standing->push_back(std::move(sprite));
        }
    }

    /// True when any posed corner of the body lands inside the turned window.
    /// The classic quad ignores height and tilt, so a tall body just above
    /// that window can still face the camera.
    bool seen_by_turn(const MatchSoftware::Body& body, const oa::app::GroundLayers& layers) const {
        const auto* matrix = layers.turned;
        if (matrix == nullptr)
            return false;
        const auto width = static_cast<int32_t>(window.width);
        const auto height = static_cast<int32_t>(window.height);
        for (const auto& material : body.materials) {
            for (const auto& point : material.triangles) {
                const auto at = oa::app::renderer_live_camera::screen_point(
                    *matrix,
                    point.x + layers.turned_origin_x,
                    point.elevation,
                    point.z + layers.turned_origin_y
                );
                if (at[0] >= 0 && at[0] < width && at[1] >= 0 && at[1] < height)
                    return true;
            }
        }
        return false;
    }

    /// Keep partially shaded, clipped or blended bodies in the game's original
    /// ordered picture. Only replace a complete visible layer by its posed faces.
    /// A body the classic quad misses, or only partly covers, stays when the
    /// turned camera still sees one of its corners. That crop ignores object
    /// height and camera tilt, so a tall top just past the window is kept
    /// only by the turned test.
    std::vector<bool> submit_models(Cutouts& out, const oa::app::GroundLayers& layers) const {
        std::vector<bool> visible(source.bodies.size() + 1, true);
        visible[0] = false;
        const auto& shroud = source.world.shroud;
        const float width = static_cast<float>(window.width);
        const float height = static_cast<float>(window.height);
        for (const auto& q : source.world.layers) {
            if (!visible[q.pose])
                continue;
            const auto& a = q.vertices[0];
            const auto& b = q.vertices[2];
            const bool covered = std::any_of(shroud.begin(), shroud.end(), [&](const auto& cell) {
                if (cell.vertices[0].x >= b.x || cell.vertices[0].y >= b.y ||
                    cell.vertices[2].x <= a.x || cell.vertices[2].y <= a.y)
                    return false;
                const oa::Rect32 area{
                    static_cast<int32_t>(cell.vertices[0].x),
                    static_cast<int32_t>(cell.vertices[0].y),
                    static_cast<int32_t>(cell.vertices[2].x) - 1,
                    static_cast<int32_t>(cell.vertices[2].y) - 1
                };
                const auto& faces = source.bodies[q.pose - 1].faces;
                return std::any_of(faces.begin(), faces.end(), [&](const auto& face) {
                    return oa::base::geometry::rects_overlap(&face, &area);
                });
            });
            const bool outside = b.x <= 0 || a.x >= width || b.y <= 0 || a.y >= height;
            const bool clipped = a.x < 0 || a.y < 0 || b.x > width || b.y > height;
            if (q.blend || covered)
                visible[q.pose] = false;
            else if (outside || clipped)
                visible[q.pose] = seen_by_turn(source.bodies[q.pose - 1], layers);
        }
        for (std::size_t i = 0; i < source.bodies.size(); ++i)
            if (visible[i + 1]) {
                const auto& body = source.bodies[i];
                out.insert(out.end(), body.materials.begin(), body.materials.end());
                if (layers.foundations != nullptr && body.footprint.present)
                    layers.foundations->push_back(
                        {body.footprint.left,
                         body.footprint.right,
                         body.footprint.top,
                         body.footprint.bottom,
                         body.footprint.height}
                    );
            }
        return visible;
    }

    /// Uses the card's ground when available. The other paths draw the original texture runs.
    void paint(std::span<uint32_t> pixels, bool card, oa::app::GroundLayers layers = {}) const {
        MatchSoftware target(
            source.frame.width(), source.frame.height(), source.backend.hooks.pixels
        );
        auto& frame = target.frame;
        frame.set_clip(
            0, 0, static_cast<int32_t>(window.width), static_cast<int32_t>(window.height)
        );
        target.backend.fast_fill = source.backend.fast_fill;
        if (card)
            std::transform(pixels.begin(), pixels.end(), frame.pixels(), packed);
        const auto posed =
            layers.standing ? submit_models(*layers.standing, layers) : std::vector<bool>{};
        const auto& world = source.world;
        if (!card)
            present::scene::replay_quads(world.ground, target.backend, source.device_pictures());
        const auto fog = std::min(world.fog_start, world.draws.size());
        for (std::size_t i = 0; i <= world.draws.size(); ++i) {
            if (i == fog)
                shade(target);
            if (i == world.draws.size())
                break;
            // The desktop layer over this picture holds the points already.
            if (world.draws[i].kind == oa::present::scene::DrawKind::pixel_square)
                continue;
            const auto command = piece(i);
            if (layers.labels && command.anchor)
                continue;
            if (layers.standing && (command.upright || posed[command.pose]))
                continue;
            if (layers.place && command.textured && command.keyed && !command.blend) {
                const auto sprite = material(target, i, command, pixels);
                if (sprite.pixels.empty())
                    continue;
                layers.place(layers.context, sprite);
                for (uint32_t y = 0; y < sprite.height; ++y) {
                    const auto start = (sprite.top + y) * frame.stride() + sprite.left;
                    std::transform(
                        pixels.data() + start,
                        pixels.data() + start + sprite.width,
                        frame.pixels() + start,
                        packed
                    );
                }
            } else
                draw(target, i);
        }
        words.assign(frame.pixels(), frame.pixels() + frame.pixel_count());
        expand_frame(frame, pixels);
        if (layers.standing)
            standing(target, layers);
        // Decoding a label borrows the target, so finish the terrain readback first.
        if (layers.labels) {
            for (std::size_t i = 0; i < world.draws.size(); ++i) {
                const auto command = piece(i);
                if (!command.anchor || (layers.standing && command.upright))
                    continue;
                auto label = material(target, i, command, {});
                if (!label.pixels.empty())
                    place(*layers.labels, *command.anchor, std::move(label));
            }
        }
    }
};

} // namespace

void MatchSoftware::capture_layer(
    std::size_t start,
    const present::model::ModelMesh& model,
    present::core::PicturePoint at,
    int32_t height,
    const uint16_t* ramp,
    bool lit,
    bool cached,
    bool structure,
    int32_t slot
) {
    if (start == world.layers.size())
        return;
    PosedLayer layer{model, at, height, ramp, lit ? model.shades : std::span<const uint8_t>{}};
    present::model::visit_posed_faces(
        model,
        lit,
        cached,
        {&layer,
         [](void* context,
            std::span<const KingdomsPoint> points,
            const present::core::Picture* image,
            uint8_t colour,
            uint8_t level) {
             static_cast<PosedLayer*>(context)->append(points, image, colour, level);
         }}
    );
    if (layer.body.materials.empty())
        return;
    if (structure) {
        oa::app::structure_ground::BasePiece piece;
        const float standing = static_cast<float>(height);
        float raw_lowest = 0.F;
        for (const auto& material : layer.body.materials) {
            for (const auto& corner : material.triangles) {
                const float below = standing - corner.elevation;
                raw_lowest = std::max(raw_lowest, below);
                oa::app::structure_ground::note_base_corner(piece, below, corner.x, corner.z);
            }
        }
        if (piece.left <= piece.right && piece.top <= piece.bottom) {
            layer.body.footprint = {
                piece.left,
                piece.right,
                piece.top,
                piece.bottom,
                standing - piece.depth,
                piece.depth,
                raw_lowest,
                slot,
                true
            };
        }
    }
    bodies.push_back(std::move(layer.body));
    for (auto& quad : std::span(world.layers).subspan(start))
        quad.pose = bodies.size();
}

void MatchSoftware::begin_picture(bool card) {
    present::scene::clear_frame(world);
    bodies.clear();
    replayed = {};
    for_card = card;
    if (card)
        std::fill_n(frame.pixels(), frame.pixel_count(), uint16_t{});
    recording = true;
}

void MatchSoftware::replay() {
    if (recording && !for_card)
        present::scene::replay_pending(world, replayed, backend, device_pictures());
}

present::scene::DevicePictures MatchSoftware::device_pictures() noexcept {
    present::scene::DevicePictures pictures{};
    pictures.context = this;
    pictures.texture = [](void* context, oa_ref32 handle) -> const present::core::SoftwareTexture& {
        return static_cast<MatchSoftware*>(context)->texture(handle);
    };
    pictures.leaf = [](void* context, oa_ref32 handle) -> const present::scene::LeafPicture& {
        const auto& known = static_cast<MatchSoftware*>(context)->leaves;
        const auto entry = known.find(handle);
        if (entry == known.end())
            ui::hud::not_implemented("recorded picture texture");
        return *entry->second;
    };
    return pictures;
}

void MatchSoftware::submit(
    oa_ref32 handle, const present::core::HandlerQuad& quad, present::scene::QuadList list
) {
    if (recording) {
        present::scene::record_quad(world, list, handle, quad, record);
        // The caller may change the texture's texels as soon as this returns.
        if (list == present::scene::QuadList::layers)
            replay();
    } else if (handle)
        backend.blit_sprite(texture(handle), quad);
    else
        backend.fill_span(quad);
}

void MatchSoftware::present(
    GroundPicture& picture,
    const ui::hud::BattleView& view,
    const formats::tnt::KingdomsMap& map,
    std::ostream& report
) {
    const auto send = [&](oa::app::GroundView& ground) {
        ground.drawn = &picture.presenter.drawn;
        picture.pixels.resize(static_cast<std::size_t>(frame.pixel_count()));
        picture.presenter.draw(picture.presenter.context, ground, picture.pixels, report);
        std::transform(picture.pixels.begin(), picture.pixels.end(), frame.pixels(), packed);
    };
    if (picture.presenter.path() == oa::app::GroundPath::texture) {
        // The display expansion drops bit 15; keep the packed words so the
        // repack below restores each word's own bit instead of setting all.
        const std::vector<uint16_t> before(frame.pixels(), frame.pixels() + frame.pixel_count());
        oa::app::GroundView desktop{};
        desktop.width = static_cast<uint32_t>(frame.width());
        desktop.height = static_cast<uint32_t>(frame.height());
        desktop.context = &frame;
        desktop.software = [](void* context, std::span<uint32_t> pixels) {
            expand_frame(*static_cast<const present::surface::Frame*>(context), pixels);
        };
        send(desktop);
        for (std::size_t i = 0; i < before.size(); ++i)
            frame.pixels()[i] =
                static_cast<uint16_t>((frame.pixels()[i] & 0x7fffu) | (before[i] & 0x8000u));
        return;
    }
    const auto& game = view.game;
    // A negative origin is still not drawn here. An empty terrain pass is a
    // camera the map tiles already cover: every recorded quad is past it.
    if (game.view_x < 0 || game.view_y < 0)
        ui::hud::not_implemented("battle camera");
    const auto x = static_cast<uint32_t>(game.view_x), y = static_cast<uint32_t>(game.view_y);
    const auto width_bits = game.map_x, height_bits = game.map_y;
    std::vector<uint32_t> overlay(static_cast<std::size_t>(frame.pixel_count()));
    const oa::app::GroundWindow window{
        x % edge,
        y % edge,
        std::bit_cast<uint32_t>(width_bits),
        std::bit_cast<uint32_t>(height_bits),
        static_cast<uint32_t>(frame.width()),
        static_cast<uint32_t>(frame.height()),
        overlay
    };
    for (uint32_t row = 0; row < window.screen_height; ++row) {
        for (uint32_t column = 0; column < window.screen_width; ++column) {
            const auto i = row * window.screen_width + column;
            const auto sample = frame.pixels()[i];
            if (sample || column >= window.width || row >= window.height)
                overlay[i] = present::output::display_rgb565(sample);
        }
    }
    const auto columns = (window.x + window.width + edge - 1) / edge;
    const auto rows = (window.y + window.height + edge - 1) / edge;
    std::vector<Tile> tiles(columns * rows);
    std::vector<const uint16_t*> samples;
    samples.reserve(tiles.size());
    for (uint32_t row = 0; row < rows; ++row) {
        for (uint32_t column = 0; column < columns; ++column) {
            auto& tile = tiles[row * columns + column];
            read_tile(*this, view, x / edge + column, y / edge + row, tile);
            samples.push_back(tile.data());
        }
    }
    BattlePicture battle{*this, window, {}};
    oa::app::GroundView ground{};
    ground.context = &battle;
    ground.software = [](void* context, std::span<uint32_t> pixels) {
        static_cast<BattlePicture*>(context)->paint(pixels, false);
    };
    ground.finish = [](void* context, std::span<uint32_t> pixels, oa::app::GroundLayers layers) {
        static_cast<BattlePicture*>(context)->paint(pixels, true, layers);
    };
    ground.colour = present::output::display_rgb565;
    ground.tiles = samples;
    ground.width = columns * edge;
    ground.height = rows * edge;
    ground.left = x - window.x;
    ground.top = y - window.y;
    ground.heights = map.heights;
    ground.columns = map.width;
    ground.window = &window;
    // The map origin stays the match's. A turn changes only this picture.
    if (owner)
        match_calls::fill_picture_camera(
            *static_cast<const match_calls::Setup*>(owner), picture.live_camera
        );
    oa::app::GroundLiveCamera posed = picture.live_camera;
    bool refused = false;
    const bool turned = oa::app::live_turn(false, &posed);
    if (oa::app::arm_live(ground, &posed, turned, &refused)) {
    }
    if (turned) {
        report << "Camera yaw " << posed.yaw_degrees << " pitch " << posed.pitch_degrees << " zoom "
               << posed.zoom << " unlocked " << (posed.unlocked ? 1 : 0) << " focus "
               << posed.focus_dx << ',' << posed.focus_dz << ".\n";
    }
    const auto mixed =
        std::ranges::count_if(world.shroud, [](const auto& cell) { return cell.weighted != 0; });
    report << "Mixed shroud cells: " << mixed << ".\n";
    for (const auto& body : bodies) {
        if (!body.footprint.present)
            continue;
        // The slot is the same on every host. The depth is not: its printed
        // digits follow the C library, so the battle log names the slot only.
        report << "Structure base slot " << body.footprint.slot << ".\n";
    }
    // Keep the words the panel and desktop draws left in the frame: the
    // completed pass below only covers the playfield, and the panel's own
    // writers mark their words as the original's do.
    const std::vector<uint16_t> before(frame.pixels(), frame.pixels() + frame.pixel_count());
    send(ground);
    // The completed pass kept its packed words before the display expansion
    // discarded bit 15. Put each word's own bit back: the classic writers
    // leave it clear from their ramps and set it only where the original
    // marks a word opaque, so setting it everywhere invents a difference.
    // The window overlay says which words the panels own: those keep the
    // frame's bit, and the rest take the completed pass's bit. A panel can
    // cover part of the playfield, so a rectangle cannot make that choice.
    if (battle.words.size() == static_cast<std::size_t>(frame.pixel_count())) {
        for (std::size_t i = 0; i < battle.words.size(); ++i) {
            const bool panel = i < overlay.size() && (overlay[i] >> 24) != 0;
            const uint16_t bit = panel ? before[i] : battle.words[i];
            frame.pixels()[i] =
                static_cast<uint16_t>((frame.pixels()[i] & 0x7fffu) | (bit & 0x8000u));
        }
    }
    if (refused) {
        if (!picture.told_refusal) {
            picture.told_refusal = true;
            picture.presenter.graphics = false;
            report << present::live::refused_message << '\n';
            report << "Camera yaw 0 pitch 0 zoom 1 unlocked 0 focus 0,0.\n";
        }
        if (owner)
            match_calls::refuse_picture_camera(*static_cast<match_calls::Setup*>(owner));
        picture.live_camera = {};
    }
    if (present::live::allowance_pending())
        report << "Classic allowance: " << present::live::frame_allowance().size() << ".\n";
}

} // namespace oa::kingdoms::app
