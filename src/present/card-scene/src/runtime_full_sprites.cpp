// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Full tier's sprite stage (runtime_full.hpp): the frame's sprites,
// particle squares, lines and selection lines as quads of the card's
// command list, in the planner's order, each sprite from its cell on the
// sprite pages; a draw at a time, so that the branch keeps the list's order
// between the sprites and the models.
#include "oa/present/card_scene/runtime_full.hpp"

#include "oa/present/card_scene/full_fog.hpp"
#include "oa/present/card_scene/materials_stage.hpp"
#include "oa/present/effects_shared/effects.hpp"

#include "oa/present/scene/sight.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace oa::app::full {

namespace {

namespace gpu = oa::present::gpu_world;

/// The vertex colour and alpha of a sprite the planner blends through the
/// alpha table: one half, which under the premultiplied blend halves the
/// sprite and leaves half of what is under it.
constexpr float translucent_level = 0.5F;

/// Highest value of a colour's channel.
constexpr float channel_full = 255.0F;

/// The vertex colour of an explosion's flash at FlashStrength::reduced:
/// one half, which halves the light of each texel, as the processor halves
/// the light table's row.
constexpr float reduced_flash_light = 0.5F;

/// How much of a flash's light covers what is under it with white where
/// another flash lights it already, as much as the turned view's flashes.
constexpr float stacked_flash_white = 0.55F;

/// The vertex colour of a flash at FlashStrength::white. A lit texel holds its
/// row's share of light_rows_per_doubling, and the flash covers what is under
/// it with the row's share of flash_white_shares.
constexpr float white_flash_light = static_cast<float>(gpu::light_rows_per_doubling) /
                                    static_cast<float>(oa::present::scene::flash_white_shares);

/// What tells one batch of the stage from the next.
struct BatchKey {
    card::PageHandle page{};
    card::Blend blend{card::Blend::none};
    card::Sampling sampling{card::Sampling::nearest};
    /// The batch draws a feature's or an effect's frames, cut off where the
    /// map ends.
    bool on_map{};
    /// The batch's corners lie between pixels (card::Batch::keeps_fractions).
    bool keeps_fractions{};

    friend bool operator==(const BatchKey&, const BatchKey&) = default;
};

/// Appends the stage's quads to a frame, consecutive quads that share
/// their key in one batch.
class Emitter {
  public:

    /// Readies the emitter for a view.
    ///
    /// @param frame the frame appended to
    /// @param view the view every batch draws through
    /// @param list the frame's draws, whose shown map a feature's frames are
    ///     cut off at; null for none
    Emitter(card::CardFrame& frame, const SceneView& view, const oa::present::scene::Frame* list)
        : frame_(frame), view_(view) {
        scissor_.x = static_cast<int32_t>(std::lround(view.origin_x));
        scissor_.y = static_cast<int32_t>(std::lround(view.origin_y));
        scissor_.width =
            static_cast<int32_t>(std::lround(static_cast<double>(view.width) * view.scale));
        scissor_.height =
            static_cast<int32_t>(std::lround(static_cast<double>(view.height) * view.scale));
        if (list != nullptr)
            map_scissor_ = shown_map_scissor(
                view,
                view.origin_x,
                view.origin_y,
                list->shown_map_width,
                list->shown_map_height,
                scissor_
            );
    }

    /// Tells whether a feature's frames show anywhere: whether the map the
    /// view shows lies on the battlefield.
    ///
    /// @return false when the map lies wholly off it
    [[nodiscard]] bool map_shown() const noexcept {
        return map_scissor_.width > 0 && map_scissor_.height > 0;
    }

    /// Returns a scene pixel column's place in the target.
    ///
    /// @param x scene pixel column, at the zoom
    /// @return the target pixel column
    [[nodiscard]] float place_x(float x) const noexcept {
        return view_.origin_x + (x - static_cast<float>(view_.offset.x) * view_.zoom) * view_.scale;
    }

    /// Returns a scene pixel row's place in the target.
    ///
    /// @param y scene pixel row, at the zoom
    /// @return the target pixel row
    [[nodiscard]] float place_y(float y) const noexcept {
        return view_.origin_y + (y - static_cast<float>(view_.offset.y) * view_.zoom) * view_.scale;
    }

    /// Appends an axis-aligned quad, in target pixels, to the batch of a
    /// key, opening one when the last batch has another key.
    ///
    /// @param key the batch's page, blend and sampling
    /// @param x the left edge
    /// @param y the top edge
    /// @param width pixels across
    /// @param height pixels down
    /// @param u0 the left edge's texture coordinate
    /// @param v0 the top edge's
    /// @param u1 the right edge's
    /// @param v1 the bottom edge's
    /// @param colour the colour of every corner
    void quad(
        const BatchKey& key,
        float x,
        float y,
        float width,
        float height,
        float u0,
        float v0,
        float u1,
        float v1,
        const card::Colour& colour
    ) {
        open(key);
        card::append_quad(frame_, x, y, width, height, u0, v0, u1, v1, colour);
        frame_.batches[last_].index_count += indices_per_quad;
    }

    /// Appends a convex polygon, its corners in order round it, each with
    /// its own place, colour and texture coordinates, to the batch of a
    /// key, as a fan of triangles from its first corner.
    ///
    /// @param key the batch's page, blend and sampling
    /// @param corners the corners, in target pixels; fewer than 3 append nothing
    void polygon(const BatchKey& key, std::span<const card::Vertex> corners) {
        if (corners.size() < 3)
            return;
        open(key);
        const auto first = static_cast<card::Index>(frame_.vertices.size());
        frame_.vertices.insert(frame_.vertices.end(), corners.begin(), corners.end());
        for (std::size_t corner = 1; corner + 1 < corners.size(); ++corner) {
            frame_.indices.push_back(first);
            frame_.indices.push_back(static_cast<card::Index>(first + corner));
            frame_.indices.push_back(static_cast<card::Index>(first + corner + 1));
        }
        frame_.batches[last_].index_count += static_cast<uint32_t>((corners.size() - 2) * 3);
    }

    /// Appends a line's quad (append_line_quad) to the untextured batch.
    ///
    /// @param x0 the first pixel's centre column, in target pixels
    /// @param y0 its centre row
    /// @param x1 the last pixel's centre column
    /// @param y1 its centre row
    /// @param width pixels across the line
    /// @param colour the line's colour
    void line(float x0, float y0, float x1, float y1, float width, const card::Colour& colour) {
        BatchKey key;
        key.keeps_fractions = view_.keeps_fractions;
        open(key);
        append_line_quad(frame_, x0, y0, x1, y1, width, colour);
        frame_.batches[last_].index_count += indices_per_quad;
    }

    /// Returns the batches opened.
    ///
    /// @return the count
    [[nodiscard]] uint32_t batches() const noexcept { return batches_; }

    /// Returns the batches the emitter opened, in the order it opened them.
    ///
    /// @return their positions among the frame's batches
    [[nodiscard]] const std::vector<std::size_t>& opened() const noexcept { return opened_; }

  private:

    /// Indices a quad adds: two triangles.
    static constexpr uint32_t indices_per_quad = 6;

    /// Opens a batch of a key unless the last batch opened has it, is still
    /// the frame's last and holds the indices up to the frame's end. Another
    /// stage drawing to the same frame between two of this stage's draws
    /// appends batches of its own, which a quad of this stage must not
    /// join: it would draw from that stage's page with its blend.
    ///
    /// @param key the batch's page, blend and sampling
    void open(const BatchKey& key) {
        if (open_ && key_ == key && last_ + 1 == frame_.batches.size()) {
            const card::Batch& last = frame_.batches[last_];
            if (std::size_t{last.first_index} + last.index_count == frame_.indices.size())
                return;
        }
        card::Batch batch;
        batch.operation = card::Operation::draw;
        batch.target = view_.target;
        batch.page = key.page;
        batch.level = 0;
        batch.blend = key.blend;
        batch.sampling = key.sampling;
        batch.scissored = true;
        batch.scissor = key.on_map ? map_scissor_ : scissor_;
        batch.first_index = static_cast<card::Index>(frame_.indices.size());
        batch.index_count = 0;
        batch.keeps_fractions = key.keeps_fractions;
        frame_.batches.push_back(batch);
        open_ = true;
        key_ = key;
        last_ = frame_.batches.size() - 1;
        opened_.push_back(last_);
        ++batches_;
    }

    card::CardFrame& frame_;
    const SceneView& view_;
    card::Rect scissor_{};
    card::Rect map_scissor_{}; ///< the part of scissor_ over the map the view shows
    bool open_{};
    BatchKey key_{};
    std::size_t last_{};                ///< the position of the batch last opened
    std::vector<std::size_t> opened_{}; ///< the positions of every batch opened
    uint32_t batches_{};
};

/// A sprite placed on the pages this frame, to be found again after the
/// frame's draws are emitted when the pages evicted frames meanwhile.
struct Placed {
    uint64_t key{};
    gpu::DrawMode mode{};
    gpu::ColourSet colours{};
    gpu::FrameRecord record{};
};

/// The size and the hotspot of a sprite's picture, texels.
struct PictureSize {
    int32_t width{};
    int32_t height{};
    int32_t origin_x{};
    int32_t origin_y{};
};

/// Returns the size of a sprite's picture, from its frame or its samples.
///
/// @param sprite the sprite
/// @return the size; none for a sprite with neither, or with samples that
///     mix by a fan, which no sprite does
std::optional<PictureSize> size_of(const SpriteDraw& sprite) noexcept {
    if (const auto* frame = sprite.frame)
        return PictureSize{frame->width, frame->height, frame->origin_x, frame->origin_y};
    const PackedPicture* packed = sprite.packed;
    constexpr auto largest = static_cast<int32_t>(gpu::max_page_size);
    if (packed == nullptr || packed->pixels == nullptr ||
        packed->format != oa::present::scene::PackedFormat::argb1555 || packed->width <= 0 ||
        packed->height <= 0 || packed->width > largest || packed->height > largest)
        return std::nullopt;
    return PictureSize{packed->width, packed->height, packed->origin_x, packed->origin_y};
}

/// Widens a texel of 5 bits a channel by repeating its highest bits.
std::array<uint8_t, 3> widen_by_repeating(uint16_t sample) noexcept {
    const auto channel = [&](int shift) {
        const uint32_t five = (uint32_t{sample} >> shift) & 0x1FU;
        return static_cast<uint8_t>(five << 3 | five >> 2);
    };
    return {channel(10), channel(5), channel(0)};
}

} // namespace

CellFog cell_fog(const SightView& sight, int32_t map_x, int32_t map_z) noexcept {
    if (sight.width <= 0 || sight.height <= 0 || map_x < 0 || map_z < 0)
        return CellFog::seen;
    const int32_t cell_x = map_x / oa::present::scene::fog_tile_pixels;
    const int32_t cell_z = map_z / oa::present::scene::fog_tile_pixels;
    if (cell_x >= sight.width || cell_z >= sight.height)
        return CellFog::seen;
    const auto index = static_cast<std::size_t>(cell_z) * static_cast<std::size_t>(sight.width) +
                       static_cast<std::size_t>(cell_x);
    const oa::present::scene::FogOptions options{
        sight.line_of_sight, sight.mapping, sight.shared_bits
    };
    const bool in_sight = oa::present::scene::cell_shown_in_sight(
        index < sight.coverage.size() ? sight.coverage[index] : uint16_t{0},
        index < sight.player_bits.size() ? sight.player_bits[index] : uint16_t{0},
        static_cast<uint16_t>(sight.mapped_bits & ~sight.shared_bits),
        options
    );
    if (!in_sight && oa::present::scene::view_greys(options))
        return CellFog::unseen;
    const bool mapped = !sight.mapping || (index < sight.player_bits.size() &&
                                           (sight.player_bits[index] & sight.mapped_bits) != 0);
    return mapped ? CellFog::seen : CellFog::unmapped;
}

bool sprite_kind(WorldDrawKind kind) noexcept {
    switch (kind) {
    case WorldDrawKind::sprite:
    case WorldDrawKind::blended_sprite:
    case WorldDrawKind::lit_sprite:
    case WorldDrawKind::pixel_square:
    case WorldDrawKind::line:
    case WorldDrawKind::selection_line:
    case WorldDrawKind::ring:
    case WorldDrawKind::bolt:
    case WorldDrawKind::beam:
        return true;
    case WorldDrawKind::commit:
    case WorldDrawKind::commit_always:
    case WorldDrawKind::model:
    case WorldDrawKind::model_shadow:
    case WorldDrawKind::projectile:
    case WorldDrawKind::debris:
    case WorldDrawKind::fragment:
    case WorldDrawKind::lens:
        break;
    }
    return false;
}

bool model_kind(WorldDrawKind kind) noexcept {
    switch (kind) {
    case WorldDrawKind::model:
    case WorldDrawKind::model_shadow:
    case WorldDrawKind::projectile:
    case WorldDrawKind::debris:
    case WorldDrawKind::fragment:
        return true;
    case WorldDrawKind::commit:
    case WorldDrawKind::commit_always:
    case WorldDrawKind::sprite:
    case WorldDrawKind::blended_sprite:
    case WorldDrawKind::lit_sprite:
    case WorldDrawKind::pixel_square:
    case WorldDrawKind::line:
    case WorldDrawKind::selection_line:
    case WorldDrawKind::lens:
    case WorldDrawKind::ring:
    case WorldDrawKind::bolt:
    case WorldDrawKind::beam:
        break;
    }
    return false;
}

card::Sampling sprite_sampling(float zoom) noexcept {
    if (std::floor(zoom) == zoom)
        return card::Sampling::nearest;
    return zoom < 1.0F ? card::Sampling::linear : card::Sampling::pixel_art;
}

float line_width(const SceneView& view) noexcept {
    return std::max(1.0F, view.zoom) * view.scale;
}

card::Colour
flat_colour(const std::array<uint8_t, 3>& rgb, const std::array<uint8_t, 256>* gamma) noexcept {
    const auto shown = [&](uint8_t channel) {
        return static_cast<float>(gamma != nullptr ? (*gamma)[channel] : channel) / channel_full;
    };
    return {shown(rgb[0]), shown(rgb[1]), shown(rgb[2]), 1.0F};
}

void append_line_quad(
    card::CardFrame& frame,
    float x0,
    float y0,
    float x1,
    float y1,
    float width,
    const card::Colour& colour
) {
    float along_x = x1 - x0;
    float along_y = y1 - y0;
    const float length = std::sqrt(along_x * along_x + along_y * along_y);
    if (length > 0.0F) {
        along_x /= length;
        along_y /= length;
    } else {
        // A line of one pixel runs along its row.
        along_x = 1.0F;
        along_y = 0.0F;
    }
    const float half = width * 0.5F;
    const float start_x = x0 - along_x * half;
    const float start_y = y0 - along_y * half;
    const float end_x = x1 + along_x * half;
    const float end_y = y1 + along_y * half;
    const float across_x = -along_y * half;
    const float across_y = along_x * half;
    const auto first = static_cast<card::Index>(frame.vertices.size());
    frame.vertices.push_back({start_x + across_x, start_y + across_y, colour, 0.0F, 0.0F});
    frame.vertices.push_back({end_x + across_x, end_y + across_y, colour, 0.0F, 0.0F});
    frame.vertices.push_back({end_x - across_x, end_y - across_y, colour, 0.0F, 0.0F});
    frame.vertices.push_back({start_x - across_x, start_y - across_y, colour, 0.0F, 0.0F});
    frame.indices.push_back(first);
    frame.indices.push_back(first + 1);
    frame.indices.push_back(first + 2);
    frame.indices.push_back(first);
    frame.indices.push_back(first + 2);
    frame.indices.push_back(first + 3);
}

/// One frame's emission: what emit_sprites kept on its stack, so that the
/// branch can hand the list's draws over one at a time.
struct SpriteFrame::Impl {
    const SpriteStageInputs& inputs;
    gpu::SpritePages& pages;
    const SpritePageHooks& hooks;
    card::CardFrame& frame;
    SpriteStageResult result{};
    bool drawing{}; ///< the inputs name a list and a view that draws
    // Where the frame stood before the stage, to take the stage back.
    std::size_t vertices_before{};
    std::size_t indices_before{};
    std::size_t batches_before{};
    uint64_t evictions_before{};

    /// A flash's middle and how far it reaches, map pixels.
    struct Flash {
        float x{};
        float y{};
        float reach{};
    };

    std::vector<Flash> flashes{}; ///< the frame's flashes emitted so far
    std::vector<Placed> placed{};
    Emitter emitter;
    card::Sampling sampling{card::Sampling::nearest};
    float zoom{1.0F};
    float width{1.0F}; ///< a line's width in target pixels
    /// The fog greys the map sprites it lies on, where their colours have a
    /// gray table.
    bool fog_greys{};
    /// The texels of a picture in colours of its own as the pages hold them.
    std::vector<uint8_t> packed_texels{};
    /// The greyed pass's pieces over the sprite drawn last, kept so that a
    /// frame's sprites reuse its storage.
    std::vector<full_fog::CoverPiece> cover_pieces{};

    /// A sprite's cell on the card: its page and its texture coordinates.
    struct Cell {
        card::PageHandle page{};
        float u0{};
        float v0{};
        float u1{};
        float v1{};
    };

    /// Readies the frame's emission.
    ///
    /// @param stage_inputs the list, the view, the sight and the gamma
    /// @param sprite_pages the sprite pages
    /// @param page_hooks the host's pages
    /// @param card_frame the card's frame
    Impl(
        const SpriteStageInputs& stage_inputs,
        gpu::SpritePages& sprite_pages,
        const SpritePageHooks& page_hooks,
        card::CardFrame& card_frame
    )
        : inputs(stage_inputs), pages(sprite_pages), hooks(page_hooks), frame(card_frame),
          emitter(card_frame, stage_inputs.view, stage_inputs.list) {
        drawing = inputs.list != nullptr && inputs.view.width > 0 && inputs.view.height > 0;
        if (!drawing)
            return;
        vertices_before = frame.vertices.size();
        indices_before = frame.indices.size();
        batches_before = frame.batches.size();
        evictions_before = pages.statistics().evictions;
        placed.reserve(inputs.list->sprites.size());
        sampling = sprite_sampling(inputs.view.zoom);
        zoom = inputs.view.zoom;
        width = line_width(inputs.view);
        fog_greys = inputs.profile == nullptr ||
                    inputs.profile->fog.explored == oa::present::ExploredLook::greyed;
    }

    /// Returns the colour set a sprite is read through.
    ///
    /// @param sprite the sprite
    /// @return the pages' number of it
    [[nodiscard]] gpu::ColourSet colours_of(const SpriteDraw& sprite) const {
        return hooks.colours != nullptr
                   ? hooks.colours(hooks.context, sprite.use, sprite.colour_set)
                   : gpu::ColourSet{0};
    }

    /// Places the picture a graphics pack gives in place of a sprite's.
    ///
    /// @param sprite the sprite, whose key the pages hold it under
    /// @param picture the pack's picture, rgba8
    /// @return where it lies, or why it is not there
    gpu::FrameResult
    place_given(const SpriteDraw& sprite, const oa::present::materials::Picture& picture) {
        const gpu::FrameResult held = pages.find(sprite.key, gpu::DrawMode::opaque);
        if (held.status != gpu::FrameStatus::not_held)
            return held;
        constexpr uint32_t opaque = gpu::opaque_alpha;
        constexpr std::size_t alpha_channel = gpu::texel_bytes - 1;
        packed_texels.resize(picture.pixels.size());
        for (std::size_t at = 0; at < packed_texels.size(); at += gpu::texel_bytes) {
            const uint32_t alpha = picture.pixels[at + alpha_channel];
            for (std::size_t channel = 0; channel < alpha_channel; ++channel) {
                const uint8_t colour = picture.pixels[at + channel];
                const uint32_t shown = inputs.gamma != nullptr ? (*inputs.gamma)[colour] : colour;
                packed_texels[at + channel] =
                    static_cast<uint8_t>((shown * alpha + opaque / 2) / opaque);
            }
            packed_texels[at + alpha_channel] = static_cast<uint8_t>(alpha);
        }
        return pages.texels(
            sprite.key,
            static_cast<uint16_t>(picture.width),
            static_cast<uint16_t>(picture.height),
            0,
            0,
            packed_texels
        );
    }

    /// Places a sprite's picture on the pages.
    ///
    /// @param sprite the sprite, which has a picture (size_of)
    /// @param given the picture a graphics pack gives in its place; one of no width for none
    /// @param mode how it is drawn; a picture in colours of its own has one way
    /// @param colours the set its indices are read through
    /// @return where it lies, or why it is not there
    gpu::FrameResult place(
        const SpriteDraw& sprite,
        const oa::present::materials::Picture& given,
        gpu::DrawMode mode,
        gpu::ColourSet colours
    ) {
        if (given.width != 0)
            return place_given(sprite, given);
        if (sprite.frame != nullptr)
            return pages.frame(sprite.key, mode, *sprite.frame, colours);
        const gpu::FrameResult held = pages.find(sprite.key, gpu::DrawMode::opaque);
        if (held.status != gpu::FrameStatus::not_held)
            return held;
        const PackedPicture& picture = *sprite.packed;
        const auto count =
            static_cast<std::size_t>(picture.width) * static_cast<std::size_t>(picture.height);
        const auto widen = inputs.profile != nullptr && inputs.profile->widen_sample != nullptr
                               ? inputs.profile->widen_sample
                               : widen_by_repeating;
        packed_texels.assign(count * gpu::texel_bytes, 0);
        for (std::size_t index = 0; index < count; ++index) {
            const uint16_t sample = picture.pixels[index];
            if (sample == 0)
                continue;
            const std::array<uint8_t, 3> colour = widen(sample);
            uint8_t* texel = packed_texels.data() + index * gpu::texel_bytes;
            for (std::size_t channel = 0; channel < colour.size(); ++channel)
                texel[channel] =
                    inputs.gamma != nullptr ? (*inputs.gamma)[colour[channel]] : colour[channel];
            texel[colour.size()] = gpu::opaque_alpha;
        }
        return pages.texels(
            sprite.key,
            static_cast<uint16_t>(picture.width),
            static_cast<uint16_t>(picture.height),
            static_cast<int16_t>(picture.origin_x),
            static_cast<int16_t>(picture.origin_y),
            packed_texels
        );
    }

    /// Emits a sprite's quad from its cell on the pages.
    ///
    /// @param sprite the sprite
    /// @param blended the planner blends it through the alpha table
    void emit_sprite(const SpriteDraw& sprite, bool blended) {
        // A frame drawn too far out for shadows draws no feature's shadow,
        // and a feature's frames show only over the map.
        if ((sprite.shadow && !shadows_drawn(*inputs.list)) ||
            ((sprite.on_map || sprite.ends_with_map) && !emitter.map_shown()))
            return;
        const std::optional<PictureSize> size = size_of(sprite);
        if (!size || hooks.card_page == nullptr) {
            ++result.refused;
            return;
        }
        const gpu::ColourSet colours = colours_of(sprite);
        // A shadow keeps the game's own picture, as in the turned view.
        const auto given = inputs.materials != nullptr && !sprite.shadow
                               ? card_scene::MaterialsStage::sprite(sprite.name)
                               : oa::present::materials::Picture{};
        const bool indexed = sprite.frame != nullptr && given.width == 0;
        const bool greys = fog_greys && indexed && pages.has_gray_table(colours);
        const SceneView& view = inputs.view;
        // The frame lies over the map pixels from its place less its
        // origin, where the terrain draws them at the zoom.
        const float left =
            static_cast<float>(sprite.place.x - size->origin_x * sprite.effect_scale) * zoom;
        const float top =
            static_cast<float>(sprite.place.y - size->origin_y * sprite.effect_scale) * zoom;
        const float x = emitter.place_x(left);
        const float y = emitter.place_y(top);
        const float wide =
            static_cast<float>(size->width) * sprite.effect_scale * zoom * view.scale;
        const float high =
            static_cast<float>(size->height) * sprite.effect_scale * zoom * view.scale;
        // A feature's opaque frame takes the fog's greyed pass pixel by
        // pixel, as the ground under it does; any other sprite takes the
        // fog's state where it is drawn: the map pixel under its place, as
        // the fog lays its tiles by map column and row alone, whatever
        // height the point was lifted by.
        const bool fog_by_pixel = inputs.list != nullptr && !inputs.list->fog.tiles.empty() &&
                                  greys && !inputs.sight.dithered && sprite.on_map &&
                                  !sprite.shadow && !blended;
        full_fog::Cover cover = full_fog::Cover::none;
        if (fog_by_pixel) {
            cover = full_fog::greyed_cover(
                inputs.list->fog,
                inputs.fog_shapes,
                fog_placement(),
                x,
                y,
                x + wide,
                y + high,
                cover_pieces
            );
        } else {
            const CellFog fog = cell_fog(
                inputs.sight, view.camera_x + sprite.place.x, view.camera_y + sprite.place.y
            );
            if (fog == CellFog::unseen && greys && !inputs.sight.dithered)
                cover = full_fog::Cover::whole;
        }
        const bool greyed = cover == full_fog::Cover::whole;
        const auto mode = greyed ? gpu::DrawMode::greyed : gpu::DrawMode::opaque;
        const auto cell = [&](gpu::DrawMode drawn) -> std::optional<Cell> {
            const gpu::FrameResult found = place(sprite, given, drawn, colours);
            if (found.status != gpu::FrameStatus::ok)
                return std::nullopt;
            const card::PageHandle page = hooks.card_page(hooks.context, found.record.page);
            if (page == card::PageHandle{})
                return std::nullopt;
            const gpu::ColourSet held = indexed ? colours : gpu::ColourSet{0};
            placed.push_back({sprite.key, drawn, held, found.record});
            const auto size = static_cast<float>(pages.pages()[found.record.page].size);
            const gpu::TexelRect& rect = found.record.rect;
            return Cell{
                page,
                static_cast<float>(rect.x) / size,
                static_cast<float>(rect.y) / size,
                static_cast<float>(rect.x + rect.width) / size,
                static_cast<float>(rect.y + rect.height) / size,
            };
        };
        const std::optional<Cell> drawn = cell(mode);
        if (!drawn) {
            ++result.refused;
            return;
        }
        // A feature's shadow frame draws as dark as the list's shadow
        // level: under the premultiplied blend, a vertex colour and alpha of
        // the level's strength mix that much of the frame (or of its blend)
        // into what is under it. A picture that fades by a strength of its
        // own is mixed the same way.
        float strength = sprite.shadow
                             ? oa::present::scene::shadow_level_strength(inputs.list->shadow_level)
                             : sprite.effect_opacity;
        if (sprite.opacity)
            strength *= oa::present::blend_strength(
                *sprite.opacity,
                inputs.profile != nullptr ? inputs.profile->blend_steps : uint8_t{0}
            );
        const card::Colour opaque{strength, strength, strength, strength};
        const float level = translucent_level * strength;
        const card::Colour translucent{level, level, level, level};
        const card::Sampling reading = sprite.soft_effect ? card::Sampling::linear : sampling;
        emitter.quad(
            {drawn->page,
             card::Blend::alpha_premultiplied,
             reading,
             sprite.on_map || sprite.ends_with_map},
            x,
            y,
            wide,
            high,
            drawn->u0,
            drawn->v0,
            drawn->u1,
            drawn->v1,
            blended ? translucent : opaque
        );
        ++result.sprites;
        if (greyed)
            ++result.greyed;
        if (cover != full_fog::Cover::part)
            return;
        // The greyed cell over the pieces the greyed pass covers, at their
        // alphas, by straight alpha with a white vertex colour: a vertex
        // alpha of the pass's alpha mixes that much of the grey into the
        // colour drawn, as the pass mixes the ground's, and the key's clear
        // texels leave it. Straight alpha, which the pieces' texels give as
        // premultiplied alpha does where they are opaque or clear, is the
        // blend every renderer draws on triangles cut to any shape.
        const std::optional<Cell> grey = cell(gpu::DrawMode::greyed);
        if (!grey)
            return;
        const BatchKey grey_key{grey->page, card::Blend::alpha, reading, sprite.on_map};
        std::array<card::Vertex, full_fog::most_cover_points> corners{};
        for (const full_fog::CoverPiece& piece : cover_pieces) {
            for (uint32_t index = 0; index < piece.count; ++index) {
                const full_fog::FogPoint& point = piece.points[index];
                corners[index] = {
                    point.x,
                    point.y,
                    {1.0F, 1.0F, 1.0F, point.alpha * strength},
                    grey->u0 + (grey->u1 - grey->u0) * (point.x - x) / wide,
                    grey->v0 + (grey->v1 - grey->v0) * (point.y - y) / high,
                };
            }
            emitter.polygon(grey_key, std::span<const card::Vertex>(corners.data(), piece.count));
        }
        ++result.greyed;
        ++result.fog_cut;
    }

    /// Returns where the frame's fog grid lands in the view's target: the
    /// grid's camera at its map pixel's place, each map pixel the zoom
    /// times the view's scale.
    ///
    /// @return the placement
    [[nodiscard]] full_fog::FogPlacement fog_placement() const noexcept {
        const SceneView& view = inputs.view;
        const float scale = zoom * view.scale;
        const oa::present::scene::FogDraw& fog = inputs.list->fog;
        full_fog::FogPlacement placement;
        placement.camera_x = fog.camera_x;
        placement.camera_z = fog.camera_y;
        placement.origin_x =
            emitter.place_x(static_cast<float>(fog.camera_x - view.camera_x) * zoom);
        placement.origin_y =
            emitter.place_y(static_cast<float>(fog.camera_y - view.camera_y) * zoom);
        placement.scale = scale;
        return placement;
    }

    /// Finds how much of a flash falls on what the frame's flashes before
    /// it light already, and notes the flash for those after it. The share
    /// changes a little at a time as flashes grow, shrink and move.
    ///
    /// @param sprite the flash
    /// @return the share, 0 for a flash clear of every other to 1
    float stacked_share(const SpriteDraw& sprite) {
        const auto& picture = *sprite.frame;
        const Flash flash{
            static_cast<float>(sprite.place.x) +
                (static_cast<float>(picture.width) * 0.5F - static_cast<float>(picture.origin_x)) *
                    sprite.effect_scale,
            static_cast<float>(sprite.place.y) +
                (static_cast<float>(picture.height) * 0.5F - static_cast<float>(picture.origin_y)) *
                    sprite.effect_scale,
            static_cast<float>(std::max(picture.width, picture.height)) * 0.5F * sprite.effect_scale
        };
        float share = 0.0F;
        if (flash.reach > 0.0F)
            for (const Flash& other : flashes) {
                const float apart = std::hypot(flash.x - other.x, flash.y - other.y);
                share += std::min(1.0F, other.reach / flash.reach) *
                         std::max(0.0F, 1.0F - apart / std::max(flash.reach, other.reach));
            }
        flashes.push_back(flash);
        return std::min(share, 1.0F);
    }

    /// Emits an explosion's flash from its frame's lit cell on the pages. A
    /// flash alone is a quad of the lighten blend, which makes light what is
    /// under it: the vertex colour halves each texel's light at
    /// FlashStrength::reduced, and the vertex alpha 0 leaves the texels'
    /// alpha out. The share of it that falls on what another flash lights
    /// already covers it with white instead. Light upon light would take one
    /// channel to its limit before the others, and leave a rim of another
    /// colour round a white disc; the light table goes back to the palette
    /// after each flash, whose nearest colours are paler. At
    /// FlashStrength::white the whole flash covers with white by its rows'
    /// shares, half of them at FlashStrength::white_reduced, and one lies
    /// over another.
    ///
    /// @param sprite the flash
    void emit_lit(const SpriteDraw& sprite) {
        if (sprite.frame == nullptr || hooks.card_page == nullptr) {
            ++result.refused;
            return;
        }
        if (sprite.ends_with_map && !emitter.map_shown())
            return;
        const uint64_t key = sprite.key;
        const gpu::ColourSet colours = colours_of(sprite);
        const gpu::FrameResult found = pages.frame(key, gpu::DrawMode::lit, *sprite.frame, colours);
        if (found.status != gpu::FrameStatus::ok) {
            ++result.refused;
            return;
        }
        const card::PageHandle page = hooks.card_page(hooks.context, found.record.page);
        if (page == card::PageHandle{}) {
            ++result.refused;
            return;
        }
        placed.push_back({key, gpu::DrawMode::lit, colours, found.record});
        const SceneView& view = inputs.view;
        const auto size = static_cast<float>(pages.pages()[found.record.page].size);
        const gpu::TexelRect& rect = found.record.rect;
        // The frame lies over the map pixels from its place less its
        // origin, where the terrain draws them at the zoom.
        const float left =
            static_cast<float>(sprite.place.x - sprite.frame->origin_x * sprite.effect_scale) *
            zoom;
        const float top =
            static_cast<float>(sprite.place.y - sprite.frame->origin_y * sprite.effect_scale) *
            zoom;
        const float light =
            inputs.list->flash_strength == FlashStrength::reduced ? reduced_flash_light : 1.0F;
        const float white_level =
            oa::present::scene::flash_white_level(inputs.list->flash_strength);
        const bool white_flash = white_level > 0.0F;
        const float stacked = white_flash ? 0.0F : stacked_share(sprite);
        // A flash drawn larger than its frame is light, not squares of it.
        const card::Sampling reading = zoom > 1.0F ? card::Sampling::linear : sampling;
        const auto quad = [&](card::Blend blend, const card::Colour& colour) {
            emitter.quad(
                {page, blend, reading, sprite.ends_with_map},
                emitter.place_x(left),
                emitter.place_y(top),
                static_cast<float>(sprite.frame->width) * sprite.effect_scale * zoom * view.scale,
                static_cast<float>(sprite.frame->height) * sprite.effect_scale * zoom * view.scale,
                static_cast<float>(rect.x) / size,
                static_cast<float>(rect.y) / size,
                static_cast<float>(rect.x + rect.width) / size,
                static_cast<float>(rect.y + rect.height) / size,
                colour
            );
        };
        if (white_flash) {
            const float white = white_flash_light * white_level;
            quad(card::Blend::alpha_premultiplied, {white, white, white, white});
        } else if (stacked < 1.0F) {
            const float alone = light * (1.0F - stacked);
            quad(card::Blend::lighten, {alone, alone, alone, 0.0F});
        }
        if (stacked > 0.0F) {
            const float white = light * stacked * stacked_flash_white;
            quad(card::Blend::alpha_premultiplied, {white, white, white, white});
        }
        ++result.sprites;
        ++result.lit;
    }

    /// Emits one line through the centres of its end pixels, as a frame line.
    ///
    /// @param from the first pixel
    /// @param to the last pixel
    /// @param color the line's colour
    void emit_stroke(FramePoint from, FramePoint to, const std::array<uint8_t, 3>& color) {
        emitter.line(
            emitter.place_x(static_cast<float>(from.x) + 0.5F),
            emitter.place_y(static_cast<float>(from.y) + 0.5F),
            emitter.place_x(static_cast<float>(to.x) + 0.5F),
            emitter.place_y(static_cast<float>(to.y) + 0.5F),
            width,
            flat_colour(color, inputs.gamma)
        );
        ++result.lines;
    }

    /// Emits a ring's pairs. A pair past the path is left undrawn.
    ///
    /// @param ring the ring
    void emit_ring(const RingDraw& ring) {
        if (ring.count > inputs.list->path_points.size() ||
            ring.first > inputs.list->path_points.size() - ring.count)
            return;
        const auto points =
            std::span<const PathPoint>(inputs.list->path_points).subspan(ring.first, ring.count);
        for (std::size_t index = 0; index + 1 < points.size(); index += 2)
            emit_stroke(points[index].place, points[index + 1].place, ring.color);
    }

    /// Emits a bolt's steps, each as five lines. A step past the path is left undrawn.
    ///
    /// @param bolt the bolt
    void emit_bolt(const BoltDraw& bolt) {
        if (bolt.count > inputs.list->path_points.size() ||
            bolt.first > inputs.list->path_points.size() - bolt.count)
            return;
        const auto points =
            std::span<const PathPoint>(inputs.list->path_points).subspan(bolt.first, bolt.count);
        oa::present::effects::draw_bolt(
            points,
            bolt.inner,
            bolt.middle,
            bolt.outer,
            [&](FramePoint from, FramePoint to, const std::array<uint8_t, 3>& color) {
                emit_stroke(from, to, color);
            }
        );
    }

    /// Emits a beam. A missing picture or a host without a packed page refuses it.
    /// A segment along a row is a quad; any other segment is a polygon, so the
    /// picture runs along the segment rather than across the target's rows.
    ///
    /// @param beam the beam
    void emit_beam(const BeamDraw& beam) {
        const PackedPicture* picture = beam.picture;
        if (picture == nullptr || picture->pixels == nullptr || picture->width < 1 ||
            picture->height < 1 || hooks.packed_page == nullptr) {
            ++result.refused;
            return;
        }
        const auto count =
            static_cast<std::size_t>(picture->width) * static_cast<std::size_t>(picture->height);
        std::vector<card::Texel> texels(count);
        for (std::size_t index = 0; index < count; ++index) {
            const auto widened = oa::present::effects::widen_4444(picture->pixels[index]);
            card::Texel texel{};
            if (widened.alpha == 0) {
                texels[index] = texel;
                continue;
            }
            if (picture->additive) {
                texel.red = widened.red;
                texel.green = widened.green;
                texel.blue = widened.blue;
                texel.alpha = widened.alpha;
            } else {
                texel.red = static_cast<uint8_t>(uint32_t{widened.red} * widened.alpha / 255U);
                texel.green = static_cast<uint8_t>(uint32_t{widened.green} * widened.alpha / 255U);
                texel.blue = static_cast<uint8_t>(uint32_t{widened.blue} * widened.alpha / 255U);
                texel.alpha = widened.alpha;
            }
            texels[index] = texel;
        }
        const card::PageHandle page =
            hooks.packed_page(hooks.context, picture->width, picture->height, texels.data());
        if (page == card::PageHandle{}) {
            ++result.refused;
            return;
        }
        const auto corners =
            oa::present::effects::beam_corners(beam.from, beam.to, picture->height);
        const card::Colour white{};
        BatchKey key;
        key.page = page;
        key.blend = picture->additive ? card::Blend::additive : card::Blend::alpha_premultiplied;
        key.sampling = card::Sampling::linear;
        const bool along_a_row = beam.from.y == beam.to.y && beam.from.x != beam.to.x;
        if (along_a_row) {
            const float left = std::min(corners[0].x, corners[1].x);
            const float right = std::max(corners[0].x, corners[1].x);
            const float top = std::min(corners[0].y, corners[3].y);
            const float bottom = std::max(corners[0].y, corners[3].y);
            const bool start_at_left = corners[0].x <= corners[1].x;
            const bool top_is_first = corners[0].y <= corners[3].y;
            const float scale = inputs.view.scale;
            emitter.quad(
                key,
                emitter.place_x(left),
                emitter.place_y(top),
                (right - left) * scale,
                (bottom - top) * scale,
                start_at_left ? corners[0].u : corners[1].u,
                top_is_first ? corners[0].v : corners[3].v,
                start_at_left ? corners[1].u : corners[0].u,
                top_is_first ? corners[3].v : corners[0].v,
                white
            );
            return;
        }
        std::array<card::Vertex, 4> fan{};
        for (std::size_t index = 0; index < fan.size(); ++index) {
            fan[index].x = emitter.place_x(corners[index].x);
            fan[index].y = emitter.place_y(corners[index].y);
            fan[index].colour = white;
            fan[index].u = corners[index].u;
            fan[index].v = corners[index].v;
        }
        emitter.polygon(key, fan);
    }

    /// Emits one draw of the list.
    ///
    /// @param draw the draw
    void emit(const WorldDraw& draw) {
        if (!drawing)
            return;
        const oa::present::scene::Frame& list = *inputs.list;
        const SceneView& view = inputs.view;
        switch (draw.kind) {
        case WorldDrawKind::sprite:
        case WorldDrawKind::blended_sprite:
            if (draw.index < list.sprites.size())
                emit_sprite(list.sprites[draw.index], draw.kind == WorldDrawKind::blended_sprite);
            break;
        case WorldDrawKind::lit_sprite:
            if (draw.index < list.sprites.size())
                emit_lit(list.sprites[draw.index]);
            break;
        case WorldDrawKind::pixel_square: {
            if (draw.index >= list.squares.size())
                break;
            const SquareDraw& square = list.squares[draw.index];
            if (square.right <= square.left || square.bottom <= square.top)
                break;
            emitter.quad(
                BatchKey{},
                emitter.place_x(static_cast<float>(square.left)),
                emitter.place_y(static_cast<float>(square.top)),
                static_cast<float>(square.right - square.left) * view.scale,
                static_cast<float>(square.bottom - square.top) * view.scale,
                0.0F,
                0.0F,
                0.0F,
                0.0F,
                flat_colour(square.color, inputs.gamma)
            );
            ++result.squares;
            break;
        }
        case WorldDrawKind::line: {
            if (draw.index >= list.lines.size())
                break;
            const LineDraw& line = list.lines[draw.index];
            emitter.line(
                emitter.place_x(static_cast<float>(line.x0) + 0.5F),
                emitter.place_y(static_cast<float>(line.y0) + 0.5F),
                emitter.place_x(static_cast<float>(line.x1) + 0.5F),
                emitter.place_y(static_cast<float>(line.y1) + 0.5F),
                width,
                flat_colour(line.color, inputs.gamma)
            );
            ++result.lines;
            break;
        }
        case WorldDrawKind::selection_line: {
            if (draw.index >= list.lines.size())
                break;
            // The line's pixels are map pixels about the camera, which the
            // bridge writes back at the zoom.
            const LineDraw& line = list.lines[draw.index];
            emitter.line(
                emitter.place_x((static_cast<float>(line.x0) + 0.5F) * zoom),
                emitter.place_y((static_cast<float>(line.y0) + 0.5F) * zoom),
                emitter.place_x((static_cast<float>(line.x1) + 0.5F) * zoom),
                emitter.place_y((static_cast<float>(line.y1) + 0.5F) * zoom),
                width,
                flat_colour(line.color, inputs.gamma)
            );
            ++result.lines;
            break;
        }
        case WorldDrawKind::ring:
            if (draw.index < list.rings.size())
                emit_ring(list.rings[draw.index]);
            break;
        case WorldDrawKind::bolt:
            if (draw.index < list.bolts.size())
                emit_bolt(list.bolts[draw.index]);
            break;
        case WorldDrawKind::beam:
            if (draw.index < list.beams.size())
                emit_beam(list.beams[draw.index]);
            break;
        case WorldDrawKind::commit:
        case WorldDrawKind::commit_always:
        case WorldDrawKind::model:
        case WorldDrawKind::model_shadow:
        case WorldDrawKind::projectile:
        case WorldDrawKind::debris:
        case WorldDrawKind::fragment:
        case WorldDrawKind::lens:
            break;
        }
    }

    /// Ends the emission (SpriteFrame::finish).
    ///
    /// @return what was emitted
    SpriteStageResult finish() {
        if (!drawing)
            return result;
        result.batches = emitter.batches();
        // The pages evict least recently used first, so a frame placed this
        // frame goes only once every older one has: when the frame's
        // distinct sprites exceed the pages' memory. A cell drawn from after
        // its frame left it would show another sprite, so the stage then
        // draws nothing.
        if (pages.statistics().evictions != evictions_before)
            for (const Placed& sprite : placed) {
                const gpu::FrameResult held = pages.find(sprite.key, sprite.mode, sprite.colours);
                if (held.status == gpu::FrameStatus::ok && held.record.page == sprite.record.page &&
                    held.record.rect.x == sprite.record.rect.x &&
                    held.record.rect.y == sprite.record.rect.y)
                    continue;
                take_back();
                result = {};
                result.pages_overflowed = true;
                break;
            }
        return result;
    }

    /// Takes the stage's draws out of the frame: where its batches are the
    /// frame's last ones, by cutting the frame back to where it stood when
    /// the stage began; where another stage's batches lie among them, by
    /// emptying each of the stage's batches, whose vertices then stay in
    /// the frame but draw nothing. An emptied batch names no page, since
    /// the page it named may be gone by the time the frame runs.
    void take_back() {
        const std::vector<std::size_t>& opened = emitter.opened();
        const bool last = opened.size() == frame.batches.size() - batches_before;
        if (last) {
            frame.vertices.resize(vertices_before);
            frame.indices.resize(indices_before);
            frame.batches.resize(batches_before);
            return;
        }
        for (const std::size_t position : opened) {
            frame.batches[position].index_count = 0;
            frame.batches[position].page = {};
        }
    }
};

SpriteFrame::SpriteFrame(
    const SpriteStageInputs& inputs,
    gpu::SpritePages& pages,
    const SpritePageHooks& hooks,
    card::CardFrame& frame
)
    : impl_(std::make_unique<Impl>(inputs, pages, hooks, frame)) {
}

SpriteFrame::~SpriteFrame() = default;

void SpriteFrame::emit(const WorldDraw& draw) {
    impl_->emit(draw);
}

SpriteStageResult SpriteFrame::finish() {
    return impl_->finish();
}

SpriteStageResult emit_sprites(
    const SpriteStageInputs& inputs,
    gpu::SpritePages& pages,
    const SpritePageHooks& hooks,
    card::CardFrame& frame
) {
    SpriteFrame emission(inputs, pages, hooks, frame);
    if (inputs.list != nullptr)
        for (const WorldDraw& draw : inputs.list->draws)
            emission.emit(draw);
    return emission.finish();
}

} // namespace oa::app::full
