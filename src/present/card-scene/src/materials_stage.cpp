// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/present/card_scene/materials_stage.hpp"

#include "oa/present/card_scene/runtime_full.hpp"
#include "oa/present/gpu_world/face_textures.hpp"
#include "oa/present/gpu_world/sprite_pictures.hpp"

#include <algorithm>
#include <mutex>
#include <span>

namespace oa::app::card_scene {
namespace {

namespace gw = oa::present::gpu_world;
namespace materials = oa::present::materials;
using oa::present::scene::ColourPicture;

/// Tells whether a picture is one a page holds: packed colours, no edge
/// longer than a page's room.
bool page_holds(const materials::Picture& picture) noexcept {
    constexpr auto longest = static_cast<uint32_t>(oa::present::scene::longest_colour_picture_edge);
    return picture.format == materials::PixelFormat::rgba8 && picture.width > 0 &&
           picture.height > 0 && picture.width <= longest && picture.height <= longest &&
           picture.pixels.size() ==
               std::size_t{picture.width} * picture.height * materials::bytes_per_pixel;
}

/// The number of a wearer's colours; never 0.
uint32_t wearer_number(FaceWearer wearer) noexcept {
    return (uint32_t{wearer.colour_set} << 8 | wearer.team) + 1;
}

} // namespace

bool MaterialsStage::follow(const oa::present::GameRenderProfile& profile) {
    const materials::Lookup* lookup = gw::bound_drawing_replacements();
    const uint64_t serial = lookup != nullptr ? lookup->serial() : 0;
    const materials::MapLight light = materials::draw_light();
    const bool same =
        profile_ == &profile && serial == lookup_ && materials::same_sun(light, light_);
    if (same)
        return false;
    profile_ = &profile;
    lookup_ = serial;
    light_ = light;
    textures_.clear();
    ground_map_ = 0;
    return true;
}

const MaterialsStage::Face*
MaterialsStage::known(const Texture& texture, int32_t frame, uint32_t wearer) {
    const uint32_t worn_by = texture.worn ? wearer : 0;
    for (const auto& face : texture.faces)
        if (face->frame == frame && face->wearer == worn_by)
            return face.get();
    return nullptr;
}

void MaterialsStage::fill(Face& face, std::string_view texture, FaceWearer wearer) const {
    const gw::FacePicture given =
        gw::card_face_picture(texture, false, static_cast<uint16_t>(face.frame));
    constexpr auto longest = static_cast<uint32_t>(oa::present::scene::longest_colour_picture_edge);
    if (given.pixels.empty() || given.width > longest || given.height > longest)
        return;
    const auto palette =
        profile_->colours != nullptr
            ? profile_->colours(profile_->context, oa::present::PictureUse::unit, wearer.colour_set)
                  .palette
            : std::span<const uint8_t>{};
    materials::Colour owner{};
    if (const auto team =
            oa::present::team_middle_colour(*profile_, palette, wearer.colour_set, wearer.team))
        owner = {(*team)[0], (*team)[1], (*team)[2]};
    const auto lit = materials::lit_card_pixels(
        given.pixels, given.width, texture, given.height, owner, face.texels, palette, given.format
    );
    const std::size_t bytes = std::size_t{given.width} * given.height * materials::bytes_per_pixel;
    if (lit.size() < bytes)
        return;
    if (lit.data() != face.texels.data())
        face.texels.assign(lit.begin(), lit.begin() + static_cast<std::ptrdiff_t>(bytes));
    face.picture.texels = face.texels.data();
    face.picture.width = static_cast<int32_t>(given.width);
    face.picture.height = static_cast<int32_t>(given.height);
    for (std::size_t alpha = materials::bytes_per_pixel - 1; alpha < bytes;
         alpha += materials::bytes_per_pixel)
        if (face.texels[alpha] < oa::present::scene::colour_cut_out_alpha) {
            face.picture.cut_out = true;
            break;
        }
}

const ColourPicture*
MaterialsStage::face(std::string_view texture, int32_t frame, FaceWearer wearer) {
    if (lookup_ == 0 || texture.empty())
        return nullptr;
    const uint32_t number = wearer_number(wearer);
    const auto shown = [](const Face& face) {
        return face.picture.texels != nullptr ? &face.picture : nullptr;
    };
    {
        const std::shared_lock reading(guard_);
        if (const auto held = textures_.find(texture); held != textures_.end())
            if (const Face* face = known(held->second, frame, number))
                return shown(*face);
    }
    const std::unique_lock writing(guard_);
    auto held = textures_.find(texture);
    if (held == textures_.end()) {
        held = textures_.emplace(texture, Texture{}).first;
        const gw::FacePicture given =
            gw::card_face_picture(texture, false, static_cast<uint16_t>(frame));
        const materials::Lookup* lookup = gw::bound_drawing_replacements();
        const materials::SurfaceRecord surface =
            lookup != nullptr ? lookup->surface(texture) : materials::SurfaceRecord{};
        // Palette indices take the unit's own colours, and a mask its team's.
        held->second.worn = given.format == materials::PixelFormat::palette8 ||
                            !surface.team_colour.pixels.empty() ||
                            materials::face_place_key(surface, given.format).team;
    }
    if (const Face* face = known(held->second, frame, number))
        return shown(*face);
    auto& face = *held->second.faces.emplace_back(std::make_unique<Face>());
    face.frame = frame;
    face.wearer = held->second.worn ? number : 0;
    face.picture.name = held->first;
    fill(face, texture, wearer);
    return shown(face);
}

materials::Picture MaterialsStage::sprite(const oa::present::scene::PictureName* name) {
    if (name == nullptr || name->sequence.empty())
        return {};
    const auto given =
        gw::sprite_picture(name->sequence, name->frame, true, gw::bound_drawing_replacements());
    return given.enhanced && page_holds(given.picture) ? given.picture : materials::Picture{};
}

bool MaterialsStage::ensure_ground(
    card::Executor& executor,
    const oa::present::scene::TerrainSource& terrain,
    uint32_t texture_limit,
    bool (*fits)(void* context, std::size_t bytes),
    void* context
) {
    if (ground_map_ == terrain.revision && terrain.revision != 0)
        return !ground_pages_.empty();
    for (const card::PageHandle page : ground_pages_)
        executor.destroy_page(page);
    ground_pages_.clear();
    ground_ = {};
    ground_map_ = terrain.revision;
    if (terrain.cells_x <= 0 || terrain.cells_y <= 0)
        return false;
    const auto given =
        gw::map_terrain_picture(terrain.name, true, gw::bound_drawing_replacements());
    const auto& picture = given.picture;
    const auto across = static_cast<uint32_t>(terrain.cells_x);
    const auto down = static_cast<uint32_t>(terrain.cells_y);
    const uint32_t declared = gw::covering_scale(across, down, picture);
    if (!given.enhanced || declared == 0)
        return false;
    constexpr uint32_t longest_chunk = 2048;
    ground_ = gw::plan_terrain_picture(
        across,
        down,
        declared,
        texture_limit == 0 ? longest_chunk : std::min(texture_limit, longest_chunk)
    );
    const std::size_t bytes =
        std::size_t{ground_.width} * ground_.height * std::size_t{card::texel_bytes};
    if (ground_.chunks.empty() || (fits != nullptr && !fits(context, bytes)))
        return false;
    std::vector<uint8_t> texels;
    for (const gw::TerrainPictureChunk& chunk : ground_.chunks) {
        texels.resize(std::size_t{chunk.width} * chunk.height * card::texel_bytes);
        gw::copy_covering_chunk(picture, declared, ground_, chunk, texels);
        card::PageDescription description;
        description.width = chunk.width;
        description.height = chunk.height;
        description.level_count = 1;
        const card::PageHandle page = executor.create_page(description);
        if (page == card::PageHandle{})
            throw full::CardError(
                "a page of the pack's ground could not be made: " + executor.error()
            );
        ground_pages_.push_back(page);
        if (!executor.update_page(page, 0, nullptr, texels.data(), chunk.width * card::texel_bytes))
            throw full::CardError(
                "a page of the pack's ground could not be filled: " + executor.error()
            );
    }
    return true;
}

uint32_t MaterialsStage::append_ground(
    card::CardFrame& frame,
    const full_terrain::TerrainView& view,
    card::TargetHandle target,
    const card::Rect* scissor
) const {
    full_terrain::TerrainPass pass;
    // A texel over whole pixels keeps its edges, as the game's tiles do.
    const float texel = view.scale / static_cast<float>(std::max(1U, ground_.texels_per_map_pixel));
    pass.sampling = texel >= 1.0F && texel == static_cast<float>(static_cast<uint32_t>(texel))
                        ? card::Sampling::nearest
                        : card::Sampling::linear;
    return full_terrain::append_terrain_picture(
        frame, ground_, ground_pages_, view, pass, target, scissor
    );
}

void MaterialsStage::close(card::Executor& executor) noexcept {
    for (const card::PageHandle page : ground_pages_)
        executor.destroy_page(page);
    ground_pages_.clear();
    ground_ = {};
    ground_map_ = 0;
    textures_.clear();
    profile_ = nullptr;
    lookup_ = 0;
    light_ = {};
}

} // namespace oa::app::card_scene
