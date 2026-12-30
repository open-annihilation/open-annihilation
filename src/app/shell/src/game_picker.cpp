// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Choose a game, with the pictures the game carries for it, and where that
// choice starts.
#include "oa/app/shell/game_picker.hpp"

#include "oa/app/shell/window_icon.hpp"
#include "oa/formats/jpeg.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/game_installs.hpp"
#include "oa/platform/preferences/identity.hpp"
#include "oa/ui/kit/canvas.hpp"
#include "oa/ui/kit/theme.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <ostream>
#include <span>
#include <string>
#include <string_view>
#include <utility>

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

/// Decodes one of the pictures the game carries into card art.
[[nodiscard]] oa::ui::game_picker::CardArt decode_menu(std::span<const uint8_t> jpeg) {
    const auto decoded = oa::formats::jpeg::decode(jpeg);
    // A refused file comes back with no components.
    if (decoded.picture.color_components != 3)
        return {};
    const auto& picture = decoded.picture;
    return rgba_from_rgb(picture.pixels, picture.width, picture.height, picture.bytes_per_row);
}

/// Decodes the app icon, whole, as the logo.
[[nodiscard]] oa::ui::game_picker::CardArt decode_logo() {
    WindowIcon icon;
    std::string error;
    if (!decode_window_icon(window_icon_png(), icon, error))
        return {};
    return {icon.width, icon.height, std::move(icon.pixels)};
}

} // namespace

oa::ui::game_picker::Screen
open_game_picker(const oa::ui::game_picker::Installs& installs, int width, int height) {
    oa::ui::game_picker::Screen screen = oa::ui::game_picker::open(installs, width, height);
    screen.cards[0].art = decode_menu(totala_menu_jpeg());
    screen.cards[1].art = decode_menu(kingdoms_menu_jpeg());
    screen.logo = decode_logo();
    return screen;
}

PickerLaunch launch_for(oa::ui::game_picker::Action action) {
    using oa::ui::game_picker::Action;
    PickerLaunch launch;
    switch (action) {
    case Action::play_totala:
        launch.kind = PickerLaunch::Kind::play;
        launch.game = GameId::totala;
        break;
    case Action::play_kingdoms:
        launch.kind = PickerLaunch::Kind::play;
        launch.game = GameId::kingdoms;
        break;
    case Action::play_totala_demo:
        launch.kind = PickerLaunch::Kind::play;
        launch.game = GameId::totala;
        launch.demo = true;
        break;
    case Action::play_kingdoms_demo:
        launch.kind = PickerLaunch::Kind::play;
        launch.game = GameId::kingdoms;
        launch.demo = true;
        break;
    case Action::locate_totala:
        launch.kind = PickerLaunch::Kind::game_files;
        launch.game = GameId::totala;
        break;
    case Action::locate_kingdoms:
        launch.kind = PickerLaunch::Kind::game_files;
        launch.game = GameId::kingdoms;
        break;
    case Action::installer_totala:
        launch.kind = PickerLaunch::Kind::installer;
        launch.game = GameId::totala;
        break;
    case Action::installer_kingdoms:
        launch.kind = PickerLaunch::Kind::installer;
        launch.game = GameId::kingdoms;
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

std::string picker_place(const std::filesystem::path& folder, const PickerPlaces& places) {
    namespace installs = oa::platform::game_installs;
    namespace fs = std::filesystem;
    if (!places.documents.empty()) {
        const oa::platform::ApplicationIdentity& program = oa::platform::application();
        const fs::path root = places.documents / program.user_folder;
        // path_under_home writes ~ for the folder it is given.
        if (installs::path_under_home(root, folder).starts_with('~')) {
            std::string words = "Documents › " + std::string(program.user_folder);
            const std::string tail = oa::platform::path_to_generic_utf8(
                folder.lexically_normal().lexically_relative(root.lexically_normal())
            );
            const auto slash = tail.find('/');
            const std::string first = slash == std::string::npos ? tail : tail.substr(0, slash);
            // A managed copy under Games keeps the short name. Kingdoms, and any
            // other folder beside it, names that folder.
            if (!first.empty() && first != "." && first != ".." &&
                first != program.managed_games_folder)
                words += " › " + first;
            return words;
        }
    }
    return installs::path_under_home(places.home, folder);
}

oa::ui::game_picker::Installs installs_present(
    std::span<const PickerInstall, platform::game_count> games,
    const PickerPlaces& places,
    bool phone
) {
    const PickerInstall& totala = games[static_cast<std::size_t>(GameId::totala)];
    const PickerInstall& kingdoms = games[static_cast<std::size_t>(GameId::kingdoms)];
    oa::ui::game_picker::Installs installs;
    installs.totala_full = !totala.full.empty();
    installs.kingdoms_full = !kingdoms.full.empty();
    installs.totala_demo = totala.demo;
    installs.kingdoms_demo = kingdoms.demo;
    installs.phone = phone;
    installs.totala_folder = picker_place(totala.full, places);
    installs.kingdoms_folder = picker_place(kingdoms.full, places);
    return installs;
}

void note_the_picker(std::ostream& out, const oa::ui::game_picker::Screen& screen, bool quiet) {
    if (quiet)
        return;
    namespace picker = oa::ui::game_picker;
    out << screen.id;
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

int picker_layout_point(
    float value, int sdl_span, int pixel_span, int32_t scale_percent, int origin
) noexcept {
    const float pixels = sdl_span > 0
                             ? value * static_cast<float>(pixel_span) / static_cast<float>(sdl_span)
                             : value;
    const float scale = static_cast<float>(std::max(scale_percent, int32_t{1})) / 100.0F;
    return static_cast<int>(std::lround(pixels / scale)) - origin;
}

PickerChoice choice_from(const PickerLaunch& launch) {
    PickerChoice choice;
    choice.start.game = launch.game;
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

bool use_playing_folder(bool kingdoms, bool switched, bool ask, bool demo, bool dir_empty) {
    return !kingdoms && !switched && (ask || demo) && (dir_empty || (ask && demo));
}

} // namespace oa::app
