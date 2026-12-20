// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Choose a game, in the neutral tones, loading card art from installed or
// demo data, and where that choice starts.
#include "oa/app/shell/game_picker.hpp"

#include "oa/app/shell/tone_for_game.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/jpeg.hpp"
#include "oa/platform/files.hpp"
#include "oa/ui/kit/canvas.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <ostream>
#include <span>
#include <string_view>

namespace oa::app {
namespace {

/// Expands tightly packed RGB rows into straight-alpha RGBA card art.
[[nodiscard]] oa::ui::game_picker::CardArt
rgba_from_rgb(std::span<const uint8_t> rgb, uint32_t width, uint32_t height, uint32_t row_bytes) {
    // A picture with no width or no height comes out empty too: it has no
    // pixels, so the card shows its well.
    oa::ui::game_picker::CardArt art;
    if (row_bytes < width * 3U)
        return art;
    if (rgb.size() < static_cast<std::size_t>(height) * static_cast<std::size_t>(row_bytes))
        return art;
    art.width = width;
    art.height = height;
    art.rgba.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4U);
    for (uint32_t y = 0; y < height; ++y) {
        const uint8_t* src = rgb.data() + static_cast<std::size_t>(y) * row_bytes;
        uint8_t* dst = art.rgba.data() + static_cast<std::size_t>(y) * width * 4U;
        for (uint32_t x = 0; x < width; ++x) {
            dst[x * 4U + 0U] = src[x * 3U + 0U];
            dst[x * 4U + 1U] = src[x * 3U + 1U];
            dst[x * 4U + 2U] = src[x * 3U + 2U];
            dst[x * 4U + 3U] = 255U;
        }
    }
    return art;
}

/// Decodes a PCX resource from a mounted store into card art.
[[nodiscard]] oa::ui::game_picker::CardArt
decode_store_pcx(const oa::AssetStore& store, std::string_view path) {
    const auto data = store.read_if_present(path);
    if (!data)
        return {};
    const auto decoded = oa::decode_pcx(data->bytes);
    if (!decoded.ok())
        return {};
    const oa::Image& image = *decoded.value;
    return rgba_from_rgb(image.rgb, image.width, image.height, image.width * 3U);
}

/// Decodes a JPEG resource from a mounted store into card art.
[[nodiscard]] oa::ui::game_picker::CardArt
decode_store_jpeg(const oa::AssetStore& store, std::string_view path) {
    const auto data = store.read_if_present(path);
    if (!data)
        return {};
    const auto decoded = oa::formats::jpeg::decode(data->bytes);
    if (decoded.error != oa::formats::jpeg::Error::none)
        return {};
    if (decoded.picture.color_components != 3)
        return {};
    const auto& pic = decoded.picture;
    return rgba_from_rgb(pic.pixels, pic.width, pic.height, pic.bytes_per_row);
}

/// Loads Total Annihilation's menu backdrop from an installed or demo folder.
[[nodiscard]] oa::ui::game_picker::CardArt load_totala_art(const std::filesystem::path& folder) {
    if (folder.empty())
        return {};
    try {
        oa::AssetStore store(folder);
        static_cast<void>(store.discover("31"));
        for (const std::string_view candidate :
             {"bitmaps/frontendx.pcx", "bitmaps/frontend.pcx", "bitmaps/loadgame2bg.pcx"}) {
            if (auto art = decode_store_pcx(store, candidate); art.valid())
                return art;
        }
    } catch (const std::exception&) {
        return {};
    }
    return {};
}

/// Loads Kingdoms' title backdrop from an installed or demo folder.
[[nodiscard]] oa::ui::game_picker::CardArt load_kingdoms_art(const std::filesystem::path& folder) {
    if (folder.empty())
        return {};
    try {
        oa::AssetStore store(folder);
        static_cast<void>(store.discover(oa::kingdoms_discovery_plan()));
        if (auto art = decode_store_jpeg(store, "anims/TitleScreen.jpg"); art.valid())
            return art;
        if (auto art = decode_store_pcx(store, "bitmaps/initscreen.pcx"); art.valid())
            return art;
    } catch (const std::exception&) {
        return {};
    }
    return {};
}

} // namespace

oa::ui::game_picker::Screen
open_game_picker(const oa::ui::game_picker::Installs& installs, int width, int height) {
    select_tone_set(nullptr);
    return oa::ui::game_picker::open(installs, width, height);
}

PickerLaunch launch_for(oa::ui::game_picker::Action action) {
    using oa::ui::game_picker::Action;
    PickerLaunch launch;
    switch (action) {
    case Action::play_totala:
        launch.kind = PickerLaunch::Kind::play;
        launch.game = PickerGame::totala;
        break;
    case Action::play_kingdoms:
        launch.kind = PickerLaunch::Kind::play;
        launch.game = PickerGame::kingdoms;
        break;
    case Action::play_totala_demo:
        launch.kind = PickerLaunch::Kind::play;
        launch.game = PickerGame::totala;
        launch.demo = true;
        break;
    case Action::play_kingdoms_demo:
        launch.kind = PickerLaunch::Kind::play;
        launch.game = PickerGame::kingdoms;
        launch.demo = true;
        break;
    case Action::locate_totala:
        launch.kind = PickerLaunch::Kind::game_files;
        launch.game = PickerGame::totala;
        break;
    case Action::locate_kingdoms:
        launch.kind = PickerLaunch::Kind::game_files;
        launch.game = PickerGame::kingdoms;
        break;
    case Action::installer_totala:
        launch.kind = PickerLaunch::Kind::installer;
        launch.game = PickerGame::totala;
        break;
    case Action::installer_kingdoms:
        launch.kind = PickerLaunch::Kind::installer;
        launch.game = PickerGame::kingdoms;
        break;
    case Action::cancel:
        launch.kind = PickerLaunch::Kind::cancel;
        break;
    case Action::none:
        launch.kind = PickerLaunch::Kind::stay;
        break;
    }
    return launch;
}

oa::ui::game_picker::Installs installs_present(
    bool totala_full,
    bool kingdoms_full,
    bool totala_demo,
    bool kingdoms_demo,
    bool phone,
    const std::filesystem::path& totala_folder,
    const std::filesystem::path& kingdoms_folder
) {
    oa::ui::game_picker::Installs installs;
    installs.totala_full = totala_full;
    installs.kingdoms_full = kingdoms_full;
    installs.totala_demo = totala_demo;
    installs.kingdoms_demo = kingdoms_demo;
    installs.phone = phone;
    if (!totala_folder.empty())
        installs.totala_folder = oa::platform::path_to_utf8(totala_folder);
    if (!kingdoms_folder.empty())
        installs.kingdoms_folder = oa::platform::path_to_utf8(kingdoms_folder);
    return installs;
}

void load_picker_art(
    oa::ui::game_picker::Screen& screen,
    const std::filesystem::path& totala_folder,
    const std::filesystem::path& totala_demo,
    const std::filesystem::path& kingdoms_folder,
    const std::filesystem::path& kingdoms_demo
) {
    auto ta_art = load_totala_art(totala_folder);
    if (!ta_art.valid())
        ta_art = load_totala_art(totala_demo);
    screen.cards[0].art = std::move(ta_art);

    auto tak_art = load_kingdoms_art(kingdoms_folder);
    if (!tak_art.valid())
        tak_art = load_kingdoms_art(kingdoms_demo);
    screen.cards[1].art = std::move(tak_art);
}

void note_the_picker(std::ostream& out, const oa::ui::game_picker::Screen& screen, bool quiet) {
    if (quiet)
        return;
    namespace picker = oa::ui::game_picker;
    out << screen.id << " neutral";
    for (int index = 0; index < screen.control_count; ++index) {
        const picker::Control& control = screen.controls[static_cast<std::size_t>(index)];
        out << ' ' << control.id << ' ' << control.width << 'x' << control.height;
        const std::string_view caption = picker::caption_english(control.caption);
        if (caption != "Play")
            out << ' ' << caption;
    }
    for (const picker::Card& card : screen.cards)
        out << ' ' << picker::state_english(card.presence);
    out << '\n';
}

void show_the_picker(const oa::ui::game_picker::Screen& screen, const oa::ui::kit::Canvas& canvas) {
    oa::ui::game_picker::draw(screen, canvas);
}

int picker_layout_point(float value, int points_span, int sdl_span) noexcept {
    if (sdl_span <= 0 || points_span <= 0)
        return static_cast<int>(std::lround(value));
    return static_cast<int>(
        std::lround(value * static_cast<float>(points_span) / static_cast<float>(sdl_span))
    );
}

oa::ui::kit::Viewport
picker_viewport(int32_t pixel_width, int32_t pixel_height, float density) noexcept {
    oa::ui::kit::Viewport viewport;
    viewport.width = pixel_width;
    viewport.height = pixel_height;
    viewport.density = density;
    return oa::ui::kit::layer_viewport(viewport, 0);
}

PickerChoice choice_from(const PickerLaunch& launch) {
    PickerChoice choice;
    choice.start.game = launch.game == PickerGame::kingdoms ? GameId::kingdoms : GameId::totala;
    choice.start.demo = launch.demo;
    choice.start.files = launch.kind == PickerLaunch::Kind::game_files;
    choice.start.installer = launch.kind == PickerLaunch::Kind::installer;
    if (launch.kind == PickerLaunch::Kind::stay)
        choice.kind = PickerChoice::Kind::stay;
    else if (launch.kind == PickerLaunch::Kind::cancel)
        choice.kind = PickerChoice::Kind::cancel;
    else
        choice.kind = PickerChoice::Kind::ready;
    return choice;
}

void take_the_choice(
    const ChosenStart& chosen, GameId& game, bool& demo, bool& files, bool& installer
) {
    game = chosen.game;
    demo = chosen.demo;
    files = chosen.files;
    installer = chosen.installer;
}

bool starts_as_demo(
    bool ask,
    bool picked_demo,
    GameId game,
    const std::filesystem::path& game_dir,
    const std::filesystem::path& ta_demo,
    bool last_ta_demo,
    bool last_tak_demo,
    bool forced,
    bool kingdoms_present
) {
    const bool ta_demo_selected = game_dir.empty() ? last_ta_demo : game_dir == ta_demo;
    const bool kingdoms_demo_selected =
        last_tak_demo || (forced && !game_dir.empty() && !kingdoms_present);
    return (ask && picked_demo) || (!ask && ((game == GameId::totala && ta_demo_selected) ||
                                             (game == GameId::kingdoms && kingdoms_demo_selected)));
}

bool use_playing_folder(bool kingdoms, bool switched, bool ask, bool demo, bool dir_empty) {
    return !kingdoms && !switched && (ask || demo) && (dir_empty || (ask && demo));
}

} // namespace oa::app
