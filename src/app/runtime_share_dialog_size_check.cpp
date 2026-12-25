// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// --check-share-dialog-size: SHARE.GUI opened over a skirmish in a 1024x768
// window, first as the game ships it, laid out for 640x480, then as a mod
// lays it out for 1024x768 (written under --mod-dir: the same dialog with
// its root at 400 across and 600 up from the bottom edge). The game's dialog
// is drawn at the interface's scale, placed from the 640x480 screen's edges.
// The mod's is drawn at its own size, its root placed from the window's
// edges, at (400, 168), whole on the screen; a press on its OK button lands
// on OK.
#include "oa/app/runtime.hpp"

#include "oa/data/defs/layout.hpp"
#include "oa/ui/display_layout.hpp"

#include <SDL3/SDL.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace oa::app {

namespace {

namespace fs = std::filesystem;

/// The window: a screen the mod's dialog is laid out for.
constexpr int kWindowWidth = 1024;
constexpr int kWindowHeight = 768;
/// Where the mod's layout puts the dialog's root: from the left edge, and
/// (negative) from the bottom edge.
constexpr int kModRootX = 400;
constexpr int kModRootY = -600;

[[noreturn]] void fail(const std::string& what) {
    throw std::runtime_error("share dialog size check: " + what);
}

void require(bool condition, const std::string& what) {
    if (!condition)
        fail(what);
}

/// Sets the value of the first `key=` line of a GUI file, the root's.
///
/// @param text the GUI file
/// @param key the key, such as "xpos"
/// @param value the value it is given
/// @return the file with the value set
std::string set_first_value(std::string text, std::string_view key, int value) {
    const std::string marker = std::string(key) + "=";
    std::size_t at = 0;
    for (;;) {
        at = text.find(marker, at);
        if (at == std::string::npos)
            fail("SHARE.GUI has no " + std::string(key));
        // A whole key: at the start of a line, after its indent.
        if (at == 0 || text[at - 1] == '\t' || text[at - 1] == ' ' || text[at - 1] == '\n')
            break;
        at += marker.size();
    }
    const auto start = at + marker.size();
    const auto end = text.find(';', start);
    if (end == std::string::npos)
        fail("SHARE.GUI's " + std::string(key) + " has no end");
    text.replace(start, end - start, std::to_string(value));
    return text;
}

/// Removes the GUI file the check wrote, and the folder it made, however the
/// check ends, so that the mod folder is left as it was found.
class WrittenGui {
  public:

    WrittenGui(fs::path file, bool made_folder)
        : file_(std::move(file)), made_folder_(made_folder) {}

    WrittenGui(const WrittenGui&) = delete;
    WrittenGui& operator=(const WrittenGui&) = delete;

    ~WrittenGui() {
        std::error_code ignored;
        fs::remove(file_, ignored);
        if (made_folder_ && fs::is_empty(file_.parent_path(), ignored))
            fs::remove(file_.parent_path(), ignored);
    }

  private:

    fs::path file_;
    bool made_folder_;
};

} // namespace

void Runtime::check_share_dialog_size() {
    if (sdl_.renderer == nullptr || sdl_.window == nullptr)
        fail("needs the SDL renderer");
    if (options_.mod_dir.empty())
        fail("needs --mod-dir");
    const fs::path gui_folder =
        options_.mod_dir / oa::data::defs::directory_name(oa::data::defs::DataDirectory::guis);
    const fs::path mod_gui = gui_folder / "SHARE.GUI";
    std::error_code io_error;
    require(!fs::exists(mod_gui, io_error), "needs a mod folder with no SHARE.GUI");

    if (!SDL_SetWindowSize(sdl_.window, kWindowWidth, kWindowHeight) ||
        !SDL_SyncWindow(sdl_.window))
        fail(std::string("SDL_SetWindowSize: ") + SDL_GetError());
    apply_output_mode();
    start_benchmark_skirmish();
    apply_output_mode();
    render_match_surface();
    require(
        match_layout_.width == kWindowWidth && match_layout_.height == kWindowHeight,
        "the match is drawn " + std::to_string(match_layout_.width) + "x" +
            std::to_string(match_layout_.height) + ", not 1024x768"
    );

    // The game's own dialog keeps the interface's scale and its place on the
    // 640x480 screen.
    require(load_team_panel("SHARE.GUI", true), "the game's SHARE.GUI did not open");
    {
        const auto& root = match_hud_->layout.gadgets.front().common;
        require(!placed_panel_area(), "the game's SHARE.GUI is drawn at its own size");
        require(
            root.x >= 0 && root.y >= 0 &&
                root.x + root.width <= oa::ui::display_layout::kSourceWidth &&
                root.y + root.height <= oa::ui::display_layout::kSourceHeight,
            "the game's SHARE.GUI is not on the 640x480 screen"
        );
    }
    resume_match_pause();

    // The mod's dialog, laid out for 1024x768.
    const auto shipped = assets_.read(oa::data::defs::gui_path("SHARE.GUI")).bytes;
    std::string text(reinterpret_cast<const char*>(shipped.data()), shipped.size());
    text = set_first_value(std::move(text), "xpos", kModRootX);
    text = set_first_value(std::move(text), "ypos", kModRootY);
    const bool made_folder = !fs::exists(gui_folder, io_error);
    fs::create_directories(gui_folder, io_error);
    require(!io_error, "cannot make the mod folder's GUI folder");
    const WrittenGui cleanup(mod_gui, made_folder);
    {
        std::ofstream out(mod_gui, std::ios::binary | std::ios::trunc);
        out.write(text.data(), static_cast<std::streamsize>(text.size()));
        require(static_cast<bool>(out), "cannot write the mod's SHARE.GUI");
    }
    assets_.mark_loose_shadows();

    require(load_team_panel("SHARE.GUI", true), "the mod's SHARE.GUI did not open");
    const auto& root = match_hud_->layout.gadgets.front().common;
    const auto area = placed_panel_area();
    require(area.has_value(), "the mod's SHARE.GUI is drawn at the interface's scale");
    const int expected_x = kModRootX;
    const int expected_y = kWindowHeight + kModRootY;
    require(
        area->x == expected_x && area->y == expected_y && area->width == root.width &&
            area->height == root.height,
        "the mod's SHARE.GUI is drawn at " + std::to_string(area->x) + "," +
            std::to_string(area->y) + " " + std::to_string(area->width) + "x" +
            std::to_string(area->height) + ", not at " + std::to_string(expected_x) + "," +
            std::to_string(expected_y) + " at its own size " + std::to_string(root.width) + "x" +
            std::to_string(root.height)
    );

    // A press on the middle of OK lands on OK.
    const oa::ui::gui_layout::CommonFields* ok = nullptr;
    for (const auto& gadget : match_hud_->layout.gadgets)
        if (gadget.common.name == "OK")
            ok = &gadget.common;
    require(ok != nullptr, "SHARE.GUI has no OK");
    const int press_x = area->x + (ok->x - root.x) + ok->width / 2;
    const int press_y = area->y + (ok->y - root.y) + ok->height / 2;
    const auto pressed = hud_source_point(static_cast<float>(press_x), static_cast<float>(press_y));
    require(
        pressed.x >= ok->x && pressed.x < ok->x + ok->width && pressed.y >= ok->y &&
            pressed.y < ok->y + ok->height,
        "a press at " + std::to_string(press_x) + "," + std::to_string(press_y) +
            " does not land on OK"
    );

    // The match's frame shows the dialog's own pixels there, one to one.
    renderer::Surface frame;
    render_match_surface();
    compose_match_frame(frame);
    require(
        frame.width == static_cast<uint32_t>(kWindowWidth) &&
            frame.height == static_cast<uint32_t>(kWindowHeight),
        "the match's frame is " + std::to_string(frame.width) + "x" + std::to_string(frame.height) +
            ", not 1024x768"
    );
    const auto& dialog = match_dialog_pixels_;
    require(
        dialog.width == static_cast<uint32_t>(root.width) &&
            dialog.height == static_cast<uint32_t>(root.height),
        "the dialog's pixels are not its own size"
    );
    std::size_t same = 0;
    for (int row = 0; row < root.height; ++row)
        for (int column = 0; column < root.width; ++column) {
            const auto from =
                (static_cast<std::size_t>(row) * dialog.width + static_cast<std::size_t>(column)) *
                3U;
            const auto to = (static_cast<std::size_t>(area->y + row) * frame.width +
                             static_cast<std::size_t>(area->x + column)) *
                            3U;
            if (frame.rgb[to] == dialog.rgb[from] && frame.rgb[to + 1] == dialog.rgb[from + 1] &&
                frame.rgb[to + 2] == dialog.rgb[from + 2])
                ++same;
        }
    const auto pixels =
        static_cast<std::size_t>(root.width) * static_cast<std::size_t>(root.height);
    if (!options_.snapshot.empty())
        write_ppm(options_.snapshot, frame);
    require(
        same == pixels,
        std::to_string(pixels - same) + " of the dialog's " + std::to_string(pixels) +
            " pixels differ on the frame"
    );
    std::cout << "share dialog size check: the game's dialog at the interface's scale; the "
                 "mod's at its own size "
              << root.width << "x" << root.height << " at " << area->x << "," << area->y
              << ", OK under a press at " << press_x << "," << press_y << '\n';
    resume_match_pause();
}

} // namespace oa::app
