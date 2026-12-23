// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One windowless match with the example graphics pack installed: two Arm
// commanders of different owners, drawn by Full 3D with its camera not
// turned, and then turned. The pack's model shows its own picture and each
// owner's colour at named points of its two squares in both views, and
// without its surfaces it shows what a pack's model without them shows. A
// piece the pack keeps is the commander's own and shows the commander's own
// colours at named points, and a kept piece the commander has not got leaves
// the commander's own model drawn. Software and Hardware 2D then draw the
// same two commanders from the pack's model: finished, being built and
// damaged, with nothing else of the pack and nothing changed around them.
// A building of theirs, which the game lights as it does no commander, shows
// a pack's bright colours in Full 3D as Software shows them.
#include "oa/app/runtime.hpp"

#include "live_battle.hpp"
#include "live_scene_frame.hpp"
#include "oa/app/shell/live_picture_replacements.hpp"
#include "full_presentation.hpp"
#include "match_models.hpp"
#include "renderer_live_scene.hpp"
#include "oa/app/package_install/oagfx.hpp"
#include "oa/base/fnv1a.hpp"
#include "oa/present/gpu_world/face_textures.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#if defined(__linux__)
#include <unistd.h>
#endif

namespace oa::app {
namespace {

namespace fs = std::filesystem;
namespace model_render = oa::present::model;

/// Fails the check with a message.
///
/// @param condition what must hold
/// @param message what failed
void require(bool condition, const std::string& message) {
    if (!condition)
        throw std::runtime_error("pack surfaces: " + message);
}

/// The piece of the example's model that carries its two squares, and the
/// points of each square in the piece, as make_example.py writes them: the
/// body's four, then the owner's four. Of each four the first takes the
/// picture's top right corner, the second its top left, the third its bottom
/// left and the fourth its bottom right.
constexpr std::string_view square_piece = "torso";
constexpr std::size_t body_square = 0;
constexpr std::size_t owner_square = 4;
constexpr std::size_t square_points = 4;

/// The piece of the commander the pack's model keeps in the check's last
/// frames, and a name no piece of the commander has.
constexpr std::string_view kept_piece = "head";
constexpr std::string_view lacking_piece = "spinner";

/// The faces of the commander's head whose middles are the named points of
/// the kept piece: each lies on the head in the frame. The middles of its
/// other three faces, 1, 6 and 8, lie beside it, where the pack's square
/// shows.
constexpr std::array<std::size_t, 13> kept_faces{0, 2, 3, 4, 5, 7, 9, 10, 11, 12, 13, 14, 15};

/// A place on a picture, as shares of its width and height.
struct Share {
    double across{};
    double down{};
};

/// A colour as the frame holds it.
struct Rgb {
    uint8_t red{};
    uint8_t green{};
    uint8_t blue{};

    friend bool operator==(const Rgb&, const Rgb&) = default;
};

/// A point well inside each block of the body's picture and its colour, as
/// make_example.py writes them: top left, top right, bottom left and bottom
/// right. No point lies on the line the square's two triangles share.
struct BodyPoint {
    Share place{};
    Rgb colour{};
};

constexpr std::array<BodyPoint, 4> body_points{{
    {{0.3, 0.2}, {200, 48, 40}},
    {{0.8, 0.3}, {48, 176, 64}},
    {{0.2, 0.7}, {56, 72, 208}},
    {{0.7, 0.8}, {232, 192, 48}},
}};

/// The building the check also draws from the pack's model, its model's name,
/// and its picture's four blocks, in the order of the body's: white, gold,
/// bone and pale blue. The light on a level face takes each past white.
constexpr std::string_view bright_unit = "ARMMSTOR";
constexpr std::string_view bright_model = "armmstor";
constexpr std::array<Rgb, 4> bright_blocks{{
    {255, 251, 255},
    {239, 211, 90},
    {231, 227, 206},
    {148, 190, 255},
}};

/// The most a pixel of a pack's model in Full 3D's default view may lie from
/// Software's, by the largest of its three channel differences: on average,
/// for 95 of 100 pixels and for 99.
constexpr std::size_t most_mean_difference = 16;
constexpr int most_difference_of_95 = 32;
constexpr int most_difference_of_99 = 48;

/// A point well inside each block of the owner's picture: its dark block on
/// the left, then its light block on the right.
constexpr std::array<Share, 2> owner_points{{{0.25, 0.4}, {0.75, 0.6}}};

/// What the colours inside the four squares mix to where the pack's model
/// lists no surfaces and each triangle is drawn as the shipped torso's most
/// common face: measured from that frame on the software renderer.
constexpr uint64_t plain_squares_mix = 4507092403476728625ULL;

/// How bright a colour is, as an owner's part reads its picture: 77 parts of
/// its red, 150 of its green and 29 of its blue in 256.
///
/// @param colour the colour
/// @return the brightness
int brightness_of(const Rgb& colour) {
    return (77 * colour.red + 150 * colour.green + 29 * colour.blue) / 256;
}

/// How far apart two colours are: the differences of their parts, added.
///
/// @param one a colour
/// @param other another
/// @return the distance, 0 for the same colour
int colour_gap(const Rgb& one, const Rgb& other) {
    return std::abs(int{one.red} - int{other.red}) + std::abs(int{one.green} - int{other.green}) +
           std::abs(int{one.blue} - int{other.blue});
}

/// The battlefield as a view presented it.
struct Shown {
    int width{};
    int height{};
    std::vector<uint8_t> rgb{};

    /// The colour at a pixel.
    ///
    /// @param x pixels from the battlefield's left
    /// @param y pixels from its top
    /// @return the colour
    [[nodiscard]] Rgb at(int x, int y) const {
        require(x >= 0 && y >= 0 && x < width && y < height, "a named point is off the frame");
        const std::size_t first = (static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
                                   static_cast<std::size_t>(x)) *
                                  3;
        return {rgb[first], rgb[first + 1], rgb[first + 2]};
    }
};

/// The four corners of a square on the frame, in the order of its points.
struct Square {
    std::array<std::array<double, 2>, square_points> corners{};

    /// The pixel a place on the square's picture lies on.
    ///
    /// @param share the place on the picture
    /// @return the pixel, across and down
    [[nodiscard]] std::array<int, 2> pixel(const Share& share) const {
        // The second point holds the picture's top left, the first its top
        // right and the third its bottom left.
        std::array<int, 2> at{};
        for (std::size_t axis = 0; axis < 2; ++axis)
            at[axis] = static_cast<int>(std::floor(
                corners[1][axis] + share.across * (corners[0][axis] - corners[1][axis]) +
                share.down * (corners[2][axis] - corners[1][axis])
            ));
        return at;
    }
};

/// Says a colour as three numbers.
///
/// @param colour the colour
/// @return the text
std::string said(const Rgb& colour) {
    return std::to_string(colour.red) + "," + std::to_string(colour.green) + "," +
           std::to_string(colour.blue);
}

/// Returns how much memory the game holds now, for the lines that say what
/// a pack costs.
///
/// @return the resident set in KiB; 0 where the system does not say
long resident_kib() {
#if defined(__linux__)
    std::ifstream in("/proc/self/statm");
    long total_pages = 0;
    long resident_pages = 0;
    if (in >> total_pages >> resident_pages)
        return resident_pages * (sysconf(_SC_PAGESIZE) / 1024);
#endif
    return 0;
}

/// Reads a whole file.
///
/// @param path the file
/// @return its text
std::string file_text(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    require(static_cast<bool>(in), "a file of the example pack cannot be read");
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

/// Returns a manifest without the lines of a key and of what is written
/// under it, more deeply indented.
///
/// @param manifest the manifest
/// @param key the line that opens the key, with its indent
/// @param whole true when the key must be there
/// @return the manifest without it
std::string without_key(const std::string& manifest, std::string_view key, bool whole) {
    const std::size_t indent = key.find_first_not_of(' ');
    std::string kept;
    bool dropping = false;
    bool found = false;
    std::size_t start = 0;
    while (start < manifest.size()) {
        std::size_t end = manifest.find('\n', start);
        end = end == std::string::npos ? manifest.size() : end + 1;
        const std::string_view line(manifest.data() + start, end - start);
        if (line.substr(0, key.size()) == key) {
            dropping = true;
            found = true;
        } else if (dropping) {
            const std::size_t first = line.find_first_not_of(' ');
            dropping = first != std::string_view::npos && line[first] != '\n' && first > indent;
        }
        if (!dropping)
            kept += line;
        start = end;
    }
    require(found || !whole, "the example's manifest lacks a key the check takes out");
    return kept;
}

/// Returns the example's model for a unit of other pieces: its nodes take the
/// names of the unit's pieces, the one that carries the squares first.
///
/// @param glb the example's model file
/// @param pieces the unit's pieces, no more than the model has nodes
/// @return the file with its nodes renamed
std::string
renamed_nodes(const std::string& glb, const std::vector<oa::formats::objects3d::Object>& pieces) {
    constexpr std::size_t text_at = 20;
    constexpr std::size_t text_length_at = 12;
    constexpr std::size_t file_length_at = 8;
    const auto word = [&](std::size_t at) {
        uint32_t value = 0;
        for (std::size_t byte = 0; byte < 4; ++byte)
            value |= uint32_t{static_cast<uint8_t>(glb.at(at + byte))} << (8 * byte);
        return std::size_t{value};
    };
    std::string text = glb.substr(text_at, word(text_length_at));
    const std::string rest = glb.substr(text_at + text.size());
    const std::string opens = "{\"name\":\"";
    const std::string square = opens + std::string(square_piece) + "\"";
    std::size_t at = text.find(square);
    require(at != std::string::npos && !pieces.empty(), "the example's model has no torso");
    // The other nodes keep their order, and those no piece is left for keep
    // their names.
    text.replace(at, square.size(), opens + pieces.front().name + "\"");
    at = text.find(opens);
    for (std::size_t piece = 1; piece < pieces.size(); ++piece) {
        const std::string first = opens + pieces.front().name + "\"";
        if (text.compare(at, first.size(), first) == 0)
            at = text.find(opens, at + 1);
        require(at != std::string::npos, "the unit has more pieces than the example's model");
        const std::size_t name_at = at + opens.size();
        text.replace(name_at, text.find('"', name_at) - name_at, pieces[piece].name);
        at = text.find(opens, name_at);
    }
    while (text.size() % 4 != 0)
        text += ' ';
    std::string file = glb.substr(0, text_at) + text + rest;
    const auto put = [&](std::size_t place, std::size_t value) {
        for (std::size_t byte = 0; byte < 4; ++byte)
            file[place + byte] = static_cast<char>(value >> (8 * byte));
    };
    put(file_length_at, file.size());
    put(text_length_at, text.size());
    return file;
}

} // namespace

int Runtime::check_pack_surfaces(const fs::path& example) {
    require(!user_folder().empty(), "the run has no player folder");
    require(SDL_InitSubSystem(SDL_INIT_VIDEO), "could not initialize windowless video");
    require(display_gamma_ == 1.0F, "the check reads its colours at a gamma of 1");
    {
        auto chosen = engine_settings();
        chosen.allow_full_3d = true;
        chosen.set_renderer(oa::ui::engine_settings::Renderer::full_3d);
        chosen.smooth_motion = false;
        chosen.lighter_far_units = false;
        chosen.new_unit_shadows = false;
        chosen.anti_aliasing = oa::ui::engine_settings::AntiAliasing::off;
        apply_engine_settings(chosen);
    }
    load(Screen::main_menu);
    start_benchmark_skirmish();
    require(match_ != nullptr && selected_tnt_.has_value(), "the match did not start");
    select_local_commander();
    require(selected_match_unit_ != 0, "the match has no commander");
    constexpr int frame_width = 640;
    constexpr int frame_height = 480;
    match_layout_ = lay_out_match(frame_width, frame_height);
    match_zoom_ = match_zoom_target_ = 1.0F;

    // Two Arm commanders of different owners, on dry ground beside the
    // player's own, far enough apart that neither square of one lies on the
    // other.
    const auto& world = match_->world().record;
    const auto other_player = static_cast<uint8_t>(match_local_player_ == 0 ? 1 : 0);
    const std::array<uint8_t, 2> owners{static_cast<uint8_t>(match_local_player_), other_player};
    std::array<uint8_t, 2> teams{};
    for (std::size_t index = 0; index < owners.size(); ++index) {
        const auto* player = oa::world_player(&world, owners[index]);
        const auto* info = player != nullptr ? oa::world_player_info(&world, player) : nullptr;
        require(info != nullptr, "an owner has no place in the match");
        teams[index] = info->color;
    }
    require(teams[0] != teams[1], "the two owners wear one colour");
    const int32_t home_x = world.units[selected_match_unit_].position.x >> 16;
    const int32_t home_z = world.units[selected_match_unit_].position.z >> 16;
    const int32_t map_width = static_cast<int32_t>(selected_tnt_->attribute_width) * 16;
    const int32_t map_height = static_cast<int32_t>(selected_tnt_->attribute_height) * 16;
    const auto sea = static_cast<int32_t>(match_->state().game.sea_level);
    constexpr int32_t apart = 80;
    constexpr int32_t reach = 48;
    const auto dry = [&](int32_t x, int32_t z) {
        if (x < reach * 2 || z < reach * 2 || x >= map_width - reach * 2 ||
            z >= map_height - reach * 2)
            return false;
        for (const int32_t dx : {-reach, 0, reach})
            for (const int32_t dz : {-reach, 0, reach})
                if (match_->map_height(
                        static_cast<uint32_t>(x + dx) << 16U, static_cast<uint32_t>(z + dz) << 16U
                    ) <= sea)
                    return false;
        return true;
    };
    std::array<uint16_t, 2> units{};
    int32_t middle_x = 0;
    int32_t middle_z = 0;
    for (const auto& [dx, dz] : std::array<std::array<int32_t, 2>, 6>{
             {{0, 128}, {0, -128}, {224, 0}, {-224, 0}, {224, 128}, {-224, -128}}
         }) {
        middle_x = home_x + dx;
        middle_z = home_z + dz;
        if (!dry(middle_x - apart, middle_z) || !dry(middle_x + apart, middle_z))
            continue;
        units[0] = place_check_unit("ARMCOM", owners[0], middle_x - apart, middle_z);
        units[1] = place_check_unit("ARMCOM", owners[1], middle_x + apart, middle_z);
        break;
    }
    require(units[0] != 0 && units[1] != 0, "no dry ground for two commanders by the start");
    const uint16_t building = place_check_unit(bright_unit, owners[0], middle_x, middle_z);
    // One tick, so each new unit's script has posed it and each owner's
    // sight holds it.
    step_match_simulation();
    clear_match_selection();
    set_camera_position(middle_x - visible_map_width() / 2, middle_z - visible_map_height() / 2, 0);

    // Full's card presents on a software renderer, which hands the frame back.
    require(
        sdl_.renderer == nullptr && sdl_.window == nullptr,
        "the check must not own a visible window"
    );

    struct Presenter {
        Runtime& runtime;
        SDL_Surface* canvas{};
        bool headless{};
        bool accelerated{};
        render_policy::LadderState rung{};

        ~Presenter() { end(); }

        /// Puts the run back as it was before the card presented.
        void end() {
            runtime.set_full_presentation(false);
            runtime.switch_accelerated_presentation(accelerated, rung);
            runtime.destroy_match_layer_textures();
            if (runtime.sdl_.renderer != nullptr)
                SDL_DestroyRenderer(runtime.sdl_.renderer);
            runtime.sdl_.renderer = nullptr;
            if (canvas != nullptr)
                SDL_DestroySurface(canvas);
            canvas = nullptr;
            runtime.options_.headless_check = headless;
        }
    } presenter{*this, nullptr, options_.headless_check, accelerated_.on, accelerated_.rung};

    const auto present_full_3d = [&](Presenter& by) {
        by.canvas = SDL_CreateSurface(frame_width, frame_height, SDL_PIXELFORMAT_XRGB8888);
        require(by.canvas != nullptr, "the frame's canvas was not made");
        sdl_.renderer = SDL_CreateSoftwareRenderer(by.canvas);
        require(sdl_.renderer != nullptr, "the frame's renderer was not made");
        options_.headless_check = false;
        switch_accelerated_presentation(true, by.rung);
        set_full_presentation(true);
        reset_live_renderer();
    };
    present_full_3d(presenter);

    // One frame of the default view, read back.
    const auto default_frame = [&]() {
        render_match_surface();
        require(
            full_presentation() && full_frame_drawn() && !live_renderer_active(),
            "the frame was not Full 3D's default view"
        );
        require(present_full_match_layers(false), "the frame did not present");
        const SDL_Rect area{
            match_layout_.left,
            match_layout_.top,
            match_layout_.battlefield_width(),
            match_layout_.battlefield_height()
        };
        SDL_Surface* read = SDL_RenderReadPixels(sdl_.renderer, &area);
        require(read != nullptr, "the frame was not read back");
        SDL_Surface* rgb = SDL_ConvertSurface(read, SDL_PIXELFORMAT_RGB24);
        SDL_DestroySurface(read);
        require(rgb != nullptr, "the frame was not read as colours");
        Shown shown;
        shown.width = rgb->w;
        shown.height = rgb->h;
        const auto row_bytes = static_cast<std::size_t>(rgb->w) * 3;
        shown.rgb.resize(row_bytes * static_cast<std::size_t>(rgb->h));
        for (int row = 0; row < rgb->h; ++row)
            std::copy_n(
                static_cast<const uint8_t*>(rgb->pixels) + row * rgb->pitch,
                row_bytes,
                shown.rgb.data() + static_cast<std::size_t>(row) * row_bytes
            );
        SDL_DestroySurface(rgb);
        return shown;
    };
    // The default view binds the installed packs after it has built a
    // frame, so the second frame is the first a changed pack draws.
    const auto changed_frame = [&]() {
        forget_live_picture_replacements();
        (void)default_frame();
        return default_frame();
    };
    // The draw of a placed commander in the frame drawn last.
    const auto draw_of = [&](uint16_t unit) -> const ModelDraw& {
        if (const MatchModels* models = drawn_match_models())
            for (const ModelDraw& draw : models->draws.models)
                if (draw.stand_in < 0 && draw.model.unit != nullptr &&
                    draw.model.unit->id == unit && draw.model.instance != nullptr)
                    return draw;
        throw std::runtime_error("pack surfaces: a placed commander was not drawn");
    };
    // Where one square of a drawn commander lies on the frame: each of its
    // points as the unit's pose holds it, about the unit's place, a map
    // pixel to a frame pixel, raised by half its height.
    const auto square_of = [&](const ModelDraw& draw,
                               std::size_t first_point,
                               std::string_view carrier = square_piece) {
        const auto& model = draw.model.instance->model();
        const auto pieces = draw.model.instance->pieces();
        const auto object = static_cast<std::size_t>(
            std::find_if(
                model.objects.begin(),
                model.objects.end(),
                [&](const auto& named) { return named.name == carrier; }
            ) -
            model.objects.begin()
        );
        const auto piece = std::find_if(pieces.begin(), pieces.end(), [&](const auto& posed) {
            return posed.object_index == object;
        });
        require(piece != pieces.end(), "the drawn model has no torso");
        const auto& points = piece->transformed_vertices;
        require(
            points.size() >= first_point + square_points,
            "the drawn torso does not hold the example's squares"
        );
        const auto& unit = *draw.model.unit;
        Square square;
        for (std::size_t corner = 0; corner < square_points; ++corner) {
            const auto& point = points[first_point + corner];
            const double height =
                (static_cast<double>(unit.position.y) + static_cast<double>(point.y)) / 65536.0;
            square.corners[corner] = {
                (static_cast<double>(unit.position.x) + static_cast<double>(point.x)) / 65536.0 -
                    static_cast<double>(match_camera_x_),
                (static_cast<double>(unit.position.z) - static_cast<double>(point.z)) / 65536.0 -
                    height / 2.0 - static_cast<double>(match_camera_z_)
            };
        }
        return square;
    };
    // The colours inside both squares of both commanders, mixed into one
    // number: nine rows of nine points a square.
    const auto squares_mix = [&](const Shown& shown) {
        std::vector<uint8_t> read;
        for (const uint16_t unit : units)
            for (const std::size_t first : {body_square, owner_square}) {
                const Square square = square_of(draw_of(unit), first);
                for (int down = 1; down <= 9; ++down)
                    for (int across = 1; across <= 9; ++across) {
                        const auto at = square.pixel({across / 10.0, down / 10.0});
                        const Rgb colour = shown.at(at[0], at[1]);
                        read.insert(read.end(), {colour.red, colour.green, colour.blue});
                    }
            }
        return oa::base::fnv1a::bytes64(oa::base::fnv1a::basis64, read);
    };

    // The example pack as its folder holds it, without its shaders, which
    // are not this check's: its manifest, its pictures and its model.
    const fs::path installed = user_folder() /
                               fs::path(std::string(package_install::oagfx::graphics_folder_name)) /
                               "example-units";
    const std::string manifest = without_key(file_text(example / "oagfx.yaml"), "shaders:", true);
    const std::string bare = without_key(manifest, "    surfaces:", true);
    require(
        manifest.find("owner-colour: true") != std::string::npos &&
            bare.find("owner-colour") == std::string::npos,
        "the example's manifest does not list an owner's part"
    );
    const auto install = [&](const std::string& text) {
        std::error_code failed;
        fs::create_directories(installed, failed);
        for (const char* folder : {"textures", "objects3d"}) {
            fs::copy(
                example / folder,
                installed / folder,
                fs::copy_options::recursive | fs::copy_options::overwrite_existing,
                failed
            );
            require(!failed, "the example pack was not copied");
        }
        std::ofstream out(installed / "oagfx.yaml", std::ios::binary | std::ios::trunc);
        out << text;
        out.close();
        require(static_cast<bool>(out), "the example's manifest was not written");
    };

    struct Removed {
        const fs::path& folder;

        ~Removed() {
            std::error_code ignored;
            fs::remove_all(folder, ignored);
            forget_live_picture_replacements();
        }
    } removed{installed};

    // Without surfaces the pack's model is drawn in the shipped model's
    // faces.
    install(bare);
    const Shown plain = changed_frame();
    for (const uint16_t unit : units)
        require(
            &draw_of(unit).model.instance->model() !=
                &match_->runtime_state(unit).instance->model().model(),
            "a commander was not drawn from the pack's model"
        );
    const uint64_t plain_mix = squares_mix(plain);
    std::cout << "pack surfaces: without surfaces the squares mix to " << plain_mix << '\n';
    require(
        plain_mix == plain_squares_mix,
        "without surfaces the squares are not drawn as the shipped torso's faces"
    );

    // With them, each block of the body's picture shows its own colour on
    // both commanders, and the owner's part a colour of that owner's team
    // textures, the light block no darker than the dark one.
    install(manifest);
    const Shown dressed = changed_frame();
    const auto& textures = match_models().library.textures;
    std::array<std::vector<Rgb>, 2> team_colours;
    for (const auto& [name, texture] : textures.sequences) {
        (void)name;
        if (!texture.team_archive || texture.sequence == nullptr)
            continue;
        for (std::size_t index = 0; index < teams.size(); ++index) {
            if (teams[index] >= texture.sequence->frames.size())
                continue;
            const auto& frame = texture.sequence->frames[teams[index]];
            const std::size_t count = static_cast<std::size_t>(frame.width) * frame.height;
            if (frame.compressed || !frame.layers.empty() || frame.pixels.size() < count)
                continue;
            for (std::size_t texel = 0; texel < count; ++texel) {
                const uint8_t entry = frame.pixels[texel];
                if (entry == frame.transparency_index)
                    continue;
                const Rgb colour{
                    match_palette_[std::size_t{entry} * 4],
                    match_palette_[std::size_t{entry} * 4 + 1],
                    match_palette_[std::size_t{entry} * 4 + 2]
                };
                if (std::find(team_colours[index].begin(), team_colours[index].end(), colour) ==
                    team_colours[index].end())
                    team_colours[index].push_back(colour);
            }
        }
    }
    require(
        !team_colours[0].empty() && !team_colours[1].empty(),
        "the game's team textures hold no colour for an owner"
    );
    // Reads both squares of both commanders in a frame, each found by
    // `square_in`. Where the frame holds the pictures' own colours (`exact`),
    // each block of the body's picture shows the colour `body_colour` makes of
    // the pack's, and the owner's part a colour of that owner's team textures;
    // where a card's light and filter stand between, the colour nearest to it
    // must be so. The light block is no darker than the dark one.
    const auto read_squares = [&](const Shown& shown,
                                  const std::string& view,
                                  const auto& square_in,
                                  const auto& body_colour,
                                  bool exact) {
        for (std::size_t index = 0; index < units.size(); ++index) {
            const ModelDraw& draw = draw_of(units[index]);
            const std::string who = view + "commander " + std::to_string(index) + ": block ";
            const Square body = square_in(draw, body_square);
            for (std::size_t block = 0; block < body_points.size(); ++block) {
                const auto at = body.pixel(body_points[block].place);
                const Rgb read = shown.at(at[0], at[1]);
                const Rgb wanted = body_colour(body_points[block].colour);
                const auto nearest = std::min_element(
                    body_points.begin(),
                    body_points.end(),
                    [&](const BodyPoint& one, const BodyPoint& other) {
                        return colour_gap(read, body_colour(one.colour)) <
                               colour_gap(read, body_colour(other.colour));
                    }
                );
                require(
                    exact ? read == wanted
                          : static_cast<std::size_t>(nearest - body_points.begin()) == block,
                    who + std::to_string(block) + " of the body's picture shows " + said(read) +
                        " at " + std::to_string(at[0]) + "," + std::to_string(at[1]) + ", not " +
                        said(wanted)
                );
            }
            const Square part = square_in(draw, owner_square);
            std::array<Rgb, 2> shades{};
            for (std::size_t block = 0; block < owner_points.size(); ++block) {
                const auto at = part.pixel(owner_points[block]);
                const Rgb read = shown.at(at[0], at[1]);
                const auto& own = team_colours[index];
                const auto& others = team_colours[1 - index];
                const auto distance = [&](const std::vector<Rgb>& colours) {
                    int least = colour_gap(read, colours.front());
                    for (const Rgb& colour : colours)
                        least = std::min(least, colour_gap(read, colour));
                    return least;
                };
                require(
                    exact ? distance(own) == 0 : distance(own) < distance(others),
                    who + std::to_string(block) + " of the owner's part shows " + said(read) +
                        " at " + std::to_string(at[0]) + "," + std::to_string(at[1]) +
                        ", no colour of its owner's team textures"
                );
                require(
                    !exact || distance(others) != 0,
                    who + std::to_string(block) + " of the owner's part shows " + said(read) +
                        ", a colour of the other owner's team textures"
                );
                shades[block] = read;
            }
            require(
                brightness_of(shades[0]) <= brightness_of(shades[1]),
                view + "commander " + std::to_string(index) +
                    ": the owner's dark block is brighter than its light block"
            );
            std::cout << "pack surfaces: " << view << "commander " << index << " of team "
                      << static_cast<int>(teams[index]) << " shows the body's four blocks and "
                      << said(shades[0]) << " and " << said(shades[1]) << " on its owner's part\n";
        }
    };
    // The same in a frame of the default view, whichever renderer drew it.
    const auto read_named_points =
        [&](const Shown& frame, const std::string& drawn_as, const auto& body_colour) {
            read_squares(frame, drawn_as, square_of, body_colour, true);
        };
    const auto as_the_pack_has_it = [](const Rgb& colour) { return colour; };
    read_named_points(dressed, "", as_the_pack_has_it);

    // With the surfaces taken out again, the frame is the one the pack gave
    // before it listed any.
    install(bare);
    const Shown again = changed_frame();
    require(
        again.width == plain.width && again.height == plain.height && again.rgb == plain.rgb,
        "the frame without surfaces changed after the pack had listed them"
    );
    require(squares_mix(again) == plain_mix, "the squares without surfaces changed");
    std::cout << "pack surfaces: the frame without surfaces is drawn as before\n";

    // A piece the pack keeps is the game's own, whole. The commander's own
    // model, and the object a piece of a name is in it.
    const auto& shipped = match_->runtime_state(units[0]).instance->model().model();
    const auto object_named = [&](std::string_view name) {
        const auto found =
            std::find_if(shipped.objects.begin(), shipped.objects.end(), [&](const auto& object) {
                return object.name == name;
            });
        require(found != shipped.objects.end(), "the commander has no piece of a kept name");
        return static_cast<std::size_t>(found - shipped.objects.begin());
    };
    // A piece's points in a draw, as the unit's pose holds them.
    const auto posed = [&](const ModelDraw& draw, std::size_t object) -> const auto& {
        const auto pieces = draw.model.instance->pieces();
        const auto piece = std::find_if(pieces.begin(), pieces.end(), [&](const auto& held) {
            return held.object_index == object;
        });
        require(piece != pieces.end(), "a drawn model lacks a piece of the commander");
        return piece->transformed_vertices;
    };
    // The pixel the middle of a face of a drawn piece lies on.
    const auto middle_of = [&](const ModelDraw& draw, std::size_t object, std::size_t face) {
        const auto& corners = draw.model.instance->model().objects[object].primitives[face];
        const auto& points = posed(draw, object);
        std::array<double, 3> sum{};
        for (const uint16_t corner : corners.vertex_indices) {
            require(corner < points.size(), "a face names a point its piece has not got");
            sum[0] += static_cast<double>(points[corner].x);
            sum[1] += static_cast<double>(points[corner].y);
            sum[2] += static_cast<double>(points[corner].z);
        }
        const auto count = static_cast<double>(corners.vertex_indices.size()) * 65536.0;
        const auto& place = draw.model.unit->position;
        const double up = static_cast<double>(place.y) / 65536.0 + sum[1] / count;
        return std::array<int, 2>{
            static_cast<int>(std::floor(
                static_cast<double>(place.x) / 65536.0 + sum[0] / count -
                static_cast<double>(match_camera_x_)
            )),
            static_cast<int>(std::floor(
                static_cast<double>(place.z) / 65536.0 - sum[2] / count - up / 2.0 -
                static_cast<double>(match_camera_z_)
            ))
        };
    };
    const std::size_t kept_object = object_named(kept_piece);
    require(
        shipped.objects[kept_object].primitives.size() > kept_faces.back(),
        "the commander's head has fewer faces than the check names"
    );
    const std::string keeps = "    kept-pieces: [" + std::string(kept_piece);
    const std::string surfaces_key = "    surfaces:\n";
    const std::size_t model_at = manifest.find(surfaces_key);
    require(model_at != std::string::npos, "the example's model lists no surfaces");
    std::string keeping = manifest;
    keeping.insert(model_at, keeps + "]\n");
    install(keeping);
    const Shown kept_frame = changed_frame();
    std::array<std::array<std::array<int, 2>, kept_faces.size()>, 2> middles{};
    std::array<std::array<Rgb, kept_faces.size()>, 2> kept_colours{};
    std::size_t team_faces = 0;
    for (std::size_t index = 0; index < units.size(); ++index) {
        const ModelDraw& draw = draw_of(units[index]);
        const auto& drawn = draw.model.instance->model();
        require(&drawn != &shipped, "a commander that keeps a piece was not drawn from the pack");
        require(drawn.objects.size() == shipped.objects.size(), "the pack's model lost a piece");
        // Its points, its faces and its place under its parent are the
        // game's own; every other piece is the pack's.
        for (std::size_t object = 0; object < shipped.objects.size(); ++object) {
            const auto& ours = drawn.objects[object];
            const auto& theirs = shipped.objects[object];
            const bool same_points = std::equal(
                ours.vertices.begin(),
                ours.vertices.end(),
                theirs.vertices.begin(),
                theirs.vertices.end(),
                [](const auto& a, const auto& b) { return a.x == b.x && a.y == b.y && a.z == b.z; }
            );
            const bool same_faces = std::equal(
                ours.primitives.begin(),
                ours.primitives.end(),
                theirs.primitives.begin(),
                theirs.primitives.end(),
                [](const auto& a, const auto& b) {
                    return a.vertex_indices == b.vertex_indices &&
                           a.texture_name == b.texture_name && a.color_index == b.color_index &&
                           a.is_colored == b.is_colored;
                }
            );
            require(
                ours.offset_from_parent.x == theirs.offset_from_parent.x &&
                    ours.offset_from_parent.y == theirs.offset_from_parent.y &&
                    ours.offset_from_parent.z == theirs.offset_from_parent.z &&
                    ours.parent == theirs.parent,
                "a piece of the pack's model left the commander's piece's place"
            );
            if (object == kept_object)
                require(
                    same_points && same_faces &&
                        ours.selection_primitive == theirs.selection_primitive,
                    "the kept piece is not the commander's own"
                );
            else
                require(!same_points, "a piece the pack does not keep is the commander's own");
        }
        // Its faces show the game's own textures, and its owner's colour
        // where the commander's do.
        const auto* own = model_render::find_prepared_model(match_models().library, shipped);
        const auto* pack = model_render::find_prepared_model(match_models().library, drawn);
        require(own != nullptr && pack != nullptr, "a drawn model was not readied");
        const auto& own_faces = own->objects[kept_object].faces;
        const auto& pack_faces = pack->objects[kept_object].faces;
        require(own_faces.size() == pack_faces.size(), "the kept piece has other faces");
        std::size_t owned = 0;
        for (std::size_t face = 0; face < own_faces.size(); ++face) {
            const auto& a = own_faces[face];
            const auto& b = pack_faces[face];
            require(
                a.primitive == b.primitive && a.flags == b.flags && a.color == b.color &&
                    a.picture == b.picture && a.sequence.data() == b.sequence.data() &&
                    a.sequence.size() == b.sequence.size() && b.corners.empty() &&
                    b.colours == nullptr,
                "a face of the kept piece is not covered as the commander's own is"
            );
            if ((b.flags & oa::present::scene::face_team) != 0)
                ++owned;
        }
        team_faces = owned;
        for (std::size_t named = 0; named < kept_faces.size(); ++named) {
            const auto at = middle_of(draw, kept_object, kept_faces[named]);
            middles[index][named] = at;
            kept_colours[index][named] = kept_frame.at(at[0], at[1]);
        }
    }
    require(team_faces != 0, "the commander's head has no face in its owner's colour");
    std::cout << "pack surfaces: the kept piece " << kept_piece
              << " is the game's own: " << shipped.objects[kept_object].vertices.size()
              << " points, " << shipped.objects[kept_object].primitives.size() << " faces, "
              << team_faces << " in its owner's colour\n";

    // A kept piece the commander has not got refuses the pack's model, and
    // the commander's own is drawn.
    std::string lacking = manifest;
    lacking.insert(model_at, keeps + ", " + std::string(lacking_piece) + "]\n");
    install(lacking);
    (void)changed_frame();
    for (const uint16_t unit : units)
        require(
            &draw_of(unit).model.instance->model() == &shipped,
            "a model that keeps a piece the commander lacks was drawn"
        );
    std::cout << "pack surfaces: a model that keeps a piece the commander lacks is not drawn\n";

    // With no pack the commander's own model is drawn. The kept piece stood
    // where the commander's own stands, and showed its colours at each named
    // point, where the pack's model without a kept piece shows others.
    std::error_code gone;
    fs::remove_all(installed, gone);
    const Shown own_frame = changed_frame();
    std::size_t owners_differ = 0;
    for (std::size_t index = 0; index < units.size(); ++index) {
        const ModelDraw& draw = draw_of(units[index]);
        require(&draw.model.instance->model() == &shipped, "a pack that is gone still draws");
        for (std::size_t named = 0; named < kept_faces.size(); ++named) {
            const std::string point = "commander " + std::to_string(index) +
                                      ": the middle of face " + std::to_string(kept_faces[named]) +
                                      " of the kept piece ";
            const auto at = middle_of(draw, kept_object, kept_faces[named]);
            require(at == middles[index][named], point + "is not where the commander's own lies");
            const Rgb own_colour = own_frame.at(at[0], at[1]);
            require(
                kept_colours[index][named] == own_colour,
                point + "shows " + said(kept_colours[index][named]) + " at " +
                    std::to_string(at[0]) + "," + std::to_string(at[1]) +
                    ", and the commander's own " + said(own_colour)
            );
            require(
                !(dressed.at(at[0], at[1]) == own_colour),
                point + "shows the same without a kept piece: " + said(own_colour)
            );
        }
    }
    for (std::size_t named = 0; named < kept_faces.size(); ++named)
        if (!(kept_colours[0][named] == kept_colours[1][named]))
            ++owners_differ;
    require(owners_differ != 0, "the kept piece shows no owner's colour");
    std::cout << "pack surfaces: the kept piece shows the commander's own colours at "
              << kept_faces.size() << " named points of both commanders, " << owners_differ
              << " of them in each owner's colour\n";

    // The turned view of the same two commanders with the surfaces installed
    // again, through the table a Kingdoms battle is drawn by; Runtime draws a
    // Total Annihilation battle's without it. A machine without a graphics
    // device draws the picture on the processor from the triangles the scene
    // lists, each in its atlas texels.
    install(manifest);
    (void)changed_frame();
    LiveBattle battle(LiveMachine{});
    const auto live = battle.hooks();
    require(live.ready(live.context, nullptr), "nothing can draw the turned view");

    struct Turned {
        Shown shown{};
        LiveCamera camera{};
        LiveCounts counts{};
        double milliseconds{}; ///< how long the picture took to build and draw
    };

    // One picture of the frame planned last, turned and tilted about the
    // middle of the default view.
    const auto turned_frame = [&](float zoom) {
        auto& models = match_models();
        renderer_live_scene::Inputs named;
        name_planned_frame(named, models.draws, models.renderer);
        describe_meshes(models.draws, models.renderer);
        const auto& profile = render_profile();
        LivePlace place{};
        place.terrain = profile.terrain;
        renderer_live_camera::set_unlocked(place.pose, true);
        renderer_live_camera::orbit(place.pose, 25.0F, -20.0F);
        place.zoom = zoom;
        place.width = match_layout_.battlefield_width();
        place.height = match_layout_.battlefield_height();
        const auto view_corner = match_view_place();
        const double nearer = (1 - 1 / static_cast<double>(zoom)) / 2;
        place.corner = {
            view_corner[0] + place.width * nearer, view_corner[1] + place.height * nearer
        };
        const auto camera = live.prepare(live.context, place);
        require(camera.has_value(), "the turned view shows nothing");
        const auto& sight = match_->sight();
        LiveView view{};
        view.frame = named.frame;
        view.profile = &profile;
        view.match = 1;
        view.camera = *camera;
        view.zoom = zoom;
        view.width = place.width;
        view.height = place.height;
        view.sight.coverage = match_->player_coverage(match_view_player());
        view.sight.player_bits = sight.player_bits;
        view.sight.width = sight.width;
        view.sight.height = sight.height;
        view.sight.mapped_bits = static_cast<uint16_t>(1U << (sight.viewpoint_player & 0x1fU));
        view.sight.line_of_sight = match_line_of_sight_on();
        view.sight.mapping = match_mapping_on();
        view.sun_shadows = false;
        view.name = "totala";
        std::vector<uint32_t> pixels(
            static_cast<std::size_t>(view.width) * static_cast<std::size_t>(view.height)
        );
        Turned turned;
        turned.camera = *camera;
        std::string error;
        const auto began = std::chrono::steady_clock::now();
        const LiveStop stop = live.draw(live.context, view, pixels, turned.counts, error);
        turned.milliseconds =
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began)
                .count();
        require(stop == LiveStop::none, "the turned view was not drawn: " + error);
        turned.shown.width = view.width;
        turned.shown.height = view.height;
        turned.shown.rgb.reserve(pixels.size() * 3);
        for (const uint32_t pixel : pixels)
            for (int shift = 16; shift >= 0; shift -= 8)
                turned.shown.rgb.push_back(static_cast<uint8_t>(pixel >> shift));
        return turned;
    };
    const Turned turned = turned_frame(1.5F);
    // Where one square of a drawn commander lies in the turned picture: each
    // of its points through the picture's camera.
    const auto turned_square_of = [&](const ModelDraw& draw, std::size_t first_point) {
        const auto& model = draw.model.instance->model();
        const auto pieces = draw.model.instance->pieces();
        const auto object = static_cast<std::size_t>(
            std::find_if(
                model.objects.begin(),
                model.objects.end(),
                [](const auto& listed) { return listed.name == square_piece; }
            ) -
            model.objects.begin()
        );
        const auto piece = std::find_if(pieces.begin(), pieces.end(), [&](const auto& held) {
            return held.object_index == object;
        });
        require(piece != pieces.end(), "the drawn model has no torso");
        const auto& points = piece->transformed_vertices;
        require(
            points.size() >= first_point + square_points,
            "the drawn torso does not hold the example's squares"
        );
        const auto& unit = *draw.model.unit;
        constexpr double fixed = 65536.0;
        Square square;
        for (std::size_t corner = 0; corner < square_points; ++corner) {
            const auto& point = points[first_point + corner];
            const auto at = renderer_live_camera::screen_point(
                turned.camera.projection,
                static_cast<float>(
                    (static_cast<double>(unit.position.x) + static_cast<double>(point.x)) / fixed
                ),
                static_cast<float>(
                    (static_cast<double>(unit.position.y) + static_cast<double>(point.y)) / fixed
                ),
                static_cast<float>(
                    (static_cast<double>(unit.position.z) - static_cast<double>(point.z)) / fixed
                )
            );
            square.corners[corner] = {static_cast<double>(at[0]), static_cast<double>(at[1])};
        }
        return square;
    };
    const std::string_view drawn_by =
        turned.counts.by_processor ? "by the processor" : "by the card";
    read_squares(
        turned.shown,
        "turned, " + std::string(drawn_by) + ": ",
        turned_square_of,
        as_the_pack_has_it,
        turned.counts.by_processor
    );

    // The building drawn from the example's model with its body in bright
    // colours. Software is held to this frame below.
    const auto& storage = match_->runtime_state(building).instance->model().model();
    const std::string& bright_piece = storage.objects.front().name;
    const std::string bright_file = "objects3d/" + std::string(bright_model);
    // The manifest with the example's model and its two pictures alone.
    std::string alone = without_key(manifest, "materials:", true);
    for (const char* face : {"armpanel3", "corve01b", "armpanel2", "armpanel1", "graynoise3"})
        alone = without_key(alone, std::string("  - original: ") + face + "\n", true);
    std::string bright = alone;
    const auto now_reads = [&](std::string_view old, const std::string& text) {
        const std::size_t at = bright.find(old);
        require(at != std::string::npos, "the example's manifest is not the one the check knows");
        bright.replace(at, old.size(), text);
    };
    now_reads("objects3d/armcom.3do", bright_file + ".3do");
    now_reads("objects3d/armcom.glb", bright_file + ".glb");
    now_reads("textures/armcom-body.rgba", "textures/bright.rgba");
    const auto install_bright = [&]() {
        install(bright);
        std::string picture;
        constexpr std::size_t edge = 64;
        for (std::size_t texel = 0; texel < edge * edge; ++texel) {
            const std::size_t block = texel / edge / (edge / 2) * 2 + texel % edge / (edge / 2);
            const Rgb& colour = bright_blocks[block];
            for (const uint8_t channel :
                 {colour.red, colour.green, colour.blue, std::numeric_limits<uint8_t>::max()})
                picture.push_back(static_cast<char>(channel));
        }
        std::ofstream(installed / "textures" / "bright.rgba", std::ios::binary) << picture;
        std::ofstream(installed / (bright_file + ".glb"), std::ios::binary)
            << renamed_nodes(file_text(example / "objects3d" / "armcom.glb"), storage.objects);
    };
    install_bright();
    const Shown bright_frame = changed_frame();
    require(
        &draw_of(building).model.instance->model() != &storage,
        "the building was not drawn from the pack's model"
    );

    // The building cloaked, without anti-aliasing and at 2x and 4x: each time
    // its square shows the mean of the building seen whole and of the ground
    // it stands on. Its outline and the lines between the picture's blocks are
    // left out: it is laid down from a picture of one sample a pixel, which
    // mixes each with its neighbours.
    const Square cloaked_square = square_of(draw_of(building), body_square, bright_piece);
    auto& cloaking = match_->world().record.units[building];
    for (const auto level :
         {oa::ui::engine_settings::AntiAliasing::off,
          oa::ui::engine_settings::AntiAliasing::x2,
          oa::ui::engine_settings::AntiAliasing::x4}) {
        auto chosen = engine_settings();
        chosen.anti_aliasing = level;
        apply_engine_settings(chosen);
        const Shown whole_building = default_frame();
        const auto samples = static_cast<uint32_t>(level);
        require(
            full_->supersample == std::max<uint32_t>(samples, 1),
            "the frame was not drawn with the samples asked for"
        );
        const auto own_state = cloaking.state_flags;
        cloaking.state_flags |= model_render::unit_state_cloaked;
        const Shown cloaked = default_frame();
        cloaking.state_flags = own_state;
        const auto own_place = cloaking.position;
        cloaking.position.x += visible_map_width() << 16;
        const Shown bare_ground = default_frame();
        cloaking.position = own_place;
        int most = 0;
        constexpr int places = 32;
        constexpr int border = 4;
        const auto on_a_line = [](int place) { return std::abs(place - places / 2) < 3; };
        for (int down = border; down < places - border; ++down)
            for (int across = border; across < places - border; ++across) {
                if (on_a_line(down) || on_a_line(across))
                    continue;
                const auto at = cloaked_square.pixel(
                    {static_cast<double>(across) / places, static_cast<double>(down) / places}
                );
                const Rgb seen = cloaked.at(at[0], at[1]);
                const Rgb over = whole_building.at(at[0], at[1]);
                const Rgb under = bare_ground.at(at[0], at[1]);
                most = std::max(
                    {most,
                     std::abs(seen.red - (over.red + under.red) / 2),
                     std::abs(seen.green - (over.green + under.green) / 2),
                     std::abs(seen.blue - (over.blue + under.blue) / 2)}
                );
            }
        std::cout << "pack surfaces: the cloaked building at " << samples << " samples lies within "
                  << most << " of half strength\n";
        constexpr int most_by_rounding = 4;
        require(most <= most_by_rounding, "the cloaked building is not at half strength in place");
    }
    {
        auto chosen = engine_settings();
        chosen.anti_aliasing = oa::ui::engine_settings::AntiAliasing::off;
        apply_engine_settings(chosen);
    }

    // Software, then Hardware 2D: the processor draws the battlefield, and
    // of a pack only its models.
    presenter.end();
    using oa::ui::engine_settings::Renderer;
    // The renderer the player chose, which decides whose packs a frame reads.
    const auto choose = [&](Renderer renderer) {
        auto chosen = engine_settings();
        chosen.set_renderer(renderer);
        apply_engine_settings(chosen);
        require(asked_renderer() == renderer, "the renderer chosen is not the one asked for");
    };
    choose(Renderer::software);
    // The battlefield as the processor drew it, before any scaling.
    const auto processor_frame = [&](Renderer drawing) {
        render_match_surface();
        require(active_renderer() == drawing, "the frame was not drawn by the renderer asked");
        Shown shown;
        shown.width = static_cast<int>(match_world_cpu_.width);
        shown.height = static_cast<int>(match_world_cpu_.height);
        shown.rgb = match_world_cpu_.rgb;
        require(
            shown.rgb.size() ==
                static_cast<std::size_t>(shown.width) * static_cast<std::size_t>(shown.height) * 3,
            "the processor's battlefield is not whole"
        );
        return shown;
    };
    const auto reread_frame = [&](Renderer drawing) {
        forget_live_picture_replacements();
        release_model_images();
        return processor_frame(drawing);
    };
    // The colour the game's palette holds nearest a colour of the pack's:
    // the smallest sum of the three differences, the first entry on a tie,
    // the entry a model leaves empty left out.
    const auto& policy = render_profile().model;
    const auto palette_colour = [&](const Rgb& colour) {
        int least = 3 * 256;
        Rgb nearest{};
        for (std::size_t entry = 0; entry < 256; ++entry) {
            if (entry == policy.texture_key || entry == policy.image_key)
                continue;
            const Rgb held{
                match_palette_[entry * 4],
                match_palette_[entry * 4 + 1],
                match_palette_[entry * 4 + 2]
            };
            const int apart_by = std::abs(held.red - colour.red) +
                                 std::abs(held.green - colour.green) +
                                 std::abs(held.blue - colour.blue);
            if (apart_by < least) {
                least = apart_by;
                nearest = held;
            }
        }
        // The palette holds each of the pack's four colours closely enough
        // to tell them apart.
        constexpr int most_apart = 96;
        require(least <= most_apart, "the palette holds no colour near " + said(colour));
        return nearest;
    };
    // The rectangle round each unit's drawn model and its shadow in the
    // frame drawn last: left, top, right and bottom, by the unit's number. A
    // unit on the ground casts its outline a few pixels to the right.
    using Outlines = std::map<uint16_t, std::array<int, 4>>;
    constexpr int shadow_reach = 8;
    const auto outlines_of = [&](bool replaced_alone) {
        Outlines outlines;
        const MatchModels* models = drawn_match_models();
        if (models == nullptr)
            return outlines;
        for (const ModelDraw& draw : models->draws.models) {
            if (draw.model.unit == nullptr || draw.model.instance == nullptr ||
                draw.model.prepared == nullptr ||
                (replaced_alone && !draw.model.prepared->mesh.from_pack))
                continue;
            const auto& unit = *draw.model.unit;
            const auto frame = model_render::measure_model_bounds(*draw.model.instance, nullptr);
            const int left = (unit.position.x >> 16) - match_camera_x_ - frame.origin_x;
            const int top = (unit.position.z >> 16) - (unit.position.y >> 17) - match_camera_z_ -
                            frame.origin_y;
            outlines[unit.id] = {
                left, top, left + frame.width + shadow_reach, top + frame.height + shadow_reach
            };
        }
        return outlines;
    };

    fs::remove_all(installed, gone);
    const Shown unpacked = reread_frame(Renderer::software);
    for (const uint16_t unit : units)
        require(
            &draw_of(unit).model.instance->model() ==
                &match_->runtime_state(unit).instance->model().model(),
            "Software drew a commander from a pack's model with no pack installed"
        );
    const Outlines own_outlines = outlines_of(false);

    // The whole example: its five face pictures, its material and its two
    // shaders beside its model, with a map's ground and a sun added.
    std::string whole = file_text(example / "oagfx.yaml");
    const std::size_t materials_at = whole.find("\nmaterials:\n");
    require(materials_at != std::string::npos, "the example's manifest lists no material");
    whole.insert(
        materials_at + 1,
        "  - original: \"maps/some ground.tnt\"\n"
        "    file: textures/ground.rgba\n"
        "    role: texture\n"
        "    format: rgba8\n"
        "    width: 64\n"
        "    height: 64\n"
    );
    whole += "suns:\n  - map: \"maps/some ground.tnt\"\n    direction: [192, 224, 160]\n";
    const auto install_whole = [&]() {
        install(whole);
        std::error_code failed;
        fs::copy(
            example / "shaders",
            installed / "shaders",
            fs::copy_options::recursive | fs::copy_options::overwrite_existing,
            failed
        );
        fs::copy_file(
            example / "textures" / "armpanel1.rgba",
            installed / "textures" / "ground.rgba",
            fs::copy_options::overwrite_existing,
            failed
        );
        require(!failed, "the example's shaders and the ground's picture were not copied");
    };
    install_whole();
    const Shown finished = reread_frame(Renderer::software);
    for (const uint16_t unit : units)
        require(
            draw_of(unit).model.prepared->mesh.from_pack,
            "Software did not draw a commander from the pack's model"
        );
    read_named_points(finished, "Software, finished: ", palette_colour);
    // Around the replaced commanders the frame changed; everywhere else it
    // is the frame without the pack.
    require(
        finished.width == unpacked.width && finished.height == unpacked.height,
        "the pack changed the size of Software's frame"
    );
    // A replaced unit reaches as far as its own model or the pack's does.
    const Outlines pack_outlines = outlines_of(true);
    require(pack_outlines.size() >= units.size(), "Software replaced too few commanders");
    const auto by_a_replaced_unit = [&](int x, int y) {
        const auto inside = [&](const std::array<int, 4>& box) {
            return x >= box[0] && x < box[2] && y >= box[1] && y < box[3];
        };
        return std::any_of(pack_outlines.begin(), pack_outlines.end(), [&](const auto& replaced) {
            const auto own = own_outlines.find(replaced.first);
            return inside(replaced.second) || (own != own_outlines.end() && inside(own->second));
        });
    };
    std::size_t changed_by_a_unit = 0;
    for (int y = 0; y < finished.height; ++y)
        for (int x = 0; x < finished.width; ++x) {
            if (finished.at(x, y) == unpacked.at(x, y))
                continue;
            require(
                by_a_replaced_unit(x, y),
                "the pack changed Software's frame at " + std::to_string(x) + "," +
                    std::to_string(y) + ", away from every unit it replaces"
            );
            ++changed_by_a_unit;
        }
    require(changed_by_a_unit != 0, "the pack's model changed nothing of Software's frame");
    std::cout << "pack surfaces: Software's frame differs from the one without the pack at "
              << changed_by_a_unit << " pixels, all by a replaced unit\n";

    // How far Software's picture of the pack's model lies from Full 3D's
    // inside a square: the largest of the three channel differences. Within
    // `border` places of the lines between the picture's blocks, where the two
    // may round to texels of different blocks, nothing is compared.
    std::vector<int> differences;
    constexpr int places_across = 32;
    const auto compare_square =
        [&](const Shown& full_frame, const Shown& soft_frame, const Square& square, int border) {
            const auto on_a_line = [&](int place) {
                return std::abs(place - places_across / 2) < border;
            };
            for (int down = 2; down < places_across - 2; ++down)
                for (int across = 2; across < places_across - 2; ++across) {
                    if (on_a_line(down) || on_a_line(across))
                        continue;
                    const auto at = square.pixel(
                        {static_cast<double>(across) / places_across,
                         static_cast<double>(down) / places_across}
                    );
                    const Rgb full = full_frame.at(at[0], at[1]);
                    const Rgb soft = soft_frame.at(at[0], at[1]);
                    differences.push_back(
                        std::max(
                            {std::abs(full.red - soft.red),
                             std::abs(full.green - soft.green),
                             std::abs(full.blue - soft.blue)}
                        )
                    );
                }
        };
    // Says the differences gathered since it last did, and whether they are
    // within the limit.
    const auto within_the_limit = [&](const std::string& where) {
        std::sort(differences.begin(), differences.end());
        std::size_t sum = 0;
        for (const int difference : differences)
            sum += static_cast<std::size_t>(difference);
        const int of_95 = differences[differences.size() * 95 / 100];
        const int of_99 = differences[differences.size() * 99 / 100];
        std::cout << "pack surfaces: Software against Full 3D inside " << where
                  << ", the largest channel difference: mean " << sum / differences.size()
                  << ", 95% within " << of_95 << ", 99% within " << of_99 << ", most "
                  << differences.back() << "\n";
        const bool within = sum <= most_mean_difference * differences.size() &&
                            of_95 <= most_difference_of_95 && of_99 <= most_difference_of_99;
        differences.clear();
        return within;
    };
    for (const uint16_t unit : units)
        for (const std::size_t first_point : {body_square, owner_square})
            compare_square(dressed, finished, square_of(draw_of(unit), first_point), 0);
    // The palette holds no colour within the limit of one block, whatever
    // the light.
    (void)within_the_limit("the squares");

    // Being built, with a twentieth left, and then damaged to half: the
    // two frames, each read at the named points of both commanders.
    auto& records = match_->world().record;
    const auto unfinished_frames = [&](Renderer drawing, const std::string& name) {
        for (const uint16_t unit : units)
            records.units[unit].build_remaining = 0.05F;
        release_model_images();
        std::array<Shown, 2> frames{};
        frames[0] = processor_frame(drawing);
        read_named_points(frames[0], name + ", being built: ", palette_colour);
        require(
            frames[0].rgb != finished.rgb, name + " draws a commander being built as a finished one"
        );
        std::array<int16_t, 2> healths{};
        for (std::size_t index = 0; index < units.size(); ++index) {
            records.units[units[index]].build_remaining = 0.0F;
            healths[index] = records.units[units[index]].health;
            records.units[units[index]].health = static_cast<int16_t>(healths[index] / 2);
            records.units[units[index]].health_percent = 50;
        }
        release_model_images();
        frames[1] = processor_frame(drawing);
        read_named_points(frames[1], name + ", damaged: ", palette_colour);
        for (std::size_t index = 0; index < units.size(); ++index) {
            records.units[units[index]].health = healths[index];
            records.units[units[index]].health_percent = 100;
        }
        release_model_images();
        return frames;
    };
    const std::array<Shown, 2> software_unfinished =
        unfinished_frames(Renderer::software, "Software");

    // The model and its two pictures alone give the same frame as the whole
    // pack: nothing else of a pack is drawn here.
    install(alone);
    const Shown models_alone = reread_frame(Renderer::software);
    require(
        models_alone.rgb == finished.rgb,
        "the pack's pictures, ground, sun or shaders changed Software's frame"
    );
    std::cout << "pack surfaces: Software draws the whole pack as its model alone\n";

    // The building's bright square, lit.
    install_bright();
    const Shown bright_software = reread_frame(Renderer::software);
    const Square bright_square = square_of(draw_of(building), body_square, bright_piece);
    for (std::size_t block = 0; block < bright_blocks.size(); ++block) {
        const auto at = bright_square.pixel(body_points[block].place);
        std::cout << "pack surfaces: bright block " << said(bright_blocks[block]) << " shows "
                  << said(bright_frame.at(at[0], at[1])) << " in Full 3D and "
                  << said(bright_software.at(at[0], at[1])) << " in Software\n";
    }
    compare_square(bright_frame, bright_software, bright_square, 2);
    require(
        within_the_limit("the building's bright square"),
        "Full 3D's bright colours on the lit building are not Software's"
    );

    // Hardware 2D presents what the processor drew: the same battlefield.
    Presenter second{*this, nullptr, options_.headless_check, accelerated_.on, accelerated_.rung};
    second.canvas = SDL_CreateSurface(frame_width, frame_height, SDL_PIXELFORMAT_XRGB8888);
    require(second.canvas != nullptr, "Hardware 2D's canvas was not made");
    sdl_.renderer = SDL_CreateSoftwareRenderer(second.canvas);
    require(sdl_.renderer != nullptr, "Hardware 2D's renderer was not made");
    options_.headless_check = false;
    choose(Renderer::hardware_2d);
    switch_accelerated_presentation(true, second.rung);
    set_full_presentation(false);
    install_whole();
    const Shown hardware = reread_frame(Renderer::hardware_2d);
    read_named_points(hardware, "Hardware 2D, finished: ", palette_colour);
    require(
        hardware.width == finished.width && hardware.height == finished.height &&
            hardware.rgb == finished.rgb,
        "Hardware 2D's battlefield is not Software's"
    );
    const std::array<Shown, 2> hardware_unfinished =
        unfinished_frames(Renderer::hardware_2d, "Hardware 2D");
    for (std::size_t state = 0; state < hardware_unfinished.size(); ++state)
        require(
            hardware_unfinished[state].rgb == software_unfinished[state].rgb,
            "Hardware 2D's battlefield is not Software's with a commander being built or damaged"
        );
    std::cout << "pack surfaces: Hardware 2D's battlefield is Software's, pixel for pixel\n";

    // Hardware 2D drawing in place of Full 3D, which the player chose and the
    // machine does not run, reads the pack's models as well.
    choose(Renderer::full_3d);
    oa::present::gpu_world::bind_model_replacements(nullptr);
    release_model_images();
    const Shown stepped_down = processor_frame(Renderer::hardware_2d);
    for (const uint16_t unit : units)
        require(
            draw_of(unit).model.prepared->mesh.from_pack,
            "Hardware 2D in place of Full 3D did not draw a commander from the pack's model"
        );
    require(
        stepped_down.rgb == finished.rgb,
        "Hardware 2D in place of Full 3D does not draw what it draws when chosen"
    );
    std::cout << "pack surfaces: Hardware 2D in place of Full 3D draws the pack's model\n";

    // How many units the frame drawn last draws from a model that is not
    // their own.
    const auto replaced = [&]() {
        std::size_t count = 0;
        if (const MatchModels* models = drawn_match_models())
            for (const ModelDraw& draw : models->draws.models)
                if (draw.stand_in < 0 && draw.model.unit != nullptr &&
                    draw.model.instance != nullptr &&
                    &draw.model.instance->model() !=
                        &match_->runtime_state(draw.model.unit->id).instance->model().model())
                    ++count;
        return count;
    };

    // Thirty replaced commanders in Software, with the pack and without it:
    // what the first frame and a later frame cost, and what the game holds.
    second.end();
    choose(Renderer::software);
    constexpr int more_units = 28;
    constexpr int units_across = 7;
    constexpr int32_t unit_spacing = 64;
    for (int placed = 0; placed < more_units; ++placed)
        (void)place_check_unit(
            "ARMCOM",
            owners[static_cast<std::size_t>(placed) % owners.size()],
            middle_x - 3 * unit_spacing + (placed % units_across) * unit_spacing,
            middle_z + unit_spacing + (placed / units_across) * (unit_spacing / 2)
        );
    step_match_simulation();
    const auto measure = [&](const char* how) {
        using clock = std::chrono::steady_clock;
        forget_live_picture_replacements();
        release_model_images();
        const auto begun = clock::now();
        (void)processor_frame(Renderer::software);
        const auto first_drawn = clock::now();
        constexpr int later_frames = 20;
        for (int frame = 0; frame < later_frames; ++frame)
            render_match_surface();
        const auto ended = clock::now();
        const std::size_t drawn = replaced();
        const auto microseconds = [](clock::duration time) {
            return std::chrono::duration_cast<std::chrono::microseconds>(time).count();
        };
        std::cout << "pack surfaces: thirty commanders in Software " << how << ": " << drawn
                  << " drawn from a pack's model, the first frame "
                  << microseconds(first_drawn - begun) << " microseconds, a later frame "
                  << microseconds(ended - first_drawn) / later_frames << " microseconds, "
                  << resident_kib() << " KiB resident\n";
        return drawn;
    };
    require(measure("with the pack") >= 30, "the thirty commanders were not all replaced");
    fs::remove_all(installed, gone);
    require(measure("without the pack") == 0, "a commander stayed replaced without the pack");

    // How long a turned picture of the same thirty takes, drawn from the
    // pack's model and then, the pack removed, from the game's own.
    choose(Renderer::full_3d);
    Presenter third{*this, nullptr, options_.headless_check, accelerated_.on, accelerated_.rung};
    present_full_3d(third);
    install(manifest);
    (void)changed_frame();
    const auto timed = [&](std::string_view what) {
        constexpr std::size_t frames = 5;
        std::array<double, frames> took{};
        // The first picture packs what the others find packed.
        Turned last = turned_frame(1.0F);
        for (double& milliseconds : took) {
            last = turned_frame(1.0F);
            milliseconds = last.milliseconds;
        }
        std::sort(took.begin(), took.end());
        std::cout << "pack surfaces: thirty commanders turned " << what << ", " << drawn_by << ": "
                  << took[frames / 2] << " ms a picture, the quickest " << took.front() << " ms, "
                  << replaced() << " drawn from a pack's model, " << last.counts.models
                  << " models, " << last.counts.vertices << " corners listed\n";
    };
    require(replaced() >= 30, "thirty commanders are not drawn from the pack's model");
    timed("with the pack");
    fs::remove_all(installed, gone);
    (void)changed_frame();
    require(replaced() == 0, "a unit is drawn from a pack's model after the pack was removed");
    timed("without the pack");
    live.forget(live.context);
    return 0;
}

} // namespace oa::app
