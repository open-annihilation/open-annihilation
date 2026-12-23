// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Faces sampled from a truecolour replacement or from the palette frame the
// classic model image would show.
#include "oa/present/gpu_world/face_textures.hpp"

#include "oa/present/gpu_world/sun_shadows.hpp"
#include "oa/present/gpu_world/texel.hpp"
#include "oa/present/materials/installed_pack.hpp"
#include "oa/present/palette_tables.hpp"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iterator>
#include <limits>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace oa::present::gpu_world {
namespace {

constexpr int32_t fixed_one = 0x10000;
constexpr int32_t fixed_ceiling = 0xffff;
/// Texels the classic sampler reads from the start of a palette frame.
constexpr uint32_t palette_sampler_window = 0x10000;
constexpr uint8_t opaque = 255;

/// The lookup bound for the picture that is drawing. Null leaves every face
/// on its palette frame and asks nothing.
const materials::Lookup* bound_replacements = nullptr;
// The lookup a unit's replacement model is found in: bound_replacements, or
// the models a picture drawn by the processor reads.
const materials::Lookup* bound_models = nullptr;

/// One corner of a face as the edge walk reads it.
struct Corner {
    int32_t x{};
    int32_t y{};
    /// Texel coordinate, whole texels. The walk keeps it in 16.16.
    int32_t u{};
    int32_t v{};
    FaceTexel colour{};
};

/// One scanline of a face.
struct Row {
    int32_t left{};
    int32_t right{};
    int64_t u_left{};
    int64_t v_left{};
    int64_t u_right{};
    int64_t v_right{};
};

/// Adds two 32-bit values with wrap, as the classic span walk does.
int32_t wrap_add(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) + static_cast<uint32_t>(right));
}

/// Multiplies two 32-bit values with wrap, as the classic span walk does.
int32_t wrap_mul(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) * static_cast<uint32_t>(right));
}

/// The palette entry at `index`, with gamma, opaque.
FaceTexel palette_texel(const Palette& palette, uint8_t index, float gamma) noexcept {
    const PaletteEntry& entry = palette.entries[index];
    return {
        gamma_channel(entry.r, gamma),
        gamma_channel(entry.g, gamma),
        gamma_channel(entry.b, gamma),
        opaque
    };
}

/// Reports whether a lookup picture has the bytes its size names.
bool picture_bytes(const materials::Picture& picture) noexcept {
    if (picture.width == 0 || picture.height == 0)
        return false;
    if (picture.width > (std::numeric_limits<uint64_t>::max() / texel_bytes) / picture.height)
        return false;
    const uint64_t need = static_cast<uint64_t>(picture.width) * picture.height * texel_bytes;
    return picture.pixels.size() == need;
}

/// The texel column or row of a 0-to-1 coordinate on an edge of `edge` texels.
int32_t coordinate_to_texel(float coordinate, uint32_t edge) noexcept {
    if (edge <= 1)
        return 0;
    double clamped = coordinate;
    if (!(clamped > 0.0))
        clamped = 0.0;
    if (clamped > 1.0)
        clamped = 1.0;
    const double scaled = clamped * static_cast<double>(edge - 1);
    if (scaled >= static_cast<double>(INT32_MAX))
        return INT32_MAX;
    return static_cast<int32_t>(std::floor(scaled));
}

/// A truecolour texel, clamped to the picture.
FaceTexel truecolour_texel(const FacePicture& picture, int64_t x, int64_t y) noexcept {
    if (picture.width == 0 || picture.height == 0 || picture.pixels.empty())
        return {};
    if (x < 0)
        x = 0;
    if (y < 0)
        y = 0;
    if (x >= picture.width)
        x = static_cast<int64_t>(picture.width) - 1;
    if (y >= picture.height)
        y = static_cast<int64_t>(picture.height) - 1;
    const uint64_t offset =
        (static_cast<uint64_t>(y) * picture.width + static_cast<uint64_t>(x)) * texel_bytes;
    if (offset + texel_bytes > picture.pixels.size())
        return {};
    const uint8_t* texel = picture.pixels.data() + offset;
    return {texel[0], texel[1], texel[2], texel[3]};
}

/// A palette texel through the classic sampler's window.
///
/// A coordinate past the window, or past the frame, is palette index 0.
FaceTexel palette_sample(
    const scene::FacePicture& frame,
    int64_t u_fixed,
    int64_t v_fixed,
    const Palette& palette,
    float gamma
) noexcept {
    const int32_t u = static_cast<int32_t>(u_fixed);
    const int32_t v = static_cast<int32_t>(v_fixed);
    if (u_fixed != u || v_fixed != v || frame.indices == nullptr)
        return palette_texel(palette, 0, gamma);
    const int32_t offset = wrap_add(u >> 16, wrap_mul(v >> 16, frame.width));
    uint8_t index = 0;
    const auto count = static_cast<uint32_t>(frame.width) * static_cast<uint32_t>(frame.height);
    if (offset >= 0 && static_cast<uint32_t>(offset) < palette_sampler_window &&
        static_cast<uint32_t>(offset) < count)
        index = frame.indices[offset];
    return palette_texel(palette, index, gamma);
}

/// The palette frame a texture shows, or null when that frame cannot be read.
const scene::FacePicture*
palette_frame_of(const MeshTexture& texture, uint8_t team, uint16_t animated_frame) {
    std::size_t index = 0;
    if (texture.kind == TextureKind::team)
        index = team;
    else if (texture.kind == TextureKind::animated)
        index = animated_frame;
    if (index >= texture.frames.size())
        return nullptr;
    const scene::FacePicture& frame = texture.frames[index];
    if (frame.indices == nullptr || frame.width == 0 || frame.height == 0)
        return nullptr;
    return &frame;
}

/// A face picture of one palette frame.
FacePicture from_palette(const scene::FacePicture* frame) {
    FacePicture picture;
    if (frame == nullptr)
        return picture;
    picture.palette_frame = frame;
    picture.width = static_cast<uint32_t>(frame->width);
    picture.height = static_cast<uint32_t>(frame->height);
    return picture;
}

/// Walks one edge from `from` down to `to` into successive rows of one side.
void scan_edge(
    std::vector<Row>& rows,
    std::size_t& cursor,
    bool right,
    const Corner& from,
    const Corner& to,
    int32_t last_row
) {
    if (to.y <= 0 || from.y >= to.y)
        return;
    const int32_t dy = to.y - from.y;
    const int64_t dx = (static_cast<int64_t>(to.x) - from.x) * fixed_one / dy;
    int64_t x = static_cast<int64_t>(from.x) * fixed_one + fixed_ceiling;
    int64_t u = static_cast<int64_t>(from.u) * fixed_one;
    int64_t v = static_cast<int64_t>(from.v) * fixed_one;
    const int64_t du = (static_cast<int64_t>(to.u) - from.u) * fixed_one / dy;
    const int64_t dv = (static_cast<int64_t>(to.v) - from.v) * fixed_one / dy;
    int32_t y = from.y;
    if (y < 0) {
        const int32_t skipped = -y;
        x += static_cast<int64_t>(skipped) * dx;
        u += static_cast<int64_t>(skipped) * du;
        v += static_cast<int64_t>(skipped) * dv;
        y = 0;
    }
    const int32_t end = std::min(to.y, last_row);
    for (; y < end; ++y, ++cursor) {
        if (cursor >= rows.size())
            return;
        Row& row = rows[cursor];
        if (right) {
            row.right = static_cast<int32_t>(x >> 16);
            row.u_right = u;
            row.v_right = v;
        } else {
            row.left = static_cast<int32_t>(x >> 16);
            row.u_left = u;
            row.v_left = v;
        }
        x += dx;
        u += du;
        v += dv;
    }
}

/// Writes one span. A truecolour texel of alpha 0 is left unwritten.
void sample_span(
    UnitFrame& frame,
    int32_t y,
    Row row,
    const FacePicture* picture,
    FaceTexel solid,
    const Palette& palette,
    float gamma
) {
    const int32_t span = row.right - row.left;
    if (span <= 0)
        return;
    const int64_t du = (row.u_right - row.u_left) / span;
    const int64_t dv = (row.v_right - row.v_left) / span;
    if (row.left < 0) {
        row.u_left -= static_cast<int64_t>(row.left) * du;
        row.v_left -= static_cast<int64_t>(row.left) * dv;
        row.left = 0;
    }
    if (row.right > frame.width - 1)
        row.right = frame.width - 1;
    const int32_t count = row.right - row.left;
    if (count <= 0)
        return;
    int64_t u = row.u_left;
    int64_t v = row.v_left;
    uint8_t* pixel =
        frame.pixels.data() + (static_cast<std::size_t>(y) * frame.width + row.left) * texel_bytes;
    for (int32_t i = 0; i < count; ++i) {
        FaceTexel texel = solid;
        if (picture != nullptr && picture->truecolour)
            texel = truecolour_texel(*picture, u >> 16, v >> 16);
        else if (picture != nullptr && picture->palette_frame != nullptr)
            texel = palette_sample(*picture->palette_frame, u, v, palette, gamma);
        if (texel.alpha != 0) {
            pixel[0] = texel.red;
            pixel[1] = texel.green;
            pixel[2] = texel.blue;
            pixel[3] = texel.alpha;
        }
        pixel += texel_bytes;
        u += du;
        v += dv;
    }
}

/// Rasterises one convex face. The last row and the last column stay unfilled.
void raster_face(
    UnitFrame& frame,
    const std::vector<Corner>& corners,
    const FacePicture* picture,
    const Palette& palette,
    float gamma
) {
    if (corners.size() < 3 || frame.width <= 1 || frame.height <= 1)
        return;
    const auto count = static_cast<int32_t>(corners.size());
    int32_t top = corners[0].y;
    int32_t bottom = corners[0].y;
    int32_t top_index = 0;
    int32_t bottom_index = 0;
    int32_t left_x = corners[0].x;
    int32_t right_x = corners[0].x;
    for (int32_t i = 1; i < count; ++i) {
        if (corners[static_cast<std::size_t>(i)].y < top) {
            top = corners[static_cast<std::size_t>(i)].y;
            top_index = i;
        }
        if (bottom < corners[static_cast<std::size_t>(i)].y) {
            bottom = corners[static_cast<std::size_t>(i)].y;
            bottom_index = i;
        }
        left_x = std::min(left_x, corners[static_cast<std::size_t>(i)].x);
        right_x = std::max(right_x, corners[static_cast<std::size_t>(i)].x);
    }
    const int32_t last_row = frame.height - 1;
    if (right_x < 0 || left_x > frame.width - 1 || bottom < 0 || top > last_row)
        return;
    top = std::max(top, 0);
    bottom = std::min(bottom, last_row);
    if (bottom == top)
        return;
    const std::size_t rows_needed =
        static_cast<std::size_t>(bottom - top) * corners.size() + corners.size();
    std::vector<Row> rows(rows_needed);
    std::size_t cursor = 0;
    int32_t i = top_index;
    do {
        const int32_t previous = i - 1 < 0 ? count - 1 : i - 1;
        scan_edge(
            rows,
            cursor,
            false,
            corners[static_cast<std::size_t>(i)],
            corners[static_cast<std::size_t>(previous)],
            last_row
        );
        i = previous;
    } while (i != bottom_index);
    cursor = 0;
    i = top_index;
    do {
        const int32_t next = i + 1 >= count ? 0 : i + 1;
        scan_edge(
            rows,
            cursor,
            true,
            corners[static_cast<std::size_t>(i)],
            corners[static_cast<std::size_t>(next)],
            last_row
        );
        i = next;
    } while (i != bottom_index);
    const FaceTexel solid = corners[0].colour;
    for (int32_t y = top, row = 0; y < bottom; ++y, ++row)
        sample_span(frame, y, rows[static_cast<std::size_t>(row)], picture, solid, palette, gamma);
}

/// Places one mesh corner into the frame.
Corner place_corner(
    const MeshVertex& vertex,
    const formats::objects3d::FixedVector3& point,
    int32_t origin_x,
    int32_t origin_y,
    const FacePicture* picture
) {
    const PixelPoint pixel = pixel_of_model_point(point, 0);
    Corner corner;
    corner.x = pixel.x + origin_x;
    corner.y = pixel.y + origin_y;
    corner.colour = {vertex.red, vertex.green, vertex.blue, vertex.alpha};
    if (picture != nullptr && picture->width > 0 && picture->height > 0) {
        corner.u = coordinate_to_texel(vertex.u, picture->width);
        corner.v = coordinate_to_texel(vertex.v, picture->height);
    }
    return corner;
}

// The next bind keeps face pictures unless Legacy noted otherwise.
// One drawing thread. The bind clears it.
bool keep_drawn_faces = true;

} // namespace

bool replacements_apply(const renderer::Capabilities& capabilities) noexcept {
    return capabilities.programmable_materials;
}

bool models_apply(const renderer::Capabilities& capabilities) noexcept {
    return capabilities.replacement_models;
}

std::unique_ptr<materials::Lookup> enhanced_lookup(const renderer::Capabilities& capabilities) {
    return materials::make_lookup(replacements_apply(capabilities));
}

void sun_shadow_note_faces(bool keep) noexcept {
    keep_drawn_faces = keep;
}

void bind_drawing_replacements(
    const materials::Lookup* lookup, std::string_view played_map
) noexcept {
    const materials::Lookup* bound = lookup;
    // Legacy noted that the faces stay off. The sun below is still read.
    if (!keep_drawn_faces)
        bound = nullptr;
    keep_drawn_faces = true;
    if (bound && (!bound->has_replacements() ||
                  !replacements_apply(renderer::engine_session().claims(renderer::Path::live))))
        bound = nullptr;
    bound_replacements = bound;
    bound_models = bound;
    materials::bind_draw_light(materials::map_light(lookup, played_map));
    materials::bind_card_lookup(bound);
}

const materials::Lookup* bound_model_replacements() noexcept {
    return bound_models;
}

void bind_model_replacements(const materials::Lookup* lookup) noexcept {
    // A picture drawn by the processor takes no face picture, sun or shader
    // of a pack, whatever a card's picture bound before it. A pack that gives
    // only a sun binds no lookup, so the sun is cleared on its own account.
    keep_drawn_faces = true;
    bound_replacements = nullptr;
    materials::bind_draw_light(materials::map_light(nullptr, {}));
    materials::bind_card_lookup(nullptr);
    bound_models = lookup != nullptr && lookup->model_count() != 0 ? lookup : nullptr;
}

const materials::Lookup* bound_drawing_replacements() noexcept {
    return bound_replacements;
}

FacePicture card_face_picture(std::string_view name, bool team, uint16_t animated_frame) {
    const materials::Lookup* lookup = bound_replacements;
    if (lookup == nullptr)
        return {};
    if (team)
        return {};
    if (name.empty())
        return {};
    const materials::ResolvedTexture resolved =
        lookup->texture(name, {}, static_cast<int32_t>(animated_frame));
    if (!resolved.enhanced)
        return {};
    if (resolved.picture.width == 0)
        return {};
    if (resolved.picture.height == 0)
        return {};
    FacePicture picture;
    picture.format = resolved.picture.format;
    picture.width = resolved.picture.width;
    picture.height = resolved.picture.height;
    picture.pixels = resolved.picture.pixels;
    if (resolved.picture.format == materials::PixelFormat::palette8) {
        const uint64_t need =
            static_cast<uint64_t>(resolved.picture.width) * resolved.picture.height;
        if (resolved.picture.pixels.size() != need)
            return {};
        return picture;
    }
    if (!picture_bytes(resolved.picture))
        return {};
    picture.truecolour = true;
    return picture;
}

std::unique_ptr<materials::Lookup> load_installed_replacements(
    const std::filesystem::path& graphics,
    std::string_view playing_id,
    std::vector<std::string>* notes,
    std::span<const std::filesystem::path> carried,
    const std::filesystem::path& shaders,
    std::span<const std::string> off
) {
    return load_installed_replacements(
        renderer::engine_session().claims(renderer::Path::live),
        graphics,
        playing_id,
        notes,
        carried,
        shaders,
        off
    );
}

std::unique_ptr<materials::Lookup> load_installed_replacements(
    const renderer::Capabilities& claims,
    const std::filesystem::path& graphics,
    std::string_view playing_id,
    std::vector<std::string>* notes,
    std::span<const std::filesystem::path> carried,
    const std::filesystem::path& shaders,
    std::span<const std::string> off
) {
    // A picture with programmable materials reads every part of a pack, and
    // so does one that draws the battlefield on the card, for the map's sun.
    // One that leaves the battlefield to the processor reads the models
    // alone, where it claims them.
    const bool models_only =
        !replacements_apply(claims) && !claims.draws_on_card && models_apply(claims);
    if (!models_only && !sun_shadow_reads_pack(replacements_apply(claims), claims.uses_card))
        return nullptr;
    // The mod's packs go first, so at equal priority the player's own win.
    // A pack the player turned off leaves the list here, before any of its
    // files is read; the mod's own are listed apart, so none of them does.
    std::vector<materials::InstalledPack> packs =
        materials::installed_packs({}, playing_id, carried);
    for (materials::InstalledPack& pack : materials::installed_packs(graphics, playing_id))
        if (std::find(off.begin(), off.end(), pack.id) == off.end())
            packs.push_back(std::move(pack));
    if (models_only) {
        std::unique_ptr<materials::Lookup> models = materials::lookup_from_packs(
            std::move(packs), {}, playing_id, notes, materials::PackParts::models
        );
        if (!models || models->model_count() == 0)
            return nullptr;
        return models;
    }
    std::vector<std::filesystem::path> shader_folders;
    std::copy_if(
        carried.begin(),
        carried.end(),
        std::back_inserter(shader_folders),
        materials::shader_package_folder
    );
    if (replacements_apply(claims)) {
        const auto installed = materials::installed_pack_folders({}, shaders);
        shader_folders.insert(shader_folders.end(), installed.begin(), installed.end());
    }
    if (packs.empty() && shader_folders.empty())
        return nullptr;
    std::unique_ptr<materials::Lookup> lookup =
        materials::lookup_from_packs(std::move(packs), shader_folders, playing_id, notes);
    if (!lookup || !lookup->has_replacements())
        return nullptr;
    return lookup;
}

FacePicture face_picture(
    const MeshTexture& texture,
    uint8_t team,
    uint16_t animated_frame,
    bool replacements,
    const materials::Lookup* lookup
) {
    if (replacements && lookup != nullptr && texture.kind != TextureKind::team &&
        !texture.name.empty()) {
        const materials::ResolvedTexture resolved =
            lookup->texture(texture.name, {}, static_cast<int32_t>(animated_frame), -1);
        if (resolved.enhanced && picture_bytes(resolved.picture)) {
            FacePicture picture;
            picture.truecolour = true;
            picture.width = resolved.picture.width;
            picture.height = resolved.picture.height;
            picture.pixels = resolved.picture.pixels;
            return picture;
        }
    }
    return from_palette(palette_frame_of(texture, team, animated_frame));
}

FaceTexel sample_face(
    const FacePicture& picture, float u, float v, const Palette& palette, float gamma
) noexcept {
    if (picture.width == 0 || picture.height == 0)
        return {};
    const int32_t x = coordinate_to_texel(u, picture.width);
    const int32_t y = coordinate_to_texel(v, picture.height);
    if (picture.truecolour)
        return truecolour_texel(picture, x, y);
    if (picture.palette_frame == nullptr)
        return {};
    return palette_sample(
        *picture.palette_frame,
        static_cast<int64_t>(x) << 16,
        static_cast<int64_t>(y) << 16,
        palette,
        gamma
    );
}

UnitFrame draw_unit_frame(
    const ModelMesh& mesh,
    const sim::model_runtime::Instance& instance,
    int32_t width,
    int32_t height,
    int32_t origin_x,
    int32_t origin_y,
    const Palette& palette,
    float gamma,
    uint8_t team,
    uint16_t animated_frame,
    bool replacements,
    const materials::Lookup* lookup
) {
    UnitFrame frame;
    if (width <= 0 || height <= 0 || width > max_unit_frame_edge || height > max_unit_frame_edge)
        return frame;
    if (static_cast<int64_t>(width) * height > max_unit_frame_pixels)
        return frame;
    frame.width = width;
    frame.height = height;
    frame.origin_x = origin_x;
    frame.origin_y = origin_y;
    frame.pixels.assign(
        static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * texel_bytes, 0
    );

    const auto visible = static_cast<uint16_t>(sim::model_runtime::PieceFlag::visible);
    const auto pieces = instance.pieces();
    std::vector<Corner> corners;
    for (std::size_t n = pieces.size(); n != 0; --n) {
        const sim::model_runtime::PieceState& state = pieces[n - 1];
        if ((state.flags & visible) == 0)
            continue;
        if (state.object_index >= mesh.pieces.size())
            continue;
        const MeshPiece& piece = mesh.pieces[state.object_index];
        for (uint32_t p = piece.first_primitive; p < piece.first_primitive + piece.primitive_count;
             ++p) {
            const MeshPrimitive& run = mesh.primitives[p];
            if (run.corner_count < 3)
                continue;
            FacePicture face;
            const FacePicture* sampled = nullptr;
            if ((run.flags & primitive_flag_textured) != 0) {
                if (run.texture >= mesh.textures.size())
                    continue;
                face = face_picture(
                    mesh.textures[run.texture], team, animated_frame, replacements, lookup
                );
                if (!face.truecolour && face.palette_frame == nullptr)
                    continue;
                sampled = &face;
            }
            corners.clear();
            bool placed = true;
            for (uint32_t k = 0; k < run.corner_count; ++k) {
                const uint32_t vertex_index = run.first_vertex + k;
                if (vertex_index >= mesh.vertices.size() ||
                    vertex_index >= mesh.source_vertex.size()) {
                    placed = false;
                    break;
                }
                const uint16_t source = mesh.source_vertex[vertex_index];
                if (source >= state.transformed_vertices.size()) {
                    placed = false;
                    break;
                }
                corners.push_back(place_corner(
                    mesh.vertices[vertex_index],
                    state.transformed_vertices[source],
                    origin_x,
                    origin_y,
                    sampled
                ));
            }
            if (placed)
                raster_face(frame, corners, sampled, palette, gamma);
        }
    }
    return frame;
}

} // namespace oa::present::gpu_world
