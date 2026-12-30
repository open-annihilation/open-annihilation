// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A photo's look on the preview and on the picture that is saved. The
// filter runs after the player's gamma. With no look on, nothing here runs.
#include "oa/app/runtime.hpp"

#include "oa/present/card_scene/full_effects.hpp"
#include "photo_state.hpp"

#include "oa/app/photo/photo_painting.hpp"
#include "oa/formats/tnt.hpp"
#include "oa/present/photo/looks.hpp"
#include "oa/present/world_renderer/world_fog.hpp"
#include "oa/sim/visibility_state.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <exception>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace oa::app {
namespace {

namespace photo = oa::present::photo;

/// Mixes one value into a preview key.
void mix_key(uint64_t& hash, uint64_t value) noexcept {
    hash ^= value + 0x9E3779B97F4A7C15ULL + (hash << 6U) + (hash >> 2U);
}

/// The bits of a float, so a zoom or an angle can join the preview key.
uint32_t float_bits(float value) noexcept {
    static_assert(sizeof(uint32_t) == sizeof(float));
    uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}

/// The map's height at one pixel, bilinearly, as the ground under a unit is
/// read. Below 0 is off the grid. Water is not raised: a low shore stays low.
int32_t sampled_height(const oa::formats::tnt::Map& map, int32_t x, int32_t z) noexcept {
    constexpr int kSpacing = 16;
    if (map.attribute_width < 2 || map.attribute_height < 2 || x < 0 || z < 0)
        return -1;
    const int cell_x = x >> 4;
    const int cell_z = z >> 4;
    if (cell_x < 0 || cell_z < 0 || static_cast<uint32_t>(cell_x) + 1U >= map.attribute_width ||
        static_cast<uint32_t>(cell_z) + 1U >= map.attribute_height)
        return -1;
    const std::size_t at =
        static_cast<std::size_t>(cell_z) * map.attribute_width + static_cast<std::size_t>(cell_x);
    if (at + map.attribute_width + 1U >= map.attributes.size())
        return -1;
    const int fx = x & 15;
    const int fz = z & 15;
    const int top_left = map.attributes[at].height;
    const int top_right = map.attributes[at + 1U].height;
    const int bottom_left = map.attributes[at + map.attribute_width].height;
    const int bottom_right = map.attributes[at + map.attribute_width + 1U].height;
    const int top = top_left + (top_right - top_left) * fx / kSpacing;
    const int bottom = bottom_left + (bottom_right - bottom_left) * fx / kSpacing;
    return top + (bottom - top) * fz / kSpacing;
}

namespace world_renderer = oa::present::world_renderer;

/// The map the haze samples, and the fog of war the battlefield draws. One
/// column at a time.
struct GroundColumn {
    const oa::formats::tnt::Map* map{nullptr};
    /// 1 for each sight cell the fog draws as never mapped, row by row. Null
    /// when the view draws no such fog.
    const uint8_t* unmapped{nullptr};
    int32_t fog_width{0};  ///< sight cells across
    int32_t fog_height{0}; ///< sight cells down
    /// The black tiles' art, for the ragged edge of a tile with some corners
    /// never mapped. Without it those tiles draw nothing, as in the view.
    const world_renderer::FogTileSet* fog_tiles{nullptr};
};

/// Writes one column of ground heights for the haze, from map row `first_row`.
void write_ground_column(
    void* user, int32_t map_x, int32_t first_row, int32_t* heights, int32_t count
) {
    const auto* ground = static_cast<const GroundColumn*>(user);
    if (ground == nullptr || ground->map == nullptr || heights == nullptr)
        return;
    for (int32_t row = 0; row < count; ++row)
        heights[row] = sampled_height(*ground->map, map_x, first_row + row);
}

/// `value` divided by `by`, rounded toward negative infinity.
int32_t floor_divided(int32_t value, int32_t by) noexcept {
    const int32_t quotient = value / by;
    return (value % by != 0 && (value < 0) != (by < 0)) ? quotient - 1 : quotient;
}

/// Marks the screen rows of map column `map_x`, from `first_row`, that the
/// fog of war draws black over, as draw_fog_grid draws them: the fog's tiles
/// sit half a sight cell off the cells, each corner on a cell's centre; a
/// tile whose four corners were never mapped is filled, and one with some is
/// drawn through its black FOG.GAF tile. A corner past the map's edge reads
/// the edge's cell, as the view copies the border tiles' corners outward.
void write_fog_column(void* user, int32_t map_x, int32_t first_row, uint8_t* black, int32_t count) {
    const auto* ground = static_cast<const GroundColumn*>(user);
    if (ground == nullptr || ground->unmapped == nullptr || black == nullptr ||
        ground->fog_width <= 0 || ground->fog_height <= 0)
        return;
    constexpr int32_t kCell = world_renderer::fog_cell_pixels;
    constexpr int32_t kHalf = kCell / 2;
    const auto never_mapped = [ground](int32_t cell_x, int32_t cell_z) {
        const int32_t x = std::clamp(cell_x, int32_t{0}, ground->fog_width - 1);
        const int32_t z = std::clamp(cell_z, int32_t{0}, ground->fog_height - 1);
        return ground->unmapped
                   [static_cast<std::size_t>(z) * static_cast<std::size_t>(ground->fog_width) +
                    static_cast<std::size_t>(x)] != 0;
    };
    const bool art = ground->fog_tiles != nullptr && ground->fog_tiles->loaded();
    const int32_t tile_x = floor_divided(map_x - kHalf, kCell);
    const int32_t texel_x = map_x - kHalf - tile_x * kCell;
    int32_t row = 0;
    while (row < count) {
        const int32_t map_z = first_row + row;
        const int32_t tile_z = floor_divided(map_z - kHalf, kCell);
        const int32_t tile_top = tile_z * kCell + kHalf;
        const int32_t rows = std::min(count - row, tile_top + kCell - map_z);
        uint8_t mask = 0;
        if (never_mapped(tile_x, tile_z))
            mask |= world_renderer::fog_corner_top_left;
        if (never_mapped(tile_x + 1, tile_z))
            mask |= world_renderer::fog_corner_top_right;
        if (never_mapped(tile_x, tile_z + 1))
            mask |= world_renderer::fog_corner_bottom_left;
        if (never_mapped(tile_x + 1, tile_z + 1))
            mask |= world_renderer::fog_corner_bottom_right;
        if (mask == world_renderer::fog_mask_full) {
            std::fill(black + row, black + row + rows, uint8_t{1});
        } else if (mask != 0 && art) {
            // The view's variant is (row + column + phase) & 3 counted from
            // its first tile, which is the tile's own (x + z + 2) & 3.
            const int32_t variant =
                (tile_x + tile_z + 2) & (oa::present::scene::fog_shape_variants - 1);
            const world_renderer::FogTileArt& tile =
                ground->fog_tiles->at(oa::present::scene::FogBank::black, variant, mask);
            for (int32_t at = 0; at < rows; ++at) {
                const int32_t texel_z = map_z + at - tile_top;
                black[row + at] = tile.opaque[static_cast<std::size_t>(
                    texel_z * world_renderer::fog_art_pixels + texel_x
                )];
            }
        }
        row += rows;
    }
}

/// How many map pixels the height grid covers. The last cell has no neighbour
/// to blend with, so it is not a pixel the ground can answer.
int32_t map_pixels(uint32_t attributes) noexcept {
    if (attributes < 2U)
        return 0;
    const uint64_t cells = static_cast<uint64_t>(attributes) - 1U;
    if (cells > static_cast<uint64_t>(std::numeric_limits<int32_t>::max() / 16))
        return std::numeric_limits<int32_t>::max();
    return static_cast<int32_t>(cells * 16U);
}

/// True when a render scale is one, within a hundredth.
bool scale_is_one(float scale) noexcept {
    const float delta = scale - 1.0F;
    return delta < 0.01F && delta > -0.01F;
}

/// Copies RGBA rows into a packed buffer. The pitch may be wider than the row.
void pack_rgba(
    std::vector<uint8_t>& packed,
    const uint8_t* bytes,
    uint32_t width,
    uint32_t height,
    uint32_t pitch
) {
    const std::size_t row = static_cast<std::size_t>(width) * 4U;
    packed.resize(row * height);
    for (uint32_t y = 0; y < height; ++y) {
        std::memcpy(
            packed.data() + static_cast<std::size_t>(y) * row,
            bytes + static_cast<std::size_t>(y) * pitch,
            row
        );
    }
}

} // namespace

int Runtime::photo_look_scale(int size_factor, uint32_t photo_width, int32_t field_width) noexcept {
    return oa::app::photo_look_scale(size_factor, photo_width, field_width);
}

int32_t Runtime::photo_haze_step(
    int size_factor, float zoom, uint32_t photo_width, int32_t field_width
) noexcept {
    return photo_map_step(photo_look_scale(size_factor, photo_width, field_width), zoom);
}

bool Runtime::photo_look_active() const noexcept {
    return photo_mode() && photo_ != nullptr &&
           photo_look_changes(*photo_, !live_renderer_active());
}

uint64_t Runtime::photo_look_key() const {
    uint64_t hash = 0x6C6F6F6BULL;
    if (photo_ == nullptr)
        return hash;
    const bool held = photo_->picture_held && photo_->camera_held;
    const uint32_t tick =
        held ? photo_->held_tick : (match_ != nullptr ? match_->state().game.tick : 0U);
    mix_key(hash, photo_->look_preset);
    mix_key(hash, static_cast<uint64_t>(photo_->look_vignette));
    mix_key(hash, static_cast<uint64_t>(photo_->look_roundness));
    mix_key(hash, static_cast<uint64_t>(photo_->look_grain));
    mix_key(hash, static_cast<uint64_t>(photo_->look_grain_size));
    mix_key(hash, photo_->look_frame);
    mix_key(hash, static_cast<uint64_t>(photo_->look_tilt_centre));
    mix_key(hash, static_cast<uint64_t>(photo_->look_tilt_width));
    mix_key(hash, static_cast<uint64_t>(photo_->look_tilt_radius));
    mix_key(hash, static_cast<uint64_t>(photo_->look_haze));
    mix_key(hash, static_cast<uint64_t>(photo_->look_depth_of_field));
    mix_key(hash, live_renderer_active() ? 1U : 0U);
    mix_key(hash, tick);
    mix_key(hash, static_cast<uint64_t>(photo_->shutter_eighth));
    mix_key(hash, photo_->show_selection ? 1U : 0U);
    mix_key(hash, photo_->show_health_bars ? 1U : 0U);
    mix_key(hash, held ? 1U : 0U);
    // A crop moves the look to the crop, so a new guide filters again.
    mix_key(hash, photo_->guide);
    const int32_t camera_x = held ? photo_->held_camera_x : match_camera_x_;
    const int32_t camera_z = held ? photo_->held_camera_z : match_camera_z_;
    const float zoom = held ? photo_->held_zoom : match_zoom_;
    mix_key(hash, static_cast<uint64_t>(static_cast<uint32_t>(camera_x)));
    mix_key(hash, static_cast<uint64_t>(static_cast<uint32_t>(camera_z)));
    mix_key(hash, float_bits(zoom));
    if (live_renderer_active() || held) {
        const float yaw = held ? photo_->held_live_yaw : live_camera_angles()[0];
        const float pitch = held ? photo_->held_live_pitch : live_camera_angles()[1];
        mix_key(hash, float_bits(yaw));
        mix_key(hash, float_bits(pitch));
    }
    const uint32_t width = held ? photo_->held_width : match_world_cpu_.width;
    const uint32_t height = held ? photo_->held_height : match_world_cpu_.height;
    mix_key(hash, width);
    mix_key(hash, height);
    if (photo_->look_frame == static_cast<uint8_t>(photo::Frame::caption))
        for (const char letter : photo_caption(selected_map_name_runtime_, tick))
            mix_key(hash, static_cast<unsigned char>(letter));
    return hash;
}

bool Runtime::photo_look_preview_due() const {
    if (!photo_look_active() || photo_ == nullptr)
        return false;
    if (!photo_look_key_set_ || photo_look_key_ != photo_look_key())
        return true;
    const bool still = photo_->picture_held || photo_->time == PhotoState::Time::frozen;
    return !still;
}

/// What a picture's look is painted from: the view it shows, and the ground
/// and the fog of war under it. It is made in place, since the ground's
/// callbacks read it.
struct Runtime::PhotoLookGround {
    /// @param runtime the match
    /// @param corner a poster's corner, or nothing for the view
    PhotoLookGround(const Runtime& runtime, std::optional<std::array<int32_t, 2>> corner) {
        const PhotoState& state = *runtime.photo_;
        const bool held = state.picture_held;
        const bool camera_held = held && state.camera_held;
        paint.visit = &state;
        paint.map = runtime.selected_map_name_runtime_;
        if (held)
            paint.tick = state.held_tick;
        else if (runtime.match_ != nullptr)
            paint.tick = runtime.match_->state().game.tick;
        paint.classic = !runtime.live_renderer_active();
        paint.pool = runtime.draw_pool_.get();
        if (!paint.classic || state.look_haze <= 0 || !runtime.selected_tnt_)
            return;
        const oa::formats::tnt::Map& map = *runtime.selected_tnt_;
        column.map = &map;
        ground.heights = write_ground_column;
        ground.user = &column;
        ground.map_columns = map_pixels(map.attribute_width);
        ground.map_rows = map_pixels(map.attribute_height);
        ground.camera_x = camera_held ? state.held_camera_x : runtime.match_camera_x_;
        ground.camera_z = camera_held ? state.held_camera_z : runtime.match_camera_z_;
        ground.zoom = camera_held ? state.held_zoom : runtime.match_zoom_;
        // A poster is drawn at zoom 1 from its own corner, which is not the
        // window's view: its haze follows the poster's ground.
        if (corner) {
            ground.camera_x = (*corner)[0];
            ground.camera_z = (*corner)[1];
            ground.zoom = 1.0F;
        }
        // The fog the picture was drawn with: the held picture's when one is
        // held, else the view's now. A replay watched through one player's
        // eyes draws that player's fog, and so does this.
        const std::vector<uint8_t>* cells = &state.held_unmapped;
        int32_t width = state.held_fog_width;
        int32_t height = state.held_fog_height;
        if (!held) {
            cells = &live_cells;
            if (!runtime.photo_fog_cells(live_cells, width, height))
                width = 0;
        }
        if (width > 0 && height > 0 &&
            cells->size() >= static_cast<std::size_t>(width) * static_cast<std::size_t>(height)) {
            column.unmapped = cells->data();
            column.fog_width = width;
            column.fog_height = height;
            column.fog_tiles = &runtime.fog_tiles_;
            ground.fog = write_fog_column;
        }
        paint.ground = &ground;
    }

    PhotoLookGround(const PhotoLookGround&) = delete;
    PhotoLookGround& operator=(const PhotoLookGround&) = delete;

    std::vector<uint8_t> live_cells{}; ///< the view's fog, where none is held
    GroundColumn column{};             ///< what the callbacks read
    PhotoGround ground{};              ///< the ground under the picture
    PhotoPaint paint{};                ///< the painting
};

bool Runtime::photo_fog_cells(
    std::vector<uint8_t>& unmapped, int32_t& width, int32_t& height
) const {
    unmapped.clear();
    width = 0;
    height = 0;
    // The fog's own conditions (apply_match_fog): no black without mapping,
    // and no fog at all without the viewer's sight.
    if (match_ == nullptr || !match_mapping_on())
        return false;
    const uint8_t viewer = match_view_player();
    try {
        if (match_->player_coverage(viewer).empty())
            return false;
    } catch (const std::exception&) {
        return false;
    }
    const oa::sim::visibility_state::PlayerSightGrid& sight = match_->sight();
    if (sight.width <= 0 || sight.height <= 0)
        return false;
    // The viewer's mapped bit and its allies', as build_fog_grid reads them.
    const auto shown = static_cast<uint16_t>((1U << (viewer & 0x1fU)) | allied_mapped_bits());
    const std::size_t cells =
        static_cast<std::size_t>(sight.width) * static_cast<std::size_t>(sight.height);
    unmapped.assign(cells, 1);
    const std::size_t read = std::min(cells, sight.player_bits.size());
    for (std::size_t cell = 0; cell < read; ++cell)
        unmapped[cell] = static_cast<uint8_t>((sight.player_bits[cell] & shown) == 0 ? 1 : 0);
    width = sight.width;
    height = sight.height;
    return true;
}

void Runtime::apply_photo_look_rgb(
    std::vector<uint8_t>& rgb,
    uint32_t width,
    uint32_t height,
    int size_factor,
    int32_t crop_x,
    int32_t crop_y,
    std::optional<std::array<int32_t, 2>> corner,
    int grain_factor
) const {
    if (!photo_look_active() || photo_ == nullptr || width == 0 || height == 0)
        return;
    const std::size_t pixels = static_cast<std::size_t>(width) * height;
    if (rgb.size() < pixels * 3U)
        return;
    if (width > static_cast<uint32_t>(std::numeric_limits<int32_t>::max()) ||
        height > static_cast<uint32_t>(std::numeric_limits<int32_t>::max()))
        return;
    // The caller passes the factor the picture was drawn at. take_photo
    // widens it when a Screen photo is the window's pixels and those are
    // finer than the battlefield. A caller that passes 1 on a larger
    // picture is asking for the panel's grain, and keeps it.
    PhotoLookGround under(*this, corner);
    under.paint.size_factor = size_factor;
    under.paint.grain_factor = grain_factor;
    photo::Picture picture;
    picture.bytes = rgb.data();
    picture.width = static_cast<int32_t>(width);
    picture.height = static_cast<int32_t>(height);
    picture.channels = 3;
    paint_photo_look(picture, under.paint, crop_x, crop_y);
}

void Runtime::paint_photo_look_preview(
    uint8_t* bytes,
    uint32_t width,
    uint32_t height,
    uint32_t stride,
    uint32_t channels,
    int size_factor
) const {
    if (!photo_look_active() || photo_ == nullptr || bytes == nullptr || width == 0 || height == 0)
        return;
    constexpr auto most = static_cast<uint32_t>(std::numeric_limits<int32_t>::max());
    if (width > most || height > most || stride > most || (channels != 3U && channels != 4U))
        return;
    // A preview of the window's pixels at a density above 1 is painted at
    // the factor take_photo gives a Screen photo of those pixels.
    PhotoLookGround under(*this, std::nullopt);
    under.paint.size_factor = size_factor;
    photo::Picture picture;
    picture.bytes = bytes;
    picture.width = static_cast<int32_t>(width);
    picture.height = static_cast<int32_t>(height);
    picture.stride = static_cast<int32_t>(stride);
    picture.channels = static_cast<int32_t>(channels);
    paint_photo_preview(picture, under.paint);
}

bool Runtime::refresh_photo_look_cpu() {
    if (!photo_look_active() || photo_ == nullptr)
        return false;
    const uint64_t key = photo_look_key();
    if (photo_look_cpu_valid_ && photo_look_key_set_ && photo_look_key_ == key &&
        !photo_look_preview_due())
        return !photo_look_cpu_.rgb.empty();

    std::vector<uint8_t> rgb;
    uint32_t width = 0;
    uint32_t height = 0;
    if (photo_picture_held()) {
        width = photo_->held_width;
        height = photo_->held_height;
        const std::size_t pixels = static_cast<std::size_t>(width) * height;
        if (width == 0 || height == 0 || photo_->held_rgb.size() != pixels * 3U)
            return false;
        rgb = photo_->held_rgb;
        apply_gamma_rgb(rgb.data(), pixels, 3);
    } else if (!copy_world_with_player_gamma(rgb, width, height)) {
        return false;
    }
    if (rgb.size() < static_cast<std::size_t>(width) * height * 3U)
        return false;
    paint_photo_look_preview(
        rgb.data(),
        width,
        height,
        width * 3U,
        3U,
        photo_look_scale(1, width, match_layout_.battlefield_width())
    );
    photo_look_cpu_.width = width;
    photo_look_cpu_.height = height;
    photo_look_cpu_.rgb = std::move(rgb);
    photo_look_key_ = key;
    photo_look_key_set_ = true;
    photo_look_cpu_valid_ = true;
    return !photo_look_cpu_.rgb.empty();
}

void Runtime::present_photo_look_full(
    int x, int y, int width, int height, bool moved, SDL_Texture* target
) {
    if (!photo_look_active() || sdl_.renderer == nullptr || width <= 0 || height <= 0)
        return;
    float scale_x = 1.0F;
    float scale_y = 1.0F;
    int logical_width = 0;
    int logical_height = 0;
    SDL_RendererLogicalPresentation mode = SDL_LOGICAL_PRESENTATION_DISABLED;
    const bool scales =
        SDL_GetRenderScale(sdl_.renderer, &scale_x, &scale_y) &&
        SDL_GetRenderLogicalPresentation(sdl_.renderer, &logical_width, &logical_height, &mode);
    const bool one_to_one = !moved && scales && scale_is_one(scale_x) && scale_is_one(scale_y) &&
                            mode == SDL_LOGICAL_PRESENTATION_DISABLED;
    const uint64_t key = photo_look_key();
    const bool cached = one_to_one && photo_look_rgba_valid_ && photo_look_key_set_ &&
                        photo_look_key_ == key && !photo_look_preview_due() &&
                        photo_look_rgba_width_ == static_cast<uint32_t>(width) &&
                        photo_look_rgba_height_ == static_cast<uint32_t>(height) &&
                        photo_look_rgba_.size() ==
                            static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4U;
    if (cached) {
        SDL_Texture* texture = SDL_CreateTexture(
            sdl_.renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, width, height
        );
        if (texture != nullptr) {
            const bool drawn =
                SDL_UpdateTexture(texture, nullptr, photo_look_rgba_.data(), width * 4) &&
                SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_NONE) &&
                SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
            if (drawn) {
                const SDL_FRect destination{
                    static_cast<float>(x),
                    static_cast<float>(y),
                    static_cast<float>(width),
                    static_cast<float>(height)
                };
                if (SDL_RenderTexture(sdl_.renderer, texture, nullptr, &destination)) {
                    SDL_DestroyTexture(texture);
                    return;
                }
            }
            SDL_DestroyTexture(texture);
        }
    }

    const auto process = [this, width, height, one_to_one](const full_effects::Pixels& image) {
        if (image.bytes.empty() || image.width == 0 || image.height == 0)
            return;
        if (image.width > static_cast<uint32_t>(std::numeric_limits<int32_t>::max()) ||
            image.height > static_cast<uint32_t>(std::numeric_limits<int32_t>::max()))
            return;
        // Read in the window's pixels: at a density above 1 those are finer
        // than the battlefield's points, as the Screen photo is.
        paint_photo_look_preview(
            image.bytes.data(),
            image.width,
            image.height,
            image.pitch,
            4U,
            photo_look_scale(1, image.width, width)
        );
        if (!one_to_one || image.width != static_cast<uint32_t>(width) ||
            image.height != static_cast<uint32_t>(height)) {
            photo_look_rgba_valid_ = false;
            return;
        }
        pack_rgba(photo_look_rgba_, image.bytes.data(), image.width, image.height, image.pitch);
        photo_look_rgba_width_ = image.width;
        photo_look_rgba_height_ = image.height;
        photo_look_rgba_valid_ = true;
    };
    full_effects::Upload upload;
    const std::string failure = full_effects::compose(
        sdl_.renderer,
        upload,
        SDL_Rect{x, y, width, height},
        nullptr,
        1U,
        process,
        nullptr,
        [this](uint64_t bytes) { return accelerated_buffer_fits(bytes); },
        target,
        full_effects::Pass::world
    );
    if (failure.empty()) {
        photo_look_key_ = key;
        photo_look_key_set_ = true;
    } else {
        photo_look_rgba_valid_ = false;
    }
}

void Runtime::clear_photo_look_cache() noexcept {
    photo_look_cpu_valid_ = false;
    photo_look_key_set_ = false;
    photo_look_rgba_valid_ = false;
    photo_look_rgba_width_ = 0;
    photo_look_rgba_height_ = 0;
    photo_look_cpu_.rgb.clear();
    photo_look_cpu_.width = 0;
    photo_look_cpu_.height = 0;
    photo_look_rgba_.clear();
}

} // namespace oa::app
