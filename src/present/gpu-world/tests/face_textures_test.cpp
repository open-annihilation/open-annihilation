// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A unit's faces sampled from a truecolour picture of any size in place of a
// palette frame. The owner's team colour still selects a team texture's
// frame. The classic model image does not read the replacement.

#include "oa/present/card_model.hpp"
#include "oa/present/gpu_world/sun_shadows.hpp"

#include "oa/app/package_install.hpp"
#include "oa/app/package_install/oagfx.hpp"
#include "oa/app/package_install/prompts.hpp"
#include "oa/base/sha256.hpp"
#include "oa/formats/gltf.hpp"
#include "oa/formats/graphics_pack.hpp"
#include "oa/formats/zip.hpp"
#include "oa/present/display.hpp"
#include "oa/present/materials.hpp"
#include "oa/present/materials/installed_pack.hpp"
#include "oa/present/model/model_draw.hpp"
#include "oa/present/model/model_library.hpp"
#include "oa/present/model_binding.hpp"
#include "oa/present/renderer.hpp"
#include "oa/present/shader_packs/unit_shading.hpp"
#include "oa/sim/model_runtime/instance.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using namespace oa::present::gpu_world;
namespace draw = oa::present::model;
namespace materials = oa::present::materials;
namespace renderer = oa::present::renderer;

using oa::Sprite;
using oa::formats::objects3d::Model;
using oa::formats::objects3d::Object;
using oa::formats::objects3d::Primitive;
using oa::sim::model_runtime::Instance;

constexpr int32_t unit = 0x10000;
constexpr uint32_t sampler_window = 0x10000;
constexpr uint8_t team_colour = 4;
constexpr float gamma = 1.0F;

// The team-4 frame of the unit with its body replaced, packed red, green,
// blue, alpha, row by row. A mismatch prints the frame between the markers.
constexpr std::string_view stored_team_four_frame =
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000b41046ffb41046ffb41046ffb41046ffc0104effc0104eff"
    "c0104effc0104effcc1056ffcc1056ffcc1056ffcc1056ffd8105effd8105eff"
    "d8105effd8105eff000000000000000000000000000000000000000000000000"
    "0000000000000000242424ff242424ff242424ff252525ff252525ff252525ff"
    "262626ff262626ff00000000000000000000000000000000b41046ffb41046ff"
    "b41046ffb41046ffc0104effc0104effc0104effc0104effcc1056ffcc1056ff"
    "cc1056ffcc1056ffd8105effd8105effd8105effd8105eff0000000000000000"
    "000000000000000000000000000000000000000000000000242424ff242424ff"
    "242424ff252525ff252525ff252525ff262626ff262626ff0000000000000000"
    "0000000000000000b41046ffb41046ffb41046ffb41046ffc0104effc0104eff"
    "c0104effc0104effcc1056ffcc1056ffcc1056ffcc1056ffd8105effd8105eff"
    "d8105effd8105eff000000000000000000000000000000000000000000000000"
    "0000000000000000242424ff242424ff242424ff252525ff252525ff252525ff"
    "262626ff262626ff00000000000000000000000000000000b41046ffb41046ff"
    "b41046ffb41046ffc0104effc0104effc0104effc0104effcc1056ffcc1056ff"
    "cc1056ffcc1056ffd8105effd8105effd8105effd8105eff0000000000000000"
    "000000000000000000000000000000000000000000000000252525ff252525ff"
    "252525ff262626ff262626ff262626ff272727ff272727ff0000000000000000"
    "0000000000000000b41046ffb41046ffb41046ffb41046ffc0104effc0104eff"
    "c0104effc0104effcc1056ffcc1056ffcc1056ffcc1056ffd8105effd8105eff"
    "d8105effd8105eff000000000000000000000000000000000000000000000000"
    "0000000000000000252525ff252525ff252525ff262626ff262626ff262626ff"
    "272727ff272727ff00000000000000000000000000000000b41046ffb41046ff"
    "b41046ffb41046ffc0104effc0104effc0104effc0104effcc1056ffcc1056ff"
    "cc1056ffcc1056ffd8105effd8105effd8105effd8105eff0000000000000000"
    "000000000000000000000000000000000000000000000000252525ff252525ff"
    "252525ff262626ff262626ff262626ff272727ff272727ff0000000000000000"
    "0000000000000000b41046ffb41046ffb41046ffb41046ffc0104effc0104eff"
    "c0104effc0104effcc1056ffcc1056ffcc1056ffcc1056ffd8105effd8105eff"
    "d8105effd8105eff000000000000000000000000000000000000000000000000"
    "0000000000000000262626ff262626ff262626ff272727ff272727ff272727ff"
    "282828ff282828ff00000000000000000000000000000000b41046ffb41046ff"
    "b41046ffb41046ffc0104effc0104effc0104effc0104effcc1056ffcc1056ff"
    "cc1056ffcc1056ffd8105effd8105effd8105effd8105eff0000000000000000"
    "000000000000000000000000000000000000000000000000262626ff262626ff"
    "262626ff272727ff272727ff272727ff282828ff282828ff0000000000000000"
    "0000000000000000b43846ffb43846ffb43846ffb43846ffc0384effc0384eff"
    "c0384effc0384effcc3856ffcc3856ffcc3856ffcc3856ffd8385effd8385eff"
    "d8385effd8385eff000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000000000000000b43846ffb43846ff"
    "b43846ffb43846ffc0384effc0384effc0384effc0384effcc3856ffcc3856ff"
    "cc3856ffcc3856ffd8385effd8385effd8385effd8385eff0000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000b43846ffb43846ffb43846ffb43846ffc0384effc0384eff"
    "c0384effc0384effcc3856ffcc3856ffcc3856ffcc3856ffd8385effd8385eff"
    "d8385effd8385eff000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000000000000000b43846ffb43846ff"
    "b43846ffb43846ffc0384effc0384effc0384effc0384effcc3856ffcc3856ff"
    "cc3856ffcc3856ffd8385effd8385effd8385effd8385eff0000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000b43846ffb43846ffb43846ffb43846ffc0384effc0384eff"
    "c0384effc0384effcc3856ffcc3856ffcc3856ffcc3856ffd8385effd8385eff"
    "d8385effd8385eff000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000000000000000b43846ffb43846ff"
    "b43846ffb43846ffc0384effc0384effc0384effc0384effcc3856ffcc3856ff"
    "cc3856ffcc3856ffd8385effd8385effd8385effd8385eff0000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000b43846ffb43846ffb43846ffb43846ffc0384effc0384eff"
    "c0384effc0384effcc3856ffcc3856ffcc3856ffcc3856ffd8385effd8385eff"
    "d8385effd8385eff000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000000000000000b43846ffb43846ff"
    "b43846ffb43846ffc0384effc0384effc0384effc0384effcc3856ffcc3856ff"
    "cc3856ffcc3856ffd8385effd8385effd8385effd8385eff0000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000000000000000000000000000000000000";

/// Counts one stand-in picture's claims.
struct Probe {
    renderer::Capabilities capabilities{};
};

/// @return the probe's claims
renderer::Capabilities probe_capabilities(void* context) {
    return static_cast<Probe*>(context)->capabilities;
}

/// @return true
bool probe_create(void* /*context*/, renderer::View) {
    return true;
}

/// @return hooks whose claims are `probe`'s
renderer::Hooks probe_hooks(Probe& probe) {
    renderer::Hooks hooks;
    hooks.context = &probe;
    hooks.capabilities = probe_capabilities;
    hooks.create_resources = probe_create;
    return hooks;
}

/// A gray palette: entry `i` is (i, i, i).
oa::Palette gray_palette() {
    oa::Palette palette{};
    for (int i = 0; i < OA_PALETTE_COLORS; ++i) {
        const auto channel = static_cast<uint8_t>(i);
        palette.entries[i] = {channel, channel, channel, 0};
    }
    return palette;
}

/// One primitive of a synthetic model.
Primitive primitive(std::vector<uint16_t> indices, std::string texture) {
    Primitive face;
    face.vertex_indices = std::move(indices);
    face.texture_name = std::move(texture);
    return face;
}

/// The classic model image of one team colour, palette indices.
struct ClassicImage {
    int32_t width{};
    int32_t height{};
    int32_t origin_x{};
    int32_t origin_y{};
    std::vector<uint8_t> pixels{};
};

/// Draws the classic model image. The display is already bound.
ClassicImage classic_image(Instance& instance, const draw::PreparedModel& prepared, uint8_t team) {
    oa::Unit record{};
    draw::ModelRenderer drawer;
    drawer.team_colors[0] = team;
    draw::ModelState state;
    const draw::ModelRef ref{&instance, &prepared, &state, &record, nullptr};
    ClassicImage image;
    if (!draw::prepare_model_image(drawer, ref, false, draw::pass_all_pieces))
        return image;
    const Sprite& sprite = state.image.sprite;
    image.width = sprite.width;
    image.height = sprite.height;
    image.origin_x = sprite.origin_x;
    image.origin_y = sprite.origin_y;
    const auto* data = static_cast<const uint8_t*>(sprite.data);
    const std::size_t size = static_cast<std::size_t>(sprite.width) * sprite.height;
    if (data != nullptr)
        image.pixels.assign(data, data + size);
    return image;
}

/// A texture library of raw frames. Texel (x, y) of frame `n` is
/// 0x20 + x + y + n, so index 0 and the model image's key are never used.
/// Each frame is padded by the classic sampler's window.
struct TextureFixture {
    std::vector<std::unique_ptr<oa::formats::gaf::Sequence>> sequences;
    std::vector<std::unique_ptr<std::vector<uint8_t>>> texels;
    draw::TextureLibrary library;

    /// Adds one sequence and keeps its pixels alive.
    void add(const std::string& name, int frames, uint16_t width, uint16_t height, bool team) {
        auto sequence = std::make_unique<oa::formats::gaf::Sequence>();
        sequence->name = name;
        draw::TextureSequence entry;
        for (int frame = 0; frame < frames; ++frame) {
            oa::formats::gaf::Frame gaf_frame;
            gaf_frame.width = width;
            gaf_frame.height = height;
            gaf_frame.duration = 1;
            sequence->frames.push_back(gaf_frame);
            auto pixels = std::make_unique<std::vector<uint8_t>>(
                sampler_window + static_cast<std::size_t>(width) * height, 0
            );
            for (int y = 0; y < height; ++y) {
                for (int x = 0; x < width; ++x) {
                    (*pixels)[static_cast<std::size_t>(y * width + x)] =
                        static_cast<uint8_t>(0x20 + x + y + frame);
                }
            }
            Sprite sprite{};
            sprite.width = width;
            sprite.height = height;
            sprite.data = pixels->data();
            entry.frames.push_back(sprite);
            texels.push_back(std::move(pixels));
        }
        entry.sequence = sequence.get();
        entry.team_archive = team;
        library.sequences.emplace(name, std::move(entry));
        sequences.push_back(std::move(sequence));
    }

    TextureFixture() {
        add("plain", 1, 16, 16, false);
        add("blink", 3, 8, 8, false);
        add("logo", 10, 4, 4, true);
    }
};

/// A flat unit: a 16x16 body and, eight pixels to its right, an 8x8 logo.
/// The corners land on those screen pixels at rest.
std::shared_ptr<Model> unit_model() {
    auto model = std::make_shared<Model>();
    Object object;
    const uint16_t order[4] = {0, 3, 2, 1};
    const std::array<std::array<int32_t, 2>, 4> body{{{{0, 0}}, {{16, 0}}, {{16, 16}}, {{0, 16}}}};
    const std::array<std::array<int32_t, 2>, 4> logo{{{{24, 0}}, {{32, 0}}, {{32, 8}}, {{24, 8}}}};
    object.vertices.resize(8);
    for (std::size_t k = 0; k < 4; ++k) {
        object.vertices[order[k]] = {-body[k][0] * unit, 0, body[k][1] * unit};
        object.vertices[4 + order[k]] = {-logo[k][0] * unit, 0, logo[k][1] * unit};
    }
    object.primitives.push_back(primitive({0, 3, 2, 1}, "Plain"));
    object.primitives.push_back(primitive({4, 7, 6, 5}, "logo"));
    model->objects.push_back(std::move(object));
    return model;
}

/// A model, its posed instance and its prepared primitives.
struct Scene {
    std::shared_ptr<const Model> model;
    Instance instance;
    draw::ModelLibrary library;
    const draw::PreparedModel* prepared{};
    draw::ModelDisplay display;
    oa::Palette palette = gray_palette();

    explicit Scene(std::shared_ptr<Model> shape, draw::TextureLibrary textures)
        : model(std::move(shape)), instance(oa::sim::model_runtime::make_instance(model)) {
        library.textures = std::move(textures);
        instance.rebuild_transforms();
        prepared = &draw::prepare_model(library, model);
        draw::build_model_display(display, palette);
        oa::present::bind_display(&display.context);
    }

    ~Scene() { oa::present::bind_display(nullptr); }

    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;

    /// @return the mesh, or a mesh whose build failed
    ModelMesh mesh() const {
        ModelMesh built;
        const MeshBuildError error =
            build_model_mesh(*model, prepared->mesh, palette, gamma, built);
        OA_CHECK(error.message == nullptr);
        return built;
    }
};

/// Packs one solid truecolour picture.
std::vector<uint8_t> solid_picture(uint32_t width, uint32_t height, FaceTexel texel) {
    std::vector<uint8_t> pixels(static_cast<std::size_t>(width) * height * texel_bytes);
    for (std::size_t i = 0; i < pixels.size(); i += texel_bytes) {
        pixels[i] = texel.red;
        pixels[i + 1] = texel.green;
        pixels[i + 2] = texel.blue;
        pixels[i + 3] = texel.alpha;
    }
    return pixels;
}

/// A 5x3 picture whose texels are chromatic, so none is a gray palette entry.
std::vector<uint8_t> body_picture() {
    constexpr uint32_t width = 5;
    constexpr uint32_t height = 3;
    std::vector<uint8_t> pixels(width * height * texel_bytes);
    for (uint32_t y = 0; y < height; ++y) {
        for (uint32_t x = 0; x < width; ++x) {
            uint8_t* texel = pixels.data() + (y * width + x) * texel_bytes;
            texel[0] = static_cast<uint8_t>(180 + x * 12);
            texel[1] = static_cast<uint8_t>(16 + y * 40);
            texel[2] = static_cast<uint8_t>(70 + x * 8);
            texel[3] = 255;
        }
    }
    return pixels;
}

/// @return true when `texel` is one of `picture`'s texels
bool picture_holds(const std::vector<uint8_t>& picture, const uint8_t* texel) {
    for (std::size_t i = 0; i + texel_bytes <= picture.size(); i += texel_bytes) {
        if (picture[i] == texel[0] && picture[i + 1] == texel[1] && picture[i + 2] == texel[2] &&
            picture[i + 3] == texel[3])
            return true;
    }
    return false;
}

/// Lowercase hex of `bytes`.
std::string hex_of(const std::vector<uint8_t>& bytes) {
    static constexpr char digits[] = "0123456789abcdef";
    std::string hex(bytes.size() * 2, '0');
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        hex[2 * i] = digits[bytes[i] >> 4];
        hex[2 * i + 1] = digits[bytes[i] & 0xf];
    }
    return hex;
}

/// Decodes a continuous hex string. Empty on a bad digit or an odd length.
std::vector<uint8_t> from_hex(std::string_view hex) {
    std::vector<uint8_t> bytes;
    if (hex.size() % 2 != 0)
        return bytes;
    bytes.reserve(hex.size() / 2);
    auto nibble = [](char c) -> int {
        if (c >= '0' && c <= '9')
            return c - '0';
        if (c >= 'a' && c <= 'f')
            return c - 'a' + 10;
        return -1;
    };
    for (std::size_t i = 0; i < hex.size(); i += 2) {
        const int high = nibble(hex[i]);
        const int low = nibble(hex[i + 1]);
        if (high < 0 || low < 0)
            return {};
        bytes.push_back(static_cast<uint8_t>((high << 4) | low));
    }
    return bytes;
}

/// Draws one team into the classic image's frame.
UnitFrame draw_team(
    const ModelMesh& mesh,
    const Instance& instance,
    const ClassicImage& classic,
    uint8_t team,
    bool replacements,
    const materials::Lookup* lookup
) {
    return draw_unit_frame(
        mesh,
        instance,
        classic.width,
        classic.height,
        classic.origin_x,
        classic.origin_y,
        gray_palette(),
        gamma,
        team,
        0,
        replacements,
        lookup
    );
}

/// @return true when every classic index agrees with the frame: the key is
/// transparent, and any other index is that gray palette entry, opaque
bool matches_palette(const ClassicImage& classic, const UnitFrame& frame) {
    if (frame.width != classic.width || frame.height != classic.height)
        return false;
    if (frame.pixels.size() != classic.pixels.size() * texel_bytes)
        return false;
    for (std::size_t i = 0; i < classic.pixels.size(); ++i) {
        const uint8_t index = classic.pixels[i];
        const uint8_t* texel = frame.pixels.data() + i * texel_bytes;
        if (index == draw::image_key) {
            if (texel[3] != 0)
                return false;
        } else if (texel[0] != index || texel[1] != index || texel[2] != index || texel[3] != 255) {
            return false;
        }
    }
    return true;
}

/// Prints the first palette mismatches.
void show_palette_mismatches(const ClassicImage& classic, const UnitFrame& frame) {
    std::fprintf(
        stderr,
        "palette frame %d x %d origin %d %d, drawn %d x %d\n",
        classic.width,
        classic.height,
        classic.origin_x,
        classic.origin_y,
        frame.width,
        frame.height
    );
    if (frame.pixels.size() != classic.pixels.size() * texel_bytes)
        return;
    int shown = 0;
    for (std::size_t i = 0; i < classic.pixels.size() && shown < 8; ++i) {
        const uint8_t index = classic.pixels[i];
        const uint8_t* texel = frame.pixels.data() + i * texel_bytes;
        const bool key = index == draw::image_key;
        const bool agree =
            key ? texel[3] == 0
                : texel[0] == index && texel[1] == index && texel[2] == index && texel[3] == 255;
        if (agree)
            continue;
        std::fprintf(
            stderr,
            "pixel %zu classic %u frame %u %u %u %u\n",
            i,
            index,
            texel[0],
            texel[1],
            texel[2],
            texel[3]
        );
        ++shown;
    }
}

/// The mesh texture of `name`, or null.
const MeshTexture* texture_named(const ModelMesh& mesh, const std::string& name) {
    for (const MeshTexture& texture : mesh.textures)
        if (texture.name == name)
            return &texture;
    return nullptr;
}

/// A face picture's truecolour bytes equal `pixels`.
bool picture_is(const FacePicture& picture, const std::vector<uint8_t>& pixels) {
    return picture.truecolour && picture.pixels.size() == pixels.size() &&
           std::equal(picture.pixels.begin(), picture.pixels.end(), pixels.begin());
}

/// Sampling at the corners and the middle of pictures of several sizes.
void check_sampling() {
    const oa::Palette palette = gray_palette();
    const std::vector<uint8_t> small = body_picture();
    FacePicture picture;
    picture.truecolour = true;
    picture.width = 5;
    picture.height = 3;
    picture.pixels = small;

    const FaceTexel origin = sample_face(picture, 0.0F, 0.0F, palette, gamma);
    OA_CHECK(origin.red == 180 && origin.green == 16 && origin.blue == 70 && origin.alpha == 255);
    const FaceTexel end = sample_face(picture, 1.0F, 1.0F, palette, gamma);
    OA_CHECK(end.red == 228 && end.green == 96 && end.blue == 102 && end.alpha == 255);
    // floor(0.5 * 4) = 2 and floor(0.5 * 2) = 1.
    const FaceTexel middle = sample_face(picture, 0.5F, 0.5F, palette, gamma);
    OA_CHECK(middle.red == 204 && middle.green == 56 && middle.blue == 86 && middle.alpha == 255);
    const FaceTexel clamped = sample_face(picture, 2.0F, -1.0F, palette, gamma);
    OA_CHECK(
        clamped.red == 228 && clamped.green == 16 && clamped.blue == 102 && clamped.alpha == 255
    );
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const FaceTexel not_a_number = sample_face(picture, nan, 0.0F, palette, gamma);
    OA_CHECK(not_a_number.red == origin.red && not_a_number.green == origin.green);

    std::vector<uint8_t> one = {1, 2, 3, 255};
    FacePicture single;
    single.truecolour = true;
    single.width = 1;
    single.height = 1;
    single.pixels = one;
    const FaceTexel only = sample_face(single, 0.5F, 1.0F, palette, gamma);
    OA_CHECK(only.red == 1 && only.green == 2 && only.blue == 3 && only.alpha == 255);

    std::vector<uint8_t> tall(3 * 5 * texel_bytes, 0);
    tall[(2 * 3 + 1) * texel_bytes + 0] = 7;
    tall[(2 * 3 + 1) * texel_bytes + 3] = 255;
    FacePicture three_by_five;
    three_by_five.truecolour = true;
    three_by_five.width = 3;
    three_by_five.height = 5;
    three_by_five.pixels = tall;
    // floor(0.5 * 2) = 1 and floor(0.5 * 4) = 2.
    const FaceTexel tall_middle = sample_face(three_by_five, 0.5F, 0.5F, palette, gamma);
    OA_CHECK(tall_middle.red == 7 && tall_middle.alpha == 255);

    std::vector<uint8_t> row(1000 * texel_bytes, 9);
    row[999 * texel_bytes] = 4;
    row[999 * texel_bytes + 1] = 5;
    row[999 * texel_bytes + 2] = 6;
    row[999 * texel_bytes + 3] = 255;
    FacePicture long_row;
    long_row.truecolour = true;
    long_row.width = 1000;
    long_row.height = 1;
    long_row.pixels = row;
    const FaceTexel far = sample_face(long_row, 1.0F, 0.0F, palette, gamma);
    OA_CHECK(far.red == 4 && far.green == 5 && far.blue == 6 && far.alpha == 255);

    constexpr uint32_t wide = 300;
    constexpr uint32_t deep = 220;
    std::vector<uint8_t> large(static_cast<std::size_t>(wide) * deep * texel_bytes, 0);
    large[149 * texel_bytes] = 8;
    large[149 * texel_bytes + 3] = 255;
    const std::size_t corner =
        (static_cast<std::size_t>(deep - 1) * wide + (wide - 1)) * texel_bytes;
    large[corner] = 11;
    large[corner + 1] = 22;
    large[corner + 2] = 33;
    large[corner + 3] = 44;
    FacePicture big;
    big.truecolour = true;
    big.width = wide;
    big.height = deep;
    big.pixels = large;
    // floor(0.5 * 299) = 149. The corner is past the 64 KiB sampler window.
    const FaceTexel half = sample_face(big, 0.5F, 0.0F, palette, gamma);
    OA_CHECK(half.red == 8 && half.alpha == 255);
    const FaceTexel past_window = sample_face(big, 1.0F, 1.0F, palette, gamma);
    OA_CHECK(
        past_window.red == 11 && past_window.green == 22 && past_window.blue == 33 &&
        past_window.alpha == 44
    );

    std::vector<uint8_t> indices(static_cast<std::size_t>(wide) * deep, 0x41);
    const oa::present::scene::FacePicture frame{
        indices.data(), static_cast<int32_t>(wide), static_cast<int32_t>(deep)
    };
    FacePicture palette_face;
    palette_face.palette_frame = &frame;
    palette_face.width = wide;
    palette_face.height = deep;
    const FaceTexel palette_corner = sample_face(palette_face, 1.0F, 1.0F, palette, gamma);
    OA_CHECK(
        palette_corner.red == 0 && palette_corner.green == 0 && palette_corner.blue == 0 &&
        palette_corner.alpha == 255
    );
    const FaceTexel palette_origin = sample_face(palette_face, 0.0F, 0.0F, palette, gamma);
    OA_CHECK(palette_origin.red == 0x41 && palette_origin.alpha == 255);
    const FaceTexel doubled = sample_face(palette_face, 0.0F, 0.0F, palette, 2.0F);
    OA_CHECK(doubled.red == 0x82 && doubled.alpha == 255);

    std::vector<uint8_t> clear = {4, 5, 6, 0};
    FacePicture transparent;
    transparent.truecolour = true;
    transparent.width = 1;
    transparent.height = 1;
    transparent.pixels = clear;
    const FaceTexel skipped = sample_face(transparent, 0.0F, 0.0F, palette, gamma);
    OA_CHECK(skipped.red == 4 && skipped.alpha == 0);

    std::vector<uint8_t> short_span = {1, 2, 3};
    FacePicture broken;
    broken.truecolour = true;
    broken.width = 2;
    broken.height = 2;
    broken.pixels = short_span;
    const FaceTexel unreadable = sample_face(broken, 0.0F, 0.0F, palette, gamma);
    OA_CHECK(unreadable.alpha == 0 && unreadable.red == 0);

    FacePicture empty;
    const FaceTexel nothing = sample_face(empty, 0.0F, 0.0F, palette, gamma);
    OA_CHECK(nothing.alpha == 0);
}

/// The classic picture takes no replacement. A live picture does only when
/// it claims programmable materials.
void check_the_picture_that_is_drawing() {
    OA_CHECK(!replacements_apply(renderer::Capabilities{}));
    OA_CHECK(enhanced_lookup(renderer::Capabilities{}) == nullptr);

    renderer::Session classic_session;
    Probe classic;
    classic_session.add(renderer::Path::classic, probe_hooks(classic));
    OA_CHECK(classic_session.open(renderer::View{32, 32}));
    OA_CHECK(classic_session.drawing() == renderer::Path::classic);
    OA_CHECK(!replacements_apply(classic_session.capabilities()));
    OA_CHECK(enhanced_lookup(classic_session.capabilities()) == nullptr);
    classic_session.close();

    renderer::Session refused;
    Probe refused_classic;
    Probe refused_live;
    refused_live.capabilities.turned_view = true;
    refused.add(renderer::Path::classic, probe_hooks(refused_classic));
    refused.add(renderer::Path::live, probe_hooks(refused_live));
    OA_CHECK(refused.open(renderer::View{32, 32}));
    OA_CHECK(!refused.admit(renderer::Path::live, renderer::Setting::programmable_materials));
    OA_CHECK(refused.drawing() == renderer::Path::classic);
    OA_CHECK(!replacements_apply(refused.capabilities()));
    refused.close();

    renderer::Session admitted;
    Probe admitted_classic;
    Probe admitted_live;
    admitted_live.capabilities.programmable_materials = true;
    admitted.add(renderer::Path::classic, probe_hooks(admitted_classic));
    admitted.add(renderer::Path::live, probe_hooks(admitted_live));
    OA_CHECK(admitted.open(renderer::View{32, 32}));
    OA_CHECK(!replacements_apply(admitted.capabilities()));
    OA_CHECK(admitted.admit(renderer::Path::live, renderer::Setting::programmable_materials));
    OA_CHECK(admitted.drawing() == renderer::Path::live);
    OA_CHECK(replacements_apply(admitted.capabilities()));
    OA_CHECK(enhanced_lookup(admitted.capabilities()) != nullptr);
    admitted.close();
}

/// The body is replaced, the logo keeps its team frame, and the classic
/// image is unchanged by the picture.
void check_a_unit_with_a_replacement() {
    TextureFixture textures;
    Scene scene(unit_model(), std::move(textures.library));
    const ModelMesh mesh = scene.mesh();
    const MeshTexture* plain = texture_named(mesh, "plain");
    const MeshTexture* logo = texture_named(mesh, "logo");
    OA_CHECK(plain != nullptr && logo != nullptr);
    if (plain == nullptr || logo == nullptr)
        return;
    OA_CHECK(plain->kind == TextureKind::fixed && plain->width == 16);
    OA_CHECK(logo->kind == TextureKind::team && logo->frame_count == 10);

    const ClassicImage before_team0 = classic_image(scene.instance, *scene.prepared, 0);
    const ClassicImage before_team4 = classic_image(scene.instance, *scene.prepared, team_colour);
    OA_CHECK(!before_team4.pixels.empty());
    OA_CHECK(before_team0.width == before_team4.width);
    OA_CHECK(before_team0.pixels.size() == before_team4.pixels.size());

    bool coverage = before_team0.pixels.size() == before_team4.pixels.size();
    std::size_t team_pixels = 0;
    std::size_t body_pixels = 0;
    for (std::size_t i = 0; i < before_team0.pixels.size() && i < before_team4.pixels.size(); ++i) {
        const bool key0 = before_team0.pixels[i] == draw::image_key;
        const bool key4 = before_team4.pixels[i] == draw::image_key;
        if (key0 != key4)
            coverage = false;
        else if (!key4 && before_team0.pixels[i] != before_team4.pixels[i])
            ++team_pixels;
        else if (!key4)
            ++body_pixels;
    }
    OA_CHECK(coverage);
    OA_CHECK(team_pixels > 0);
    OA_CHECK(body_pixels > 0);

    const UnitFrame palette_team0 =
        draw_team(mesh, scene.instance, before_team4, 0, false, nullptr);
    const UnitFrame palette_team4 =
        draw_team(mesh, scene.instance, before_team4, team_colour, false, nullptr);
    const bool palette_ok = matches_palette(before_team0, palette_team0) &&
                            matches_palette(before_team4, palette_team4);
    if (!palette_ok) {
        show_palette_mismatches(before_team0, palette_team0);
        show_palette_mismatches(before_team4, palette_team4);
    }
    OA_CHECK(palette_ok);

    const std::vector<uint8_t> body = body_picture();
    materials::Lookup lookup;
    materials::TextureAsset asset;
    asset.name = "plain";
    asset.picture = {5, 3, body};
    const materials::InstallResult installed = lookup.install(asset);
    OA_CHECK(installed.status == materials::InstallStatus::installed);

    const ClassicImage after_team0 = classic_image(scene.instance, *scene.prepared, 0);
    const ClassicImage after_team4 = classic_image(scene.instance, *scene.prepared, team_colour);
    OA_CHECK(after_team0.pixels == before_team0.pixels);
    OA_CHECK(after_team4.pixels == before_team4.pixels);

    const UnitFrame ignored =
        draw_team(mesh, scene.instance, before_team4, team_colour, false, &lookup);
    OA_CHECK(matches_palette(before_team4, ignored));
    const UnitFrame unread =
        draw_team(mesh, scene.instance, before_team4, team_colour, true, nullptr);
    OA_CHECK(matches_palette(before_team4, unread));

    MeshTexture folded = *plain;
    folded.name = "Plain";
    const FacePicture found = face_picture(folded, 0, 0, true, &lookup);
    OA_CHECK(picture_is(found, body));
    const FacePicture held = face_picture(*plain, 0, 0, false, &lookup);
    OA_CHECK(!held.truecolour && held.palette_frame == &plain->frames[0]);
    const FacePicture no_lookup = face_picture(*plain, 0, 0, true, nullptr);
    OA_CHECK(!no_lookup.truecolour && no_lookup.palette_frame == held.palette_frame);
    materials::Lookup empty_lookup;
    const FacePicture no_picture = face_picture(*plain, 0, 0, true, &empty_lookup);
    OA_CHECK(!no_picture.truecolour);

    const FacePicture team_frame = face_picture(*logo, team_colour, 0, true, &lookup);
    OA_CHECK(!team_frame.truecolour && team_frame.palette_frame == &logo->frames[team_colour]);
    const FacePicture team_missing = face_picture(*logo, 10, 0, true, &lookup);
    OA_CHECK(!team_missing.truecolour && team_missing.palette_frame == nullptr);

    MeshTexture blink;
    blink.name = "blink";
    // No model of the scene shows the sequence, so its pictures are made here.
    std::vector<oa::present::scene::FacePicture> blink_frames;
    for (const Sprite& frame : scene.library.textures.sequences.at("blink").frames)
        blink_frames.push_back(
            {static_cast<const uint8_t*>(frame.data), frame.width, frame.height}
        );
    blink.frames = blink_frames;
    blink.kind = TextureKind::animated;
    blink.frame_count = 3;
    const FacePicture blink0 = face_picture(blink, 0, 0, false, nullptr);
    const FacePicture blink2 = face_picture(blink, 0, 2, false, nullptr);
    OA_CHECK(blink0.palette_frame == &blink.frames[0]);
    OA_CHECK(blink2.palette_frame == &blink.frames[2]);
    OA_CHECK(blink0.palette_frame != blink2.palette_frame);
    const FacePicture blink_past = face_picture(blink, 0, 3, false, nullptr);
    OA_CHECK(blink_past.palette_frame == nullptr);

    std::vector<uint8_t> blink_pixels = {9, 8, 7, 255};
    materials::TextureAsset blink_asset;
    blink_asset.name = "Blink";
    blink_asset.picture = {1, 1, blink_pixels};
    OA_CHECK(lookup.install(blink_asset).status == materials::InstallStatus::installed);
    const FacePicture blink_replaced0 = face_picture(blink, 0, 0, true, &lookup);
    const FacePicture blink_replaced99 = face_picture(blink, 0, 99, true, &lookup);
    OA_CHECK(picture_is(blink_replaced0, blink_pixels));
    OA_CHECK(picture_is(blink_replaced99, blink_pixels));

    const UnitFrame replaced0 = draw_team(mesh, scene.instance, before_team4, 0, true, &lookup);
    const UnitFrame replaced4 =
        draw_team(mesh, scene.instance, before_team4, team_colour, true, &lookup);
    bool teams_differ = false;
    bool body_replaced = body_pixels > 0;
    bool teams_hold = true;
    if (replaced0.pixels.size() == before_team4.pixels.size() * texel_bytes &&
        replaced4.pixels.size() == replaced0.pixels.size()) {
        for (std::size_t i = 0; i < before_team4.pixels.size(); ++i) {
            const uint8_t index0 = before_team0.pixels[i];
            const uint8_t index4 = before_team4.pixels[i];
            const uint8_t* left = replaced0.pixels.data() + i * texel_bytes;
            const uint8_t* right = replaced4.pixels.data() + i * texel_bytes;
            if (index4 == draw::image_key) {
                if (left[3] != 0 || right[3] != 0)
                    teams_hold = false;
                continue;
            }
            if (index0 == index4) {
                if (left[0] != right[0] || left[1] != right[1] || left[2] != right[2] ||
                    left[3] != right[3] || !picture_holds(body, right))
                    body_replaced = false;
                continue;
            }
            const bool left_gray =
                left[0] == index0 && left[1] == index0 && left[2] == index0 && left[3] == 255;
            const bool right_gray =
                right[0] == index4 && right[1] == index4 && right[2] == index4 && right[3] == 255;
            if (!left_gray || !right_gray || left[0] == right[0])
                teams_hold = false;
            else
                teams_differ = true;
        }
    } else {
        teams_hold = false;
        body_replaced = false;
    }
    OA_CHECK(body_replaced);
    OA_CHECK(teams_hold);
    OA_CHECK(teams_differ);

    std::vector<uint8_t> logo_pixels = {255, 0, 255, 255};
    materials::TextureAsset logo_asset;
    logo_asset.name = "logo";
    logo_asset.picture = {1, 1, logo_pixels};
    OA_CHECK(lookup.install(logo_asset).status == materials::InstallStatus::installed);
    const UnitFrame logo_ignored =
        draw_team(mesh, scene.instance, before_team4, team_colour, true, &lookup);
    OA_CHECK(logo_ignored.pixels == replaced4.pixels);
    const FacePicture logo_still = face_picture(*logo, team_colour, 0, true, &lookup);
    OA_CHECK(logo_still.palette_frame == &logo->frames[team_colour]);

    const std::vector<uint8_t> stored = from_hex(stored_team_four_frame);
    if (palette_ok && body_replaced && teams_hold && stored != replaced4.pixels) {
        const std::string hex = hex_of(replaced4.pixels);
        std::fprintf(
            stderr,
            "FACE_FRAME %d %d %d %d\n%s\nFACE_FRAME_END\n",
            replaced4.width,
            replaced4.height,
            replaced4.origin_x,
            replaced4.origin_y,
            hex.c_str()
        );
    }
    OA_CHECK(stored == replaced4.pixels);

    const std::vector<uint8_t> block = solid_picture(300, 220, FaceTexel{9, 8, 7, 255});
    materials::Lookup wide;
    materials::TextureAsset wide_asset;
    wide_asset.name = "plain";
    wide_asset.picture = {300, 220, block};
    OA_CHECK(wide.install(wide_asset).status == materials::InstallStatus::installed);
    const UnitFrame painted =
        draw_team(mesh, scene.instance, before_team4, team_colour, true, &wide);
    std::size_t painted_body = 0;
    bool paint_ok = painted.pixels.size() == before_team4.pixels.size() * texel_bytes;
    for (std::size_t i = 0; paint_ok && i < before_team4.pixels.size(); ++i) {
        const uint8_t index0 = before_team0.pixels[i];
        const uint8_t index4 = before_team4.pixels[i];
        const uint8_t* texel = painted.pixels.data() + i * texel_bytes;
        if (index4 == draw::image_key) {
            paint_ok = texel[3] == 0;
        } else if (index0 == index4) {
            paint_ok = texel[0] == 9 && texel[1] == 8 && texel[2] == 7 && texel[3] == 255;
            ++painted_body;
        } else {
            paint_ok =
                texel[0] == index4 && texel[1] == index4 && texel[2] == index4 && texel[3] == 255;
        }
    }
    OA_CHECK(paint_ok);
    OA_CHECK(painted_body == body_pixels);

    const UnitFrame too_wide = draw_unit_frame(
        mesh,
        scene.instance,
        max_unit_frame_edge + 1,
        8,
        0,
        0,
        scene.palette,
        gamma,
        0,
        0,
        false,
        nullptr
    );
    OA_CHECK(too_wide.width == 0 && too_wide.pixels.empty());
    const UnitFrame too_many = draw_unit_frame(
        mesh, scene.instance, 3000, 3000, 0, 0, scene.palette, gamma, 0, 0, false, nullptr
    );
    OA_CHECK(too_many.width == 0 && too_many.pixels.empty());
    const UnitFrame none = draw_unit_frame(
        mesh, scene.instance, 0, 8, 0, 0, scene.palette, gamma, 0, 0, false, nullptr
    );
    OA_CHECK(none.width == 0 && none.pixels.empty());
}

/// Hex of the SHA-256 digest of `bytes`.
std::string digest_hex(const std::vector<uint8_t>& bytes) {
    const auto hex = oa::base::sha256::to_hex(oa::base::sha256::digest_of(bytes));
    return {hex.begin(), hex.end()};
}

/// The commander's piece names, in the order the example model lists them.
constexpr std::array<std::string_view, 15> kCommanderPieces{
    "ground",
    "pelvis",
    "lthigh",
    "lleg",
    "rthigh",
    "rleg",
    "torso",
    "ruparm",
    "biggun",
    "rbigflash",
    "luparm",
    "nanolath",
    "lfirept",
    "nanospray",
    "head",
};

/// Digests of the windowless frame without the pack and with it.
/// Filled once the draw is stable. A graphics card is not part of this check.
constexpr std::string_view kFrameWithoutPack =
    "5cb96ed7b561a52d10b88aaa66702612deb7e3244e00765fdff9c22ce6eed591";
constexpr std::string_view kFrameWithPack =
    "5a597c623ae0c958c2c9e8daccc7bb49691342a432ffa5caf142b94c9eef5747";

/// Reads a whole file.
std::vector<uint8_t> file_bytes(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    OA_CHECK(input.is_open());
    input.seekg(0, std::ios::end);
    const std::streamoff size = input.tellg();
    input.seekg(0);
    if (size < 0)
        return {};
    std::vector<uint8_t> bytes(static_cast<std::size_t>(size));
    if (!bytes.empty()) {
        input.read(
            reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())
        );
        OA_CHECK(static_cast<bool>(input));
    }
    return bytes;
}

/// Zips the example, installs it, and returns the installed pack folder.
std::filesystem::path install_example_pack(const std::filesystem::path& scratch) {
    namespace fs = std::filesystem;
    namespace pkg = oa::app::package_install;
    namespace gfx = pkg::oagfx;
    namespace zip = oa::formats::zip;
    namespace manifest = oa::formats::graphics_pack;
    const fs::path root = OA_GRAPHICS_PACK_EXAMPLES;
    const std::vector<uint8_t> yaml = file_bytes(root / "oagfx.yaml");
    manifest::Manifest document;
    std::vector<manifest::Problem> problems;
    OA_CHECK(manifest::read_manifest(yaml, document, problems));

    // The archive's spans borrow these buffers, so the buffers outlive the write.
    struct Held {
        std::string name;
        std::vector<uint8_t> bytes;
    };

    std::vector<Held> held;
    held.push_back({"oagfx.yaml", yaml});
    for (const manifest::Asset& asset : document.assets)
        held.push_back({asset.file, file_bytes(root / asset.file)});
    // Each shader folder's manifest and source go into the package too.
    for (const std::string& folder : document.shaders)
        for (const auto& entry : fs::directory_iterator(root / folder)) {
            const std::u8string leaf = entry.path().filename().u8string();
            const std::string name = folder + "/" + std::string(leaf.begin(), leaf.end());
            held.push_back({name, file_bytes(entry.path())});
        }
    std::vector<zip::NewEntry> entries;
    entries.reserve(held.size());
    for (const Held& piece : held)
        entries.push_back({piece.name, piece.bytes});
    std::vector<uint8_t> archive;
    zip::ZipError zip_error{};
    OA_CHECK(zip::write_archive(entries, archive, zip_error));
    const fs::path package = scratch / "example-units.oagfx";
    std::ofstream out(package, std::ios::binary | std::ios::trunc);
    out.write(
        reinterpret_cast<const char*>(archive.data()), static_cast<std::streamsize>(archive.size())
    );
    // Closed before the package is read back: a stream library may hold the
    // archive's last bytes, its central directory, until then.
    out.close();
    OA_CHECK(static_cast<bool>(out));

    const pkg::PackageKind* kind = pkg::find_kind("oagfx");
    OA_CHECK(kind != nullptr);
    if (kind == nullptr)
        return {};
    const auto opened = pkg::open_package(package);
    if (!opened.package) {
        std::fprintf(stderr, "pack open: %s\n", pkg::refusal_text(*kind, opened.problem).c_str());
        OA_CHECK(opened.package);
        return {};
    }
    const fs::path graphics = scratch / "Graphics";
    pkg::Incoming incoming = opened.package->incoming;
    pkg::Origin origin{};
    origin.installed = "2000-01-01";
    incoming.origin = origin;
    const pkg::InstallPlan plan = gfx::plan_install(incoming, pkg::folder_hooks(*kind, graphics));
    pkg::Problem problem{};
    pkg::Unpacking unpacking;
    const pkg::InstalledPackage expected{};
    if (!unpacking.start(*opened.package, graphics, plan.target, expected, origin, problem)) {
        std::fprintf(stderr, "pack unpack: %s\n", pkg::refusal_text(*kind, problem).c_str());
        OA_CHECK(false);
        return {};
    }
    auto step = zip::StreamStep::more;
    while (step == zip::StreamStep::more)
        step = unpacking.step(uint64_t{1} << 20, problem);
    if (step != zip::StreamStep::done) {
        unpacking.cancel();
        std::fprintf(stderr, "pack step: %s\n", pkg::refusal_text(*kind, problem).c_str());
        OA_CHECK(false);
        return {};
    }
    pkg::ChangeOptions options{};
    options.expected = expected;
    options.first_retry_ms = 0;
    const pkg::ChangeResult result =
        pkg::commit_change(*kind, graphics, plan.target, pkg::Change::install, options);
    pkg::Discarder discarder;
    discarder.add(result.discards);
    discarder.add(unpacking.discards());
    while (discarder.step()) {
    }
    OA_CHECK(result.changed);
    const fs::path folder = graphics / plan.target;
    OA_CHECK(gfx::read_installed(folder).supported_games == std::vector<std::string>{"totala"});
    return folder;
}

/// Claims the engine session's live picture reports.
oa::present::renderer::Capabilities live_claims{};

oa::present::renderer::Capabilities live_claims_of(void*) {
    return live_claims;
}

/// Registers the live picture with `claims`. The capabilities hook reads
/// live_claims, so a later change is seen without registering again.
void set_live_claims(oa::present::renderer::Capabilities claims) {
    live_claims = claims;
    oa::present::renderer::Hooks hooks;
    hooks.capabilities = live_claims_of;
    oa::present::renderer::engine_session().add(oa::present::renderer::Path::live, hooks);
}

/// Drops the live picture and the bound lookup when the check returns.
struct LiveClaimsGuard {
    ~LiveClaimsGuard() {
        bind_drawing_replacements(nullptr);
        oa::present::renderer::engine_session().remove(oa::present::renderer::Path::live);
    }
};

/// Nearest sampling, the byte cap, team faces and animated frames. The live
/// picture's claim is what lets a lookup be bound. Software's picture is the
/// classic one: with the live picture unregistered, a lookup is not bound.
void check_replacement_policy() {
    const LiveClaimsGuard guard;
    OA_CHECK(load_installed_replacements("oa-no-such-graphics-folder", "totala") == nullptr);

    oa::present::renderer::Capabilities full;
    full.programmable_materials = true;
    full.uses_card = true;
    full.draws_on_card = true;
    full.turned_view = true;
    full.turned_on_card = true;
    set_live_claims(full);
    OA_CHECK(load_installed_replacements("oa-no-such-graphics-folder", "totala") == nullptr);

    materials::Lookup empty;
    bind_drawing_replacements(&empty);
    OA_CHECK(!card_face_picture("body", false, 0).truecolour);

    std::vector<uint8_t> unframed_bytes{1, 2, 3, 255};
    std::vector<uint8_t> frame_one_bytes{9, 8, 7, 255};
    materials::Lookup lookup;
    materials::TextureAsset unframed;
    unframed.name = "body";
    unframed.picture.width = 1;
    unframed.picture.height = 1;
    unframed.picture.pixels = unframed_bytes;
    unframed.frame = -1;
    materials::TextureAsset exact = unframed;
    exact.picture.pixels = frame_one_bytes;
    exact.frame = 1;
    std::vector<uint8_t> team_zero_bytes{4, 5, 6, 255};
    std::vector<uint8_t> team_marked_bytes{7, 8, 9, 255};
    materials::TextureAsset team_zero = unframed;
    team_zero.picture.pixels = team_zero_bytes;
    team_zero.team = 0;
    materials::TextureAsset team_marked = unframed;
    team_marked.picture.pixels = team_marked_bytes;
    team_marked.team = -2;
    OA_CHECK(lookup.install(unframed).status == materials::InstallStatus::installed);
    OA_CHECK(lookup.install(exact).status == materials::InstallStatus::installed);
    OA_CHECK(lookup.install(team_zero).status == materials::InstallStatus::installed);
    OA_CHECK(lookup.install(team_marked).status == materials::InstallStatus::installed);
    bind_drawing_replacements(&lookup);
    const FacePicture framed = card_face_picture("body", false, 1);
    OA_CHECK(picture_is(framed, frame_one_bytes));
    OA_CHECK(framed.width == 1 && framed.height == 1);
    // The card asks for no team. An unframed picture beats a team-0 picture
    // and a picture stored for team -2.
    const FacePicture asked = card_face_picture("body", false, 0);
    OA_CHECK(picture_is(asked, unframed_bytes));
    OA_CHECK(asked.width == 1 && asked.height == 1);
    OA_CHECK(picture_is(card_face_picture("Body", false, 2), unframed_bytes));
    OA_CHECK(!card_face_picture("body", true, 1).truecolour);
    OA_CHECK(!card_face_picture({}, false, 0).truecolour);
    // One byte a pixel is not the card's rgba picture. The palette frame stays.
    std::vector<uint8_t> narrow{9};
    materials::TextureAsset narrow_asset;
    narrow_asset.name = "narrow";
    narrow_asset.picture.width = 1;
    narrow_asset.picture.height = 1;
    narrow_asset.picture.format = oa::formats::graphics_pack::PixelFormat::r8;
    narrow_asset.picture.pixels = narrow;
    OA_CHECK(lookup.install(narrow_asset).status == materials::InstallStatus::installed);
    OA_CHECK(!card_face_picture("narrow", false, 0).truecolour);

    // A lookup that holds no picture drops the one bound above. The live
    // picture still claims programmable materials, so this is not that refusal.
    materials::Lookup none;
    OA_CHECK(none.texture_count() == 0);
    bind_drawing_replacements(&none);
    OA_CHECK(materials::card_lookup() == nullptr);
    OA_CHECK(!card_face_picture("body", false, 0).truecolour);
    // Effects and no picture still bind. The battlefield reads that list.
    materials::PictureEffectChoice warm;
    warm.effect = oa::formats::graphics_pack::PictureEffect::warm;
    warm.strength = 255;
    materials::Lookup effects_only;
    const std::array<materials::PictureEffectChoice, 1> warm_list{warm};
    OA_CHECK(
        effects_only
            .install_picture_effects(std::span<const materials::PictureEffectChoice>(warm_list))
            .status == materials::InstallStatus::installed
    );
    OA_CHECK(effects_only.texture_count() == 0);
    bind_drawing_replacements(&effects_only);
    OA_CHECK(materials::card_lookup() == &effects_only);
    bind_drawing_replacements(&lookup);

    const oa::Palette palette = gray_palette();
    std::vector<uint8_t> nearest_bytes{200, 0, 0, 255, 0, 180, 0, 255};
    FacePicture nearest;
    nearest.truecolour = true;
    nearest.width = 2;
    nearest.height = 1;
    nearest.pixels = nearest_bytes;
    const FaceTexel held = sample_face(nearest, 0.49F, 0.0F, palette, gamma);
    OA_CHECK(held.red == 200 && held.green == 0 && held.alpha == 255);
    const FaceTexel far = sample_face(nearest, 1.0F, 0.0F, palette, gamma);
    OA_CHECK(far.red == 0 && far.green == 180 && far.alpha == 255);

    // Fifty unit types, eight pictures each, at 1024 square, is about 1.7 GB.
    // The lookup's cap is 512 MB, so that set is refused. A second 1x1 picture
    // past a four-byte cap is the same refusal, without allocating the 1.7 GB.
    OA_CHECK(50ull * 8ull * 1024ull * 1024ull * 4ull > materials::max_installed_bytes);
    materials::Lookup tight(4);
    std::vector<uint8_t> texel{4, 5, 6, 7};
    materials::TextureAsset first;
    first.name = "one";
    first.picture.width = 1;
    first.picture.height = 1;
    first.picture.pixels = texel;
    OA_CHECK(tight.install(first).status == materials::InstallStatus::installed);
    materials::TextureAsset second = first;
    second.name = "two";
    const materials::InstallResult refused = tight.install(second);
    OA_CHECK(refused.status == materials::InstallStatus::refused);
    OA_CHECK(refused.reason == materials::Refusal::byte_cap);

    oa::present::renderer::Capabilities legacy;
    legacy.uses_card = true;
    legacy.draws_on_card = true;
    legacy.turned_view = true;
    set_live_claims(legacy);
    bind_drawing_replacements(&lookup);
    OA_CHECK(!card_face_picture("body", false, 1).truecolour);

    oa::present::renderer::engine_session().remove(oa::present::renderer::Path::live);
    bind_drawing_replacements(&lookup);
    OA_CHECK(!card_face_picture("body", false, 1).truecolour);
}

/// The example pack, installed through the library, replaces one real face.
///
/// The frame is a windowless software picture. A graphics card is not asked.
void test_an_installed_pack_changes_one_frame() {
    namespace fs = std::filesystem;
    const fs::path scratch = oa::test::make_scratch_directory("oa-graphics-pack-frame-");

    struct ScratchGuard {
        fs::path path;

        ~ScratchGuard() {
            std::error_code ignored;
            fs::remove_all(path, ignored);
        }
    } guard{scratch};

    std::string absent_error = "stale";
    OA_CHECK(
        materials::lookup_from_installed_folder(scratch / "missing", false, absent_error) == nullptr
    );
    OA_CHECK(absent_error.empty());

    const fs::path folder = install_example_pack(scratch);
    OA_CHECK(!folder.empty());
    if (folder.empty())
        return;

    std::string gated;
    OA_CHECK(materials::lookup_from_installed_folder(folder, false, gated) == nullptr);
    OA_CHECK(gated.empty());

    std::string error;
    const std::unique_ptr<materials::Lookup> lookup =
        materials::lookup_from_installed_folder(folder, true, error);
    if (!lookup)
        std::fprintf(stderr, "pack lookup: %s\n", error.c_str());
    OA_CHECK(lookup != nullptr);
    if (!lookup)
        return;

    const fs::path root = OA_GRAPHICS_PACK_EXAMPLES;
    std::vector<uint8_t> yaml = file_bytes(root / "oagfx.yaml");
    oa::formats::graphics_pack::Manifest document;
    std::vector<oa::formats::graphics_pack::Problem> problems;
    OA_CHECK(oa::formats::graphics_pack::read_manifest(yaml, document, problems));
    std::vector<uint8_t> model_bytes;
    for (const oa::formats::graphics_pack::Asset& asset : document.assets) {
        const std::vector<uint8_t> file = file_bytes(root / asset.file);
        if (asset.role == oa::formats::graphics_pack::AssetRole::texture) {
            const materials::Picture blank{};
            const materials::ResolvedTexture resolved = lookup->texture(asset.original, blank);
            OA_CHECK(resolved.enhanced);
            OA_CHECK(resolved.picture.pixels.size() == file.size());
            OA_CHECK(std::equal(file.begin(), file.end(), resolved.picture.pixels.begin()));
        } else {
            const materials::ResolvedModel resolved = lookup->model(asset.original, {});
            OA_CHECK(resolved.enhanced);
            OA_CHECK(resolved.bytes.size() == file.size());
            OA_CHECK(std::equal(file.begin(), file.end(), resolved.bytes.begin()));
            model_bytes.assign(resolved.bytes.begin(), resolved.bytes.end());
        }
    }

    const oa::base::bytes::Decoded<oa::formats::gltf::Document> decoded =
        oa::formats::gltf::load_binary(model_bytes);
    if (!decoded.ok()) {
        std::fprintf(
            stderr,
            "glb: %s at %llu\n",
            decoded.error.message != nullptr ? decoded.error.message : "",
            static_cast<unsigned long long>(decoded.error.offset)
        );
    }
    OA_CHECK(decoded.ok());
    if (!decoded.ok())
        return;
    const oa::present::model_binding::BindResult bound =
        oa::present::model_binding::bind(kCommanderPieces, *decoded.value);
    if (!bound.accepted)
        std::fprintf(stderr, "bind: %s\n", bound.message.c_str());
    OA_CHECK(bound.accepted);
    if (bound.accepted) {
        for (std::size_t index = 0; index < kCommanderPieces.size(); ++index)
            OA_CHECK(bound.model.piece_name(index) == kCommanderPieces[index]);
    }

    TextureFixture textures;
    textures.add("armpanel3", 1, 16, 16, false);
    auto shape = unit_model();
    shape->objects[0].primitives[0].texture_name = "Armpanel3";
    Scene scene(std::move(shape), std::move(textures.library));
    const ModelMesh mesh = scene.mesh();
    const MeshTexture* panel = texture_named(mesh, "armpanel3");
    OA_CHECK(panel != nullptr);
    if (panel == nullptr)
        return;
    OA_CHECK(panel->name == "armpanel3");
    const std::vector<uint8_t> panel_file = file_bytes(root / "textures" / "armpanel3.rgba");
    const FacePicture found = face_picture(*panel, 0, 0, true, lookup.get());
    OA_CHECK(picture_is(found, panel_file));

    // The Graphics folder is not read while the live picture claims nothing.
    // Once it claims programmable materials, the installed pack is the lookup
    // the card asks, except on a team face.
    const LiveClaimsGuard claims_guard;
    OA_CHECK(load_installed_replacements(folder.parent_path(), "totala") == nullptr);
    oa::present::renderer::Capabilities full;
    full.programmable_materials = true;
    set_live_claims(full);
    const std::unique_ptr<materials::Lookup> installed =
        load_installed_replacements(folder.parent_path(), "totala");
    OA_CHECK(installed != nullptr && installed->texture_count() > 0);
    if (installed) {
        bind_drawing_replacements(installed.get());
        OA_CHECK(picture_is(card_face_picture("armpanel3", false, 0), panel_file));
        OA_CHECK(!card_face_picture("armpanel3", true, 0).truecolour);
    }
    oa::present::renderer::Capabilities legacy;
    legacy.uses_card = true;
    legacy.draws_on_card = true;
    legacy.turned_view = true;
    set_live_claims(legacy);
    if (installed)
        bind_drawing_replacements(installed.get());
    OA_CHECK(!card_face_picture("armpanel3", false, 0).truecolour);
    OA_CHECK(load_installed_replacements(folder.parent_path(), "totala") != nullptr);

    const ClassicImage classic = classic_image(scene.instance, *scene.prepared, team_colour);
    const ClassicImage other = classic_image(scene.instance, *scene.prepared, 0);
    OA_CHECK(!classic.pixels.empty());
    materials::Lookup empty;
    const UnitFrame without = draw_team(mesh, scene.instance, classic, team_colour, true, nullptr);
    const UnitFrame empty_frame =
        draw_team(mesh, scene.instance, classic, team_colour, true, &empty);
    const UnitFrame ignored =
        draw_team(mesh, scene.instance, classic, team_colour, false, lookup.get());
    OA_CHECK(matches_palette(classic, without));
    OA_CHECK(without.pixels == empty_frame.pixels);
    OA_CHECK(without.pixels == ignored.pixels);

    const UnitFrame with =
        draw_team(mesh, scene.instance, classic, team_colour, true, lookup.get());
    OA_CHECK(with.pixels != without.pixels);
    bool body_replaced = false;
    bool teams_hold = true;
    if (with.pixels.size() == without.pixels.size() &&
        classic.pixels.size() == other.pixels.size()) {
        for (std::size_t i = 0; i < classic.pixels.size(); ++i) {
            const uint8_t* packed = with.pixels.data() + i * texel_bytes;
            const uint8_t* plain = without.pixels.data() + i * texel_bytes;
            if (classic.pixels[i] == draw::image_key)
                continue;
            if (classic.pixels[i] != other.pixels[i]) {
                if (packed[0] != plain[0] || packed[1] != plain[1] || packed[2] != plain[2] ||
                    packed[3] != plain[3])
                    teams_hold = false;
                continue;
            }
            if (packed[0] != plain[0] || packed[1] != plain[1] || packed[2] != plain[2] ||
                packed[3] != plain[3])
                body_replaced = true;
        }
    }
    OA_CHECK(body_replaced);
    OA_CHECK(teams_hold);

    const std::string without_hex = digest_hex(without.pixels);
    const std::string with_hex = digest_hex(with.pixels);
    if (without_hex != kFrameWithoutPack || with_hex != kFrameWithPack) {
        std::fprintf(
            stderr,
            "PACK_FRAME without %s\nwith %s\nPACK_FRAME_END\n",
            without_hex.c_str(),
            with_hex.c_str()
        );
    }
    OA_CHECK(without_hex == kFrameWithoutPack);
    OA_CHECK(with_hex == kFrameWithPack);
}

/// Writes `bytes` at `path`, creating the folders above it.
void write_bytes(const std::filesystem::path& path, std::string_view bytes) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    OA_CHECK(static_cast<bool>(out));
}

/// One installed texture, named `original`, of one texel.
constexpr std::string_view one_texture_manifest = R"(oagfx: 1
id: one-face
name: One face
version: "1.0"
author:
  name: The Open Annihilation Authors
licence: Original work.
assets:
  - original: panel
    file: panel.rgba
    role: texture
    format: rgba8
    width: 1
    height: 1
)";

/// The Graphics folder is read only for a picture that claims programmable
/// materials. One installed texture is kept. A folder that is not a pack is
/// left out, and a playing id that is not a base game installs nothing.
void check_the_graphics_folder() {
    namespace fs = std::filesystem;
    const LiveClaimsGuard guard;
    const fs::path scratch = oa::test::make_scratch_directory("oa-graphics-folder-");

    struct ScratchGuard {
        fs::path path;

        ~ScratchGuard() {
            std::error_code ignored;
            fs::remove_all(path, ignored);
        }
    } scratch_guard{scratch};

    oa::present::renderer::Capabilities full;
    full.programmable_materials = true;
    set_live_claims(full);

    const fs::path graphics = scratch / "Graphics";
    write_bytes(graphics / "only" / "oagfx.yaml", one_texture_manifest);
    write_bytes(graphics / "only" / "panel.rgba", std::string_view("\x08\x07\x06\x05", 4));
    fs::create_directory(graphics / "loose");
    write_bytes(graphics / "readme.txt", "not a pack");
    const std::vector<uint8_t> panel{8, 7, 6, 5};
    const std::unique_ptr<materials::Lookup> installed =
        load_installed_replacements(graphics, "totala");
    OA_CHECK(installed != nullptr && installed->texture_count() == 1);
    if (installed) {
        bind_drawing_replacements(installed.get());
        const FacePicture picture = card_face_picture("panel", false, 0);
        OA_CHECK(picture_is(picture, panel));
        OA_CHECK(picture.width == 1 && picture.height == 1);
    }

    // A model and no texture binds a lookup that holds no face picture.
    constexpr std::string_view model_only = R"(oagfx: 1
id: model-only
name: Model only
version: "1.0"
author:
  name: The Open Annihilation Authors
licence: Original work.
assets:
  - original: objects3d/unit.3do
    file: unit.bin
    role: model
)";
    const fs::path models = scratch / "models";
    write_bytes(models / "model-only" / "oagfx.yaml", model_only);
    write_bytes(models / "model-only" / "unit.bin", "m");
    const std::unique_ptr<materials::Lookup> model_lookup =
        load_installed_replacements(models, "totala");
    OA_CHECK(model_lookup != nullptr);
    if (model_lookup) {
        // The lookup is kept for the model a unit is drawn from.
        OA_CHECK(model_lookup->texture_count() == 0 && model_lookup->model_count() == 1);
        bind_drawing_replacements(model_lookup.get());
        OA_CHECK(bound_drawing_replacements() == model_lookup.get());
        OA_CHECK(card_face_picture("panel", false, 0).pixels.empty());
        bind_drawing_replacements(installed.get());
    }

    // Two packs name one face. The pack whose path sorts later is the one kept.
    constexpr std::string_view early_manifest = R"(oagfx: 1
id: q-pack
name: Q pack
version: "1.0"
author:
  name: The Open Annihilation Authors
licence: Original work.
assets:
  - original: panel
    file: panel.rgba
    role: texture
    format: rgba8
    width: 1
    height: 1
)";
    constexpr std::string_view late_manifest = R"(oagfx: 1
id: z-pack
name: Z pack
version: "1.0"
author:
  name: The Open Annihilation Authors
licence: Original work.
assets:
  - original: panel
    file: panel.rgba
    role: texture
    format: rgba8
    width: 1
    height: 1
)";
    const fs::path ordered = scratch / "ordered";
    write_bytes(ordered / "z-pack" / "oagfx.yaml", late_manifest);
    write_bytes(ordered / "z-pack" / "panel.rgba", std::string_view("\x09\x09\x09\xff", 4));
    write_bytes(ordered / "q-pack" / "oagfx.yaml", early_manifest);
    write_bytes(ordered / "q-pack" / "panel.rgba", std::string_view("\x01\x02\x03\xff", 4));
    const std::unique_ptr<materials::Lookup> later = load_installed_replacements(ordered, "totala");
    OA_CHECK(later != nullptr);
    if (later) {
        bind_drawing_replacements(later.get());
        const std::vector<uint8_t> late{9, 9, 9, 255};
        OA_CHECK(picture_is(card_face_picture("panel", false, 0), late));
    }

    write_bytes(graphics / "unknown" / "oagfx.yaml", "x");
    OA_CHECK(load_installed_replacements(graphics, "nope") == nullptr);

    // A manifest that is a directory is not a pack. The real pack is still read.
    const fs::path mixed = scratch / "mixed";
    write_bytes(mixed / "kept" / "oagfx.yaml", one_texture_manifest);
    write_bytes(mixed / "kept" / "panel.rgba", std::string_view("\x08\x07\x06\x05", 4));
    fs::create_directories(mixed / "skipped" / "oagfx.yaml");
    const std::unique_ptr<materials::Lookup> kept_pack =
        load_installed_replacements(mixed, "totala");
    OA_CHECK(kept_pack != nullptr && kept_pack->texture_count() == 1);
    if (kept_pack) {
        bind_drawing_replacements(kept_pack.get());
        OA_CHECK(picture_is(card_face_picture("panel", false, 0), panel));
    }
}

/// The list of installed packs, and what is drawn from it: with no pack, with
/// one, with one for the other game, with one that cannot be read, and with
/// two that replace one model.
void check_the_installed_packs() {
    namespace fs = std::filesystem;
    const LiveClaimsGuard guard;
    const fs::path scratch = oa::test::make_scratch_directory("oa-installed-packs-");

    struct ScratchGuard {
        fs::path path;

        ~ScratchGuard() {
            std::error_code ignored;
            fs::remove_all(path, ignored);
        }
    } scratch_guard{scratch};

    oa::present::renderer::Capabilities full;
    full.programmable_materials = true;
    set_live_claims(full);
    const fs::path graphics = scratch / "Graphics";
    const auto write_pack = [](const fs::path& folder,
                               const std::string& id,
                               const std::string& version,
                               const std::string& extra,
                               const std::string& bytes) {
        write_bytes(
            folder / "oagfx.yaml",
            "oagfx: 1\nid: " + id + "\nname: Pack " + id + "\nversion: \"" + version +
                "\"\nauthor:\n  name: The Open Annihilation Authors\nlicence: Original work.\n" +
                extra +
                "assets:\n"
                "  - original: objects3d/lode.3do\n    file: lode.glb\n    role: model\n"
                "    surfaces: [{material: body, texture: " +
                id +
                "/body, owner-colour: true}]\n    kept-pieces: [spinner]\n"
                "  - original: " +
                id + "/body\n    file: body.rgba\n    role: texture\n    width: 1\n    height: 1\n"
        );
        write_bytes(folder / "lode.glb", bytes);
        write_bytes(folder / "body.rgba", "rgba");
    };
    const auto drawn_from = [&](std::vector<std::string>& notes,
                                std::span<const fs::path> carried = {}) {
        const auto lookup = load_installed_replacements(graphics, "totala", &notes, carried);
        if (!lookup)
            return std::string("none");
        const materials::ResolvedModel model = lookup->model("objects3d/lode.3do", {});
        const std::string id(model.pack_id);
        OA_CHECK(model.surfaces.size() == 1 && model.surfaces[0].texture == id + "/body");
        OA_CHECK(model.surfaces.size() == 1 && model.surfaces[0].owner_colour);
        OA_CHECK(model.kept_pieces.size() == 1 && model.kept_pieces[0] == "spinner");
        OA_CHECK(lookup->texture(id + "/body", {}).enhanced);
        return id + ":" + std::string(model.bytes.begin(), model.bytes.end());
    };
    std::vector<std::string> notes;

    // No Graphics folder, then one that holds no pack.
    OA_CHECK(materials::installed_packs(graphics, "totala").empty());
    OA_CHECK(drawn_from(notes) == "none");
    write_bytes(graphics / "loose" / "readme.txt", "not a pack");
    OA_CHECK(materials::installed_packs(graphics, "totala").empty());
    OA_CHECK(drawn_from(notes) == "none" && notes.empty());

    write_pack(graphics / "b-one", "one", "1.2", "", "first");
    std::vector<materials::InstalledPack> packs = materials::installed_packs(graphics, "totala");
    OA_CHECK(packs.size() == 1);
    if (packs.size() == 1) {
        OA_CHECK(packs[0].folder == graphics / "b-one");
        OA_CHECK(packs[0].id == "one" && packs[0].name == "Pack one");
        OA_CHECK(packs[0].version == "1.2" && packs[0].for_this_game);
        OA_CHECK(packs[0].models == std::vector<std::string>{"objects3d/lode.3do"});
        OA_CHECK(packs[0].refused.empty() && packs[0].manifest.assets.size() == 2);
    }
    OA_CHECK(drawn_from(notes) == "one:first" && notes.empty());
    // It is not for Kingdoms, and a name that is no game lists nothing.
    packs = materials::installed_packs(graphics, "kingdoms");
    OA_CHECK(packs.size() == 1 && !packs[0].for_this_game && packs[0].refused.empty());
    OA_CHECK(load_installed_replacements(graphics, "kingdoms") == nullptr);
    OA_CHECK(materials::installed_packs(graphics, "nope").empty());

    // A pack for the other game is listed, is not drawn, and is no fault.
    write_pack(graphics / "c-other", "other", "2.0", "supportedGames: [kingdoms]\n", "second");
    packs = materials::installed_packs(graphics, "totala");
    OA_CHECK(packs.size() == 2 && packs[1].id == "other" && packs[1].version == "2.0");
    OA_CHECK(packs.size() == 2 && !packs[1].for_this_game && packs[1].refused.empty());
    OA_CHECK(drawn_from(notes) == "one:first" && notes.empty());

    // A pack that cannot be read is listed by its folder, with the reason.
    write_bytes(graphics / "a-broken" / "oagfx.yaml", "oagfx: 2\n");
    packs = materials::installed_packs(graphics, "totala");
    OA_CHECK(packs.size() == 3);
    if (packs.size() == 3) {
        OA_CHECK(packs[0].id == "a-broken" && packs[0].name.empty() && packs[0].version.empty());
        OA_CHECK(!packs[0].for_this_game && packs[0].models.empty());
        OA_CHECK(packs[0].refused == "oagfx.yaml:1:8: oagfx: oagfx must be 1");
        OA_CHECK(packs[1].id == "one" && packs[2].id == "other");
    }
    OA_CHECK(drawn_from(notes) == "one:first");
    OA_CHECK(
        notes == std::vector<std::string>{"graphics pack a-broken: oagfx.yaml: oagfx.yaml:1:8: "
                                          "oagfx: oagfx must be 1; the pack is not drawn"}
    );

    // Two packs replace one model: the later folder wins, then the priority.
    write_pack(graphics / "d-two", "two", "1.0", "", "third");
    notes.clear();
    OA_CHECK(drawn_from(notes) == "two:third");
    write_pack(graphics / "b-one", "one", "1.2", "priority: 1\n", "first");
    OA_CHECK(drawn_from(notes) == "one:first");
    // Each taken off the list leaves the other's model.
    for (const std::string gone : {"one", "two"}) {
        packs = materials::installed_packs(graphics, "totala");
        OA_CHECK(packs.size() == 4);
        std::erase_if(packs, [&](const materials::InstalledPack& pack) { return pack.id == gone; });
        const auto lookup = materials::lookup_from_packs(std::move(packs), {}, "totala");
        OA_CHECK(
            lookup != nullptr &&
            lookup->model("objects3d/lode.3do", {}).pack_id == (gone == "one" ? "two" : "one")
        );
    }

    // A mod's packs are listed first, one with no manifest among them.
    const std::vector<fs::path> carried{scratch / "mod" / "none", scratch / "mod" / "faces"};
    write_pack(carried[1], "carried", "1.0", "", "fourth");
    packs = materials::installed_packs(graphics, "totala", carried);
    OA_CHECK(packs.size() == 6);
    if (packs.size() == 6) {
        OA_CHECK(packs[0].id == "none");
        OA_CHECK(packs[0].refused == "the pack is missing a file it names");
        OA_CHECK(packs[1].id == "carried" && packs[2].id == "a-broken");
    }
    notes.clear();
    OA_CHECK(drawn_from(notes, carried) == "one:first");
    OA_CHECK(notes.size() == 2 && notes[0].starts_with("graphics pack none: oagfx.yaml: "));
    OA_CHECK(notes.size() == 2 && notes[1].starts_with("graphics pack a-broken: oagfx.yaml: "));

    // A pack the player turned off is left out before the lookup is made,
    // so the other pack's model shows; with both off the mod's own does.
    // A name that is no installed pack's changes nothing.
    const auto drawn_without = [&](std::vector<std::string> off,
                                   std::span<const fs::path> with = {}) {
        const auto lookup = load_installed_replacements(graphics, "totala", nullptr, with, {}, off);
        return lookup ? std::string(lookup->model("objects3d/lode.3do", {}).pack_id)
                      : std::string("none");
    };
    OA_CHECK(drawn_without({}) == "one");
    OA_CHECK(drawn_without({"one"}) == "two");
    OA_CHECK(drawn_without({"two"}) == "one");
    OA_CHECK(drawn_without({"one", "two"}) == "none");
    OA_CHECK(drawn_without({"gone"}) == "one");
    OA_CHECK(drawn_without({"one", "two"}, carried) == "carried");
    // A pack a mod carries stays, also where its id is one that is off: it
    // comes and goes with the mod.
    OA_CHECK(drawn_without({"carried", "one", "two"}, carried) == "carried");
    // The same for a picture the processor draws, which reads the models alone.
    const auto processor_drawn_without = [&](std::vector<std::string> off,
                                             std::span<const fs::path> with = {}) {
        renderer::Capabilities claims;
        claims.replacement_models = true;
        const auto lookup =
            load_installed_replacements(claims, graphics, "totala", nullptr, with, {}, off);
        return lookup ? std::string(lookup->model("objects3d/lode.3do", {}).pack_id)
                      : std::string("none");
    };
    OA_CHECK(processor_drawn_without({}) == "one");
    OA_CHECK(processor_drawn_without({"one"}) == "two");
    OA_CHECK(processor_drawn_without({"two"}) == "one");
    OA_CHECK(processor_drawn_without({"one", "two"}) == "none");
    OA_CHECK(processor_drawn_without({"carried", "one", "two"}, carried) == "carried");
    // A pack that is off is not read, so it adds no note either.
    notes.clear();
    static_cast<void>(load_installed_replacements(
        graphics, "totala", &notes, {}, {}, std::vector<std::string>{"a-broken"}
    ));
    OA_CHECK(notes.empty());

    // With room for the five bytes of its model and three of its picture's
    // four, a pack's model is kept and the picture is passed over alone, for
    // either kind of picture; with room for both nothing is noted.
    const auto held_within = [&](const renderer::Capabilities& claims, std::size_t most) {
        notes.clear();
        const auto lookup = load_installed_replacements(
            claims,
            graphics,
            "totala",
            &notes,
            {},
            {},
            std::vector<std::string>{"a-broken", "two"},
            most
        );
        return lookup ? lookup->held_parts().model_bytes * 10 + lookup->held_parts().picture_bytes
                      : 0;
    };
    renderer::Capabilities processor;
    processor.replacement_models = true;
    for (const renderer::Capabilities& claims : {full, processor}) {
        OA_CHECK(held_within(claims, 9) == 54 && notes.empty());
        OA_CHECK(held_within(claims, 8) == 50);
        OA_CHECK(
            notes == std::vector<std::string>{
                         "graphics pack one: one/body: the packs' memory on this machine is full; "
                         "the game's own picture is drawn"
                     }
        );
    }

    // A shader package a mod carries is no graphics pack, and is still read.
    const std::vector<fs::path> shader{
        fs::path(OA_GRAPHICS_PACK_EXAMPLES) / "shaders" / "damage-flash"
    };
    OA_CHECK(materials::installed_packs(scratch / "none", "totala", shader).empty());
    notes.clear();
    const auto shaded = load_installed_replacements(scratch / "none", "totala", &notes, shader);
    OA_CHECK(shaded != nullptr && shaded->installed_shaders().size() == 1 && notes.empty());
    // For a name that is no game it is not read, as no pack is.
    for (const char* id : {"nope", "", "iron-plague"})
        OA_CHECK(load_installed_replacements(scratch / "none", id, &notes, shader) == nullptr);
    OA_CHECK(notes.empty());
}

/// Checks which ready shader takes a unit that is both cloaked and recently hit.
void check_shader_packages() {
    namespace fs = std::filesystem;
    namespace shaders = oa::present::shader_packs;
    const LiveClaimsGuard guard;
    renderer::Capabilities full;
    full.programmable_materials = true;
    set_live_claims(full);
    const fs::path example = OA_GRAPHICS_PACK_EXAMPLES;
    const fs::path cloak = example / "shaders/predator-cloak";
    const fs::path flash = example / "shaders/damage-flash";
    const auto scratch = oa::test::make_scratch_directory("oa-unit-shaders-");
    const auto other = scratch / "other";
    const auto broken = scratch / "broken";
    // Neither has a source. Only the shader for this game should need one.
    for (const auto& folder : {other, broken}) {
        fs::create_directory(folder);
        fs::copy_file(cloak / "oashader.yaml", folder / "oashader.yaml");
    }
    std::ofstream(other / "oashader.yaml", std::ios::app) << "supportedGames: [kingdoms]\n";

    const auto check = [&](const std::vector<fs::path>& folders,
                           std::size_t count,
                           std::string_view winner,
                           bool expect_note = false) {
        std::vector<std::string> notes;
        std::string error;
        const auto lookup =
            materials::lookup_from_installed_folders(folders, true, "totala", error, &notes);
        OA_CHECK(lookup && error.empty());
        OA_CHECK(notes.size() == (expect_note ? 1U : 0U));
        if (expect_note && !notes.empty()) {
            OA_CHECK(notes.front().find("broken") != std::string::npos);
            OA_CHECK(notes.front().find("predator-cloak.glsl") != std::string::npos);
        }
        if (!lookup)
            return;
        bind_drawing_replacements(lookup.get());
        OA_CHECK(bound_drawing_replacements() == lookup.get());
        shaders::UnitShading shading;
        shading.set_shaders(lookup->installed_shaders());
        OA_CHECK(shading.shaders().size() == count);
        for (std::size_t i = 0; i < shading.shaders().size(); ++i)
            shading.set_state(i, shaders::ShaderState::ready);
        shaders::UnitState hit;
        hit.cloaked = true;
        hit.damage_countdown = 1;
        const auto chosen = shading.choose(hit, {}, 0);
        OA_CHECK(chosen && shading.shaders()[chosen->shader].shader.manifest.id == winner);
        if (count > 1) {
            hit.damage_countdown = 0;
            const auto unhurt = shading.choose(hit, {}, 0);
            OA_CHECK(
                unhurt && shading.shaders()[unhurt->shader].shader.manifest.id == "predator-cloak"
            );
        }
        bind_drawing_replacements(nullptr);
    };
    check({cloak}, 1, "predator-cloak");
    check({flash}, 1, "damage-flash");
    // The pack lists Predator Cloak first, ahead of its own Damage Flash.
    check({flash, example}, 3, "damage-flash");
    check({cloak, flash}, 2, "damage-flash");
    check({flash, cloak}, 2, "damage-flash");
    check({other, flash, broken}, 1, "damage-flash", true);
    fs::remove_all(scratch);
}

/// A pack that holds a map's sun and nothing else lights that map, and
/// gives none once the player turns it off.
void check_a_pack_of_suns_alone() {
    namespace fs = std::filesystem;
    const LiveClaimsGuard guard;
    const fs::path scratch = oa::test::make_scratch_directory("oa-suns-alone-");

    struct ScratchGuard {
        fs::path path;

        ~ScratchGuard() {
            std::error_code ignored;
            fs::remove_all(path, ignored);
            bind_drawing_replacements(nullptr);
        }
    } scratch_guard{scratch};

    write_bytes(
        scratch / "dawn" / "oagfx.yaml",
        "oagfx: 1\nid: dawn\nname: Dawn\nversion: \"1.0\"\nauthor:\n"
        "  name: The Open Annihilation Authors\nlicence: Original work.\n"
        "suns:\n  - map: \"maps/dry.tnt\"\n    direction: [192, 224, 160]\n"
    );
    oa::present::renderer::Capabilities full;
    full.programmable_materials = true;
    full.uses_card = true;
    set_live_claims(full);
    std::vector<std::string> notes;
    const auto lookup = load_installed_replacements(scratch, "totala", &notes);
    OA_CHECK(notes.empty());
    OA_CHECK(lookup != nullptr);
    bind_drawing_replacements(lookup.get(), "dry");
    const materials::MapLight light = materials::draw_light();
    OA_CHECK(light.enabled);
    OA_CHECK(light.sun_x == 192 && light.sun_y == 224 && light.sun_z == 160);
    // Every face keeps the game's own picture.
    OA_CHECK(bound_drawing_replacements() == nullptr);

    const std::vector<std::string> off{"dawn"};
    OA_CHECK(load_installed_replacements(scratch, "totala", nullptr, {}, {}, off) == nullptr);
    // A picture that reads the models alone has none to read.
    oa::present::renderer::Capabilities processor;
    processor.replacement_models = true;
    OA_CHECK(
        load_installed_replacements(processor, scratch, "totala", nullptr, {}, {}, {}) == nullptr
    );
}

/// The played map's sun is the one the card bakes with. Another map, an empty
/// name, or no lookup leaves the sun off.
void check_the_played_map_sun() {
    const LiveClaimsGuard guard;
    oa::present::renderer::Capabilities full;
    full.programmable_materials = true;
    full.uses_card = true;
    set_live_claims(full);

    materials::Lookup lookup;
    const std::vector<uint8_t> red{255, 0, 0, 255};
    materials::TextureAsset asset;
    asset.name = "panel";
    asset.picture = {1, 1, red};
    OA_CHECK(lookup.install(asset).status == materials::InstallStatus::installed);
    OA_CHECK(
        lookup.install_sun("dry", 255, 128, 128).status == materials::InstallStatus::installed
    );

    bind_drawing_replacements(&lookup, "dry");
    const materials::MapLight on = materials::draw_light();
    OA_CHECK(on.enabled);
    OA_CHECK(on.sun_x == 255);
    OA_CHECK(on.sun_y == 128);
    OA_CHECK(on.sun_z == 128);
    std::vector<uint8_t> storage;
    const std::span<const uint8_t> lit =
        materials::lit_card_pixels(red, 1, "panel", 1, {}, storage);
    OA_CHECK(lit.size() == 4);
    if (lit.size() == 4) {
        OA_CHECK(lit[0] == 40);
        OA_CHECK(lit[1] == 0);
        OA_CHECK(lit[2] == 0);
        OA_CHECK(lit[3] == 255);
    }

    bind_drawing_replacements(&lookup, "dry");
    OA_CHECK(card_face_picture("panel", false, 0).truecolour);
    OA_CHECK(materials::draw_light().enabled);
    OA_CHECK(materials::draw_light().sun_x == 255);

    bind_drawing_replacements(&lookup, "sea");
    OA_CHECK(!materials::draw_light().enabled);
    bind_drawing_replacements(&lookup, {});
    OA_CHECK(!materials::draw_light().enabled);
    bind_drawing_replacements(nullptr, "dry");
    OA_CHECK(!materials::draw_light().enabled);
    OA_CHECK(materials::card_lookup() == nullptr);

    // A lookup of a sun alone binds the sun and no faces. A picture the
    // processor draws after it has no sun either.
    materials::Lookup only_sun;
    OA_CHECK(
        only_sun.install_sun("dry", 255, 128, 128).status == materials::InstallStatus::installed
    );
    bind_drawing_replacements(&only_sun, "dry");
    OA_CHECK(bound_drawing_replacements() == nullptr);
    OA_CHECK(materials::draw_light().enabled);
    bind_model_replacements(nullptr);
    OA_CHECK(!materials::draw_light().enabled);
}

} // namespace

int main() {
    check_sampling();
    check_the_picture_that_is_drawing();
    check_a_unit_with_a_replacement();
    check_replacement_policy();
    test_an_installed_pack_changes_one_frame();
    check_the_graphics_folder();
    check_the_installed_packs();
    check_shader_packages();
    check_the_played_map_sun();
    check_a_pack_of_suns_alone();
    return oa::test::check_exit_status();
}
