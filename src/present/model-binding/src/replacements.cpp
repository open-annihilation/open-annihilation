// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Finds, reads and binds a match's replacement models, and gives their
// faces the pack's own coordinates and pictures.

#include "oa/present/model_binding/replacements.hpp"

#include "oa/formats/gltf.hpp"
#include "oa/formats/graphics_pack/model_surfaces.hpp"
#include "oa/formats/graphics_pack/names.hpp"
#include "oa/present/model_binding.hpp"
#include "oa/present/model_pipeline/mesh_raster.hpp"

#include <algorithm>
#include <array>
#include <iostream>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace oa::present::model_binding {
namespace {

using oa::formats::objects3d::Model;

constexpr std::size_t texel_bytes = 4;
constexpr std::size_t palette_colours = 256;
constexpr std::size_t palette_entry_bytes = 4;

/// The pictures of one part that takes its owner's colour, in one of the
/// game's sets of colours: one a team, in palette indices.
struct TeamPictures {
    uint8_t colour_set{};
    std::array<std::vector<uint8_t>, team_picture_count> indices{};
    std::array<scene::FacePicture, team_picture_count> pictures{};
};

/// A pack's picture in one of the game's sets of colours, as palette
/// indices: what the processor's raster draws of it.
struct IndexedPicture {
    uint8_t colour_set{};
    std::vector<uint8_t> indices{};
    scene::FacePicture picture{};
};

/// A pack's picture, copied from the lookup it was read through.
struct HeldPicture {
    std::string name{};
    std::vector<uint8_t> texels{};
    scene::ColourPicture picture{};
    /// What it is in the game's indices, one for each colour set a model
    /// asked for it in. Their addresses stay as they are.
    std::vector<std::unique_ptr<IndexedPicture>> indexed{};
    /// What it is for each team, a set of pictures for each colour set a
    /// model asked for it in. Their addresses stay as they are.
    std::vector<std::unique_ptr<TeamPictures>> teams{};
};

/// How one material of a drawn model is drawn.
struct Surface {
    HeldPicture* picture{}; ///< null for a material the model's surfaces do not list
    bool owner_colour{};
};

/// What covers one drawn model.
struct Dressed {
    /// Tells the model from another made later at its address.
    std::weak_ptr<const Model> owner{};
    /// Each object's faces, by primitive; empty for a model without surfaces.
    std::vector<std::vector<DrawnFace>> faces{};
    std::vector<Surface> materials{}; ///< by the file's material index
};

/// Returns the colours a game's models take in one of its sets.
///
/// @param profile the game's rules
/// @param colour_set the set
/// @return the colours; none for a profile that gives none
ColourTables colours_of(const GameRenderProfile& profile, uint8_t colour_set) {
    return profile.colours != nullptr
               ? profile.colours(profile.context, PictureUse::unit, colour_set)
               : ColourTables{};
}

/// Writes a pack's picture in the game's indices for the processor's raster
/// (model_pipeline::index_picture).
///
/// @param source the pack's picture
/// @param profile the game's rules
/// @param[in,out] indexed the picture, whose colour set is read
void write_indexed_picture(
    const HeldPicture& source, const GameRenderProfile& profile, IndexedPicture& indexed
) {
    model_pipeline::PaletteMatch match(
        colours_of(profile, indexed.colour_set).palette, profile.model
    );
    indexed.indices.resize(source.texels.size() / texel_bytes);
    model_pipeline::index_picture(
        source.picture, match, profile.model.texture_key, indexed.indices
    );
    indexed.picture = {indexed.indices.data(), source.picture.width, source.picture.height};
}

/// Writes a part's picture for each team in the game's indices (dress).
///
/// @param source the pack's picture
/// @param profile the game's rules
/// @param[in,out] team the pictures, whose colour set is read
void write_team_pictures(
    const HeldPicture& source, const GameRenderProfile& profile, TeamPictures& team
) {
    const std::size_t count = source.texels.size() / texel_bytes;
    const uint8_t texture_key = profile.model.texture_key;
    // The palette a team with no ramp is matched in, read when the first
    // such team asks.
    std::optional<model_pipeline::PaletteMatch> matched;
    const auto match = [&](const uint8_t* texel) {
        if (!matched)
            matched.emplace(colours_of(profile, team.colour_set).palette, profile.model);
        return matched->nearest(texel[0], texel[1], texel[2]);
    };
    for (std::size_t player = 0; player < team_picture_count; ++player) {
        const std::span<const uint8_t> ramp =
            profile.team_ramp != nullptr
                ? profile.team_ramp(profile.context, team.colour_set, static_cast<uint8_t>(player))
                : std::span<const uint8_t>{};
        std::vector<uint8_t>& indices = team.indices[player];
        indices.resize(count);
        const uint8_t* texel = source.texels.data();
        for (std::size_t at = 0; at < count; ++at, texel += texel_bytes) {
            if (source.picture.cut_out && texel[3] < scene::colour_cut_out_alpha)
                indices[at] = texture_key;
            else if (!ramp.empty())
                indices[at] =
                    ramp[brightness(texel[0], texel[1], texel[2]) * ramp.size() / palette_colours];
            else
                indices[at] = match(texel);
        }
        team.pictures[player] = {indices.data(), source.picture.width, source.picture.height};
    }
}

} // namespace

std::vector<uint8_t> ordered_team_ramp(
    std::span<const uint8_t> shades, std::span<const uint8_t> palette, const ModelPolicy& policy
) {
    const bool known = palette.size() >= palette_colours * palette_entry_bytes;
    const auto bright = [&](uint8_t index) {
        const uint8_t* entry = palette.data() + std::size_t{index} * palette_entry_bytes;
        return known ? brightness(entry[0], entry[1], entry[2]) : uint8_t{0};
    };
    std::vector<uint8_t> ramp;
    for (const uint8_t shade : shades)
        if (shade != policy.texture_key && shade != policy.image_key &&
            std::find(ramp.begin(), ramp.end(), shade) == ramp.end())
            ramp.push_back(shade);
    std::sort(ramp.begin(), ramp.end(), [&](uint8_t left, uint8_t right) {
        return std::pair{bright(left), left} < std::pair{bright(right), right};
    });
    return ramp;
}

struct Replacements::Impl {
    std::mutex guard{};
    /// The lookup `models` and `pictures` were made from; another lookup
    /// makes them again.
    const materials::Lookup* lookup{};
    /// That lookup's own number, which tells it from one made later at its
    /// address (materials::Lookup::serial).
    uint64_t lookup_serial{};
    const GameRenderProfile* profile{}; ///< the game's rules, as find() last had them
    /// The drawn model made for each shipped model; null where the pack names
    /// none or its model was refused.
    std::unordered_map<const Model*, std::shared_ptr<const Model>> models{};
    /// The lookup's pictures read so far, by their stored name.
    std::unordered_map<std::string, HeldPicture*> pictures{};
    /// Every picture read, and what covers every model made, of this lookup
    /// and of those before it: faces and pages name them by address.
    std::vector<std::unique_ptr<HeldPicture>> held{};
    std::unordered_map<const Model*, std::unique_ptr<Dressed>> dressed{};
    /// What covered a model whose address a later model took.
    std::vector<std::unique_ptr<Dressed>> retired{};

    /// Returns a surface's picture, copied from the lookup the first time.
    ///
    /// @param name the picture's stored name
    /// @param cut_out whether its material leaves its clear texels out
    /// @param[out] problem why there is none, in words that follow the
    ///     picture's name; left alone when there is one
    /// @return the picture, or null when the lookup holds none as colours or
    ///     it is longer than scene::longest_colour_picture_edge
    HeldPicture* picture_of(const std::string& name, bool cut_out, std::string& problem) {
        // A material that cuts its picture out and one that does not show two
        // pictures of the same texels.
        const std::string key = name + (cut_out ? "\ncut" : "");
        if (const auto found = pictures.find(key); found != pictures.end())
            return found->second;
        const materials::ResolvedTexture resolved = lookup->texture(name, {});
        const materials::Picture& source = resolved.picture;
        const std::size_t bytes = std::size_t{source.width} * source.height * texel_bytes;
        if (!resolved.enhanced || source.format != materials::PixelFormat::rgba8 ||
            source.width == 0 || source.height == 0 || source.pixels.size() != bytes) {
            problem = "cannot be read as colours";
            return nullptr;
        }
        constexpr uint32_t longest_edge = scene::longest_colour_picture_edge;
        if (source.width > longest_edge || source.height > longest_edge) {
            problem = "is " + std::to_string(source.width) + " by " +
                      std::to_string(source.height) + " pixels, and a model's own picture is " +
                      "at most " + std::to_string(longest_edge) + " on an edge";
            return nullptr;
        }
        auto made = std::make_unique<HeldPicture>();
        made->name = name;
        made->texels.assign(source.pixels.begin(), source.pixels.end());
        made->picture = {
            made->name,
            made->texels.data(),
            static_cast<int32_t>(source.width),
            static_cast<int32_t>(source.height),
            cut_out
        };
        HeldPicture* const kept = held.emplace_back(std::move(made)).get();
        pictures.emplace(key, kept);
        return kept;
    }
};

Replacements::Replacements() : impl_(std::make_unique<Impl>()) {
}

Replacements::~Replacements() = default;

std::shared_ptr<const Model> Replacements::find(
    const materials::Lookup* lookup,
    std::string_view archive_name,
    const Model& shipped,
    const GameRenderProfile& profile
) {
    if (lookup == nullptr || lookup->model_count() == 0)
        return nullptr;
    Impl& impl = *impl_;
    const std::lock_guard lock(impl.guard);
    impl.profile = &profile;
    if (impl.lookup != lookup || impl.lookup_serial != lookup->serial()) {
        impl.models.clear();
        impl.pictures.clear();
        impl.lookup = lookup;
        impl.lookup_serial = lookup->serial();
    }
    if (const auto found = impl.models.find(&shipped); found != impl.models.end())
        return found->second;
    auto& made = impl.models[&shipped];
    std::string name;
    if (!oa::formats::graphics_pack::canonical_archive_name(archive_name, name))
        return nullptr;
    const materials::ResolvedModel resolved = lookup->model(name, {});
    if (!resolved.enhanced)
        return nullptr;
    const std::string said =
        "open-annihilation: graphics pack " + std::string(resolved.pack_id) + ": " + name + ": ";
    const auto refuse = [&](std::string_view why) {
        std::cerr << said << why << "; the game's own model is drawn\n";
        return nullptr;
    };
    // A model without surfaces is read for its shape alone, whatever its file
    // says of its materials.
    const bool surfaced = !resolved.surfaces.empty();
    const auto document = oa::formats::gltf::load_binary(
        resolved.bytes,
        surfaced ? oa::formats::gltf::Detail::surfaces : oa::formats::gltf::Detail::shape
    );
    if (!document.ok())
        return refuse("the model cannot be read: " + std::string(document.error.message));
    auto dressed = std::make_unique<Dressed>();
    if (surfaced) {
        const std::string problem =
            oa::formats::graphics_pack::model_surface_problem(resolved.surfaces, *document.value);
        if (!problem.empty())
            return refuse("the model " + problem);
        dressed->materials.resize(document.value->materials.size());
        for (std::size_t index = 0; index < dressed->materials.size(); ++index) {
            const auto& material = document.value->materials[index];
            const auto listed = std::find_if(
                resolved.surfaces.begin(),
                resolved.surfaces.end(),
                [&](const materials::ModelSurface& surface) {
                    return surface.material == material.name;
                }
            );
            if (listed == resolved.surfaces.end())
                continue;
            std::string unfit;
            HeldPicture* const picture = impl.picture_of(listed->texture, material.cut_out, unfit);
            if (picture == nullptr)
                return refuse("the picture " + listed->texture + " " + unfit);
            dressed->materials[index] = {picture, listed->owner_colour};
        }
    }
    DrawnModel result = drawn_model(shipped, *document.value, resolved.kept_pieces);
    if (result.model == nullptr)
        return refuse(result.message);
    std::size_t points = 0;
    for (const auto& object : result.model->objects)
        points += object.vertices.size();
    std::cerr << said << "drawn from the pack's model, " << points << " points\n";
    dressed->owner = result.model;
    if (surfaced)
        dressed->faces = std::move(result.faces);
    auto& kept = impl.dressed[result.model.get()];
    if (kept != nullptr)
        impl.retired.push_back(std::move(kept));
    kept = std::move(dressed);
    made = std::move(result.model);
    return made;
}

bool Replacements::dress(
    scene::MeshModel& mesh, std::size_t object, std::span<scene::MeshFace> faces, uint8_t colour_set
) {
    Impl& impl = *impl_;
    const std::lock_guard lock(impl.guard);
    const auto found = impl.dressed.find(mesh.model);
    if (found == impl.dressed.end())
        return false;
    Dressed& dressed = *found->second;
    const auto ours = dressed.owner.lock();
    if (ours == nullptr || ours != mesh.owner.lock())
        return false;
    mesh.from_pack = true;
    if (object >= dressed.faces.size() || impl.profile == nullptr)
        return true;
    const std::vector<DrawnFace>& covered = dressed.faces[object];
    for (scene::MeshFace& face : faces) {
        if (face.primitive >= covered.size())
            continue;
        const DrawnFace& drawn = covered[face.primitive];
        if (drawn.material >= dressed.materials.size())
            continue;
        const Surface& surface = dressed.materials[drawn.material];
        if (surface.picture == nullptr)
            continue;
        face.corners = drawn.corners;
        face.picture = nullptr;
        face.cursor = nullptr;
        face.flags &= ~(scene::face_colored | scene::face_animated | scene::face_team);
        HeldPicture& held = *surface.picture;
        if (!surface.owner_colour) {
            auto indexed =
                std::find_if(held.indexed.begin(), held.indexed.end(), [&](const auto& picture) {
                    return picture->colour_set == colour_set;
                });
            if (indexed == held.indexed.end()) {
                auto written = std::make_unique<IndexedPicture>();
                written->colour_set = colour_set;
                write_indexed_picture(held, *impl.profile, *written);
                held.indexed.push_back(std::move(written));
                indexed = held.indexed.end() - 1;
            }
            face.sequence = {};
            face.colours = &held.picture;
            face.indexed = &(*indexed)->picture;
            continue;
        }
        auto team = std::find_if(held.teams.begin(), held.teams.end(), [&](const auto& pictures) {
            return pictures->colour_set == colour_set;
        });
        if (team == held.teams.end()) {
            auto written = std::make_unique<TeamPictures>();
            written->colour_set = colour_set;
            write_team_pictures(held, *impl.profile, *written);
            held.teams.push_back(std::move(written));
            team = held.teams.end() - 1;
        }
        face.colours = nullptr;
        face.indexed = nullptr;
        face.sequence = (*team)->pictures;
        face.flags |= scene::face_animated | scene::face_team;
    }
    return true;
}

void Replacements::recolour(const GameRenderProfile& profile) {
    Impl& impl = *impl_;
    const std::lock_guard lock(impl.guard);
    impl.profile = &profile;
    for (const auto& held : impl.held) {
        for (const auto& team : held->teams)
            write_team_pictures(*held, profile, *team);
        for (const auto& indexed : held->indexed)
            write_indexed_picture(*held, profile, *indexed);
    }
}

} // namespace oa::present::model_binding
