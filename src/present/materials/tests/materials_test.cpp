// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// With nothing installed, a resolve is the original picture. A set that
// replaces one texture and one model is what the lookup returns until that
// set is removed, and then the original picture is returned again.

#include "oa/present/materials.hpp"
#include "oa/present/materials/installed_pack.hpp"

#include "oa/test/check.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <new>
#include <span>
#include <string>
#include <vector>

#if defined(_WIN32)
#include <malloc.h>
#endif

/// Allocations made through the test's replacements of operator new.
std::size_t g_allocations = 0;

void* operator new(std::size_t size) {
    ++g_allocations;
    if (void* pointer = std::malloc(size == 0 ? 1 : size))
        return pointer;
    throw std::bad_alloc();
}

void* operator new(std::size_t size, std::align_val_t alignment) {
    ++g_allocations;
    std::size_t align = static_cast<std::size_t>(alignment);
    if (align < sizeof(void*))
        align = sizeof(void*);
    if (size == 0)
        size = align;
    void* pointer = nullptr;
#if defined(_WIN32)
    pointer = _aligned_malloc(size, align);
    if (pointer == nullptr)
        throw std::bad_alloc();
#else
    if (posix_memalign(&pointer, align, size) != 0)
        throw std::bad_alloc();
#endif
    return pointer;
}

/// Frees a block the aligned operator new above returned.
void release_aligned(void* pointer) noexcept {
#if defined(_WIN32)
    _aligned_free(pointer);
#else
    std::free(pointer);
#endif
}

void* operator new[](std::size_t size) {
    return operator new(size);
}

void* operator new[](std::size_t size, std::align_val_t alignment) {
    return operator new(size, alignment);
}

void operator delete(void* pointer) noexcept {
    std::free(pointer);
}

void operator delete(void* pointer, std::size_t) noexcept {
    std::free(pointer);
}

void operator delete(void* pointer, std::align_val_t) noexcept {
    release_aligned(pointer);
}

void operator delete(void* pointer, std::size_t, std::align_val_t) noexcept {
    release_aligned(pointer);
}

void operator delete[](void* pointer) noexcept {
    std::free(pointer);
}

void operator delete[](void* pointer, std::size_t) noexcept {
    std::free(pointer);
}

void operator delete[](void* pointer, std::align_val_t) noexcept {
    release_aligned(pointer);
}

void operator delete[](void* pointer, std::size_t, std::align_val_t) noexcept {
    release_aligned(pointer);
}

namespace materials = oa::present::materials;

namespace {

/// Reports whether two byte spans hold the same bytes.
bool same(std::span<const uint8_t> left, std::span<const uint8_t> right) {
    return std::equal(left.begin(), left.end(), right.begin(), right.end());
}

/// A picture whose pixels are `pixels`.
materials::Picture view(const std::vector<uint8_t>& pixels, uint32_t width, uint32_t height) {
    return materials::Picture{width, height, pixels};
}

/// A base colour and no map is a plain material.
void test_a_colour_alone_names_no_map() {
    const materials::Material material = materials::colour_only(materials::Colour{8, 16, 24, 255});
    OA_CHECK(materials::plain(material));
    OA_CHECK(material.base_colour.red == 8);
    OA_CHECK(material.base_colour.green == 16);
    OA_CHECK(material.base_colour.blue == 24);
    OA_CHECK(material.base_colour.alpha == 255);

    materials::Material mapped = material;
    mapped.normal = "normal";
    OA_CHECK(!materials::plain(mapped));
    mapped = material;
    mapped.base = "base";
    OA_CHECK(!materials::plain(mapped));
    mapped = material;
    mapped.blend = materials::Blend::alpha;
    OA_CHECK(!materials::plain(mapped));
    mapped = material;
    mapped.team_count = 1;
    OA_CHECK(!materials::plain(mapped));
    mapped = material;
    mapped.format = materials::PixelFormat::r8;
    OA_CHECK(!materials::plain(mapped));
    mapped = material;
    mapped.frames = 2;
    OA_CHECK(!materials::plain(mapped));
    mapped = material;
    mapped.roughness_factor = 0.5F;
    OA_CHECK(!materials::plain(mapped));
}

/// An empty lookup returns the caller's picture and model bytes.
void test_nothing_installed_returns_the_original() {
    materials::Lookup lookup;
    const std::vector<uint8_t> original{1, 1, 1, 255, 2, 2, 2, 255, 3, 3, 3, 255, 4, 4, 4, 255};
    const std::vector<uint8_t> model{9, 8, 7, 6};

    const materials::ResolvedTexture picture = lookup.texture("Logo", view(original, 2, 2));
    OA_CHECK(!picture.enhanced);
    OA_CHECK(picture.picture.width == 2);
    OA_CHECK(picture.picture.height == 2);
    OA_CHECK(picture.picture.pixels.data() == original.data());
    OA_CHECK(same(picture.picture.pixels, original));

    const materials::ResolvedModel bytes = lookup.model("ARMCOM.3DO", model);
    OA_CHECK(!bytes.enhanced);
    OA_CHECK(bytes.bytes.data() == model.data());
    OA_CHECK(same(bytes.bytes, model));
    OA_CHECK(original[0] == 1);
    OA_CHECK(model[0] == 9);
}

/// One texture and one model replace the originals until they are removed.
void test_a_set_replaces_one_texture_and_one_model() {
    materials::Lookup lookup;
    const std::vector<uint8_t> caller_picture{
        1, 1, 1, 255, 2, 2, 2, 255, 3, 3, 3, 255, 4, 4, 4, 255
    };
    const std::vector<uint8_t> replacement_picture{
        9, 0, 0, 255, 0, 9, 0, 255, 0, 0, 9, 255, 9, 9, 9, 255
    };
    const std::vector<uint8_t> caller_model{1, 0, 0, 1};
    const std::vector<uint8_t> replacement_model{2, 0, 0, 2};
    const std::vector<uint8_t> other_picture{5, 5, 5, 255};

    std::vector<uint8_t> installed_picture = replacement_picture;
    materials::TextureAsset texture;
    texture.name = "Logo";
    texture.picture = view(installed_picture, 2, 2);
    const materials::InstallResult texture_result = lookup.install(texture);
    OA_CHECK(texture_result.status == materials::InstallStatus::installed);
    OA_CHECK(texture_result.reason == materials::Refusal::none);
    installed_picture[0] = 0;

    materials::ModelAsset model;
    model.name = "ARMCOM.3DO";
    model.bytes = replacement_model;
    const materials::InstallResult model_result = lookup.install(model);
    OA_CHECK(model_result.status == materials::InstallStatus::installed);
    OA_CHECK(lookup.texture_count() == 1);
    OA_CHECK(lookup.model_count() == 1);

    const materials::ResolvedTexture picture = lookup.texture("logo", view(caller_picture, 2, 2));
    OA_CHECK(picture.enhanced);
    OA_CHECK(picture.picture.width == 2);
    OA_CHECK(picture.picture.height == 2);
    OA_CHECK(picture.picture.pixels.data() != caller_picture.data());
    OA_CHECK(same(picture.picture.pixels, replacement_picture));
    OA_CHECK(picture.picture.pixels[0] == 9);

    const materials::ResolvedModel bytes = lookup.model("armcom.3do", caller_model);
    OA_CHECK(bytes.enhanced);
    OA_CHECK(bytes.bytes.data() != caller_model.data());
    OA_CHECK(same(bytes.bytes, replacement_model));

    const materials::ResolvedTexture other = lookup.texture("core", view(other_picture, 1, 1));
    OA_CHECK(!other.enhanced);
    OA_CHECK(other.picture.pixels.data() == other_picture.data());

    const materials::ResolvedModel not_a_model = lookup.model("logo", caller_model);
    OA_CHECK(!not_a_model.enhanced);
    OA_CHECK(not_a_model.bytes.data() == caller_model.data());

    const materials::ResolvedTexture not_a_texture =
        lookup.texture("armcom.3do", view(caller_picture, 2, 2));
    OA_CHECK(!not_a_texture.enhanced);
    OA_CHECK(not_a_texture.picture.pixels.data() == caller_picture.data());

    OA_CHECK(lookup.remove_texture("LOGO"));
    OA_CHECK(lookup.remove_model("Armcom.3do"));
    OA_CHECK(!lookup.remove_texture("logo"));
    OA_CHECK(lookup.texture_count() == 0);
    OA_CHECK(lookup.model_count() == 0);

    const materials::ResolvedTexture restored = lookup.texture("logo", view(caller_picture, 2, 2));
    OA_CHECK(!restored.enhanced);
    OA_CHECK(restored.picture.width == 2);
    OA_CHECK(restored.picture.height == 2);
    OA_CHECK(restored.picture.pixels.data() == caller_picture.data());
    OA_CHECK(same(restored.picture.pixels, caller_picture));

    const materials::ResolvedModel restored_model = lookup.model("armcom.3do", caller_model);
    OA_CHECK(!restored_model.enhanced);
    OA_CHECK(restored_model.bytes.data() == caller_model.data());
    OA_CHECK(same(restored_model.bytes, caller_model));
}

/// Clearing the lookup returns the original picture.
void test_clear_returns_the_caller_picture() {
    materials::Lookup lookup;
    const std::vector<uint8_t> original{4, 3, 2, 1};
    const std::vector<uint8_t> replacement{8, 7, 6, 5};
    const std::vector<uint8_t> model{1, 2, 3};

    materials::TextureAsset texture;
    texture.name = "logo";
    texture.picture = view(replacement, 1, 1);
    materials::ModelAsset enhanced;
    enhanced.name = "armcom.3do";
    enhanced.bytes = model;
    OA_CHECK(lookup.install(texture).status == materials::InstallStatus::installed);
    OA_CHECK(lookup.install(enhanced).status == materials::InstallStatus::installed);
    lookup.clear();

    const materials::ResolvedTexture picture = lookup.texture("logo", view(original, 1, 1));
    OA_CHECK(!picture.enhanced);
    OA_CHECK(picture.picture.pixels.data() == original.data());
    OA_CHECK(same(picture.picture.pixels, original));
    OA_CHECK(!lookup.has_model("armcom.3do"));
}

/// A second install of the same name, apart from case, replaces the first.
void test_a_second_install_replaces() {
    materials::Lookup lookup;
    const std::vector<uint8_t> first{1, 0, 0, 255};
    const std::vector<uint8_t> second{0, 1, 0, 255};
    materials::TextureAsset asset;
    asset.name = "Logo";
    asset.picture = view(first, 1, 1);
    OA_CHECK(lookup.install(asset).status == materials::InstallStatus::installed);
    asset.name = "logo";
    asset.picture = view(second, 1, 1);
    const materials::InstallResult replaced = lookup.install(asset);
    OA_CHECK(replaced.status == materials::InstallStatus::replaced);
    OA_CHECK(lookup.texture_count() == 1);
    const materials::ResolvedTexture picture = lookup.texture("LOGO", view(first, 1, 1));
    OA_CHECK(picture.enhanced);
    OA_CHECK(same(picture.picture.pixels, second));
}

/// A trailing space is a different name, and an empty name matches nothing.
void test_a_name_that_differs_by_more_than_case_stays() {
    materials::Lookup lookup;
    const std::vector<uint8_t> picture{1, 2, 3, 4};
    materials::TextureAsset asset;
    asset.name = "arm";
    asset.picture = view(picture, 1, 1);
    OA_CHECK(lookup.install(asset).status == materials::InstallStatus::installed);
    OA_CHECK(!lookup.has_texture("arm "));
    OA_CHECK(!lookup.has_texture(""));
}

/// A refused install leaves the lookup empty.
void test_refusals_leave_the_lookup_unchanged() {
    materials::Lookup lookup;
    const std::vector<uint8_t> pixel{1, 2, 3, 4};
    materials::TextureAsset asset;
    asset.name = "";
    asset.picture = view(pixel, 1, 1);
    OA_CHECK(lookup.install(asset).reason == materials::Refusal::empty_name);

    const std::string long_name(materials::max_name_bytes + 1, 'a');
    asset.name = long_name;
    OA_CHECK(lookup.install(asset).reason == materials::Refusal::name_too_long);

    asset.name = "logo";
    asset.picture = view(pixel, 2, 2);
    OA_CHECK(lookup.install(asset).reason == materials::Refusal::picture_size);

    asset.picture = materials::Picture{0, 1, pixel};
    OA_CHECK(lookup.install(asset).reason == materials::Refusal::picture_size);

    materials::ModelAsset model;
    model.name = "";
    model.bytes = pixel;
    OA_CHECK(lookup.install(model).reason == materials::Refusal::empty_name);
    model.name = "unit";
    model.bytes = {};
    OA_CHECK(lookup.install(model).reason == materials::Refusal::model_size);

    OA_CHECK(lookup.texture_count() == 0);
    OA_CHECK(lookup.model_count() == 0);
    OA_CHECK(!lookup.has_texture("logo"));
    OA_CHECK(!lookup.remove_texture(std::string(materials::max_name_bytes + 1, 'b')));
}

/// The catalogue stops at max_assets, and replacing an installed name still works.
void test_a_full_catalogue_refuses_another_asset() {
    materials::Lookup lookup;
    const std::vector<uint8_t> pixel{9, 9, 9, 255};
    for (std::size_t index = 0; index < materials::max_assets; ++index) {
        const std::string name = "t" + std::to_string(index);
        materials::TextureAsset asset;
        asset.name = name;
        asset.picture = view(pixel, 1, 1);
        const materials::InstallResult result = lookup.install(asset);
        OA_CHECK(result.status == materials::InstallStatus::installed);
    }
    OA_CHECK(lookup.texture_count() == materials::max_assets);

    materials::TextureAsset extra;
    extra.name = "one-more";
    extra.picture = view(pixel, 1, 1);
    const materials::InstallResult refused = lookup.install(extra);
    OA_CHECK(refused.status == materials::InstallStatus::refused);
    OA_CHECK(refused.reason == materials::Refusal::catalogue_full);

    materials::ModelAsset model;
    model.name = "unit.3do";
    model.bytes = pixel;
    OA_CHECK(lookup.install(model).reason == materials::Refusal::catalogue_full);

    materials::TextureAsset again;
    again.name = "t0";
    again.picture = view(pixel, 1, 1);
    OA_CHECK(lookup.install(again).status == materials::InstallStatus::replaced);
    OA_CHECK(lookup.texture_count() == materials::max_assets);

    OA_CHECK(lookup.remove_texture("t0"));
    OA_CHECK(lookup.install(extra).status == materials::InstallStatus::installed);
    OA_CHECK(lookup.install(model).reason == materials::Refusal::catalogue_full);
}

/// A map the lookup cannot supply is dropped, and the base colour stays.
void test_a_missing_map_leaves_the_base_colour() {
    materials::Lookup lookup;
    materials::Material material = materials::colour_only(materials::Colour{10, 20, 30, 255});
    material.base = "base";
    material.normal = "normal";
    material.roughness = "rough";
    material.emissive = "glow";
    material.team_colour = "team";

    const materials::Material bare = materials::material_in_effect(material, lookup);
    OA_CHECK(materials::plain(bare));
    OA_CHECK(bare.base_colour.red == 10);
    OA_CHECK(bare.base_colour.green == 20);
    OA_CHECK(bare.base_colour.blue == 30);
    OA_CHECK(bare.base_colour.alpha == 255);

    const std::vector<uint8_t> pixel{1, 2, 3, 4};
    materials::TextureAsset asset;
    asset.name = "Normal";
    asset.picture = view(pixel, 1, 1);
    OA_CHECK(lookup.install(asset).status == materials::InstallStatus::installed);

    const materials::Material kept = materials::material_in_effect(material, lookup);
    OA_CHECK(kept.normal == "normal");
    OA_CHECK(kept.base.empty());
    OA_CHECK(kept.roughness.empty());
    OA_CHECK(kept.emissive.empty());
    OA_CHECK(kept.team_colour.empty());
    OA_CHECK(kept.base_colour.green == 20);
    OA_CHECK(!materials::plain(material));
}

/// A higher priority wins, and removing it restores the other pack.
void test_priority_and_removing_a_pack() {
    materials::Lookup lookup;
    const std::vector<uint8_t> low_pixel{1, 0, 0, 255};
    const std::vector<uint8_t> high_pixel{0, 1, 0, 255};
    const std::vector<uint8_t> original{9, 9, 9, 255};
    materials::TextureAsset asset;
    asset.name = "logo";
    asset.picture = view(low_pixel, 1, 1);
    materials::AssetSource low;
    low.pack_id = "low-pack";
    low.priority = 1;
    OA_CHECK(lookup.install(asset, low).status == materials::InstallStatus::installed);
    asset.picture = view(high_pixel, 1, 1);
    materials::AssetSource high;
    high.pack_id = "high-pack";
    high.priority = 5;
    OA_CHECK(lookup.install(asset, high).status == materials::InstallStatus::installed);
    OA_CHECK(lookup.texture_count() == 1);

    const materials::ResolvedTexture winner = lookup.texture("LOGO", view(original, 1, 1));
    OA_CHECK(winner.enhanced);
    OA_CHECK(same(winner.picture.pixels, high_pixel));

    OA_CHECK(lookup.remove_pack("high-pack"));
    const materials::ResolvedTexture restored = lookup.texture("logo", view(original, 1, 1));
    OA_CHECK(restored.enhanced);
    OA_CHECK(same(restored.picture.pixels, low_pixel));

    materials::AssetSource again = low;
    asset.picture = view(high_pixel, 1, 1);
    OA_CHECK(lookup.install(asset, again).status == materials::InstallStatus::replaced);
    OA_CHECK(lookup.remove_texture("logo"));
    OA_CHECK(!lookup.texture("logo", view(original, 1, 1)).enhanced);
}

/// Equal priority: the later install wins. An exact frame beats a higher priority.
void test_later_install_and_an_exact_frame() {
    const std::vector<uint8_t> first{1, 0, 0, 255};
    const std::vector<uint8_t> second{0, 1, 0, 255};
    const std::vector<uint8_t> framed{0, 0, 1, 255};
    const std::vector<uint8_t> original{4, 4, 4, 255};

    materials::Lookup lookup;
    materials::TextureAsset asset;
    asset.name = "blink";
    asset.picture = view(first, 1, 1);
    materials::AssetSource early;
    early.pack_id = "early";
    OA_CHECK(lookup.install(asset, early).status == materials::InstallStatus::installed);
    asset.picture = view(second, 1, 1);
    materials::AssetSource later;
    later.pack_id = "later";
    OA_CHECK(lookup.install(asset, later).status == materials::InstallStatus::installed);
    OA_CHECK(same(lookup.texture("blink", view(original, 1, 1)).picture.pixels, second));

    materials::Lookup frames;
    asset.frame = -1;
    asset.picture = view(first, 1, 1);
    materials::AssetSource wide;
    wide.pack_id = "wide";
    wide.priority = 100;
    OA_CHECK(frames.install(asset, wide).status == materials::InstallStatus::installed);
    asset.frame = 2;
    asset.picture = view(framed, 1, 1);
    materials::AssetSource exact;
    exact.pack_id = "exact";
    OA_CHECK(frames.install(asset, exact).status == materials::InstallStatus::installed);
    OA_CHECK(frames.texture_count() == 1);
    OA_CHECK(same(frames.texture("blink", view(original, 1, 1), 2).picture.pixels, framed));
    OA_CHECK(same(frames.texture("blink", view(original, 1, 1), 0).picture.pixels, first));
    OA_CHECK(same(frames.texture("BLINK", view(original, 1, 1)).picture.pixels, first));
}

/// A separator and letter case name one file. The extension stays.
void test_a_separator_folds_and_the_extension_stays() {
    materials::Lookup lookup;
    const std::vector<uint8_t> pixel{8, 7, 6, 5};
    materials::TextureAsset asset;
    asset.name = "textures\\Logo.PCX";
    asset.picture = view(pixel, 1, 1);
    OA_CHECK(lookup.install(asset).status == materials::InstallStatus::installed);
    OA_CHECK(lookup.has_texture("textures/logo.pcx"));
    OA_CHECK(!lookup.has_texture("textures/logo"));
    OA_CHECK(!lookup.has_texture("textures//logo.pcx"));
    const materials::ResolvedTexture found =
        lookup.texture("textures\\logo.pcx", view(pixel, 1, 1));
    OA_CHECK(found.enhanced);
    OA_CHECK(same(found.picture.pixels, pixel));
}

/// The byte cap counts every source, and a refused move leaves the caller's buffer.
void test_the_byte_cap_and_a_moved_model() {
    materials::Lookup tiny(4);
    const std::vector<uint8_t> pixel{1, 2, 3, 4};
    materials::TextureAsset asset;
    asset.name = "one";
    asset.picture = view(pixel, 1, 1);
    OA_CHECK(tiny.install(asset).status == materials::InstallStatus::installed);
    asset.name = "two";
    OA_CHECK(tiny.install(asset).reason == materials::Refusal::byte_cap);
    asset.name = "one";
    OA_CHECK(tiny.install(asset).status == materials::InstallStatus::replaced);

    std::vector<uint8_t> refused_model(64, 3);
    OA_CHECK(tiny.install("unit", refused_model).reason == materials::Refusal::byte_cap);
    OA_CHECK(refused_model.size() == 64);
    OA_CHECK(refused_model[0] == 3);

    materials::Lookup lookup;
    std::vector<uint8_t> model(1024 * 1024, 7);
    const uint8_t* const pointer = model.data();
    OA_CHECK(lookup.install("unit.3do", model).status == materials::InstallStatus::installed);
    OA_CHECK(model.empty());
    const std::vector<uint8_t> original{1};
    const materials::ResolvedModel resolved = lookup.model("UNIT.3DO", original);
    OA_CHECK(resolved.enhanced);
    OA_CHECK(resolved.bytes.data() == pointer);
    OA_CHECK(resolved.bytes.size() == 1024 * 1024);
    OA_CHECK(resolved.bytes[0] == 7);
}

/// An empty lookup resolves any name, and a refused picture builds no lookup.
void test_an_empty_resolve_allocates_nothing() {
    materials::Lookup lookup;
    const std::vector<uint8_t> pixel{1, 2, 3, 4};
    const materials::Picture picture = view(pixel, 1, 1);
    const std::string longer_than_a_short_string(64, 'n');
    const std::string past_the_limit(materials::max_name_bytes + 32, 'm');
    const std::size_t before = g_allocations;
    const materials::ResolvedTexture named = lookup.texture(longer_than_a_short_string, picture);
    const materials::ResolvedTexture huge = lookup.texture(past_the_limit, picture);
    const materials::ResolvedModel model = lookup.model(past_the_limit, pixel);
    const std::unique_ptr<materials::Lookup> gated = materials::make_lookup(false);
    const std::size_t after = g_allocations;

    OA_CHECK(after == before);
    OA_CHECK(!named.enhanced);
    OA_CHECK(named.picture.pixels.data() == pixel.data());
    OA_CHECK(!huge.enhanced);
    OA_CHECK(huge.picture.pixels.data() == pixel.data());
    OA_CHECK(!model.enhanced);
    OA_CHECK(model.bytes.data() == pixel.data());
    OA_CHECK(gated == nullptr);
}

/// A model's surfaces and kept pieces are copied with it, and come back with
/// the bytes of the pack that wins the model.
void test_a_model_carries_its_surfaces_and_kept_pieces() {
    const std::vector<uint8_t> bytes{1, 2, 3};
    const std::vector<materials::ModelSurface> low_surfaces{{"body", "low/body", false}};
    const std::vector<std::string> low_pieces{"spinner"};
    materials::Lookup lookup;
    {
        // The lookup keeps its own copy of both lists.
        std::vector<materials::ModelSurface> surfaces = low_surfaces;
        std::vector<std::string> pieces = low_pieces;
        materials::ModelAsset asset;
        asset.name = "objects3d/lode.3do";
        asset.bytes = bytes;
        asset.surfaces = surfaces;
        asset.kept_pieces = pieces;
        OA_CHECK(lookup.install(asset, {"low", 1}).status == materials::InstallStatus::installed);
        surfaces[0].texture = "changed";
        pieces[0] = "changed";
    }
    const auto holds_low = [&](const materials::ResolvedModel& model) {
        return model.pack_id == "low" && model.surfaces.size() == 1 &&
               model.surfaces[0].material == "body" && model.surfaces[0].texture == "low/body" &&
               !model.surfaces[0].owner_colour && model.kept_pieces.size() == 1 &&
               model.kept_pieces[0] == "spinner";
    };
    const std::size_t before = g_allocations;
    const materials::ResolvedModel low = lookup.model("objects3d/lode.3do", {});
    OA_CHECK(g_allocations == before);
    OA_CHECK(holds_low(low));

    // Another pack that wins the model brings its own lists, here none and one.
    const std::vector<materials::ModelSurface> high_surfaces{
        {"body", "high/body", false}, {"flag", "high/flag", true}
    };
    materials::ModelAsset high;
    high.name = "objects3d/lode.3do";
    high.bytes = bytes;
    high.surfaces = high_surfaces;
    OA_CHECK(lookup.install(high, {"high", 2}).status == materials::InstallStatus::installed);
    const materials::ResolvedModel won = lookup.model("objects3d/lode.3do", {});
    OA_CHECK(won.pack_id == "high" && won.surfaces.size() == 2 && won.kept_pieces.empty());
    OA_CHECK(won.surfaces.size() == 2 && won.surfaces[1].owner_colour);

    // The pack's next install of the model replaces its lists too.
    high.surfaces = {};
    high.kept_pieces = low_pieces;
    OA_CHECK(lookup.install(high, {"high", 2}).status == materials::InstallStatus::replaced);
    const materials::ResolvedModel again = lookup.model("objects3d/lode.3do", {});
    OA_CHECK(again.surfaces.empty() && again.kept_pieces.size() == 1);

    OA_CHECK(lookup.remove_pack("high"));
    OA_CHECK(holds_low(lookup.model("objects3d/lode.3do", {})));
    const materials::ResolvedModel other = lookup.model("objects3d/other.3do", bytes);
    OA_CHECK(!other.enhanced && other.surfaces.empty() && other.kept_pieces.empty());
}

/// A playing id that is not a base game installs nothing, and the folders
/// are not opened.
void test_an_unknown_game_installs_nothing() {
    const std::filesystem::path missing = "this-folder-is-not-opened";
    const std::filesystem::path folders[]{missing};
    for (const char* id : {"nope", "", "iron-plague"}) {
        std::string error = "stale";
        const std::unique_ptr<materials::Lookup> lookup =
            materials::lookup_from_installed_folders(folders, true, id, error);
        OA_CHECK(lookup != nullptr);
        if (lookup != nullptr)
            OA_CHECK(lookup->texture_count() == 0);
        OA_CHECK(error == "the game is not known");
    }
}

/// A pack's shaders install from their folders; a shader that is refused
/// or missing is passed over alone with a note, and the pack's pictures and
/// other shaders still install.
void test_a_bad_shader_is_passed_over_alone() {
    namespace fs = std::filesystem;
    const fs::path scratch = fs::temp_directory_path() / "oa-materials-pack-shaders";
    std::error_code ignored;
    fs::remove_all(scratch, ignored);
    const fs::path pack = scratch / "example-units";
    fs::create_directories(pack);
    fs::copy(OA_GRAPHICS_PACK_EXAMPLES, pack, fs::copy_options::recursive);
    {
        std::ofstream manifest(pack / "oagfx.yaml", std::ios::app);
        manifest << "  - shaders/broken\n  - shaders/missing\n";
        fs::create_directories(pack / "shaders" / "broken");
        std::ofstream(pack / "shaders" / "broken" / "oashader.yaml")
            << "oashader: 1\nid: broken\nname: Broken\nversion: \"1.0\"\n"
               "author:\n  name: Someone\nlicence: Mine.\nstage: unit\nsource: broken.glsl\n";
        std::ofstream(pack / "shaders" / "broken" / "broken.glsl")
            << "// a\n// b\nlayout(location = 1) out vec4 extra;\n"
               "vec4 oa_unit_colour(vec4 standard) { return standard; }\n";
    }
    const fs::path folders[]{pack};
    std::string error;
    std::vector<std::string> notes;
    const std::unique_ptr<materials::Lookup> lookup =
        materials::lookup_from_installed_folders(folders, true, "totala", error, &notes);
    OA_CHECK(lookup != nullptr);
    OA_CHECK(error.empty());
    const auto noted = [&](const std::string& line) {
        return std::find(notes.begin(), notes.end(), line) != notes.end();
    };
    OA_CHECK(noted(
        "graphics pack example-units: shaders/broken: broken.glsl:3: 'layout' is not allowed: "
        "the engine declares every input and output; the shader is passed over"
    ));
    OA_CHECK(noted(
        "graphics pack example-units: shaders/missing: oashader.yaml: the file is missing; the "
        "shader is passed over"
    ));
    if (lookup != nullptr) {
        OA_CHECK(lookup->has_texture("armpanel3"));
        const auto shaders = lookup->installed_shaders();
        OA_CHECK(shaders.size() == 2);
        if (shaders.size() == 2) {
            OA_CHECK(shaders[0].shader.manifest.id == "predator-cloak");
            OA_CHECK(shaders[1].shader.manifest.id == "damage-flash");
            OA_CHECK(shaders[0].pack_id == "example-units");
            OA_CHECK(shaders[0].priority == 10);
            // The shader listed first comes first among the pack's own.
            OA_CHECK(shaders[0].order > shaders[1].order);
        }
    }
    fs::remove_all(scratch, ignored);
}

} // namespace

int main() {
    test_a_colour_alone_names_no_map();
    test_nothing_installed_returns_the_original();
    test_a_set_replaces_one_texture_and_one_model();
    test_clear_returns_the_caller_picture();
    test_a_second_install_replaces();
    test_a_name_that_differs_by_more_than_case_stays();
    test_refusals_leave_the_lookup_unchanged();
    test_a_full_catalogue_refuses_another_asset();
    test_a_missing_map_leaves_the_base_colour();
    test_priority_and_removing_a_pack();
    test_later_install_and_an_exact_frame();
    test_a_separator_folds_and_the_extension_stays();
    test_the_byte_cap_and_a_moved_model();
    test_an_empty_resolve_allocates_nothing();
    test_a_model_carries_its_surfaces_and_kept_pieces();
    test_an_unknown_game_installs_nothing();
    test_a_bad_shader_is_passed_over_alone();
    return oa::test::check_exit_status();
}
