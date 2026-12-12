// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// With nothing installed, a resolve is the original picture. A set that
// replaces one texture and one model is what the lookup returns until that
// set is removed, and then the original picture is returned again.

#include "oa/present/materials.hpp"

#include "oa/test/check.hpp"

#include <algorithm>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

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
    const std::vector<uint8_t> original_picture{
        1, 1, 1, 255, 2, 2, 2, 255, 3, 3, 3, 255, 4, 4, 4, 255
    };
    const std::vector<uint8_t> replacement_picture{
        9, 0, 0, 255, 0, 9, 0, 255, 0, 0, 9, 255, 9, 9, 9, 255
    };
    const std::vector<uint8_t> original_model{1, 0, 0, 1};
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

    const materials::ResolvedTexture picture = lookup.texture("logo", view(original_picture, 2, 2));
    OA_CHECK(picture.enhanced);
    OA_CHECK(picture.picture.width == 2);
    OA_CHECK(picture.picture.height == 2);
    OA_CHECK(picture.picture.pixels.data() != original_picture.data());
    OA_CHECK(same(picture.picture.pixels, replacement_picture));
    OA_CHECK(picture.picture.pixels[0] == 9);

    const materials::ResolvedModel bytes = lookup.model("armcom.3do", original_model);
    OA_CHECK(bytes.enhanced);
    OA_CHECK(bytes.bytes.data() != original_model.data());
    OA_CHECK(same(bytes.bytes, replacement_model));

    const materials::ResolvedTexture other = lookup.texture("core", view(other_picture, 1, 1));
    OA_CHECK(!other.enhanced);
    OA_CHECK(other.picture.pixels.data() == other_picture.data());

    const materials::ResolvedModel not_a_model = lookup.model("logo", original_model);
    OA_CHECK(!not_a_model.enhanced);
    OA_CHECK(not_a_model.bytes.data() == original_model.data());

    const materials::ResolvedTexture not_a_texture =
        lookup.texture("armcom.3do", view(original_picture, 2, 2));
    OA_CHECK(!not_a_texture.enhanced);
    OA_CHECK(not_a_texture.picture.pixels.data() == original_picture.data());

    OA_CHECK(lookup.remove_texture("LOGO"));
    OA_CHECK(lookup.remove_model("Armcom.3do"));
    OA_CHECK(!lookup.remove_texture("logo"));
    OA_CHECK(lookup.texture_count() == 0);
    OA_CHECK(lookup.model_count() == 0);

    const materials::ResolvedTexture restored =
        lookup.texture("logo", view(original_picture, 2, 2));
    OA_CHECK(!restored.enhanced);
    OA_CHECK(restored.picture.width == 2);
    OA_CHECK(restored.picture.height == 2);
    OA_CHECK(restored.picture.pixels.data() == original_picture.data());
    OA_CHECK(same(restored.picture.pixels, original_picture));

    const materials::ResolvedModel restored_model = lookup.model("armcom.3do", original_model);
    OA_CHECK(!restored_model.enhanced);
    OA_CHECK(restored_model.bytes.data() == original_model.data());
    OA_CHECK(same(restored_model.bytes, original_model));
}

/// Clearing the lookup returns the original picture.
void test_clear_returns_the_original_picture() {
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
    OA_CHECK(kept.roughness.empty());
    OA_CHECK(kept.emissive.empty());
    OA_CHECK(kept.team_colour.empty());
    OA_CHECK(kept.base_colour.green == 20);
    OA_CHECK(!materials::plain(material));
}

} // namespace

int main() {
    test_a_colour_alone_names_no_map();
    test_nothing_installed_returns_the_original();
    test_a_set_replaces_one_texture_and_one_model();
    test_clear_returns_the_original_picture();
    test_a_second_install_replaces();
    test_a_name_that_differs_by_more_than_case_stays();
    test_refusals_leave_the_lookup_unchanged();
    test_a_full_catalogue_refuses_another_asset();
    test_a_missing_map_leaves_the_base_colour();
    return oa::test::check_exit_status();
}
