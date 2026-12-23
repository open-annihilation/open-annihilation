// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Texture binding, primitive order and display tables for 3DO drawing.
#include "oa/present/model/model_library.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/formats/objects3d/model_order.hpp"
#include "oa/present/colour_vision/colour_vision.hpp"
#include "oa/present/model_binding/replacements.hpp"
#include "oa/present/model_pipeline.hpp"
#include "oa/present/palette_tables.hpp"
#include "oa/present/span_sample.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <functional>
#include <span>
#include <stdexcept>
#include <utility>

namespace oa::present::model {
namespace {

constexpr std::size_t sampler_window = 0x10000;
constexpr std::string_view team_archive_name = "textures/logos.gaf";

/// This game's team rule for the shared texture index: ten frames in the
/// logo archive.
bool team_sequence(void*, std::string_view archive, std::string_view, std::size_t frames) {
    return model_pipeline::fold_texture_name(archive) == team_archive_name && frames == 10;
}

bool readable_frame(const formats::gaf::Frame& frame) noexcept {
    return !frame.compressed && frame.layers.empty() && frame.width != 0 && frame.height != 0 &&
           frame.pixels.size() >= static_cast<std::size_t>(frame.width) * frame.height;
}

/// Returns whether step_texture_animations advances a primitive's cursor.
///
/// @param primitive prepared primitive
/// @return true for an animated texture that is not a team texture
bool steps_cursor(const PreparedPrimitive& primitive) noexcept {
    return (primitive.flags & primitive_animated) != 0 && (primitive.flags & primitive_team) == 0;
}

/// Fills a sequence's pictures from its frames, unless they are filled already.
///
/// @param[in,out] texture the sequence
void fill_pictures(TextureSequence& texture) {
    if (texture.pictures.size() == texture.frames.size())
        return;
    texture.pictures.clear();
    texture.pictures.reserve(texture.frames.size());
    for (const Sprite& frame : texture.frames)
        texture.pictures.push_back(
            {static_cast<const uint8_t*>(frame.data), frame.width, frame.height}
        );
}

/// Returns a prepared primitive as the shared backends read it.
///
/// @param primitive prepared primitive, at the address it keeps
/// @param texture the sequence it is bound to, its pictures filled; null for none
/// @return the face
scene::MeshFace face_of(const PreparedPrimitive& primitive, const TextureSequence* texture) {
    scene::MeshFace face;
    face.primitive = primitive.source_index;
    face.flags = primitive.flags;
    face.color = primitive.color;
    if (primitive.frame != nullptr)
        face.picture = &texture->pictures.front();
    if (primitive.texture != nullptr)
        face.sequence = texture->pictures;
    if (primitive.texture != nullptr && steps_cursor(primitive))
        face.cursor = &primitive.cursor;
    return face;
}

/// Erases the entries at the given model addresses, with the cursors they registered.
///
/// The cursors leave `cursors` before their entries are freed, and the rest
/// keep their registration order.
///
/// @param[in,out] library library whose entries and cursors are pruned
/// @param keys addresses of entries in library.models
void erase_prepared_models(
    ModelLibrary& library, std::span<const formats::objects3d::Model* const> keys
) {
    std::vector<const sim::sprite_animation::Cursor*> dropped;
    for (const auto* key : keys)
        for (const auto& object : library.models.at(key)->objects)
            for (const auto& primitive : object.primitives)
                if (steps_cursor(primitive))
                    dropped.push_back(&primitive.cursor);
    if (!dropped.empty()) {
        // Cursors of separate entries are compared through std::less, which
        // orders every pointer.
        const std::less<const sim::sprite_animation::Cursor*> before;
        std::sort(dropped.begin(), dropped.end(), before);
        std::erase_if(library.cursors, [&](const sim::sprite_animation::Cursor* cursor) {
            return std::binary_search(dropped.begin(), dropped.end(), cursor, before);
        });
    }
    for (const auto* key : keys)
        library.models.erase(key);
}

} // namespace

TextureLibrary load_texture_library(AssetStore& assets) {
    TextureLibrary library;
    const auto paths = assets.list_effective_in_mount_order("textures", ".gaf");
    std::vector<std::pair<std::string, const formats::gaf::Archive*>> order;
    const auto load = [&](const std::string& path) {
        const auto data = assets.read(path);
        // An empty file wins its path and contributes nothing (oamod-standard
        // 4.1): a mod hides an archive's texture GAF with one.
        if (data.bytes.empty())
            return;
        auto parsed = formats::gaf::parse(data.bytes);
        if (!parsed.ok())
            throw std::runtime_error(
                "cannot parse texture archive '" + path + "': " + parsed.error->message
            );
        library.archives.push_back(
            std::make_unique<formats::gaf::Archive>(std::move(*parsed.archive))
        );
        order.emplace_back(path, library.archives.back().get());
    };
    for (const auto& path : paths)
        if (model_pipeline::fold_texture_name(path) != team_archive_name)
            load(path);
    for (const auto& path : paths)
        if (model_pipeline::fold_texture_name(path) == team_archive_name)
            load(path);
    std::size_t bytes = 0;
    for (const auto& archive : library.archives)
        for (const auto& sequence : archive->sequences)
            for (const auto& frame : sequence.frames)
                if (readable_frame(frame))
                    bytes += static_cast<std::size_t>(frame.width) * frame.height;
    library.pixels.assign(bytes + sampler_window, 0);
    std::vector<model_pipeline::TextureArchiveInput> inputs;
    inputs.reserve(order.size());
    for (const auto& [path, archive] : order)
        inputs.push_back({path, archive});
    present::GameRenderProfile profile{};
    profile.team_sequence = &team_sequence;
    const model_pipeline::TextureIndex index = model_pipeline::build_texture_index(inputs, profile);
    std::size_t cursor = 0;
    for (const model_pipeline::TextureSequenceRef& ref : index.sequences) {
        if (!ref.first)
            continue;
        const formats::gaf::Sequence& sequence = *ref.sequence;
        TextureSequence entry;
        entry.sequence = &sequence;
        entry.team_archive = ref.team;
        for (const auto& frame : sequence.frames) {
            Sprite sprite{};
            if (readable_frame(frame)) {
                const std::size_t size = static_cast<std::size_t>(frame.width) * frame.height;
                std::memcpy(library.pixels.data() + cursor, frame.pixels.data(), size);
                sprite.width = frame.width;
                sprite.height = frame.height;
                sprite.origin_x = frame.origin_x;
                sprite.origin_y = frame.origin_y;
                sprite.key = frame.transparency_index;
                sprite.encoding = OA_SPRITE_RAW;
                sprite.data = library.pixels.data() + cursor;
                cursor += size;
            }
            entry.frames.push_back(sprite);
        }
        library.sequences.emplace(
            model_pipeline::fold_texture_name(sequence.name), std::move(entry)
        );
    }
    return library;
}

void recolour_team_textures(TextureLibrary& library, std::span<const uint8_t> palette) {
    namespace vision = oa::present::colour_vision;
    const bool paint = vision::active_mode() != vision::Mode::off &&
                       palette.size() >= static_cast<std::size_t>(vision::kPaletteColours) * 4U;
    // Off, and never recoloured: the arena is already the loaded indices.
    if (!paint && !library.team_colours_applied)
        return;
    const uint8_t* const arena = library.pixels.data();
    const std::size_t arena_bytes = library.pixels.size();
    std::vector<vision::RawSequence> reading;

    struct ArenaFrame {
        uint8_t* pixels{};
        std::size_t count{};
        int key{-1};
        bool ready{};
    };

    std::vector<std::array<ArenaFrame, vision::kPlayerCount>> arenas;
    for (auto& [folded_name, sequence] : library.sequences) {
        (void)folded_name;
        if (!sequence.team_archive || sequence.sequence == nullptr)
            continue;
        const formats::gaf::Sequence& source = *sequence.sequence;
        if (source.frames.size() != sequence.frames.size() ||
            source.frames.size() != static_cast<std::size_t>(vision::kPlayerCount))
            continue;
        vision::RawSequence raw;
        std::array<ArenaFrame, vision::kPlayerCount> copied{};
        bool any = false;
        for (int player = 0; player < vision::kPlayerCount; ++player) {
            const formats::gaf::Frame& frame = source.frames[static_cast<std::size_t>(player)];
            Sprite& sprite = sequence.frames[static_cast<std::size_t>(player)];
            if (!readable_frame(frame) || sprite.data == nullptr || arena == nullptr)
                continue;
            const auto count = static_cast<std::size_t>(frame.width) * frame.height;
            auto* data = static_cast<uint8_t*>(sprite.data);
            const auto begin = reinterpret_cast<uintptr_t>(arena);
            const auto at = reinterpret_cast<uintptr_t>(data);
            if (at < begin || at - begin > arena_bytes || arena_bytes - (at - begin) < count)
                continue;
            std::memcpy(data, frame.pixels.data(), count);
            raw.frames[static_cast<std::size_t>(player)] = {
                frame.pixels.data(), count, static_cast<int>(frame.transparency_index)
            };
            copied[static_cast<std::size_t>(player)] = {
                data, count, frame.transparency_index, true
            };
            any = true;
        }
        if (!any)
            continue;
        reading.push_back(raw);
        arenas.push_back(copied);
    }
    if (!paint) {
        library.team_colours_applied = false;
        return;
    }
    const vision::TeamMaps maps = vision::team_maps(vision::active_mode(), palette, reading);
    if (!reading.empty())
        vision::remember_team_maps(maps);
    for (const auto& frames : arenas) {
        for (int player = 0; player < vision::kPlayerCount; ++player) {
            const ArenaFrame& frame = frames[static_cast<std::size_t>(player)];
            if (!frame.ready)
                continue;
            vision::remap_indices(
                std::span<uint8_t>(frame.pixels, frame.count),
                maps[static_cast<std::size_t>(player)],
                frame.key
            );
        }
    }
    library.team_colours_applied = true;
}

std::array<std::vector<uint8_t>, 10> team_ramps(
    const TextureLibrary& library, std::span<const uint8_t> palette, const ModelPolicy& policy
) {
    namespace vision = oa::present::colour_vision;
    static_assert(vision::kPlayerCount == 10);
    std::vector<vision::RawSequence> originals;
    for (const auto& [folded_name, texture] : library.sequences) {
        (void)folded_name;
        if (!texture.team_archive || texture.sequence == nullptr ||
            texture.sequence->frames.size() != static_cast<std::size_t>(vision::kPlayerCount))
            continue;
        vision::RawSequence& raw = originals.emplace_back();
        for (std::size_t team = 0; team < raw.frames.size(); ++team)
            if (const auto& frame = texture.sequence->frames[team]; readable_frame(frame))
                raw.frames[team] = {
                    frame.pixels.data(),
                    static_cast<std::size_t>(frame.width) * frame.height,
                    frame.transparency_index
                };
    }
    const auto shades = vision::team_shades(originals);
    const vision::TeamMaps& maps = vision::team_map_tables();
    const bool known = palette.size() >= static_cast<std::size_t>(vision::kPaletteColours) * 4U;
    const auto bright = [&](uint8_t index) {
        const uint8_t* entry = palette.data() + std::size_t{index} * 4U;
        return known ? model_binding::brightness(entry[0], entry[1], entry[2]) : uint8_t{0};
    };
    std::array<std::vector<uint8_t>, 10> ramps;
    for (std::size_t team = 0; team < ramps.size(); ++team) {
        std::vector<uint8_t>& ramp = ramps[team];
        for (const uint8_t shade : shades[team]) {
            const uint8_t shown = library.team_colours_applied ? maps[team][shade] : shade;
            if (shown != policy.texture_key && shown != policy.image_key &&
                std::find(ramp.begin(), ramp.end(), shown) == ramp.end())
                ramp.push_back(shown);
        }
        std::sort(ramp.begin(), ramp.end(), [&](uint8_t left, uint8_t right) {
            return std::pair{bright(left), left} < std::pair{bright(right), right};
        });
    }
    return ramps;
}

void sort_object_primitives(
    const formats::objects3d::Object& object, std::vector<uint32_t>& order
) {
    const auto count = static_cast<uint32_t>(object.primitives.size());
    order.resize(count);
    for (uint32_t i = 0; i < count; ++i)
        order[i] = i;
    std::vector<int32_t> heights(count);
    for (uint32_t i = 0; i < count; ++i)
        heights[i] =
            formats::objects3d::mean_vertex_y(object.vertices, object.primitives[i].vertex_indices);
    model_pipeline::sort_piece_faces(
        heights, object.selection_primitive, [&](uint32_t a, uint32_t b) {
            std::swap(order[a], order[b]);
        }
    );
}

const PreparedModel& prepare_model(
    ModelLibrary& library, const std::shared_ptr<const formats::objects3d::Model>& handle
) {
    if (!handle)
        throw std::invalid_argument("prepare_model needs a model handle");
    const formats::objects3d::Model& model = *handle;
    if (const auto found = library.models.find(&model); found != library.models.end()) {
        // While the entry's owner lives, the object at this address is still
        // the model it was prepared for, whichever handle reached it. Only an
        // expired owner marks an entry a freed model left at this address.
        if (!found->second->owner.expired())
            return *found->second;
        const formats::objects3d::Model* const stale[] = {&model};
        erase_prepared_models(library, stale);
    }
    auto prepared = std::make_unique<PreparedModel>();
    prepared->model = &model;
    prepared->owner = handle;
    prepared->objects.resize(model.objects.size());
    std::vector<uint32_t> order;
    for (std::size_t oi = 0; oi < model.objects.size(); ++oi) {
        const auto& object = model.objects[oi];
        auto& out = prepared->objects[oi];
        out.skips_first = object.selection_primitive != -1 && !object.primitives.empty();
        sort_object_primitives(object, order);
        out.primitives.resize(order.size());
        out.faces.reserve(order.size());
        for (std::size_t pi = 0; pi < order.size(); ++pi) {
            const auto& source = object.primitives[order[pi]];
            auto& primitive = out.primitives[pi];
            primitive.source_index = order[pi];
            primitive.flags = static_cast<uint32_t>(source.is_colored);
            primitive.color = static_cast<uint8_t>(source.color_index);
            if (source.texture_name.empty()) {
                out.faces.push_back(face_of(primitive, nullptr));
                continue;
            }
            primitive.flags &= ~primitive_team;
            const auto match = library.textures.sequences.find(
                model_pipeline::fold_texture_name(source.texture_name)
            );
            if (match == library.textures.sequences.end()) {
                primitive.flags |= primitive_colored;
                primitive.color = missing_texture_color;
                out.faces.push_back(face_of(primitive, nullptr));
                continue;
            }
            TextureSequence& texture = match->second;
            fill_pictures(texture);
            if (texture.team_archive)
                primitive.flags |= primitive_team;
            const model_pipeline::TextureBinding binding = model_pipeline::classify_texture_binding(
                texture.sequence->frames.size(), texture.team_archive
            );
            if (binding == model_pipeline::TextureBinding::single ||
                binding == model_pipeline::TextureBinding::empty) {
                primitive.flags &= ~primitive_animated;
                primitive.frame = texture.frames.empty() ? nullptr : &texture.frames.front();
            } else {
                primitive.texture = &texture;
                sim::sprite_animation::initialize(primitive.cursor, texture.sequence, 0);
                primitive.flags |= primitive_animated;
            }
            out.faces.push_back(face_of(primitive, &texture));
        }
    }
    prepared->mesh_objects.reserve(prepared->objects.size());
    for (const PreparedObject& object : prepared->objects)
        prepared->mesh_objects.push_back(mesh_object(object));
    prepared->mesh = {&model, handle, prepared->mesh_objects};
    // A model an installed pack gives takes the pack's own pictures on the
    // faces the shared backends read.
    if (library.replacements != nullptr)
        for (std::size_t oi = 0; oi < prepared->objects.size(); ++oi)
            if (!library.replacements->dress(prepared->mesh, oi, prepared->objects[oi].faces, 0))
                break;
    auto& stored = *library.models.emplace(&model, std::move(prepared)).first->second;
    for (auto& object : stored.objects)
        for (auto& primitive : object.primitives)
            if (steps_cursor(primitive))
                library.cursors.push_back(&primitive.cursor);
    return stored;
}

const PreparedModel*
find_prepared_model(const ModelLibrary& library, const formats::objects3d::Model& model) noexcept {
    const auto found = library.models.find(&model);
    // A live owner at this address is the caller's model: two live models
    // cannot share an address.
    if (found == library.models.end() || found->second->owner.expired())
        return nullptr;
    return found->second.get();
}

std::size_t release_expired_models(ModelLibrary& library) {
    std::vector<const formats::objects3d::Model*> expired;
    for (const auto& [key, prepared] : library.models)
        if (prepared->owner.expired())
            expired.push_back(key);
    erase_prepared_models(library, expired);
    return expired.size();
}

const Sprite* primitive_texture(
    const PreparedPrimitive& primitive, bool first_frame, uint8_t team_color
) noexcept {
    const Sprite* sprite = nullptr;
    if ((primitive.flags & primitive_animated) == 0) {
        sprite = primitive.frame;
    } else {
        uint32_t index = 0;
        if ((primitive.flags & primitive_team) != 0) {
            index = team_color;
        } else if (!first_frame) {
            if (primitive.cursor.sequence == nullptr)
                return nullptr;
            index = primitive.cursor.frame_index;
        }
        if (primitive.texture == nullptr || index >= primitive.texture->frames.size())
            return nullptr;
        sprite = &primitive.texture->frames[index];
    }
    return sprite != nullptr && sprite->data != nullptr ? sprite : nullptr;
}

void step_texture_animations(ModelLibrary& library) noexcept {
    model_pipeline::step_cursors_last_first(library.cursors.size(), [&](std::size_t place) {
        (void)sim::sprite_animation::tick(*library.cursors[place]);
    });
}

void build_model_display(ModelDisplay& display, const Palette& palette) {
    display.palette = palette;
    display.alpha.assign(present::alpha_table_size, 0);
    display.shade.assign(present::shade_table_size, 0);
    display.blue.assign(present::blue_table_size, 0);
    display.context.palette = palette;
    display.context.alpha_table = display.alpha.data();
    display.context.shade_table = display.shade.data();
    display.context.blue_table = display.blue.data();
    // The flags select the tables to build; the vectors own them.
    display.context.flags = present::display_flag_alpha_table | present::display_flag_shade_table |
                            present::display_flag_blue_table;
    present::build_alpha_table(display.context, palette);
    present::build_shade_table(display.context, palette);
    present::build_blue_table(display.context, palette);
}

DisplayScope enter_display(ModelDisplay* display) noexcept {
    DisplayScope scope{};
    scope.previous = present::display_context();
    const auto* current = scope.previous;
    const bool complete = current != nullptr && current->alpha_table != nullptr &&
                          current->shade_table != nullptr && current->blue_table != nullptr &&
                          (current->flags & present::display_flag_alpha_table) != 0;
    if (!complete && display != nullptr) {
        present::bind_display(&display->context);
        scope.bound = true;
    }
    return scope;
}

void leave_display(const DisplayScope& scope) noexcept {
    if (scope.bound)
        present::bind_display(scope.previous);
}

} // namespace oa::present::model
