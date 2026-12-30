// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "match_radar.hpp"

#include "oa/kingdoms/present/core/picture_animation.hpp"
#include "oa/kingdoms/present/core/picture_plane.hpp"
#include "oa/kingdoms/ui/hud.hpp"

#include <algorithm>
#include <cstdlib>
#include <limits>
#include <utility>

namespace oa::kingdoms::app {
namespace {
namespace core = present::core;
namespace hud = ui::hud;

/// Gets the match store passed to picture and renderer operations.
MatchRadar& store(void* context) {
    return *static_cast<MatchRadar*>(context);
}

/// Supplies a zeroed header and pixels in the same owned block.
void* allocate_block(void*, const char*, std::size_t bytes) {
    return std::calloc(1, bytes);
}
} // namespace

void software_render_property(KingdomsSoftwareBackend&, int32_t, int32_t) noexcept {
}

void MatchRadar::Free::operator()(core::Picture* picture) const noexcept {
    std::free(picture);
}

oa_ref32 MatchRadar::refer(const void* pointer, std::size_t bytes) {
    if (!pointer)
        return 0;
    if (const auto found = slots_.find(pointer); found != slots_.end()) {
        if (bytes)
            blocks_[found->second - 1].bytes = bytes;
        return found->second;
    }
    if (blocks_.size() >= std::numeric_limits<oa_ref32>::max())
        hud::not_implemented("match picture capacity");
    blocks_.push_back({pointer, bytes});
    const auto slot = static_cast<oa_ref32>(blocks_.size());
    slots_.emplace(pointer, slot);
    return slot;
}

const MatchRadar::Block& MatchRadar::block(oa_ref32 slot) const {
    if (!slot || slot > blocks_.size())
        hud::not_implemented("match picture reference");
    return blocks_[slot - 1];
}

MatchRadar::MatchRadar() {
    auto& display = setup_.display;
    display.context = this;
    display.pixels.context = this;
    display.pixels.refer = [](void* context, const void* pointer) {
        return store(context).refer(pointer);
    };
    display.pixels.resolve = [](void* context, oa_ref32 slot) -> uint8_t* {
        if (!slot)
            return nullptr;
        return static_cast<uint8_t*>(const_cast<void*>(store(context).block(slot).pointer));
    };
    display.surface = [](void* context, oa_ref32 slot) -> core::PictureSurface& {
        const auto& pixels = store(context).setup_.display.pixels;
        return *reinterpret_cast<core::PictureSurface*>(pixels.resolve(context, slot));
    };
    setup_.allocate = allocate_block;
    setup_.picture = [](void* context, oa_ref32 slot) -> const core::Picture& {
        return *static_cast<const core::Picture*>(store(context).block(slot).pointer);
    };
    setup_.tiles = [](void* context, oa_ref32 slot) -> const KingdomsTerrainTileSet& {
        const auto* tiles = store(context).tiles_;
        if (!tiles || slot != 1)
            hud::not_implemented("terrain palette slot");
        return *tiles;
    };
    cursor_.context = this;
    cursor_.runs = [](void* context, oa_ref32 slot) -> std::span<const uint8_t> {
        const auto& data = store(context).block(slot);
        return {static_cast<const uint8_t*>(data.pointer), data.bytes};
    };
}

void MatchRadar::connect(const RadarRenderer& renderer, const KingdomsTerrainTileSet& terrain) {
    tiles_ = &terrain;
    renderer_ = renderer;
    setup_.draw = renderer.draw;
    palette_.alpha = refer(renderer.alpha);
    // The two terrain sizes are raw indexed planes with no blended children.
    setup_.blit = [](void*,
                     core::PictureSurface& target,
                     const core::Picture& source,
                     int32_t x,
                     int32_t y,
                     double sx,
                     double sy,
                     const core::PictureAccess& pixels) {
        core::render_blit_picture_or_children(target, source, x, y, sx, sy, pixels, {});
    };
    setup_.set_key = [](void* context, oa_ref32 device, int32_t key) {
        const auto& owner = store(context).renderer_;
        if (!owner.set_key)
            hud::not_implemented("radar colour key");
        owner.set_key(owner.draw.context, device, key);
    };
    setup_.texture = [](void* context,
                        oa_ref32 device,
                        int32_t format,
                        int32_t width,
                        int32_t height,
                        oa_ref32 pixels,
                        oa_ref32 palette) {
        const auto& self = store(context);
        const auto& owner = self.renderer_;
        if (!owner.texture)
            hud::not_implemented("radar texture");
        return owner.texture(
            owner.draw.context,
            device,
            format,
            width,
            height,
            pixels,
            palette,
            self.setup_.display.pixels
        );
    };
    setup_.display.upload = [](void* context, oa_ref32 texture) {
        const auto& owner = store(context).renderer_;
        if (!owner.upload)
            hud::not_implemented("radar upload");
        owner.upload(owner.draw.context, texture);
    };
}

bool MatchRadar::ready() const noexcept {
    const auto& draw = setup_.draw;
    return draw.holder && draw.acquire && draw.leave && draw.query_value && draw.release_surface &&
           draw.set_state && renderer_.set_key && renderer_.texture && renderer_.upload;
}

core::PictureAccess MatchRadar::access() const noexcept {
    return setup_.display.pixels;
}

const hud::RadarSetup& MatchRadar::setup() const noexcept {
    return setup_;
}

hud::RadarMarkers MatchRadar::markers() const noexcept {
    return {
        setup_.display,
        palette_,
        cursor_,
        [](void* context, oa_ref32 slot, int32_t index) -> const core::Picture* {
            const auto& sequences = store(context).sequences_;
            if (!slot || slot > sequences.size() || index < 0)
                return nullptr;
            const auto& frames = sequences[slot - 1];
            const auto number = static_cast<std::size_t>(index);
            return number < frames.size() ? frames[number] : nullptr;
        }
    };
}

TerrainPicture MatchRadar::allocate(const char* name, uint32_t width, uint32_t height) {
    constexpr auto maximum = std::numeric_limits<uint16_t>::max();
    if (width > maximum || height > maximum)
        return {};
    std::unique_ptr<core::Picture, Free> picture(
        core::render_alloc_picture_plane(
            name,
            static_cast<int32_t>(width),
            static_cast<int32_t>(height),
            access(),
            allocate_block,
            this
        )
    );
    if (!picture)
        return {};
    TerrainPicture result{refer(picture.get()), picture.get()};
    planes_.push_back(std::move(picture));
    return result;
}

core::Picture frame_header(const formats::gaf::Frame& source) {
    core::Picture picture{};
    picture.width = source.width;
    picture.height = source.height;
    picture.origin_x = source.origin_x;
    picture.origin_y = source.origin_y;
    picture.key = source.transparency_index;
    picture.encoding = source.format_byte;
    picture.child_count = source.layer_count;
    picture.child_draw_mode = source.special_render_flag;
    picture.aux = source.aux_plane_slot;
    return picture;
}

const core::Picture& MatchRadar::frame(const formats::gaf::Frame& source) {
    auto& node = pictures_.emplace_back();
    auto& picture = node.picture;
    picture = frame_header(source);
    picture.after_child_draw_mode = source.reserved;
    if (source.layers.empty()) {
        if (source.pixel_data_bytes)
            picture.data =
                refer(encoded_.data() + source.pixel_data_offset, source.pixel_data_bytes);
    } else {
        for (const auto& child : source.layers)
            node.children.push_back(refer(&frame(child)));
        picture.data = refer(node.children.data());
    }
    return picture;
}

namespace {

/// Reads the colour each frame of the ordinary blip shows: its middle pixel,
/// or its first one where the middle is clear.
std::vector<std::optional<uint8_t>>
dot_indices(std::span<const uint8_t> bytes, const formats::gaf::Archive& archive) {
    namespace gaf = formats::gaf;
    std::vector<std::optional<uint8_t>> dots;
    const auto named = std::ranges::find(archive.sequences, "radblips01", &gaf::Sequence::name);
    if (named == archive.sequences.end())
        return dots;
    const auto place = static_cast<std::size_t>(named - archive.sequences.begin());
    const auto read = gaf::parse_sequence(bytes, place, gaf::Game::kingdoms);
    if (!read.ok())
        return dots;
    for (const auto& frame : read.sequence->frames) {
        auto& dot = dots.emplace_back();
        const auto shows = [&](std::size_t at) {
            return at < frame.pixels.size() && frame.pixels[at] != frame.transparency_index &&
                   (at >= frame.coverage.size() || frame.coverage[at] != 0);
        };
        const std::size_t middle =
            std::size_t{frame.height} / 2 * frame.width + std::size_t{frame.width} / 2;
        if (shows(middle))
            dot = frame.pixels[middle];
        for (std::size_t at = 0; !dot && at < frame.pixels.size(); ++at)
            if (shows(at))
                dot = frame.pixels[at];
    }
    return dots;
}

} // namespace

oa_ref32 MatchRadar::open_blips(std::vector<uint8_t> bytes) {
    namespace gaf = formats::gaf;
    auto parsed = gaf::parse(bytes, gaf::PixelData::checked, UINT16_MAX, gaf::Game::kingdoms);
    if (!parsed.ok())
        return 0;
    encoded_ = std::move(bytes);
    archive_ = std::move(*parsed.archive);
    pictures_.clear();
    sequences_.clear();
    for (const auto& sequence : archive_.sequences) {
        auto& frames = sequences_.emplace_back();
        for (const auto& entry : sequence.frames)
            frames.push_back(&frame(entry));
    }
    dots_ = dot_indices(encoded_, archive_);
    return 1;
}

std::optional<uint8_t> MatchRadar::dot_index(uint8_t colour) const noexcept {
    return colour < dots_.size() ? dots_[colour] : std::nullopt;
}

const formats::gaf::Archive& MatchRadar::blips() const noexcept {
    return archive_;
}

} // namespace oa::kingdoms::app
