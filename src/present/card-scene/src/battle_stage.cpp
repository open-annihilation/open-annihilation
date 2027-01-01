// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle as the card draws it: the pages that hold the sprites and the
// terrain on the card, and the order a frame's draws are emitted in.
#include "oa/present/card_scene/battle_stage.hpp"

#include "oa/present/renderer.hpp"
#include "oa/present/surface.hpp"

#include <algorithm>
#include <bitset>
#include <cmath>
#include <iostream>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace oa::app::card_scene {

namespace {

namespace gw = oa::present::gpu_world;

using oa::present::renderer::graphics_log_prefix;

/// Returns a count of bytes in whole mebibytes, for the log.
///
/// @param bytes the count
/// @return the mebibytes
[[nodiscard]] uint64_t mebibytes(uint64_t bytes) noexcept {
    return bytes / (uint64_t{1024} * 1024);
}

} // namespace

uint64_t atlas_page_bytes(const gw::TerrainAtlas& atlas) noexcept {
    uint64_t bytes = 0;
    for (const auto& atlas_page : atlas.pages)
        for (std::size_t level = 0;
             level < std::min<std::size_t>(full_terrain_levels, atlas_page.levels.size());
             ++level)
            bytes += uint64_t{atlas_page.levels[level].width} * atlas_page.levels[level].height *
                     uint64_t{card::texel_bytes};
    return bytes;
}

void upload_atlas_pages(
    card::Executor& executor,
    gw::TerrainAtlas& atlas,
    std::vector<card::PageHandle>& pages,
    uint64_t& bytes,
    const char* what
) {
    for (auto& atlas_page : atlas.pages) {
        card::PageDescription description;
        description.width = atlas_page.width;
        description.height = atlas_page.height;
        description.level_count = static_cast<uint8_t>(
            std::min<std::size_t>(full_terrain_levels, atlas_page.levels.size())
        );
        const card::PageHandle page = executor.create_page(description);
        if (page == card::PageHandle{})
            throw full::CardError(
                std::string("a ") + what + " page could not be made: " + executor.error()
            );
        pages.push_back(page);
        for (uint8_t level = 0; level < description.level_count; ++level) {
            const auto& atlas_level = atlas_page.levels[level];
            const uint32_t pitch = atlas_level.width * card::texel_bytes;
            if (!executor.update_page(
                    page, level, nullptr, atlas_page.texels.data() + atlas_level.offset, pitch
                ))
                throw full::CardError(
                    std::string("a ") + what + " page could not be filled: " + executor.error()
                );
            bytes += uint64_t{pitch} * atlas_level.height;
        }
        // The card holds the page now; the processor keeps the page's
        // sizes and levels, which the builder reads, and lets its texels go.
        std::vector<uint8_t>().swap(atlas_page.texels);
    }
}

card::PageHandle BattleStage::card_page(uint32_t page) {
    const auto held = sprite_pages_.pages();
    if (page >= held.size())
        return {};
    if (card_pages_.size() <= page)
        card_pages_.resize(std::size_t{page} + 1);
    CardPage& slot = card_pages_[page];
    const uint32_t size = held[page].size;
    if (slot.handle != card::PageHandle{} && slot.size == size && executor_.page_alive(slot.handle))
        return slot.handle;
    // The page at its old size may be named by batches of the frame being
    // built, so it goes once the frame has run.
    if (slot.handle != card::PageHandle{})
        executor_.retire_page(slot.handle);
    slot = {};
    card::PageDescription description;
    description.width = size;
    description.height = size;
    description.level_count = 1;
    slot.handle = executor_.create_page(description);
    if (slot.handle == card::PageHandle{})
        throw full::CardError(
            "a sprite page of " + std::to_string(size) +
            " texels a side could not be made: " + executor_.error()
        );
    slot.size = size;
    return slot.handle;
}

card::PageHandle
BattleStage::packed_page(int32_t width, int32_t height, const card::Texel* texels) {
    if (width < 1 || height < 1 || texels == nullptr)
        return {};
    card::PageDescription description;
    description.width = static_cast<uint32_t>(width);
    description.height = static_cast<uint32_t>(height);
    description.level_count = 1;
    const card::PageHandle handle = executor_.create_page(description);
    if (handle == card::PageHandle{})
        throw full::CardError("a beam page could not be made: " + executor_.error());
    const uint32_t pitch = static_cast<uint32_t>(width) * card::texel_bytes;
    if (!executor_.update_page(handle, 0, nullptr, reinterpret_cast<const uint8_t*>(texels), pitch))
        throw full::CardError("a beam page could not be filled: " + executor_.error());
    beam_pages_.push_back(handle);
    return handle;
}

void BattleStage::retire_beam_pages() noexcept {
    for (const card::PageHandle handle : beam_pages_)
        executor_.retire_page(handle);
    beam_pages_.clear();
}

void BattleStage::upload_sprite_pages() {
    const auto held = sprite_pages_.pages();
    for (uint32_t index = 0; index < card_pages_.size() && index < held.size(); ++index) {
        CardPage& slot = card_pages_[index];
        if (slot.handle == card::PageHandle{})
            continue;
        const gw::Page& page = held[index];
        if (page.size == 0 || page.size != slot.size) {
            // Batches of the frame being built may name it still.
            executor_.retire_page(slot.handle);
            slot = {};
            continue;
        }
        if (slot.revision == page.revision)
            continue;
        const uint32_t pitch = page.size * card::texel_bytes;
        bool uploaded = true;
        if (slot.revision == 0) {
            uploaded = executor_.update_page(slot.handle, 0, nullptr, page.texels.data(), pitch);
        } else if (!page.dirty.empty()) {
            const card::Rect part{page.dirty.x, page.dirty.y, page.dirty.width, page.dirty.height};
            const uint8_t* first =
                page.texels.data() +
                (std::size_t{page.dirty.y} * page.size + page.dirty.x) * card::texel_bytes;
            uploaded = executor_.update_page(slot.handle, 0, &part, first, pitch);
        }
        if (!uploaded)
            throw full::CardError("a sprite page could not be filled: " + executor_.error());
        sprite_pages_.clear_dirty(index);
        slot.revision = page.revision;
    }
}

void BattleStage::note_page_memory() {
    const gw::SpritePages* const sets[] = {
        &sprite_pages_, &models_.pages(), &models_.bright_pages(), &models_.body_image_pages()
    };
    std::size_t limit = 0;
    std::size_t largest = 0;
    uint64_t held_refusals = 0;
    for (const gw::SpritePages* set : sets) {
        limit += set->limits().memory_limit;
        largest += set->limits().largest_memory_limit;
        // An optional cached body image refused admission still draws its
        // geometry, so it does not report missing sprite or material art.
        if (set != &models_.body_image_pages())
            held_refusals += set->statistics().held_refusals;
    }
    if (logged_page_memory_ == 0)
        logged_page_memory_ = limit;
    if (limit > logged_page_memory_) {
        logged_page_memory_ = limit;
        std::cout << graphics_log_prefix << "the sprite and texture pages grew to "
                  << mebibytes(limit) << " MiB for this match\n"
                  << std::flush;
    }
    if (held_refusals == held_refusals_seen_)
        return;
    held_refusals_seen_ = held_refusals;
    if (page_memory_full_)
        return;
    page_memory_full_ = true;
    std::cout << graphics_log_prefix << "the sprite and texture pages hold " << mebibytes(limit)
              << " MiB, "
              << (limit >= largest ? "the most they grow to" : "as much as the memory allows")
              << "; what one frame needs past that is left out of it\n"
              << std::flush;
}

void BattleStage::destroy_pages() noexcept {
    for (CardPage& slot : card_pages_)
        if (slot.handle != card::PageHandle{})
            executor_.destroy_page(slot.handle);
    card_pages_.clear();
    for (const card::PageHandle handle : beam_pages_)
        executor_.destroy_page(handle);
    beam_pages_.clear();
    models_.close(executor_);
}

void BattleStage::forget_card_pages() noexcept {
    card_pages_.clear();
    beam_pages_.clear();
}

void BattleStage::end_match() {
    sprite_pages_.clear();
    sprite_pages_.reset_memory_limit();
    logged_page_memory_ = 0;
    page_memory_full_ = false;
    sprite_palettes_.clear();
    sprites_ = {};
}

void BattleStage::begin_frame(const gw::GrowthHooks& growth, bool body_detail) {
    sprite_pages_.set_growth_hooks(growth);
    models_.set_growth_hooks(growth);
    retire_beam_pages();
    sprite_pages_.begin_frame();
    models_.set_body_lod_enabled(body_detail);
    models_.begin_frame();
    sprites_ = {};
    vertices_ = {};
}

void BattleStage::set_model_colours(
    const oa::present::scene::Frame& list,
    const oa::present::GameRenderProfile& profile,
    float gamma
) {
    std::bitset<256> given;
    const auto give = [&](uint8_t set) {
        if (given.test(set))
            return;
        given.set(set);
        models_.set_colours(
            set, profile.colours(profile.context, oa::present::PictureUse::unit, set), gamma
        );
    };
    for (const auto& mesh : list.meshes) {
        give(mesh.colour_set);
        for (const auto& child : mesh.carried)
            give(child.colour_set);
    }
    for (const auto& shot : list.projectiles)
        give(shot.colour_set);
    for (const auto& piece : list.debris)
        give(piece.colour_set);
    for (const auto& fragment : list.fragments)
        give(fragment.colour_set);
}

gw::ColourSet BattleStage::sprite_colours(oa::present::PictureUse use, uint8_t colour_set) {
    for (const SpriteColours& known : frame_colours_)
        if (known.use == use && known.colour_set == colour_set)
            return known.number;
    const auto colours = profile_->colours(profile_->context, use, colour_set);
    const auto held = std::ranges::find(sprite_palettes_, colours.palette.data());
    const auto number = static_cast<gw::ColourSet>(held - sprite_palettes_.begin());
    if (held == sprite_palettes_.end())
        sprite_palettes_.push_back(colours.palette.data());
    sprite_pages_.set_palette(oa::present::palette_from_bytes(colours.palette), gamma_, number);
    if (colours.gray.size() >= gw::gray_table_entries)
        sprite_pages_.set_gray_table(colours.gray.first<gw::gray_table_entries>(), number);
    frame_colours_.push_back({use, colour_set, number});
    return number;
}

namespace {

/// Returns the part of an axis whose ground shows, which the fog must cover. A
/// zoomed battlefield can begin and end inside a map pixel, and those whole
/// pixels count.
///
/// @param start where the battlefield begins, map pixels from the fog's camera
/// @param pixels the battlefield's screen pixels along the axis
/// @param zoom screen pixels to a map pixel
/// @param camera the map pixel the fog was built for
/// @param map the map's size along the axis; 0 for one not known
/// @return the first map pixel and the one past the last, from the fog's camera
[[nodiscard]] std::pair<int32_t, int32_t>
shown_ground(double start, int32_t pixels, float zoom, int32_t camera, int32_t map) noexcept {
    const auto first = static_cast<int32_t>(std::floor(start));
    const auto end = static_cast<int32_t>(std::ceil(start + static_cast<float>(pixels) / zoom));
    return {std::max(first, -camera), map > 0 ? std::min(end, map - camera) : end};
}

} // namespace

void BattleStage::emit_shroud(const full::SpriteStageInputs& inputs, card::CardFrame& frame) {
    shroud_ = {};
    const auto& list = *inputs.list;
    if (profile_ == nullptr || list.fog.tiles.empty() ||
        profile_->fog.explored != oa::present::ExploredLook::darkened)
        return;
    const full::SceneView& view = inputs.view;
    const float pan_x = static_cast<float>(view.offset.x) * view.zoom;
    const float pan_y = static_cast<float>(view.offset.y) * view.zoom;
    full_fog::FogPlacement placement;
    placement.camera_x = list.fog.camera_x;
    placement.camera_z = list.fog.camera_y;
    placement.origin_x =
        view.origin_x +
        (static_cast<float>(list.fog.camera_x - view.camera_x) * view.zoom - pan_x) * view.scale;
    placement.origin_y =
        view.origin_y +
        (static_cast<float>(list.fog.camera_y - view.camera_y) * view.zoom - pan_y) * view.scale;
    placement.scale = full::pixels_per_map_pixel(view);
    // The shroud's quads meet each other as the ground's do.
    placement.whole_pixels = placement.scale != 1.0F;
    const full_fog::TilePictures pictures{
        this,
        [](void* context,
           uint64_t key,
           uint16_t width,
           uint16_t height,
           void (*write)(const void*, std::span<uint8_t>),
           const void* tile) -> std::optional<full_fog::TileCell> {
            auto& stage = *static_cast<BattleStage*>(context);
            gw::FrameResult held = stage.sprite_pages_.find(key, gw::DrawMode::opaque);
            if (held.status == gw::FrameStatus::not_held) {
                stage.tile_texels_.assign(std::size_t{width} * height * gw::texel_bytes, 0);
                write(tile, stage.tile_texels_);
                held = stage.sprite_pages_.texels(key, width, height, 0, 0, stage.tile_texels_);
            }
            if (held.status != gw::FrameStatus::ok)
                return std::nullopt;
            const card::PageHandle page = stage.card_page(held.record.page);
            if (page == card::PageHandle{})
                return std::nullopt;
            const auto size =
                static_cast<float>(stage.sprite_pages_.pages()[held.record.page].size);
            const gw::TexelRect& rect = held.record.rect;
            return full_fog::TileCell{
                page,
                static_cast<float>(rect.x) / size,
                static_cast<float>(rect.y) / size,
                static_cast<float>(rect.x + rect.width) / size,
                static_cast<float>(rect.y + rect.height) / size
            };
        }
    };
    const card::Rect scissor{
        static_cast<int32_t>(std::lround(view.origin_x)),
        static_cast<int32_t>(std::lround(view.origin_y)),
        static_cast<int32_t>(std::lround(static_cast<double>(view.width) * view.scale)),
        static_cast<int32_t>(std::lround(static_cast<double>(view.height) * view.scale))
    };
    const auto [left, right] = shown_ground(
        view.camera_x + view.offset.x - list.fog.camera_x,
        view.width,
        view.zoom,
        list.fog.camera_x,
        list.shown_map_width
    );
    const auto [top, bottom] = shown_ground(
        view.camera_y + view.offset.y - list.fog.camera_y,
        view.height,
        view.zoom,
        list.fog.camera_y,
        list.shown_map_height
    );
    shroud_ = full_fog::append_shroud(
        frame,
        list.fog,
        profile_->fog,
        {left, top, right, bottom},
        placement,
        pictures,
        view.target,
        &scissor
    );
}

void BattleStage::emit(StageInputs& inputs, card::CardFrame& frame) {
    const auto& list = *inputs.sprites.list;
    profile_ = inputs.sprites.profile;
    gamma_ = inputs.gamma;
    inputs.models.blend_steps = profile_ != nullptr ? profile_->blend_steps : uint8_t{0};
    inputs.sprites.materials = inputs.materials;
    inputs.models.materials = inputs.materials;
    frame_colours_.clear();
    if (profile_ != nullptr)
        set_model_colours(list, *profile_, gamma_);
    const full::SceneView& view = inputs.sprites.view;
    const SceneHook& hook = inputs.hook;
    models_.prepare_body_images(inputs.models, view, executor_);
    // Every model draw's polygons gathered on the drawing threads, and
    // then emitted there into batches of their own, which the emission
    // below takes in the list's order.
    models_.prepare_draws(inputs.models, view, executor_, inputs.pool);
    models_.emit_ahead(inputs.models, view, executor_, inputs.pool);
    const full::SpritePageHooks hooks{
        this,
        [](void* context, uint32_t page) {
            return static_cast<BattleStage*>(context)->card_page(page);
        },
        [](void* context, int32_t width, int32_t height, const card::Texel* texels) {
            return static_cast<BattleStage*>(context)->packed_page(width, height, texels);
        },
        profile_ == nullptr
            ? nullptr
            : +[](
                   void* context, oa::present::PictureUse use, uint8_t colour_set
               ) { return static_cast<BattleStage*>(context)->sprite_colours(use, colour_set); }
    };
    {
        full::SpriteFrame sprites(inputs.sprites, sprite_pages_, hooks, frame);
        const auto emit_draw = [&](const full::WorldDraw& draw) {
            const std::size_t before = frame.vertices.size();
            const std::size_t first_index = frame.indices.size();
            if (full::sprite_kind(draw.kind)) {
                sprites.emit(draw);
                vertices_.sprites += frame.vertices.size() - before;
            } else if (full::model_kind(draw.kind)) {
                inputs.models.vertex_heights =
                    hook.vertex_heights ? hook.vertex_heights(hook.context, draw) : nullptr;
                models_.emit_draw(inputs.models, view, draw, executor_, frame);
                inputs.models.vertex_heights = nullptr;
                vertices_.models += frame.vertices.size() - before;
            }
            if (hook.drawn)
                hook.drawn(hook.context, frame, draw, before, first_index);
        };
        // What lies on the sea bed first, under the caller's surface; then
        // the rest of what the list draws before its ground pass, the
        // effects and the features lying on the ground; the model stage's
        // shadows over all of it, as the game's own shadows fall on it; the
        // surface; then everything else in the list's order over them.
        const auto lies_on_sea_bed = [&](const full::WorldDraw& draw) {
            return hook.on_sea_bed && hook.on_sea_bed(hook.context, draw);
        };
        const std::span<const full::WorldDraw> draws(list.draws);
        const std::size_t ground_pass = std::min(list.ground_pass_start, draws.size());
        for (const full::WorldDraw& draw : draws)
            if (lies_on_sea_bed(draw))
                emit_draw(draw);
        for (const full::WorldDraw& draw : draws.first(ground_pass))
            if (!lies_on_sea_bed(draw))
                emit_draw(draw);
        const std::size_t before = frame.vertices.size();
        models_.emit_shadows(inputs.models, view, executor_, frame, inputs.pool);
        vertices_.shadows += frame.vertices.size() - before;
        if (hook.surface)
            hook.surface(hook.context, frame);
        // What lies over the fog follows it.
        const std::size_t fog_start = std::clamp(list.fog_start, ground_pass, draws.size());
        for (const full::WorldDraw& draw : draws.subspan(ground_pass, fog_start - ground_pass))
            if (!lies_on_sea_bed(draw))
                emit_draw(draw);
        emit_shroud(inputs.sprites, frame);
        for (const full::WorldDraw& draw : draws.subspan(fog_start))
            if (!lies_on_sea_bed(draw))
                emit_draw(draw);
        sprites_ = sprites.finish();
    }
    models_.drop_emitted_ahead();
    if (sprites_.pages_overflowed && !overflow_logged_) {
        overflow_logged_ = true;
        std::cout << graphics_log_prefix
                  << "the frame's sprites do not fit the sprite pages; the card draws "
                     "none of them this frame\n"
                  << std::flush;
    }
    if (!models_.error().empty() && !stage_error_logged_) {
        stage_error_logged_ = true;
        std::cout << graphics_log_prefix << "the full tier's model stage: " << models_.error()
                  << "; it draws on without what it could not make\n"
                  << std::flush;
    }
    note_page_memory();
    upload_sprite_pages();
    if (!models_.upload(executor_))
        throw full::CardError("the model stage's pages could not be uploaded: " + models_.error());
}

} // namespace oa::app::card_scene
