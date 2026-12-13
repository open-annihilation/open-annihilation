// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A unit's faces sampled from a truecolour picture of any size in place of a
// palette frame. The owner's team colour still selects a team texture's
// frame. The classic model image does not read the replacement.

#include "oa/present/gpu_world/face_textures.hpp"

#include "oa/present/display.hpp"
#include "oa/present/materials.hpp"
#include "oa/present/model/model_draw.hpp"
#include "oa/present/model/model_library.hpp"
#include "oa/present/renderer.hpp"
#include "oa/sim/model_runtime/instance.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <memory>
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
            build_model_mesh(*model, *prepared, library.textures, palette, gamma, built);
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
    Sprite sprite{};
    sprite.width = static_cast<uint16_t>(wide);
    sprite.height = static_cast<uint16_t>(deep);
    sprite.data = indices.data();
    FacePicture palette_face;
    palette_face.palette_frame = &sprite;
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
    OA_CHECK(!held.truecolour && held.palette_frame == &plain->sequence->frames[0]);
    const FacePicture no_lookup = face_picture(*plain, 0, 0, true, nullptr);
    OA_CHECK(!no_lookup.truecolour && no_lookup.palette_frame == held.palette_frame);
    materials::Lookup empty_lookup;
    const FacePicture no_picture = face_picture(*plain, 0, 0, true, &empty_lookup);
    OA_CHECK(!no_picture.truecolour);

    const FacePicture team_frame = face_picture(*logo, team_colour, 0, true, &lookup);
    OA_CHECK(
        !team_frame.truecolour && team_frame.palette_frame == &logo->sequence->frames[team_colour]
    );
    const FacePicture team_missing = face_picture(*logo, 10, 0, true, &lookup);
    OA_CHECK(!team_missing.truecolour && team_missing.palette_frame == nullptr);

    MeshTexture blink;
    blink.name = "blink";
    blink.sequence = &scene.library.textures.sequences.at("blink");
    blink.kind = TextureKind::animated;
    blink.frame_count = 3;
    const FacePicture blink0 = face_picture(blink, 0, 0, false, nullptr);
    const FacePicture blink2 = face_picture(blink, 0, 2, false, nullptr);
    OA_CHECK(blink0.palette_frame == &blink.sequence->frames[0]);
    OA_CHECK(blink2.palette_frame == &blink.sequence->frames[2]);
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
    OA_CHECK(logo_still.palette_frame == &logo->sequence->frames[team_colour]);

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

} // namespace

int main() {
    check_sampling();
    check_the_picture_that_is_drawing();
    check_a_unit_with_a_replacement();
    return oa::test::check_exit_status();
}
