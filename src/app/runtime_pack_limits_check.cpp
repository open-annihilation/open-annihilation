// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One windowless match with graphics packs past the old limits: a manifest
// longer than 256 KiB beside a pack that cannot be read, a glTF model for
// the commander, one with its own picture, and one too large for the card. And one match of a
// mod that carries a graphics pack, or of a game whose mod carries none.
#include "oa/app/runtime.hpp"

#include "oa/app/shell/live_picture_replacements.hpp"
#include "match_models.hpp"
#include "renderer_live_models.hpp"
#include "oa/app/package_install/oagfx.hpp"
#include "oa/formats/graphics_pack/names.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/system.hpp"
#include "oa/present/gpu_world/face_textures.hpp"
#include "oa/present/materials.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app {
namespace {

namespace fs = std::filesystem;

/// Fails the check with a message.
///
/// @param condition what must hold
/// @param message what failed
void require(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(std::string("pack limits: ") + message);
}

/// Appends a little-endian word.
///
/// @param[in,out] bytes the file
/// @param value the word
void put_word(std::vector<uint8_t>& bytes, uint32_t value) {
    for (int shift = 0; shift < 32; shift += 8)
        bytes.push_back(static_cast<uint8_t>(value >> shift));
}

/// Appends a four-letter tag as the file spells it.
///
/// @param[in,out] bytes the file
/// @param tag the four letters
void put_tag(std::vector<uint8_t>& bytes, std::string_view tag) {
    bytes.insert(bytes.end(), tag.begin(), tag.end());
}

/// Writes a glTF binary whose nodes carry the given names, each with one
/// mesh of `triangles` triangles in a fan about its origin, one unit across.
///
/// @param path the file
/// @param names the node names, one node each, all scene roots
/// @param triangles the triangles of each node's mesh
/// @param material the material every mesh is made of, with its coordinates
///        the points' own x and y; empty writes neither
void write_glb(
    const fs::path& path,
    const std::vector<std::string>& names,
    uint32_t triangles,
    std::string_view material = {}
) {
    std::vector<uint8_t> binary;
    std::string nodes;
    std::string meshes;
    std::string accessors;
    std::string views;
    std::string roots;
    for (std::size_t index = 0; index < names.size(); ++index) {
        const std::size_t offset = binary.size();
        // A fan of thin triangles: point 0 at the origin, then one unit out
        // along x, stepping up y by a sixty-fourth of a unit each triangle.
        for (uint32_t triangle = 0; triangle < triangles; ++triangle) {
            const float rise = static_cast<float>(triangle % 64) / 64.0F;
            const std::array<float, 9> points{0, 0, 0, 1, rise, 0, 1, rise + 1.0F / 64.0F, 0};
            for (const float value : points)
                put_word(binary, std::bit_cast<uint32_t>(value));
        }
        const std::size_t length = binary.size() - offset;
        const std::string at = std::to_string(index);
        const char* comma = index == 0 ? "" : ",";
        nodes += std::string(comma) + "{\"name\":\"" + names[index] + "\",\"mesh\":" + at + "}";
        meshes += std::string(comma) + "{\"primitives\":[{\"attributes\":{\"POSITION\":" + at;
        // The coordinates' accessors follow the positions', one for each node,
        // over the same views: a view's stride steps over z.
        if (!material.empty())
            meshes +=
                ",\"TEXCOORD_0\":" + std::to_string(names.size() + index) + "},\"material\":0";
        else
            meshes += "}";
        meshes += ",\"mode\":4}]}";
        accessors += std::string(comma) + "{\"bufferView\":" + at +
                     ",\"componentType\":5126,\"count\":" + std::to_string(triangles * 3) +
                     ",\"type\":\"VEC3\",\"min\":[0,0,0],\"max\":[1,2,0]}";
        views += std::string(comma) + "{\"buffer\":0,\"byteOffset\":" + std::to_string(offset) +
                 ",\"byteLength\":" + std::to_string(length) +
                 (material.empty() ? "}" : ",\"byteStride\":12}");
        roots += std::string(comma) + at;
    }
    std::string materials;
    if (!material.empty()) {
        for (std::size_t index = 0; index < names.size(); ++index)
            accessors += ",{\"bufferView\":" + std::to_string(index) +
                         ",\"componentType\":5126,\"count\":" + std::to_string(triangles * 3) +
                         ",\"type\":\"VEC2\"}";
        materials = "\"materials\":[{\"name\":\"" + std::string(material) + "\"}],";
    }
    std::string json = "{\"asset\":{\"version\":\"2.0\"},\"scene\":0,\"scenes\":[{\"nodes\":[" +
                       roots + "]}]," + materials + "\"nodes\":[" + nodes + "],\"meshes\":[" +
                       meshes + "],\"accessors\":[" + accessors + "],\"bufferViews\":[" + views +
                       "],\"buffers\":[{\"byteLength\":" + std::to_string(binary.size()) + "}]}";
    while (json.size() % 4 != 0)
        json.push_back(' ');
    while (binary.size() % 4 != 0)
        binary.push_back(0);
    std::vector<uint8_t> file;
    put_tag(file, "glTF");
    put_word(file, 2);
    put_word(file, static_cast<uint32_t>(12 + 8 + json.size() + 8 + binary.size()));
    put_word(file, static_cast<uint32_t>(json.size()));
    put_tag(file, "JSON");
    file.insert(file.end(), json.begin(), json.end());
    put_word(file, static_cast<uint32_t>(binary.size()));
    put_tag(file, std::string_view("BIN\0", 4));
    file.insert(file.end(), binary.begin(), binary.end());
    std::ofstream out(path, std::ios::binary);
    out.write(
        reinterpret_cast<const char*>(file.data()), static_cast<std::streamsize>(file.size())
    );
    require(static_cast<bool>(out), "the glTF model was not written");
}

/// Writes a picture of one colour, opaque.
///
/// @param path the file
/// @param edge the picture's width and height
/// @param red its red
/// @param green its green
/// @param blue its blue
void write_rgba(const fs::path& path, uint32_t edge, uint8_t red, uint8_t green, uint8_t blue) {
    std::ofstream picture(path, std::ios::binary);
    const std::array<char, 4> texel{
        static_cast<char>(red),
        static_cast<char>(green),
        static_cast<char>(blue),
        static_cast<char>(255)
    };
    for (uint32_t index = 0; index != edge * edge; ++index)
        picture.write(texel.data(), static_cast<std::streamsize>(texel.size()));
    require(static_cast<bool>(picture), "a pack picture was not written");
}

/// The head of a manifest, ending before its assets.
///
/// @param id the pack's id
/// @return the text
std::string manifest_head(const std::string& id) {
    return "oagfx: 1\nid: " + id + "\nname: " + id +
           "\nversion: \"1.0\"\nauthor:\n  name: The Open Annihilation Authors\n"
           "licence: Original work.\nassets:\n";
}

/// One texture asset of a manifest.
///
/// @param original the name it replaces
/// @param file the picture's file
/// @param edge the picture's width and height
/// @return the text
std::string texture_asset(const std::string& original, const std::string& file, uint32_t edge) {
    return "  - original: \"" + original + "\"\n    file: " + file +
           "\n    role: texture\n    format: rgba8\n    width: " + std::to_string(edge) +
           "\n    height: " + std::to_string(edge) + "\n";
}

/// Writes a manifest.
///
/// @param folder the pack's folder
/// @param text the manifest
void write_manifest(const fs::path& folder, const std::string& text) {
    fs::create_directories(folder);
    std::ofstream manifest(folder / "oagfx.yaml", std::ios::binary);
    manifest << text;
    require(static_cast<bool>(manifest), "a manifest was not written");
}

/// The names of a drawn unit's fixed faces: every face that is not a team
/// face and shows one raw frame, whose texture name is in stored form, once
/// each, in the order the model holds them.
///
/// @param draw the unit's draw
/// @return the names
std::vector<std::string> fixed_face_names(const ModelDraw& draw) {
    namespace model = oa::present::model;
    std::vector<std::string> faces;
    const auto& shipped = draw.model.instance->model();
    const auto& prepared = *draw.model.prepared;
    const std::size_t objects = std::min(shipped.objects.size(), prepared.objects.size());
    for (std::size_t object = 0; object < objects; ++object) {
        const auto& source_faces = shipped.objects[object].primitives;
        for (const model::PreparedPrimitive& face : prepared.objects[object].primitives) {
            if ((face.flags & model::primitive_team) != 0 || face.frame == nullptr ||
                face.frame->encoding != OA_SPRITE_RAW || face.frame->data == nullptr ||
                face.source_index >= source_faces.size())
                continue;
            const std::string& name = source_faces[face.source_index].texture_name;
            std::string stored;
            if (!oa::formats::graphics_pack::canonical_archive_name(name, stored) || stored != name)
                continue;
            if (std::find(faces.begin(), faces.end(), name) == faces.end())
                faces.push_back(name);
        }
    }
    return faces;
}

} // namespace

int Runtime::check_pack_limits() {
    installed_face_check_ = true;
    namespace model = oa::present::model;
    require(!user_folder().empty(), "the run has no player folder");
    require(SDL_InitSubSystem(SDL_INIT_VIDEO), "could not initialize windowless video");
    auto chosen = engine_settings();
    chosen.allow_full_3d = true;
    apply_engine_settings(chosen);
    load(Screen::main_menu);
    start_benchmark_skirmish();
    require(match_ != nullptr, "the match did not start");
    select_local_commander();
    require(selected_match_unit_ != 0, "the match has no commander");
    match_layout_ = lay_out_match(640, 480);
    match_zoom_ = match_zoom_target_ = 1.0F;
    center_camera_on_unit(selected_match_unit_);
    render_match_surface();

    auto settings = engine_settings();
    settings.allow_full_3d = true;
    settings.set_renderer(oa::ui::engine_settings::Renderer::full_3d);
    apply_engine_settings(settings);
    set_live_renderer_legacy(false);
    // A frame's units are planned before the installed packs are read again, so
    // the first turned frame after a pack changed still draws the models of
    // the packs before it. The second draws the packs' as they are. Each is
    // turned anew: a frame without a graphics device leaves the view unturned.
    auto render_turned = [this] {
        constexpr int frames = 2;
        for (int frame = 0; frame < frames; ++frame) {
            require(turn_live_camera(20.0F, -53.0F), "the camera did not turn");
            center_camera_on_unit(selected_match_unit_);
            render_match_surface();
        }
    };
    // The commander's draw in the frame drawn last.
    auto commander_draw = [this]() -> const ModelDraw* {
        const MatchModels* models = drawn_match_models();
        if (models == nullptr)
            return nullptr;
        for (const ModelDraw& draw : models->draws.models)
            if (draw.stand_in < 0 && draw.model.unit != nullptr &&
                draw.model.unit->id == selected_match_unit_ && draw.model.instance != nullptr &&
                draw.model.prepared != nullptr)
                return &draw;
        return nullptr;
    };
    // The commander's own instance, which the match moves.
    auto match_instance = [this]() -> const oa::sim::model_runtime::Instance& {
        auto& world = match_->world().record;
        for (uint32_t slot = 1; slot < world.unit_slot_count; ++slot) {
            if (world.units[slot].id != selected_match_unit_)
                continue;
            auto& runtime = match_->runtime_state(static_cast<uint16_t>(slot));
            require(runtime.instance != nullptr, "the commander has no model instance");
            return runtime.instance->model();
        }
        throw std::runtime_error("pack limits: the commander has no slot");
    };
    auto count_texel = [this](uint8_t red, uint8_t green, uint8_t blue) {
        const std::size_t bytes = installed_face_atlas_width_ * installed_face_atlas_height_ * 4;
        if (installed_face_atlas_.size() < bytes)
            return std::size_t{0};
        std::size_t count = 0;
        for (std::size_t index = 0; index + 3 < bytes; index += 4)
            if (installed_face_atlas_[index] == red && installed_face_atlas_[index + 1] == green &&
                installed_face_atlas_[index + 2] == blue && installed_face_atlas_[index + 3] == 255)
                ++count;
        return count;
    };

    render_turned();
    const ModelDraw* first = commander_draw();
    require(first != nullptr, "the commander was not drawn");
    require(first->model.def != nullptr, "the commander has no unit type");
    const auto& shipped = match_instance().model();
    require(
        &first->model.instance->model() == &shipped, "the commander is not drawn from its model"
    );
    // The commander's piece names, its fixed face names and its model's name.
    std::vector<std::string> pieces;
    for (const auto& object : shipped.objects)
        pieces.push_back(object.name);
    const std::vector<std::string> faces = fixed_face_names(*first);
    require(!faces.empty(), "the commander has no fixed face");
    const char* object_name = first->model.def->object_name;
    std::string model_name;
    require(
        oa::formats::graphics_pack::canonical_archive_name(
            "objects3d/" +
                std::string(object_name, std::find(object_name, object_name + 32, '\0')) + ".3do",
            model_name
        ),
        "the commander's model has no stored name"
    );

    const fs::path graphics =
        user_folder() / fs::path(std::string(package_install::oagfx::graphics_folder_name));
    auto clear_packs = [&] {
        std::error_code ignored;
        fs::remove_all(graphics, ignored);
        forget_live_picture_replacements();
    };

    // A manifest past 256 KiB, naming 5000 pictures, draws its pictures, and
    // a pack beside it that cannot be read is passed over alone.
    {
        const fs::path pack = graphics / "long-manifest";
        fs::create_directories(pack);
        std::string text = manifest_head("long-manifest");
        for (std::size_t index = 0; index < faces.size(); ++index) {
            const std::string file = "face" + std::to_string(index) + ".rgba";
            write_rgba(pack / file, 4, 1, 2, 250);
            text += texture_asset(faces[index], file, 4);
        }
        for (std::size_t index = 0; index < 5000; ++index) {
            const std::string file = "spare" + std::to_string(index) + ".rgba";
            write_rgba(pack / file, 1, 9, 9, 9);
            text += texture_asset("spare/" + std::to_string(index), file, 1);
        }
        require(text.size() > 256 * 1024, "the long manifest is not past 256 KiB");
        write_manifest(pack, text);
        write_manifest(graphics / "zz-broken", "oagfx: [\n");
        forget_live_picture_replacements();
        render_turned();
        require(
            oa::present::gpu_world::card_face_picture(faces.front(), false, 0).truecolour,
            "the long manifest's picture was not bound"
        );
        require(count_texel(1, 2, 250) >= 16, "the long manifest's picture was not packed");
        std::cout << "pack limits: a manifest of " << text.size() << " bytes drew its pictures\n";
        clear_packs();
    }

    // A glTF model the pack names for the commander's model draws it, bound
    // to its pieces; the match keeps the shipped model.
    {
        const fs::path pack = graphics / "hd-commander";
        fs::create_directories(pack);
        write_glb(pack / "commander.glb", pieces, 1);
        write_manifest(
            pack,
            manifest_head("hd-commander") + "  - original: \"" + model_name +
                "\"\n    file: commander.glb\n    role: model\n"
        );
        forget_live_picture_replacements();
        render_turned();
        const ModelDraw* drawn = commander_draw();
        require(drawn != nullptr, "the commander was not drawn with the pack");
        const auto& model = drawn->model.instance->model();
        require(&model != &shipped, "the commander was not drawn from the pack's model");
        require(model.objects.size() == shipped.objects.size(), "the drawn model lost pieces");
        for (std::size_t object = 0; object < model.objects.size(); ++object) {
            const auto& piece = model.objects[object];
            require(piece.name == shipped.objects[object].name, "a drawn piece was renamed");
            require(piece.vertices.size() == 3, "a drawn piece is not the pack's triangle");
            require(
                piece.vertices[1].x == 65536 && piece.vertices[1].y == 0 &&
                    piece.vertices[2].y == 1024,
                "a drawn piece's points are not the pack's"
            );
        }
        require(&match_instance().model() == &shipped, "the match took the pack's model");
        std::cout << "pack limits: " << model_name << " drawn from the pack's glTF model\n";
        clear_packs();
    }

    // A model whose materials name the pack's own picture and whose pack keeps
    // one piece: the lookup the picture draws from gives both lists back with
    // the model, and holds the picture under the name the surface gives.
    {
        const fs::path pack = graphics / "own-picture";
        fs::create_directories(pack);
        write_glb(pack / "commander.glb", pieces, 1, "Body");
        write_rgba(pack / "body.rgba", 2, 7, 80, 9);
        write_manifest(
            pack,
            manifest_head("own-picture") + "  - original: \"" + model_name +
                "\"\n    file: commander.glb\n    role: model\n    surfaces:\n"
                "      - material: Body\n        texture: own-picture/body\n"
                "        owner-colour: true\n    kept-pieces: [\"" +
                pieces.front() + "\"]\n" + texture_asset("own-picture/body", "body.rgba", 2)
        );
        forget_live_picture_replacements();
        render_turned();
        const ModelDraw* drawn = commander_draw();
        require(drawn != nullptr, "the commander was not drawn with its own picture's pack");
        const auto& model = drawn->model.instance->model();
        require(&model != &shipped, "the commander with surfaces was not drawn from the pack");
        require(
            model.objects.back().vertices.size() == 3 &&
                model.objects.back().vertices[1].x == 65536 &&
                model.objects.back().vertices[2].y == 1024,
            "the commander with surfaces does not have the pack's points"
        );
        const auto* bound = oa::present::gpu_world::bound_drawing_replacements();
        require(bound != nullptr, "the pack with surfaces was not bound");
        const auto resolved = bound->model(model_name, {});
        require(
            resolved.surfaces.size() == 1 && resolved.surfaces[0].material == "Body" &&
                resolved.surfaces[0].texture == "own-picture/body" &&
                resolved.surfaces[0].owner_colour,
            "the bound model lost its surfaces"
        );
        require(
            resolved.kept_pieces.size() == 1 && resolved.kept_pieces[0] == pieces.front(),
            "the bound model lost its kept piece"
        );
        const auto picture = bound->texture(resolved.surfaces[0].texture, {});
        require(
            picture.enhanced && picture.picture.width == 2 && picture.picture.pixels.size() == 16 &&
                picture.picture.pixels[1] == 80,
            "the bound lookup does not hold the surface's picture"
        );
        std::cout << "pack limits: " << model_name << " names its own picture "
                  << resolved.surfaces[0].texture << '\n';
        clear_packs();
    }

    // A glTF model too large for the card is drawn from the frame's
    // vertices, its faces still taking the pack's pictures.
    {
        const fs::path pack = graphics / "huge-commander";
        fs::create_directories(pack);
        write_glb(pack / "commander.glb", pieces, 3000);
        std::string text = manifest_head("huge-commander") + "  - original: \"" + model_name +
                           "\"\n    file: commander.glb\n    role: model\n";
        for (std::size_t index = 0; index < faces.size(); ++index) {
            const std::string file = "face" + std::to_string(index) + ".rgba";
            write_rgba(pack / file, 4, 250, 3, 4);
            text += texture_asset(faces[index], file, 4);
        }
        write_manifest(pack, text);
        forget_live_picture_replacements();
        render_turned();
        const ModelDraw* drawn = commander_draw();
        require(drawn != nullptr, "the huge commander was not drawn");
        std::size_t corners = 0;
        for (const auto& piece : drawn->model.instance->model().objects)
            for (const auto& face : piece.primitives)
                corners += (face.vertex_indices.size() - 2) * 3;
        require(corners > 65536, "the huge commander is not past the card's limits");
        // The card refuses the model, and says which of its limits. Without a
        // card no frame has described its meshes yet.
        describe_meshes(match_models().draws, match_models().renderer);
        renderer_live_scene::CardTypes types;
        require(
            renderer_live_scene::card_type(
                types,
                drawn->model.prepared->mesh,
                oa::present::scene::pieces_of(
                    match_models().draws,
                    match_models().draws.meshes.at(
                        static_cast<std::size_t>(drawn - match_models().draws.models.data())
                    )
                )
            ) < 0,
            "the card took the huge commander"
        );
        require(
            types.refusal.find("it has more than 65536 ") == 0,
            "the card did not say which limit the huge commander passes"
        );
        std::cout << "pack limits: the card refuses the huge commander: " << types.refusal << '\n';
        require(count_texel(250, 3, 4) >= 16, "the huge commander lost its pictures");
        std::cout << "pack limits: a model of " << corners
                  << " triangle corners kept its pictures\n";
        clear_packs();
    }

    installed_face_check_ = false;
    return 0;
}

int Runtime::check_mod_packs() {
    const auto need = [](bool condition, const char* message) {
        if (!condition)
            throw std::runtime_error(std::string("mod packs: ") + message);
    };
    installed_face_check_ = true;
    // OA_MOD_PACKS=draws: the mod played carries packs, and the last of them
    // is written here with a picture for each of the commander's faces, and
    // lists the shader folders its sub-folder holds.
    // OA_MOD_PACKS=none: no pack is drawn, whatever another mod's folder holds.
    const auto mode = oa::platform::environment_value("OA_MOD_PACKS");
    const bool draws = mode.has_value() && *mode == "draws";
    need(!user_folder().empty(), "the run has no player folder");
    need(SDL_InitSubSystem(SDL_INIT_VIDEO), "could not initialize windowless video");
    auto chosen = engine_settings();
    chosen.allow_full_3d = true;
    apply_engine_settings(chosen);
    load(Screen::main_menu);
    start_benchmark_skirmish();
    need(match_ != nullptr, "the mod's match did not start");
    select_local_commander();
    need(selected_match_unit_ != 0, "the mod's match has no commander");
    match_layout_ = lay_out_match(640, 480);
    match_zoom_ = match_zoom_target_ = 1.0F;
    center_camera_on_unit(selected_match_unit_);
    render_match_surface();
    auto settings = engine_settings();
    settings.allow_full_3d = true;
    settings.set_renderer(oa::ui::engine_settings::Renderer::full_3d);
    apply_engine_settings(settings);
    set_live_renderer_legacy(false);
    auto render_turned = [this, &need] {
        need(turn_live_camera(20.0F, -53.0F), "the camera did not turn");
        center_camera_on_unit(selected_match_unit_);
        render_match_surface();
    };
    auto count_texel = [this](uint8_t red, uint8_t green, uint8_t blue) {
        const std::size_t bytes = installed_face_atlas_width_ * installed_face_atlas_height_ * 4;
        if (installed_face_atlas_.size() < bytes)
            return std::size_t{0};
        std::size_t count = 0;
        for (std::size_t index = 0; index + 3 < bytes; index += 4)
            if (installed_face_atlas_[index] == red && installed_face_atlas_[index + 1] == green &&
                installed_face_atlas_[index + 2] == blue && installed_face_atlas_[index + 3] == 255)
                ++count;
        return count;
    };
    render_turned();
    const ModelDraw* first = nullptr;
    if (const MatchModels* models = drawn_match_models())
        for (const ModelDraw& draw : models->draws.models)
            if (draw.stand_in < 0 && draw.model.unit != nullptr &&
                draw.model.unit->id == selected_match_unit_ && draw.model.instance != nullptr &&
                draw.model.prepared != nullptr) {
                first = &draw;
                break;
            }
    need(first != nullptr, "the mod's commander was not drawn");
    const std::vector<std::string> faces = fixed_face_names(*first);
    need(!faces.empty(), "the mod's commander has no fixed face");
    const std::vector<fs::path> carried = played_mod_graphics_packs();
    // The first texel of the picture bound for the commander's first face.
    // The atlas keeps faces packed earlier, so the bound picture says which
    // pack won.
    auto bound_red = [&faces]() -> int {
        const oa::present::gpu_world::FacePicture picture =
            oa::present::gpu_world::card_face_picture(faces.front(), false, 0);
        if (!picture.truecolour || picture.pixels.size() < 4)
            return -1;
        return picture.pixels[0];
    };

    if (!draws) {
        need(carried.empty(), "a mod with no pack named one");
        for (const std::string& face : faces)
            need(
                !oa::present::gpu_world::card_face_picture(face, false, 0).truecolour,
                "a pack no mod played carries was drawn"
            );
        std::cout << "mod packs: no pack drawn\n";
        installed_face_check_ = false;
        return 0;
    }

    need(!carried.empty(), "the mod names no pack");
    // The mod's pack, written as its author would ship it.
    auto write_mod_pack = [&](int priority) {
        const fs::path& pack = carried.back();
        fs::create_directories(pack);
        std::string text = manifest_head("mod-faces");
        if (priority != 0)
            text.insert(text.find("assets:\n"), "priority: " + std::to_string(priority) + "\n");
        // Each shader folder the mod ships in the pack's sub-folder is
        // listed, so it reaches the lookup as an installed pack's does.
        std::vector<std::string> shader_folders;
        std::error_code missing;
        fs::directory_iterator entry(pack / "shaders", missing);
        for (; !missing && entry != fs::directory_iterator(); entry.increment(missing)) {
            std::error_code unreadable;
            if (fs::is_regular_file(entry->path() / "oashader.yaml", unreadable))
                shader_folders.push_back(
                    "shaders/" + oa::platform::path_to_utf8(entry->path().filename())
                );
        }
        std::sort(shader_folders.begin(), shader_folders.end());
        if (!shader_folders.empty()) {
            std::string listed = "shaders:\n";
            for (const std::string& folder : shader_folders)
                listed += "  - " + folder + "\n";
            text.insert(text.find("assets:\n"), listed);
        }
        for (std::size_t index = 0; index < faces.size(); ++index) {
            const std::string file = "face" + std::to_string(index) + ".rgba";
            write_rgba(pack / file, 4, 1, 2, 250);
            text += texture_asset(faces[index], file, 4);
        }
        write_manifest(pack, text);
    };
    write_mod_pack(0);
    forget_live_picture_replacements();
    render_turned();
    need(bound_red() == 1, "the mod's pack was not bound");
    // The shader folder in the mod's pack was read and checked into the
    // lookup the drawing uses.
    if (fs::is_directory(carried.back() / "shaders")) {
        const oa::present::materials::Lookup* bound =
            oa::present::gpu_world::bound_drawing_replacements();
        need(
            bound != nullptr && !bound->installed_shaders().empty() &&
                bound->installed_shaders().front().pack_id == "mod-faces",
            "the mod's shader was not installed"
        );
    }
    need(count_texel(1, 2, 250) >= 16, "the mod's picture was not drawn");
    std::cout << "mod packs: the mod's pack drew its picture\n";

    // A pack of the player's own at the same priority wins over the mod's.
    const fs::path graphics =
        user_folder() / fs::path(std::string(package_install::oagfx::graphics_folder_name));
    {
        const fs::path pack = graphics / "own-faces";
        fs::create_directories(pack);
        std::string text = manifest_head("own-faces");
        for (std::size_t index = 0; index < faces.size(); ++index) {
            const std::string file = "face" + std::to_string(index) + ".rgba";
            write_rgba(pack / file, 4, 250, 3, 4);
            text += texture_asset(faces[index], file, 4);
        }
        write_manifest(pack, text);
    }
    forget_live_picture_replacements();
    render_turned();
    need(bound_red() == 250, "the player's own pack did not win at equal priority");
    need(count_texel(250, 3, 4) >= 16, "the player's own picture was not drawn");
    std::cout << "mod packs: the player's own pack wins at equal priority\n";

    // The mod's pack at a higher priority wins over the player's.
    write_mod_pack(1);
    forget_live_picture_replacements();
    render_turned();
    need(bound_red() == 1, "the mod's pack did not win at a higher priority");
    std::cout << "mod packs: the mod's pack wins at a higher priority\n";

    std::error_code ignored;
    fs::remove_all(graphics, ignored);
    // The mod's pack is left as written, at priority 0, for the next run.
    write_mod_pack(0);
    forget_live_picture_replacements();
    installed_face_check_ = false;
    return 0;
}

} // namespace oa::app
