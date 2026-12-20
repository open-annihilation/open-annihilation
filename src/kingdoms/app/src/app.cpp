// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms behind the shell's game hooks. The start refuses an option it
// cannot honour, mounts the archives, opens the main menu, draws its
// background picture, its controls and the pointer's cursor into the 16-bit
// frame and presents that frame in a window through the shell's renderer
// host, frame after frame, until the window closes, Exit is clicked or the
// frames asked for are drawn; without a window it draws one frame, or the
// frames asked for. The pointer and keys reach the menu from the window, or
// from the file --input-events names. It says what it cannot do yet.

#include "oa/kingdoms/app/start.hpp"
#include "oa/kingdoms/present/terrain_cache.hpp"
#include "oa/kingdoms/ui/screens_hud.hpp"
#include "oa/kingdoms/ui/touch.hpp"

#include "oa/app/brain_match.hpp"
#include "oa/app/mod_profile.hpp"
#include "oa/kingdoms/data/mods/archive_mount.hpp"
#include "oa/kingdoms/data/mods.hpp"
#include "oa/ui/settings/settings.hpp"
#include "oa/data/limits.hpp"
#include "oa/data/mod_profile.hpp"
#include "oa/data/mod_profile/games.hpp"
#include "oa/data/mutator_library/library.hpp"
#include "oa/data/mutators/pipeline.hpp"
#include "oa/formats/oamut/manifest.hpp"
#include "oa/formats/flash3/atlas.hpp"
#include "oa/formats/tnt.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/machine.hpp"
#include "oa/app/shell/platform_hooks.hpp"

#include "campaign.hpp"
#include "cinema.hpp"
#include "game_sound.hpp"
#include "input_script.hpp"
#include "lan.hpp"
#include "match_end.hpp"
#include "match_state.hpp"
#include "menu_controls.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "menu_panels.hpp"
#include "run_frames.hpp"
#include "runtime.hpp"
#include "skirmish.hpp"
#include "terrain.hpp"
#include "oa/kingdoms/present/live/battle_camera.hpp"
#include "window.hpp"

#include "oa/app/shell/game_hooks.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/base/sha256.hpp"
#include "oa/boneyards/controls.hpp"
#include "oa/formats/fnt.hpp"
#include "oa/formats/gaf.hpp"
#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/formats/tsf.hpp"
#include "oa/kingdoms/ui/text/fonts.hpp"
#include "oa/present/drawing/copy.hpp"
#include "oa/kingdoms/app/extension.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/kingdoms/present/blit.hpp"
#include "oa/kingdoms/data/defs_sides.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/screens_skirmish.hpp"
#include "oa/kingdoms/ui/screens_skirmish/dialogs.hpp"
#include "oa/kingdoms/ui/screens_skirmish/room.hpp"
#include "oa/kingdoms/present/output.hpp"
#include "oa/kingdoms/present/palette.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/settings/settings.hpp"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/kingdoms/ui/screens_dialogs.hpp"
#include "oa/kingdoms/ui/shell.hpp"
#include "oa/kingdoms/media/video/player.hpp"
#include "oa/kingdoms/ui/language.hpp"
#include "oa/data/languages/language_pack.hpp"
#include "oa/kingdoms/ui/screens_ingame_menus.hpp"
#include "oa/kingdoms/session/demo.hpp"
#include "oa/kingdoms/session/recorder.hpp"
#include "oa/kingdoms/session/recording.hpp"
#include "oa/kingdoms/ui/multiplayer.hpp"
#include "oa/netgame/recorder_commands.hpp"
#include "oa/kingdoms/ui/screens_multiplayer.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/app/shell/user_folder.hpp"
#include "oa/kingdoms/ui/screens_campaign.hpp"
#include "oa/kingdoms/ui/screens_options.hpp"
#include "oa/kingdoms/ui/ingame_menus/settings_rows.hpp"
#include "oa/kingdoms/ui/screens_loadsave/save_chooser.hpp"
#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/kingdoms/ui/gui/list_edit.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/hud/desktop.hpp"
#include "oa/platform/files.hpp"
#include "oa/kingdoms/platform/options.hpp"
#include "oa/platform/preferences/identity.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/engine_settings/escape.hpp"
#include "oa/platform/system.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>

#include <algorithm>
#include <array>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <optional>
#include <sstream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::kingdoms::app {

/// The setup or book under the match, and the last battle frame under F2.
struct PausedBattle {
    std::shared_ptr<MenuInput> menu;
    oa::formats::gui::Widget panel;
    std::unique_ptr<Campaign> story;
    present::surface::Frame background;
    bool room, setup;

    explicit PausedBattle(Runtime& runtime)
        : menu(std::move(runtime.menu)), panel(std::move(runtime.panel_root)),
          story(std::move(runtime.story)), background(*runtime.frame), room(runtime.in_room),
          setup(runtime.in_setup) {
        runtime.showing_battle = false;
    }

    void restore(Runtime& runtime) {
        runtime.menu = std::move(menu);
        runtime.panel_root = std::move(panel);
        runtime.story = std::move(story);
        runtime.in_room = room;
        runtime.in_multiplayer = room;
        runtime.in_setup = setup;
        runtime.showing_battle = true;
        // The options dialog may have changed show blood while the match was paused.
        if (runtime.battle)
            set_battle_blood(
                *runtime.battle, oa::kingdoms::ui::screens_options::show_blood(runtime.options)
            );
    }
};

namespace {

namespace multiplayer = oa::kingdoms::ui::screens_multiplayer;
namespace campaign = oa::kingdoms::ui::screens_campaign;
namespace gaf = oa::formats::gaf;
namespace fnt = oa::formats::fnt;
namespace fonts = oa::kingdoms::ui::text::fonts;
using campaign::Screen;
using ui::screens_loadsave::Chooser;
using ui::screens_loadsave::SaveMode;
using ui::screens_loadsave::SaveRequest;
using ui::screens_loadsave::SaveSession;
namespace settings = oa::ui::settings;

/// Converts the install's Atlas and opens it, or says why it cannot.
///
/// @param runtime the running session; its install is only read
void open_darien_atlas(Runtime& runtime) {
    const auto request = settings::current_request();
    // The application's data folder, not the Open Annihilation folder. That
    // folder is Total Annihilation's files, and Kingdoms' copy is inside it.
    const auto destination =
        oa::formats::atlas::pages_folder(oa::platform::preferences::data_directory());
    const oa::formats::atlas::Prepared prepared =
        oa::formats::atlas::prepare(runtime.folder / "atlas", destination);
    if (!prepared.ok) {
        runtime.overlay.notice(
            "oa_box_atlas",
            "Atlas of Darien",
            prepared.problem.empty() ? "The Atlas could not be prepared." : prepared.problem
        );
        return;
    }
    const auto kind =
        oa::formats::atlas::open_kind(request.phone, oa::platform::running_in_steam_game_mode());
    const std::string folder = oa::platform::path_to_utf8(destination);
    if (kind == oa::formats::atlas::OpenKind::game_mode_notice) {
        runtime.overlay.notice(
            "oa_box_atlas",
            "Atlas of Darien",
            "Steam's Game Mode has no browser for these pages. They are in " + folder + "."
        );
        return;
    }
    if (kind == oa::formats::atlas::OpenKind::web_view) {
        const oa::app::PlatformHooks& hooks = oa::app::platform_hooks();
        std::string why;
        const std::string index = oa::platform::path_to_utf8(prepared.index);
        if (hooks.show_html_page != nullptr &&
            hooks.show_html_page(hooks.context, index.c_str(), &why))
            return;
        runtime.overlay.notice(
            "oa_box_atlas",
            "Atlas of Darien",
            why.empty() ? "The Atlas pages are in " + folder + "." : why
        );
        return;
    }
    if (runtime.window != nullptr)
        runtime.window->show_folder(prepared.index, runtime.opener);
}
namespace setup = oa::kingdoms::ui::screens_skirmish;
namespace menus = oa::kingdoms::ui::screens_ingame_menus;
namespace battle_screens = oa::kingdoms::ui::screens_hud;
using menus::Destination;
namespace options = oa::kingdoms::ui::screens_options;
namespace prefs = oa::platform::preferences;
namespace output = oa::kingdoms::present::output;
using oa::kingdoms::present::surface::Frame;

/// The folder the main menu's picture list is read from.
constexpr std::string_view kPictureFolder = "anims/";

/// The longest wait for the window's events between two frames, in
/// milliseconds: about sixty frames a second.
constexpr uint32_t kFrameWaitMs = 16;

/// The fixed two-seat skirmish uses the same map for display and for Play.
constexpr const char* kSkirmishMap = "Abnar's Terrace";

/// The installed solo battle menu opened from Play the Machine.
constexpr const char* kSkirmishScreen = "battlemenusingle";

void fail(Runtime& runtime, std::string problem) {
    runtime.problem = std::move(problem);
}

/// Draws one layer's picture into the frame with its first pixel at (x, y).
bool draw_layer(
    Runtime& runtime,
    const oa::formats::tsf::Layer& layer,
    std::string_view list,
    int32_t x,
    int32_t y
) {
    const std::string file =
        std::string(list.substr(0, list.find_last_of("/\\") + 1)) + layer.filename;
    if (layer.anchor_x != 0 || layer.anchor_y != 0) {
        fail(runtime, "The picture " + file + " is placed by an anchor, which is not implemented.");
        return false;
    }
    if (auto problem = draw_jpeg(*runtime.store, file, *runtime.frame, x, y); !problem.empty()) {
        fail(runtime, std::move(problem));
        return false;
    }
    runtime.background = file;
    return true;
}

/// Draws the picture the screen's first control names for the state it
/// opens in: one frame of a sequence in a picture list, each of its layers.
bool draw_background(Runtime& runtime, const oa::formats::gui::Widget& root) {
    if (root.state < 0 || static_cast<std::size_t>(root.state) >= root.frames.size()) {
        fail(runtime, "The main menu names no background picture.");
        return false;
    }
    const oa::formats::gui::Frame& named = root.frames[static_cast<std::size_t>(root.state)];
    const std::string list = std::string(kPictureFolder) + named.gaf.text;
    const auto text = runtime.store->read_if_present(list);
    if (!text) {
        fail(runtime, "The picture list " + list + " is not in this installation.");
        return false;
    }
    const auto parsed = oa::formats::tsf::parse(
        std::string_view(reinterpret_cast<const char*>(text->bytes.data()), text->bytes.size())
    );
    if (!parsed.ok()) {
        fail(runtime, "The picture list " + list + " could not be read.");
        return false;
    }
    const auto sequence = std::find_if(
        parsed.sequences.begin(),
        parsed.sequences.end(),
        [&](const oa::formats::tsf::Sequence& each) {
            return same_name(each.name, named.sequence.text);
        }
    );
    if (sequence == parsed.sequences.end() || named.frame < 0 ||
        static_cast<std::size_t>(named.frame) >= sequence->frames.size() ||
        sequence->frames[static_cast<std::size_t>(named.frame)].layers.empty()) {
        fail(runtime, "The picture list " + list + " does not hold the main menu's picture.");
        return false;
    }
    for (const auto& layer : sequence->frames[static_cast<std::size_t>(named.frame)].layers)
        if (!draw_layer(runtime, layer, list, root.x, root.y))
            return false;
    return true;
}

/// Composes a kit pixel into the game's 1-5-5-5 frame.
void draw_pixel(void* context, int x, int y, uint8_t r, uint8_t g, uint8_t b) {
    auto& frame = *static_cast<Frame*>(context);
    if (x >= 0 && x < frame.width() && y >= 0 && y < frame.height())
        frame.pixels()[static_cast<std::ptrdiff_t>(y) * frame.stride() + x] =
            present::palette::pack_opaque(r, g, b);
}

/// The setup dialog and its caller each occupy the whole menu canvas.
bool setup_visible(const Runtime& runtime) {
    return runtime.skirmish || runtime.caller;
}

/// Report and announce only the buttons that the main menu can display.
bool main_buttons_visible(const Runtime& runtime) {
    return runtime.main_menu_visible() && !setup_visible(runtime);
}

/// Tints the selected game behind the two captions, within the visible rows.
void draw_game_selection(Frame& frame, const formats::gui::Widget& box) {
    if (box.children.empty() || box.selection < box.first_row || box.selection > box.last_row)
        return;
    const int height = box.children.front().height;
    const int top = box.y + (box.selection - box.first_row) * height;
    if (top < box.y || top + height > box.y + box.height)
        return;
    // Older lists use the selection brush from gui_list_box_stream_read.
    constexpr int defaults[] = {158, 110, 45, 75};
    const auto* colour = box.selected_colour.kind == 3 ? box.selected_colour.component : defaults;
    const int32_t mark[]{colour[0], colour[1], colour[2], colour[3]};
    fill_rectangle(frame, box.x, top, box.width, height, mark);
}

/// Paints the playback menu's settings mark over the composed battle.
void paint_playback_marks(Frame& frame) {
    for (const auto& mark : battle_screens::replay_marks()) {
        const int left = std::max(0, mark.x);
        const int top = std::max(0, mark.y);
        const int right = std::min(frame.width(), mark.x + mark.width);
        const int bottom = std::min(frame.height(), mark.y + mark.height);
        const uint16_t colour = present::palette::pack_opaque(mark.red, mark.green, mark.blue);
        for (int y = top; y < bottom; ++y) {
            auto* row = frame.pixels() + static_cast<std::ptrdiff_t>(y) * frame.stride();
            for (int x = left; x < right; ++x) {
                const bool edge = x == mark.x || y == mark.y || x == mark.x + mark.width - 1 ||
                                  y == mark.y + mark.height - 1;
                if (mark.filled || edge)
                    row[x] = colour;
            }
        }
    }
}

/// Centres and dims the current frame beneath a shell dialog.
void draw_overlay(const settings::Overlay& overlay, Frame& frame) {
    if (overlay.modal()) {
        const auto size = overlay.viewport();
        if (frame.width() != size.x || frame.height() != size.y) {
            Frame behind(size.x, size.y);
            const int width = std::min(size.x, size.y * frame.width() / frame.height());
            const int height = width * frame.height() / frame.width();
            const int left = (size.x - width) / 2;
            const int top = (size.y - height) / 2;
            for (int y = 0; y < height; ++y) {
                const auto* row = frame.pixels() + (y * frame.height() / height) * frame.stride();
                auto* dest = behind.pixels() + (y + top) * behind.stride() + left;
                for (int x = 0; x < width; ++x)
                    dest[x] = row[x * frame.width() / width];
            }
            frame = std::move(behind);
        }
        dim_frame(frame);
    }
    overlay.draw(&frame, draw_pixel);
}

/// Draw the same dialog over either a battle frame or the pause menu preview.
bool draw_chooser(Runtime& runtime, Frame& frame) {
    if (runtime.chooser) {
        auto panel = runtime.chooser->panel();
        auto error = draw_panel(*runtime.store, panel, frame, runtime.pictures);
        if (!error.empty()) {
            fail(runtime, std::move(error));
            return false;
        }
        auto radar = runtime.chooser->radar();
        const auto stride = runtime.chooser->radar_width();
        for (const auto& item : panel.children) {
            const bool map = item.name.text == "RadarView" && !radar.empty();
            if (!map && !(item.name.text == "FileName" && item.active))
                continue;
            for (int y = 0; y < item.height; ++y) {
                for (int x = 0; x < item.width; ++x) {
                    const int px = x + item.x, py = y + item.y;
                    if (px < 0 || px >= frame.width() || py < 0 || py >= frame.height())
                        continue;
                    auto& dest =
                        frame.pixels()[static_cast<std::ptrdiff_t>(py) * frame.stride() + px];
                    if (map) {
                        const auto pitch = static_cast<size_t>(stride);
                        const auto row = static_cast<size_t>(y) * (radar.size() / pitch) /
                                         static_cast<size_t>(item.height);
                        dest = radar
                            [row * pitch +
                             static_cast<size_t>(x) * pitch / static_cast<size_t>(item.width)];
                    } else {
                        const auto colour = present::palette::pack_opaque(190, 175, 90);
                        dest = static_cast<uint16_t>(
                            ((dest >> 1) & 0x3def) + ((colour >> 1) & 0x3def)
                        );
                    }
                }
            }
        }
        auto controls =
            draw_controls(*runtime.store, panel, frame, runtime.pictures, runtime.version);
        if (!controls.problem.empty()) {
            fail(runtime, std::move(controls.problem));
            return false;
        }
    }
    return true;
}

/// Paints the selected row behind its caption, across the list's template width.
void highlight_row(Frame& frame, int32_t x_start, int32_t width, const campaign::Widget& field) {
    const int left = std::max(0, x_start);
    const int right = std::min(frame.width(), x_start + width);
    const int bottom = std::min(frame.height(), field.y + field.height);
    // Both focus states use the list's gold brush.
    constexpr int red = 190, green = 175, blue = 90, opacity = 100;
    const auto blend = [](int background, int foreground) {
        constexpr int alpha = opacity >> 3;
        return (((background & 31) * (32 - alpha)) + ((foreground >> 3) * alpha)) >> 5;
    };
    for (int y = std::max(field.y, 0); y < bottom; ++y)
        for (int x = left; x < right; ++x) {
            auto& pixel = frame.pixels()[y * frame.stride() + x];
            pixel = static_cast<uint16_t>(
                (blend(pixel >> 10, red) << 10) | (blend(pixel >> 5, green) << 5) |
                blend(pixel, blue)
            );
        }
}

/// Put each slider behind the buttons and captions that overlap it.
void draw_choice_lists(campaign::Widget& shown, Frame& frame, campaign::Widget& tracks) {
    using Kind = oa::formats::gui::Kind;
    for (auto& item : shown.children) {
        if (item.kind != Kind::list_box)
            continue;
        append_list_bar(item, tracks.children, nullptr);
        for (const auto& group : item.children) {
            if (group.kind != Kind::group_box || group.height <= 0)
                continue;
            if (item.selection < item.first_row || item.selection > item.last_row)
                continue;
            auto row = group;
            row.y += (item.selection - item.first_row) * group.height;
            highlight_row(frame, item.x, group.width, row);
        }
        item.children.clear();
    }
}

/// Draws the selected chapter or dialog using the same pictures and fonts as the menu.
bool compose_adventure(Runtime& runtime) {
    const auto& adventure = runtime.story->journal;
    if (adventure.screen == Screen::loading && runtime.story->loading_picture) {
        runtime.composed = *runtime.story->loading_picture;
        return true;
    }
    const auto& battle = runtime.story->battle_picture;
    runtime.composed = runtime.battle_briefing && battle ? *battle : *runtime.background_frame;
    auto& frame = *runtime.composed;
    if (adventure.screen == Screen::movie) {
        const auto& picture = adventure.picture();
        std::fill_n(frame.pixels(), frame.stride() * frame.height(), 0);
        const int left = (frame.width() - static_cast<int>(picture.width)) / 2;
        const int top = (frame.height() - static_cast<int>(picture.height)) / 2;
        for (uint32_t y = 0; y < picture.height; ++y) {
            const auto* pixel = picture.pixels.data() + picture.stride * y;
            for (uint32_t x = 0; x < picture.width; ++x, pixel += 4)
                draw_pixel(
                    &frame,
                    left + static_cast<int>(x),
                    top + static_cast<int>(y),
                    pixel[2],
                    pixel[1],
                    pixel[0]
                );
        }
        return true;
    }
    auto draw = [&](const auto& root, bool background, MenuInput* menu = nullptr) {
        if (background)
            runtime.problem = draw_panel(*runtime.store, root, frame, runtime.pictures);
        if (runtime.problem.empty())
            runtime.problem =
                draw_controls(*runtime.store, root, frame, runtime.pictures, {}, menu).problem;
        return runtime.problem.empty();
    };
    if (adventure.screen == Screen::choice) {
        auto book = adventure.book;
        std::erase_if(book.children, [](const auto& child) { return !child.enabled; });
        for (auto& field : book.children)
            if (same_name(field.name.text, "HelpText"))
                caption(field, "");
        if (!draw(book, true))
            return false;
        dim_frame(frame);
    } else if (adventure.screen == Screen::saves && !draw(adventure.book, true))
        return false;
    auto shown = runtime.panel_root;
    for (size_t index = 0; index < shown.children.size(); ++index) {
        auto& item = shown.children[index];
        item.state = runtime.menu->state(index);
        if (item.name.text == "HelpText" && item.state >= 0 &&
            static_cast<size_t>(item.state) < item.texts.size()) {
            auto help = runtime.menu->help_text();
            if (adventure.screen == Screen::choice) {
                const int x = runtime.menu->pointer_x(), y = runtime.menu->pointer_y();
                for (const auto& row : shown.children)
                    if (row.name.text == "IronPlague" && !row.enabled && x >= row.x && y >= row.y &&
                        int64_t(x) - row.x < row.width && int64_t(y) - row.y < row.height)
                        help = row.help.text.text;
                if (!adventure.choice.confirmation.empty())
                    help = adventure.choice.confirmation;
            }
            if (adventure.screen == Screen::book && !runtime.story->notice.empty())
                help = runtime.story->notice;
            set_hover_text(item.texts[static_cast<size_t>(item.state)], help);
        }
    }
    if (adventure.screen == Screen::choice) {
        runtime.problem = draw_panel(*runtime.store, shown, frame, runtime.pictures);
        if (!runtime.problem.empty())
            return false;
        campaign::Widget tracks;
        draw_choice_lists(shown, frame, tracks);
        if (!draw(tracks, false))
            return false;
    }
    const bool panel = adventure.screen != Screen::briefing && adventure.screen != Screen::choice;
    if (!draw(shown, panel, runtime.menu.get()))
        return false;
    // Keep each slider, template and visible row under the list that owns it.
    auto children = [&](auto&& visit, const campaign::Widget& parent) -> bool {
        for (const auto& item : parent.children) {
            if (item.children.empty() || !item.enabled || item.close_byte)
                continue;
            if (!draw(item, false) || !visit(visit, item))
                return false;
        }
        return true;
    };
    if (!children(children, shown))
        return false;
    for (const auto& item : shown.children) {
        if (item.name.text != "IronPlague" || item.enabled)
            continue;
        const auto right = std::min<int64_t>(frame.width(), int64_t(item.x) + item.width);
        const auto bottom = std::min<int64_t>(frame.height(), int64_t(item.y) + item.height);
        for (int y = std::max(0, item.y); y < bottom; ++y) {
            for (int x = std::max(0, item.x); x < right; ++x) {
                auto& pixel = frame.pixels()[y * frame.stride() + x];
                const auto grey = static_cast<uint8_t>(
                    ((pixel & 31) + ((pixel >> 5) & 31) + ((pixel >> 10) & 31)) * 2
                );
                pixel = present::palette::pack_opaque(grey, grey, grey);
            }
        }
    }
    if (runtime.story->reading) {
        auto& briefing = runtime.story->briefing;
        const auto bottom = (frame.height() + briefing.height) / 2;
        for (int y = 0; y < std::min(frame.height(), bottom); ++y)
            for (int x = 0; x < frame.width(); ++x) {
                auto& pixel = frame.pixels()[y * frame.stride() + x];
                pixel = static_cast<uint16_t>((pixel >> 2) & 0x1ce7);
            }
        auto overlay = draw_controls(*runtime.store, briefing, frame, runtime.pictures);
        if (!overlay.problem.empty()) {
            fail(runtime, std::move(overlay.problem));
            return false;
        }
    }
    return true;
}

/// Drains a sample to grey. Diplomacy's disabled frame is the same gold eagle
/// as its enabled frame, so it is drawn grey beside Control's grey crown.
uint16_t grey_sample(uint16_t pixel) {
    if (pixel == present::palette::transparent_sample)
        return pixel;
    const auto channel = [](uint16_t sample, int shift) {
        const int five = (sample >> shift) & 31;
        return (five << 3) | (five >> 2);
    };
    const int red = channel(pixel, 10);
    const int green = channel(pixel, 5);
    const int blue = channel(pixel, 0);
    const int luma = (red * 30 + green * 59 + blue * 11) / 100 * 2 / 3;
    const auto grey = static_cast<uint8_t>(std::clamp(luma, 0, 255));
    return present::palette::pack_opaque(grey, grey, grey);
}

/// Draws Diplomacy's disabled frame in grey. Control already has a grey crown.
bool grey_diplomacy(Runtime& runtime, const oa::formats::gui::Widget& shown) {
    const auto diplomacy = std::ranges::find_if(shown.children, [](const auto& child) {
        return same_name(child.name.text, "Diplomacy");
    });
    if (diplomacy == shown.children.end() || diplomacy->state != 0 || diplomacy->frames.empty() ||
        static_cast<std::size_t>(diplomacy->state) >= diplomacy->frames.size())
        return true;
    const auto& named = diplomacy->frames[static_cast<std::size_t>(diplomacy->state)];
    const std::string file = std::string(kPictureFolder) + named.gaf.text;
    const auto bytes = runtime.store->read_if_present(file);
    if (!bytes) {
        fail(runtime, "The picture " + file + " is not in this installation.");
        return false;
    }
    auto parsed = gaf::parse(
        bytes->bytes, gaf::PixelData::decoded, static_cast<uint16_t>(65535), gaf::Game::kingdoms
    );
    if (!parsed.ok()) {
        fail(runtime, "The picture " + file + " could not be read.");
        return false;
    }
    const auto& archive = *parsed.archive;
    const auto sequence = std::ranges::find_if(archive.sequences, [&](const auto& each) {
        return same_name(each.name, named.sequence.text);
    });
    const gaf::Frame* chosen =
        sequence == archive.sequences.end() ? nullptr : gaf::frame_at(&*sequence, named.frame);
    if (chosen == nullptr) {
        fail(runtime, "The picture " + file + " has no disabled diplomacy frame.");
        return false;
    }
    const auto rendered = gaf::render_normal(*chosen);
    if (!rendered.ok()) {
        fail(runtime, "The picture " + file + " could not be drawn.");
        return false;
    }
    const auto colours = fnt::picture_palette(*runtime.store, file);
    if (!colours) {
        fail(runtime, "The picture " + file + " has no colours in this installation.");
        return false;
    }
    const auto& drawn = *rendered.frame;
    std::vector<uint8_t> indices(drawn.pixels.begin(), drawn.pixels.end());
    present::palette::IndexedPicture source{};
    source.width = drawn.width;
    source.height = drawn.height;
    source.key = drawn.transparency_index;
    source.indices = indices.data();
    source.bytes = static_cast<int32_t>(indices.size());
    Frame picture(drawn.width, drawn.height);
    present::palette::expand_interface(source, *colours, picture, 0, 0, nullptr);
    // The corners outside the medallion are the parchment. Greying them paints
    // a square the other buttons do not have.
    const int centre_x = drawn.width / 2;
    const int centre_y = drawn.height / 2;
    const int radius = std::min(drawn.width, drawn.height) / 2;
    const int limit = radius * radius;
    const int stride = picture.stride();
    auto* samples = picture.pixels();
    for (int y = 0; y < drawn.height; ++y) {
        for (int x = 0; x < drawn.width; ++x) {
            const int dx = x - centre_x;
            const int dy = y - centre_y;
            if (dx * dx + dy * dy > limit)
                continue;
            auto& pixel = samples[y * stride + x];
            pixel = grey_sample(pixel);
        }
    }
    oa::present::drawing::copy_surface_keyed(
        output::FrameAccess{},
        *runtime.composed,
        picture,
        diplomacy->x - drawn.origin_x,
        diplomacy->y - drawn.origin_y,
        present::palette::transparent_sample
    );
    return true;
}

/// Draws "OA" after the settings mark. The mark is painted over the menu, so
/// a caption drawn with the buttons would sit under the fill.
bool paint_playback_caption(Runtime& runtime) {
    const auto marks = battle_screens::replay_marks();
    if (marks.empty() || !runtime.composed)
        return true;
    const auto& spot = marks.front();
    // kingdoms/flow/design/design.json places the caption five rows down.
    constexpr int32_t text_row = 5;
    constexpr int design_red = 214;
    constexpr int design_green = 172;
    constexpr int design_blue = 66;
    Frame& frame = *runtime.composed;
    const int count = frame.pixel_count();
    const std::vector<uint16_t> before(frame.pixels(), frame.pixels() + count);
    const int32_t slot = runtime.pictures.load_face(*runtime.store, frame, "lombardic (cd).gaf");
    if (slot < 0) {
        fail(runtime, "The playback menu has no caption font.");
        return false;
    }
    int32_t run = 0;
    int32_t pitch = 0;
    fonts::gui_measure_font_text(
        runtime.pictures.font_handler(), runtime.pictures.font_store(), run, pitch, slot, "OA"
    );
    // Both letters are wider than the square. Centre them on it and keep the
    // pair: a box exactly as wide as the pair drops the last letter.
    const int32_t span = run > 0 ? run + 1 : spot.width;
    const int32_t left = spot.x + spot.width / 2 - run / 2;
    const int32_t height =
        pitch > 0 ? pitch : fonts::font_height(runtime.pictures.font_handler(), slot);
    const auto problem = runtime.pictures.draw_caption(
        *runtime.store,
        frame,
        slot,
        left,
        spot.y + text_row,
        span,
        height > 0 ? height : spot.height,
        "OA"
    );
    if (!problem.empty()) {
        fail(runtime, problem);
        return false;
    }
    auto* pixels = frame.pixels();
    const auto channel = [](uint16_t sample, int shift) {
        const int five = (sample >> shift) & 31;
        return (five << 3) | (five >> 2);
    };
    int brightest = 1;
    for (int index = 0; index < count; ++index) {
        if (pixels[index] == before[static_cast<size_t>(index)])
            continue;
        const int red = channel(pixels[index], 10);
        const int green = channel(pixels[index], 5);
        const int blue = channel(pixels[index], 0);
        brightest = std::max(brightest, (red * 30 + green * 59 + blue * 11) / 100);
    }
    for (int index = 0; index < count; ++index) {
        if (pixels[index] == before[static_cast<size_t>(index)])
            continue;
        const int red = channel(pixels[index], 10);
        const int green = channel(pixels[index], 5);
        const int blue = channel(pixels[index], 0);
        const int luma = (red * 30 + green * 59 + blue * 11) / 100;
        const auto ink = [&](int design) {
            return static_cast<uint8_t>(std::clamp(design * luma / brightest, 0, 255));
        };
        pixels[index] =
            present::palette::pack_opaque(ink(design_red), ink(design_green), ink(design_blue));
    }
    return true;
}

/// Draws the menu as it is now into `composed`: the background, then the
/// controls in the states the pointer left them in, the help line showing
/// its text.
bool compose_menu(Runtime& runtime) {
    // A message box keeps the previous picture. A setup dialog uses the same
    // slot for the room under it, and that room is drawn below.
    if (runtime.requester && runtime.behind_dialog) {
        oa::formats::gui::Widget shown = runtime.message_box.root;
        for (std::size_t index = 0; index < shown.children.size(); ++index)
            shown.children[index].state = runtime.menu->state(index);
        runtime.menu->apply_help(shown, runtime.menu->help_text());
        runtime.composed = *runtime.behind_dialog;
        // The box's half-black brush covers the whole desktop once. Always
        // shade the fresh copy, so hovering a button cannot darken it again.
        auto& frame = *runtime.composed;
        constexpr uint16_t black = 0x8000;
        present::blit::Draw fill{};
        fill.dest_right = frame.width();
        fill.dest_bottom = frame.height();
        fill.blend = present::blit::Blend::average;
        present::blit::scale_picture(frame, {1, 1, &black}, fill);
        auto problem = draw_panel(*runtime.store, shown, *runtime.composed, runtime.pictures);
        if (!problem.empty()) {
            fail(runtime, std::move(problem));
            return false;
        }
        auto drawn = draw_controls(
            *runtime.store,
            shown,
            *runtime.composed,
            runtime.pictures,
            runtime.version,
            runtime.menu.get()
        );
        if (!drawn.problem.empty()) {
            fail(runtime, std::move(drawn.problem));
            return false;
        }
        return true;
    }
    if (runtime.match) {
        auto shown = runtime.match->view();
        if (shown.kind == formats::gui::Kind::static_widget) {
            runtime.composed = runtime.frozen;
            formats::gui::Widget overlay;
            overlay.children.push_back(std::move(shown));
            shown = std::move(overlay);
        } else {
            runtime.composed.emplace(runtime.screen.width, runtime.screen.height);
            auto problem = draw_panel(*runtime.store, shown, *runtime.composed, runtime.pictures);
            if (!problem.empty()) {
                fail(runtime, std::move(problem));
                return false;
            }
        }
        auto drawn = draw_controls(
            *runtime.store, shown, *runtime.composed, runtime.pictures, runtime.version
        );
        if (!drawn.problem.empty())
            fail(runtime, std::move(drawn.problem));
        return runtime.problem.empty();
    }
    if (runtime.story)
        return compose_adventure(runtime) && draw_chooser(runtime, *runtime.composed);
    if (runtime.opponents) {
        runtime.composed = *runtime.background_frame;
        const auto panels = runtime.opponents->panels();
        for (const auto& source : panels) {
            auto panel = source;
            // Embedded pages can have controls over their parent's picture.
            if (panel.state >= 0 && static_cast<std::size_t>(panel.state) < panel.frames.size() &&
                !panel.frames[panel.state].gaf.text.empty()) {
                auto problem =
                    draw_panel(*runtime.store, panel, *runtime.composed, runtime.pictures);
                if (!problem.empty()) {
                    fail(runtime, std::move(problem));
                    return false;
                }
            }
            using formats::gui::Kind;
            for (auto& w : panel.children) {
                if (w.kind == Kind::list_box && !w.children.empty()) {
                    std::erase_if(w.children, [&](const auto& row) {
                        return row.y < w.y || row.y + row.height > w.y + w.height;
                    });
                    // The room's chat keeps its selection on the newest line, unshaded.
                    if (w.name.text != "UserChat")
                        draw_game_selection(*runtime.composed, w);
                    auto cells =
                        draw_controls(*runtime.store, w, *runtime.composed, runtime.pictures);
                    if (!cells.problem.empty()) {
                        fail(runtime, std::move(cells.problem));
                        return false;
                    }
                }
                if (w.kind == Kind::single_edit || w.kind == Kind::edit_box) {
                    // A War Room line starts at the left, where its caret is
                    // measured from, and a box of several lines at its top left.
                    const bool from_left = runtime.opponents->in_war_room();
                    const bool one_line = w.kind == Kind::single_edit;
                    w.kind = Kind::static_widget;
                    w.text_colour = {};
                    if (w.font.name.text.empty())
                        w.font.name.text = "lombardic (cd).gaf";
                    if (w.state >= 0 && w.state < formats::gui::limit::states) {
                        w.texts.resize(static_cast<std::size_t>(w.state) + 1);
                        set_hover_text(w.texts.back(), runtime.opponents->shown_text(w));
                        constexpr int32_t left = 1, top = 4, wrapped = 0x10;
                        if (from_left)
                            w.texts.back().alignment = one_line ? left : left | top | wrapped;
                    }
                } else if (
                    w.kind == Kind::check_box || w.kind == Kind::radio_button ||
                    w.kind == Kind::scroll_button || w.kind == Kind::slider ||
                    w.kind == Kind::stage_button
                )
                    w.kind = Kind::button;
            }
            auto drawn = draw_controls(*runtime.store, panel, *runtime.composed, runtime.pictures);
            if (!drawn.problem.empty()) {
                fail(runtime, std::move(drawn.problem));
                return false;
            }
            if (&source == &panels.front())
                runtime.opponents->draw(*runtime.composed);
            runtime.opponents->draw_pictures(source, *runtime.composed);
        }
        return true;
    }
    // A battle dialog owns the menu until the match resumes. The setup panel
    // stays loaded behind it and has a different control count. A main-menu
    // destination draws the panel that choice opened.
    const bool battle_dialog = runtime.paused != nullptr;
    oa::formats::gui::Widget shown = battle_dialog ? runtime.panel_root
                                     : runtime.destination != menu::Destination::none
                                         ? *runtime.panels->root
                                     : runtime.skirmish     ? runtime.skirmish->panel()
                                     : runtime.caller       ? *runtime.caller
                                     : runtime.covered_menu ? runtime.panel_root
                                                            : runtime.root;
    for (std::size_t index = 0; index < shown.children.size(); ++index)
        shown.children[index].state = runtime.menu->state(index);
    const auto help = !battle_dialog && setup_visible(runtime)
                          ? runtime.menu->help_text()
                          : runtime.overlay.help_text(runtime.menu->help_text());
    runtime.menu->apply_help(shown, help);
    runtime.composed = runtime.paused           ? runtime.paused->background
                       : runtime.lan_background ? *runtime.lan_background
                                                : *runtime.background_frame;
    if (!battle_dialog && runtime.skirmish && runtime.behind_dialog) {
        runtime.composed = *runtime.behind_dialog;
        constexpr uint16_t black = 0x8000;
        present::blit::Draw shade{};
        shade.dest_right = runtime.composed->width();
        shade.dest_bottom = runtime.composed->height();
        shade.blend = present::blit::Blend::average;
        present::blit::scale_picture(*runtime.composed, {1, 1, &black}, shade);
    }
    if (runtime.covered_menu || battle_dialog || setup_visible(runtime)) {
        auto problem = draw_panel(*runtime.store, shown, *runtime.composed, runtime.pictures);
        if (!problem.empty()) {
            fail(runtime, std::move(problem));
            return false;
        }
    }
    if (!battle_dialog && setup_visible(runtime)) {
        if (runtime.skirmish)
            runtime.skirmish->draw(*runtime.composed);
        using Kind = oa::formats::gui::Kind;
        for (auto& child : shown.children) {
            // Faces with their own caption use the same font layout as a label.
            if (!child.font.name.text.empty() && child.name.text != "PlayerColor")
                child.kind = Kind::static_widget;
            else
                child.kind = Kind::window;
        }
    }
    if (runtime.in_setup || runtime.choosing_map()) {
        auto& frame = *runtime.composed;
        const auto& choices = runtime.map_list;
        const auto name = runtime.choosing_map() ? "MapName" : "MapNameTemplate";
        int32_t row = choices.first_visible;
        for (const auto& field : shown.children) {
            if (!same_name(field.name.text, name) || row++ != choices.selection)
                continue;
            highlight_row(frame, choices.window.left, choices.window.width, field);
        }
    }
    const bool chatting = !battle_dialog && runtime.online_room_open();
    const auto lines = chatting ? runtime.room_chat.rows(shown) : formats::gui::Widget{};
    auto drawn = draw_controls(
        *runtime.store,
        shown,
        *runtime.composed,
        runtime.pictures,
        runtime.version,
        runtime.menu.get()
    );
    if (chatting && drawn.problem.empty())
        drawn = draw_controls(*runtime.store, lines, *runtime.composed, runtime.pictures);
    if (!drawn.problem.empty()) {
        fail(runtime, std::move(drawn.problem));
        return false;
    }
    if (runtime.options_dialog) {
        auto& frame = *runtime.composed;
        const uint16_t black = present::palette::pack_opaque(0, 0, 0);
        present::blit::Draw shade{};
        shade.dest_right = frame.width();
        shade.dest_bottom = frame.height();
        shade.blend = present::blit::Blend::average;
        present::blit::scale_picture(frame, {1, 1, &black}, shade);
        auto controls = draw_controls(
            *runtime.store, runtime.options_dialog->drawing(), *runtime.composed, runtime.pictures
        );
        if (!controls.problem.empty()) {
            fail(runtime, std::move(controls.problem));
            return false;
        }
        if (!runtime.overlay.modal())
            return true;
    }
    if (runtime.map_picture) {
        for (const auto& field : shown.children)
            if (same_name(field.name.text, "MapView"))
                runtime.map_picture->draw(*runtime.composed, field);
    }
    if (!draw_chooser(runtime, *runtime.composed))
        return false;
    if (!battle_dialog && (setup_visible(runtime) || runtime.in_setup || runtime.in_multiplayer) &&
        !runtime.overlay.modal())
        return true;
    if (!runtime.chooser && runtime.destination == menu::Destination::none)
        draw_overlay(runtime.overlay, *runtime.composed);
    if (runtime.playback_menu && runtime.dialog == Destination::pause) {
        if (!grey_diplomacy(runtime, shown))
            return false;
        paint_playback_marks(*runtime.composed);
        if (!paint_playback_caption(runtime))
            return false;
    }
    return true;
}

/// Input scripts advance on the same 16 ms cadence on a headless host
/// and in a window. A live player follows the platform clock.
uint32_t movie_time(const Runtime& runtime) {
    return runtime.script.steps.empty()
               ? oa::platform::tick_ms()
               : static_cast<uint32_t>(runtime.frames_drawn) * kFrameWaitMs;
}

/// A battle is about to load: the menu's figure clips and the pictures of the
/// screens behind it go, and are read again when those screens are next drawn.
void release_menu_pictures(Runtime& runtime) {
    runtime.hover.release();
    runtime.pictures.release_pictures();
}

/// Puts the menu with the cursor at the pointer into the presented frame.
bool draw_pointer(Runtime& runtime) {
    runtime.frame = *runtime.composed;
    runtime.changed = true;
    if (!runtime.display.visible) {
        runtime.hover.reset();
        return true;
    }
    // Movie-button figures belong to the uncovered main menu. A dialog, a
    // campaign or the options screen draws its own picture.
    const bool hover_menu = !runtime.demo && !runtime.covered_menu && !runtime.overlay.modal() &&
                            !runtime.options_dialog && !runtime.story;
    // The campaign book does not return to the menu until it closes: its clips go.
    if (runtime.story)
        runtime.hover.release();
    else if (!hover_menu)
        runtime.hover.reset();
    else
        runtime.hover.draw(*runtime.frame, runtime.menu->hover_name(), movie_time(runtime));
    const bool system = runtime.options_dialog ? runtime.options_dialog->hardware_cursor()
                                               : runtime.hardware_cursor;
    if (runtime.window && system != runtime.system_pointer) {
        if (system) {
            constexpr int side = 64;
            constexpr int centre = side / 2;
            Frame cursor(side, side);
            std::fill_n(
                cursor.pixels(), cursor.stride() * side, present::palette::transparent_sample
            );
            auto error = draw_cursor(*runtime.store, cursor, centre, centre, runtime.pictures);
            if (!error.empty()) {
                fail(runtime, std::move(error));
                return false;
            }
            runtime.system_pointer = runtime.window->show_cursor(&cursor);
        } else {
            runtime.window->show_cursor(nullptr);
            runtime.system_pointer = false;
        }
    }
    if (runtime.system_pointer) {
        runtime.changed = true;
        return true;
    }
    if (runtime.story && (runtime.story->journal.screen == Screen::movie ||
                          runtime.story->journal.screen == Screen::loading))
        return true;
    std::string problem = draw_cursor(
        *runtime.store,
        *runtime.frame,
        runtime.menu->pointer_x(),
        runtime.menu->pointer_y(),
        runtime.pictures
    );
    if (!problem.empty()) {
        fail(runtime, std::move(problem));
        return false;
    }
    return true;
}

void installation_notices(Runtime& runtime, bool discovered) {
    namespace prefs = oa::platform::preferences;
    const auto request = settings::current_request();
    runtime.missing_expansion = false;
    const bool missing = !runtime.overlay.details.expansion;
    if (!discovered && (!missing || !request.profile))
        return;
    const auto folder =
        oa::platform::path_to_utf8(std::filesystem::absolute(runtime.folder).lexically_normal());
    auto values = request.profile ? prefs::load(*request.profile) : prefs::Values{};
    if (discovered) {
        values[std::string(prefs::kingdoms_install_key)] = folder;
        runtime.overlay.notice(
            "oa_box_found_install",
            "Game folder found",
            "Total Annihilation: Kingdoms\n" + folder,
            true
        );
        runtime.missing_expansion = missing;
    } else {
        namespace sha = oa::base::sha256;
        const auto digest = sha::to_hex(
            sha::digest_of({reinterpret_cast<const uint8_t*>(folder.data()), folder.size()})
        );
        const auto key = "open-annihilation.kingdoms.expansion-notice." +
                         std::string(digest.begin(), digest.end());
        if (!values.emplace(key, "1").second)
            return;
        runtime.overlay.notice(
            "oa_box_iron_plague_missing",
            "The Iron Plague is not installed",
            "Creon, the Iron Plague campaign and its maps are unavailable. You cannot join games "
            "that allow Creon."
        );
    }
    if (request.profile)
        prefs::save(*request.profile, values);
}

/// Both the opening preview and a live requester cover the last composed
/// picture, including any panel that was already over the main menu.
bool show_message(Runtime& runtime, const ui::screens_dialogs::Request& request) {
    auto& dialog = runtime.message_box;
    dialog.display.focus = runtime.menu->focus();
    runtime.problem =
        dialog.open(*runtime.store, request, runtime.composed->width(), runtime.composed->height());
    if (!runtime.problem.empty())
        return false;
    if (dialog.root.children.empty())
        return true;
    const MenuEvent pointer{
        MenuEvent::Kind::move, runtime.menu->pointer_x(), runtime.menu->pointer_y()
    };
    runtime.requester = std::move(runtime.menu);
    runtime.behind_dialog = std::move(runtime.composed);
    runtime.menu = std::make_unique<MenuInput>(dialog, runtime.requester.get());
    runtime.menu->handle(pointer);
    if (!compose_menu(runtime))
        return false;
    runtime.pending.push_back("Message box " + request.name);
    return true;
}

/// Shows the Iron Plague notice once on this main menu when the data is absent.
void maybe_iron_plague_notice(Runtime& runtime) {
    // This launch presses Play the Adventure itself. The notice would take that press.
    if (runtime.campaign_walk)
        return;
    // The demo is its own product. It has no Iron Plague to be missing.
    if (runtime.demo)
        return;
    // Without the Book of Darien this is not a campaign folder missing the expansion.
    if (!runtime.store->read_if_present("camps/book of darien.tdf"))
        return;
    const bool missing = !campaign::expansion_installed(
        *runtime.store, runtime.options.flag("", "PretendNoExpansion", false)
    );
    const auto remembered = runtime.options.text("", "IronPlagueNoticeFolder").value_or("");
    if (!missing || remembered == oa::platform::path_to_utf8(runtime.folder))
        return;
    runtime.overlay.show_iron_plague_notice();
    const auto origin = runtime.overlay.notice_origin();
    std::ostringstream origin_line;
    origin_line << "Notice origin " << origin.x << ' ' << origin.y;
    runtime.pending.push_back(origin_line.str());
    runtime.pending.emplace_back(
        runtime.overlay.notice_focus_shown() ? "Notice focus 1" : "Notice focus 0"
    );
    std::ostringstream screen_line;
    screen_line << "OA screen " << runtime.overlay.screen().id;
    runtime.pending.push_back(screen_line.str());
    for (const auto& control : runtime.overlay.controls().controls) {
        if (!control.text.empty())
            runtime.pending.push_back(control.text);
        if (control.name.ends_with(".ok")) {
            std::ostringstream ok_line;
            ok_line << "Notice ok " << (origin.x + control.rect.x) << ' '
                    << (origin.y + control.rect.y) << ' ' << control.rect.width << ' '
                    << control.rect.height;
            runtime.pending.push_back(ok_line.str());
        }
    }
}

/// A battle size that is a phone's: shorter than a tablet, 393 or more on its
/// short side and at least twice as long as it is short. 852 by 393 is one;
/// 800 by 479 is not.
///
/// @param width the battle width
/// @param height the battle height
/// @return true for a phone-sized battle
bool phone_battle_size(int width, int height) noexcept {
    const int short_side = std::min(width, height);
    const int long_side = std::max(width, height);
    return short_side < oa::ui::touch_hud::phone_short_side_points && short_side >= 393 &&
           long_side >= short_side * 2;
}

bool open_main_menu(Runtime& runtime, bool earlier) {
    runtime.story.reset();
    runtime.battle.reset();
    runtime.covered_menu.reset();
    runtime.script.earlier_menu = earlier;
    runtime.destination = menu::Destination::none;
    const auto menu = runtime.store->read_if_present(
        runtime.script.earlier_menu ? "guis/mainmenu.gui"
                                    : oa::kingdoms::ui::shell::main_menu_resource
    );
    if (!menu) {
        fail(runtime, "This installation has no main menu screen.");
        return false;
    }
    const std::string_view text(
        reinterpret_cast<const char*>(menu->bytes.data()), menu->bytes.size()
    );
    const auto decoded = oa::formats::gui::parse(text);
    if (!decoded.ok()) {
        fail(runtime, "The main menu screen could not be read.");
        return false;
    }
    runtime.screen = oa::kingdoms::ui::shell::open_screen(*decoded.value);
    if (!runtime.screen.main_menu) {
        fail(runtime, "The screen that opened is not the main menu.");
        return false;
    }
    runtime.frame.emplace(runtime.screen.width, runtime.screen.height);
    runtime.root = decoded.value->roots.front();
    if (runtime.script.earlier_menu) {
        auto problem = draw_panel(*runtime.store, runtime.root, *runtime.frame, runtime.pictures);
        if (!problem.empty()) {
            fail(runtime, std::move(problem));
            return false;
        }
        runtime.background = std::string(kPictureFolder) +
                             runtime.root.frames[static_cast<size_t>(runtime.root.state)].gaf.text;
    } else if (!draw_background(runtime, runtime.root))
        return false;
    runtime.background_frame = *runtime.frame;
    auto drawn = draw_controls(
        *runtime.store, runtime.root, *runtime.frame, runtime.pictures, runtime.version
    );
    if (!drawn.problem.empty()) {
        fail(runtime, std::move(drawn.problem));
        return false;
    }
    runtime.options_installed = runtime.store->read_if_present("guis/options.gui").has_value();
    if (runtime.options_installed)
        runtime.hardware_cursor =
            runtime.options.flag("RendererOptions", "UseHardwareCursor", false);
    runtime.controls = std::move(drawn.lines);
    runtime.composed = *runtime.frame;
    runtime.panels =
        std::make_unique<MenuPanels>(*runtime.store, runtime.options, runtime.sound.get());
    runtime.sound->prepare_menu();
    runtime.menu = std::make_unique<MenuInput>(
        runtime.root,
        runtime.demo ? runtime.store.get() : nullptr,
        runtime.panels.get(),
        runtime.sound.get()
    );
    if (runtime.options_installed)
        runtime.menu->enable_options();
    runtime.overlay.open_menu(
        runtime.script.earlier_menu ? "mainmenu" : "mainmenu1",
        {runtime.screen.width, runtime.screen.height}
    );
    // A battle uses the shell's viewport. Keep the installed menus at their own size.
    const auto viewport = runtime.overlay.viewport();
    const int limit = oa::app::GroundView::texture_limit;
    const int extent = std::max({limit, viewport.x, viewport.y});
    int view_width = std::max(runtime.screen.width, viewport.x * limit / extent);
    int view_height = std::max(runtime.screen.height, viewport.y * limit / extent);
    // A phone battle is shorter than the menu. The shell's viewport is at least
    // the menu height, so the requested size is the one the launch carried.
    if (runtime.launch != nullptr &&
        phone_battle_size(runtime.launch->match_width, runtime.launch->match_height)) {
        view_width = runtime.launch->match_width;
        view_height = runtime.launch->match_height;
    }
    runtime.ground.viewport.emplace(view_width, view_height);
    if (!runtime.demo) {
        const auto request = settings::current_request();
        runtime.hover.open(*runtime.store, runtime.root);
        const auto installation = inspect_kingdoms_install(runtime.folder);
        runtime.overlay.details = {
            oa::platform::path_to_utf8(runtime.folder),
            request.ta_folder ? oa::platform::path_to_utf8(*request.ta_folder) : std::string{},
            installation.gog,
            installation.iron_plague
        };
        installation_notices(runtime, request.found_folder);
    }
    // The expansion notice above owns the menu when it is already open.
    if (!runtime.overlay.modal())
        maybe_iron_plague_notice(runtime);
    if (runtime.overlay.modal()) {
        if (!compose_menu(runtime))
            return false;
    } else
        runtime.overlay.draw(&*runtime.composed, draw_pixel);
    return draw_pointer(runtime);
}

/// Binds the desktop to the current setup page, preserving the pointer when pages change.
void bind_setup(Runtime& runtime) {
    auto menu = std::make_unique<MenuInput>(
        runtime.skirmish->panel(),
        nullptr,
        nullptr,
        runtime.sound.get(),
        false,
        std::string_view{},
        std::string_view{},
        true
    );
    if (runtime.skirmish->page() == setup::Page::room)
        menu->bind_skirmish(runtime.setup_battle->rules);
    // The main menu goes under the room before the room has a menu of its own.
    const auto& previous = runtime.menu ? runtime.menu : runtime.covered_menu;
    menu->handle({MenuEvent::Kind::move, previous->pointer_x(), previous->pointer_y()});
    runtime.menu = std::move(menu);
}

/// Restores the installed panel that owns the map or profile choice.
void bind_caller(Runtime& runtime) {
    auto& root = *runtime.caller;
    if (auto* label = setup::find(root, "MapName")) {
        for (auto& face : label->texts)
            face.text = {static_cast<int32_t>(runtime.network_map.size()), runtime.network_map};
    }
    if (auto* label = setup::find(root, "BookName")) {
        for (auto& face : label->texts)
            face.text = {
                static_cast<int32_t>(runtime.player_profiles.current.size()),
                runtime.player_profiles.current
            };
    }
    runtime.menu = std::make_unique<MenuInput>(
        root,
        nullptr,
        nullptr,
        runtime.sound.get(),
        false,
        std::string_view{},
        std::string_view{},
        true
    );
}

/// Retains the caller's direct controls and the visible rows and slider faces.
/// A list's row template is not a visible child.
void append_caller(std::vector<formats::gui::Widget>& controls, formats::gui::Widget& item) {
    using formats::gui::Kind;
    if (!item.enabled)
        return;
    auto nested = std::move(item.children);
    const auto kind = item.kind;
    if (kind != Kind::group_box)
        controls.push_back(std::move(item));
    for (auto& child : nested)
        if (kind != Kind::list_box || child.kind == Kind::slider)
            append_caller(controls, child);
}

bool open_caller(Runtime& runtime, std::string_view name, bool viewer) {
    auto& root = runtime.caller.emplace();
    if (!setup::load_screen(*runtime.store, name, root)) {
        fail(runtime, "Could not open " + std::string(name) + ".");
        return false;
    }
    if (name == "battlemenumulti") {
        if (!setup::Room::paint_map_caller(
                *runtime.store, root, runtime.player_profiles.current, viewer
            )) {
            fail(runtime, "Could not prepare the network battle room.");
            return false;
        }
        std::vector<formats::gui::Widget> visible;
        for (auto& child : root.children)
            append_caller(visible, child);
        root.children = std::move(visible);
    }
    for (auto& child : root.children) {
        if (child.name.text == "HelpText")
            child.texts.clear();
        if (child.name.text == "Play") {
            child.enabled = false;
            child.state = ui::gui::toolkit_ops::face::disabled;
        }
        if (child.name.text == "Map" || child.name.text == "ViewMap") {
            child.enabled = (child.name.text == "ViewMap") == viewer;
            if (!child.enabled)
                child.frames.clear();
        }
        child.hittable = child.enabled && child.kind == formats::gui::Kind::button;
    }
    bind_caller(runtime);
    runtime.pending.push_back("Opened " + std::string(name) + ".");
    return compose_menu(runtime);
}

/// The folder the player's saved games are kept in: Saves in the folder `--user-folder` named,
/// else Saves in the game's own folder inside the player's Open Annihilation folder.
std::filesystem::path player_saves_folder(const Runtime& runtime, std::string_view game_id) {
    const std::filesystem::path saves{std::string(oa::platform::application().saves_folder)};
    if (runtime.launch != nullptr && !runtime.launch->user_folder.empty())
        return runtime.launch->user_folder / saves;
    return oa::platform::preferences::default_user_folder() / std::string(game_id) / saves;
}

/// Copies `--brain-match` library specs onto the room's seats. Empty pieces are skipped.
void seat_launch_brains(Runtime& runtime) {
    if (runtime.launch == nullptr || runtime.launch->brain_match.empty() || !runtime.setup_battle)
        return;
    const std::string_view list = runtime.launch->brain_match;
    int seat = 0;
    std::size_t start = 0;
    while (seat < OA_KINGDOMS_PLAYER_COUNT && start <= list.size()) {
        const auto comma = list.find(',', start);
        const auto piece = list.substr(
            start, comma == std::string_view::npos ? std::string_view::npos : comma - start
        );
        start = comma == std::string_view::npos ? list.size() + 1 : comma + 1;
        if (piece.empty())
            continue;
        runtime.setup_battle->brains[static_cast<std::size_t>(seat)] = std::string(piece);
        ++seat;
    }
}

/// Opens a room from Play the Machine or a dialog requested by the input script.
bool open_setup(Runtime& runtime, std::string_view name) {
    seat_launch_brains(runtime);
    if (name == "bod" || name == "battlemenumulti")
        return open_caller(runtime, name, false);
    const auto page = name == "choosemap"        ? setup::Page::choose_map
                      : name == "viewmap"        ? setup::Page::view_map
                      : name == "playerdialogue" ? setup::Page::players
                                                 : setup::Page::room;
    runtime.player_profiles.folder = player_saves_folder(runtime, oa::platform::kingdoms().id);
    if (page != setup::Page::room && !runtime.caller &&
        !open_caller(
            runtime,
            page == setup::Page::players ? "bod" : "battlemenumulti",
            page == setup::Page::view_map
        ))
        return false;
    runtime.last_list.reset();
    runtime.skirmish = std::make_unique<setup::Setup>(
        *runtime.store,
        *runtime.setup_battle,
        runtime.player_profiles,
        runtime.options,
        [&runtime](const formats::gui::Widget& label, std::string& text) {
            wrap_caption(*runtime.store, *runtime.frame, runtime.pictures, label, text);
        },
        runtime.played_side()
    );
    const auto& current = page == setup::Page::players ? runtime.player_profiles.current
                          : page == setup::Page::room  ? runtime.setup_battle->map
                                                       : runtime.network_map;
    if (runtime.demo || !runtime.skirmish->open(page, current)) {
        fail(runtime, "Could not open " + std::string(name) + ".");
        return false;
    }
    if (page != setup::Page::room)
        runtime.behind_dialog = runtime.composed;
    if (page == setup::Page::room) {
        runtime.in_setup = true;
        runtime.room.reset();
        // The room covers the main menu and its moving figures.
        if (runtime.menu)
            runtime.covered_menu = std::move(runtime.menu);
        runtime.overlay.open_menu(
            "battlemenusingle", {runtime.screen.width, runtime.screen.height}
        );
    }
    bind_setup(runtime);
    runtime.pending.push_back("Opened " + std::string(name) + ".");
    return true;
}

/// Keeps the match owner alive through scoring and the next screen selection.
void begin_finish(Runtime& runtime, const MatchFinish& finish) {
    if (runtime.skirmish)
        runtime.behind_dialog.reset();
    runtime.skirmish.reset();
    runtime.caller.reset();
    runtime.room.reset();
    runtime.playable_sides.clear();
    runtime.maps.clear();
    runtime.map_list = {};
    runtime.menu = finish.desktop;
    if (finish.game.finish_clock < 0)
        runtime.frozen = finish.picture;
    ++runtime.match_opens;
    runtime.match = std::make_unique<MatchEnd>(
        finish, *runtime.store, runtime.pending, runtime.story.get(), runtime.profiles
    );
}

/// The input file supplies observed standings. Draw the installed map once
/// for runs without a running match's last frame.
void resume_finish(Runtime& runtime, const SkirmishFinish& position) {
    auto& store = *runtime.store;
    runtime.position = std::make_unique<SkirmishMatch>();
    auto& battle = *runtime.position;
    battle.resume(store, position);
    auto desktop = open_battle_desktop(store, position.side);
    std::optional<Frame> terrain;
    std::string report;
    const auto problem = check_terrain(
        runtime.keyboard,
        store,
        position.map,
        true,
        {},
        terrain,
        report,
        runtime.match_completed,
        {},
        {},
        nullptr,
        false,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        {},
        nullptr,
        runtime.profile.get(),
        runtime.mutators,
        runtime.mutators_folder,
        runtime.no_mutators
    );
    if (!problem.empty())
        throw std::runtime_error(problem);
    Frame view(runtime.screen.width, runtime.screen.height);
    output::draw_picture(
        view,
        *terrain,
        (view.width() - terrain->width()) / 2,
        (view.height() - terrain->height()) / 2
    );
    // A counts-only position carries an outcome but no score rows.
    const auto& game = battle.game;
    const bool victory = position.players ? sim::core::session::sim_local_has_no_enemy(game) != 0
                                          : position.local_units != 0;
    if (position.players && !victory && !sim::core::session::sim_local_unit_limit_zero(game))
        throw std::runtime_error("The supplied skirmish has no result.");
    const MatchFinish finish{
        battle.game,
        battle.mission,
        battle.rules,
        &battle,
        [](void* context, oa_ref32 ref) -> const KingdomsPlayerInfo& {
            const auto& owner = *static_cast<SkirmishMatch*>(context);
            if (!ref || ref > std::size(owner.info))
                throw std::runtime_error("Unknown skirmish player.");
            return owner.info[ref - 1];
        },
        desktop,
        view,
        position.map,
        victory
    };
    begin_finish(runtime, finish);
}

/// Puts the two `--brain-sides` seats on the sides they name.
///
/// Seat 1 plays the skirmish's own side and seat 2 its opponent's, numbered
/// as the game's side list numbers them. A side the list does not have, or
/// one with no monarch to start with, is refused before the map is read:
/// the match says which and the run ends. Left out, the seats keep sides 0
/// and 1.
bool seat_brain_sides(Runtime& runtime) {
    if (runtime.launch == nullptr || runtime.launch->brain_sides.empty())
        return true;
    std::string error;
    const auto parsed = oa::app::parse_brain_sides(runtime.launch->brain_sides, error);
    if (!parsed) {
        fail(runtime, error);
        return false;
    }
    const auto source = runtime.store->read_if_present("gamedata/sidedata.tdf");
    data::defs_sides::SideTable sides;
    if (!source || source->bytes.size() > UINT32_MAX ||
        !data::defs_sides::load_text(
            reinterpret_cast<const char*>(source->bytes.data()),
            static_cast<uint32_t>(source->bytes.size()),
            &sides,
            nullptr
        )) {
        fail(runtime, "Could not read the side definitions.");
        return false;
    }
    for (std::size_t index = 0; index < parsed->size(); ++index) {
        const int32_t side = (*parsed)[index];
        if (side >= 0 && side < sides.count && sides.sides[side].commander[0] != '\0')
            continue;
        oa::app::write_brain_match_side_lacked(
            std::cout, static_cast<int>(index) + 1, side, static_cast<uint32_t>(sides.count)
        );
        std::cout.flush();
        fail(runtime, "The brain match names a side this game does not have.");
        return false;
    }
    runtime.skirmish_rules.side = (*parsed)[0];
    runtime.skirmish_rules.enemy_side = (*parsed)[1];
    return true;
}

/// The pace a battle shares with the menus, or null for a run without a window, whose battles
/// step at a fixed pace.
PicturePace* live_pace(Runtime& runtime) {
    return runtime.headless ? nullptr : &runtime.pace;
}

bool walk_campaigns(Runtime& runtime);
void write_pending(Runtime& runtime);
bool open_playback_menu(Runtime& runtime);
void release_battle(Runtime& runtime);
const char* battle_parent(const Runtime& runtime);
std::string
start_watch(Runtime& runtime, std::unique_ptr<oa::kingdoms::session::demo::Watch> watch);
void enter_battle(Runtime& runtime, std::shared_ptr<LiveBattle> battle);

/// Writes a map past 1280 cells into the mod folder and asks the map picker.
///
/// Called from create_game when `--check-map-side` was given. The line is
/// reported once and the menu is not opened.
bool run_map_side_check(Runtime& runtime) {
    namespace limits = oa::data::limits;
    if (runtime.profile &&
        (!runtime.profile->kingdoms ||
         runtime.profile->kingdoms->limits.map_side.cells != limits::highest_map_side)) {
        fail(runtime, "The profile's map side is not 2040.");
        return false;
    }
    const auto maps = runtime.mod_folder / "maps";
    std::error_code failure;
    std::filesystem::create_directories(maps, failure);
    if (failure) {
        fail(runtime, "The mod folder's maps directory was not created.");
        return false;
    }
    {
        std::ofstream description(maps / "wide.ota", std::ios::binary);
        description << "[GlobalHeader]\n{\nmissionname=Wide;\n}\n";
        if (!description) {
            fail(runtime, "Could not write maps/wide.ota.");
            return false;
        }
    }
    constexpr uint32_t side =
        limits::base_map_side + oa::formats::tnt::layout::attribute_cells_per_tile_edge;
    uint8_t header[12]{};
    const auto put = [&](std::size_t at, uint32_t value) {
        header[at] = static_cast<uint8_t>(value);
        header[at + 1] = static_cast<uint8_t>(value >> 8U);
        header[at + 2] = static_cast<uint8_t>(value >> 16U);
        header[at + 3] = static_cast<uint8_t>(value >> 24U);
    };
    put(0, static_cast<uint32_t>(oa::formats::tnt::Version::kingdoms));
    put(4, side);
    put(8, side);
    {
        std::ofstream ground(maps / "wide.tnt", std::ios::binary);
        ground.write(
            reinterpret_cast<const char*>(header), static_cast<std::streamsize>(sizeof header)
        );
        if (!ground) {
            fail(runtime, "Could not write maps/wide.tnt.");
            return false;
        }
    }
    runtime.store->mark_loose_shadows();
    const auto names = setup::map_names(*runtime.store, true, runtime.played_side());
    const bool raised = runtime.profile != nullptr;
    const bool kept = std::ranges::find(names, "Wide") != names.end();
    if (raised != kept) {
        fail(
            runtime,
            raised ? "The map picker left out a map the profile allows."
                   : "The map picker kept a map past 1280."
        );
        return false;
    }
    if (raised) {
        runtime.map_side_report = "map side check: the map picker kept Wide at " +
                                  std::to_string(limits::highest_map_side);
    } else {
        runtime.map_side_report = "map side check: the map picker left out Wide; \"" +
                                  std::string(limits::oversized_map_sentence) + "\"";
    }
    return true;
}

// Shared settings cannot include this game. The speech line names the
// language the sound device loads its voices in. It changes when the player
// accepts a language, not while the list is open.
const char* speech_for(const char* /*choice*/) {
    const char* word = ui::language::active_word();
    // A pack's own speech line is what the row shows, including a language
    // the installation did not ship, which has no speech-folder row.
    if (ui::language::pack_active())
        return ui::language::speech_line(word);
    if (!ui::language::speech_present(word))
        return ui::language::speech_line("english");
    return ui::language::speech_line(word);
}

void register_language_hooks() {
    settings::set_kingdoms_language_hooks({speech_for});
}

/// @return the id of the mod this run plays, empty for none
std::string played_mod(const Runtime& runtime) {
    if (runtime.launch && !runtime.launch->mod_id.empty())
        return runtime.launch->mod_id;
    return runtime.profile ? runtime.profile->id : std::string{};
}

/// Readies one recording for watching. The battle is always the recorded map's.
/// @param runtime the run whose battle will show the recording
/// @param path recording to watch
/// @param[out] ready the recording, for start_watch
/// @return why the recording cannot be watched, empty when it is readied
std::string ready_watch(
    const Runtime& runtime,
    const std::filesystem::path& path,
    std::unique_ptr<oa::kingdoms::session::demo::Watch>& ready
) {
    using oa::kingdoms::session::demo::Watch;
    ready = std::make_unique<Watch>(oa::kingdoms::session::demo::prepare_watch(path));
    if (!ready->problem.empty())
        return ready->problem;
    const auto mod = played_mod(runtime);
    if (ready->names_mod && ready->mod != mod)
        return ready->mod.empty() ? "The recording was played without a mod."
                                  : "The recording was played with the mod " + ready->mod + ".";
    if (!runtime.terrain_map.empty() && !same_name(runtime.terrain_map, ready->map))
        return "The recording was played on " + ready->map + ".";
    return {};
}

bool create_game(void* context) {
    auto& runtime = *static_cast<Runtime*>(context);
    // The keys folder is a root even before Keys.tdf exists, so the first save
    // is what the next battle in this session reads.
    const bool custom = !runtime.custom_keys.empty();
    if (runtime.mod_folder.empty() && !custom)
        runtime.store = std::make_unique<oa::AssetStore>(runtime.folder);
    else {
        std::vector<std::filesystem::path> roots;
        if (custom)
            roots.push_back(runtime.custom_keys.parent_path());
        if (!runtime.mod_folder.empty())
            roots.push_back(runtime.mod_folder);
        roots.push_back(runtime.folder);
        runtime.store = std::make_unique<oa::AssetStore>(std::move(roots));
    }
    auto plan = oa::kingdoms_discovery_plan();
    const auto& game = oa::platform::kingdoms();
    if (runtime.demo) {
        runtime.title = game.demo_name;
        runtime.version = "v2.0 Demo";
        plan.hpi_pattern = game.demo_archive.file_name;
        plan.ufo_pattern.clear();
        plan.signature_key = "demo.key";
    }
    // The full game leaves a neighbouring demo archive out of *.HPI. A profile's
    // installation archives are mounted in their slot. A missing one stops the start.
    oa::kingdoms::data::mods::KingdomsArchiveMount mount{
        .demo = runtime.demo,
        .demo_archive = game.demo_archive.file_name,
        .profile = runtime.profile.get(),
        .profile_file = runtime.profile_file,
        .store = runtime.store.get(),
        .archives_mounted = &runtime.archives_mounted,
        .reject = [](void* context,
                     const std::string& text) { fail(*static_cast<Runtime*>(context), text); },
        .reject_context = &runtime,
    };
    if (!oa::kingdoms::data::mods::take_kingdoms_archives(plan, mount))
        return false;
    if (runtime.demo && runtime.archives_mounted == 0) {
        fail(runtime, "This folder does not hold a Kingdoms installation.");
        return false;
    }
    if (!runtime.play_demo.empty() && !std::filesystem::is_regular_file(runtime.play_demo)) {
        fail(
            runtime,
            "The recording " + oa::platform::path_to_utf8(runtime.play_demo) + " could not be read."
        );
        return false;
    }
    if (!runtime.play_demo.empty()) {
        const auto read = oa::kingdoms::session::recording::read_file(runtime.play_demo);
        const auto choice = oa::kingdoms::session::recording::play_choice(read);
        if (choice.stop)
            return (fail(runtime, choice.problem), false);
        const auto problem = ready_watch(runtime, runtime.play_demo, runtime.watch);
        if (!problem.empty())
            return (fail(runtime, problem), false);
        // A run counted in ticks plays that far and stops. Any other run
        // opens the battle over the main menu once the window is ready.
        if (runtime.match_ticks)
            runtime.terrain_map = runtime.watch->map;
        else
            runtime.terrain_map.clear();
    }
    runtime.sound = std::make_unique<GameSound>();
    runtime.cinema.sound_device = runtime.sound.get();
    const bool play_sound =
        !runtime.cinema.muted &&
        (!runtime.headless || oa::platform::environment_value("SDL_AUDIO_DRIVER") == "dummy");
    if (const auto* profile = settings::current_request().profile)
        runtime.preferences_file = *profile;
    if (runtime.preferences_file || !runtime.headless || play_sound) {
        auto file = runtime.preferences_file.value_or(prefs::default_file());
        if (runtime.demo && !runtime.preferences_file)
            file = file.parent_path() / game.demo_bundle_id / file.filename();
        if (!runtime.headless)
            runtime.preferences_file = file;
        runtime.options.restore(prefs::load(file));
    }
    show_interface_language(runtime);
    if (play_sound)
        runtime.sound->open(*runtime.store, runtime.options);
    if (runtime.check_map_side)
        return run_map_side_check(runtime);
    if (!runtime.terrain_map.empty()) {
        // The skirmish screen applies FavoriteUnitsPerPlayer from its own options
        // section (menu_panels.cpp). A --terrain start is not that screen, so the
        // ordinary path keeps the standard pool. The castle budget check is the
        // one caller that asks for the heavy pool, through its preferences file.
        const auto castle = oa::platform::environment_value("OA_CASTLE_CHECK");
        if (castle && *castle == "1") {
            const auto units = runtime.options.clamped_dword(
                "GameOptions", "FavoriteUnitsPerPlayer", 20, 500, 150
            );
            runtime.skirmish_rules.unit_modulus = static_cast<int32_t>(units);
            runtime.skirmish_rules.favorite_units = static_cast<int32_t>(units);
        }
        if (runtime.script.random_start_locations)
            runtime.skirmish_rules.random_start_locations = *runtime.script.random_start_locations;
        if (!seat_brain_sides(runtime))
            return false;
        // The menu's battle reads the order button from the same preference.
        runtime.ground.left_click_orders =
            runtime.options.flag("InterfaceOptions", "UseLeftClickIface", true);
        runtime.problem = check_terrain(
            runtime.keyboard,
            *runtime.store,
            runtime.terrain_map,
            !runtime.snapshot.empty(),
            runtime.match_ticks,
            runtime.frame,
            runtime.terrain_report,
            runtime.match_completed,
            runtime.seed,
            runtime.trace_digest,
            nullptr,
            runtime.give_orders,
            &runtime.ground,
            nullptr,
            runtime.script.sides ? &*runtime.script.sides : nullptr,
            nullptr,
            runtime.sound.get(),
            &runtime.skirmish_rules,
            runtime.options.language(),
            nullptr,
            runtime.profile.get(),
            runtime.mutators,
            runtime.mutators_folder,
            runtime.no_mutators,
            runtime.launch != nullptr ? std::string_view{runtime.launch->brain_match}
                                      : std::string_view{},
            runtime.user_folder,
            runtime.terrain_map,
            runtime.launch != nullptr ? std::string_view{runtime.launch->brain_levels}
                                      : std::string_view{},
            runtime.watch.get(),
            options::show_blood(runtime.options)
        );
        if (!runtime.problem.empty())
            return false;
        // F2 arrives later, through the same menu event a player's key takes.
        if (!runtime.play_demo.empty())
            runtime.showing_battle = true;
        return true;
    }
    if (!open_main_menu(runtime, runtime.script.earlier_menu))
        return false;
    if (runtime.finish)
        begin_finish(runtime, *runtime.finish);
    else if (runtime.script.skirmish)
        resume_finish(runtime, *runtime.script.skirmish);
    else if (
        !runtime.script.setup.empty() && (!open_setup(runtime, runtime.script.setup) ||
                                          !compose_menu(runtime) || !draw_pointer(runtime))
    )
        return false;
    if (!runtime.headless) {
        runtime.window = std::make_unique<Window>();
        const auto size = runtime.overlay.viewport();
        runtime.window->open(runtime.title.data(), size.x, size.y, window_display(runtime));
        if (const auto saved = options::saved_size(runtime.options))
            runtime.window->resize(*saved);
        runtime.opened_size = runtime.window->size();
        if (runtime.hardware_cursor && !draw_pointer(runtime))
            return false;
    }
    auto& cinema = runtime.cinema;
    cinema.window = runtime.window.get();
    cinema.open_menu = [&runtime](const char* name) {
        if (!same_name(name, "MainMenu1.gui"))
            throw std::runtime_error("Unknown movie destination.");
        if (!open_main_menu(runtime, false))
            throw std::runtime_error(runtime.problem);
        runtime.sound->menu();
    };
    if (!runtime.match && !runtime.skip_intro && !runtime.demo && !runtime.script.earlier_menu) {
        auto movies = cinema.screens(*runtime.store);
        (void)movies.video_play_bink(ui::screens_movies::logo_movie);
        if (cinema.failure)
            std::rethrow_exception(cinema.failure);
        runtime.intro_played = !cinema.film.empty();
        if (runtime.intro_played)
            runtime.pending.push_back(cinema.film + " finished. MainMenu1.gui");
    }
    if (!cinema.quit)
        runtime.sound->menu();
    if (!runtime.script.dialog.empty()) {
        const auto& script = runtime.script;
        return show_message(runtime, {script.dialog, script.message, script.language}) &&
               draw_pointer(runtime);
    }
    if (runtime.campaign_walk && !walk_campaigns(runtime))
        return false;
    if (runtime.watch) {
        if (auto problem = start_watch(runtime, std::move(runtime.watch)); !problem.empty())
            return (fail(runtime, std::move(problem)), false);
    }
    return true;
}

static_assert(
    static_cast<int>(oa::app::automation::InputKind::key_down) ==
    oa::kingdoms::present::live::input_key_down
);
static_assert(
    static_cast<int>(oa::app::automation::InputKind::key_up) ==
    oa::kingdoms::present::live::input_key_up
);
static_assert(
    static_cast<int>(oa::app::automation::InputKind::text) ==
    oa::kingdoms::present::live::input_text
);
static_assert(
    static_cast<int>(oa::app::automation::InputKind::pointer_move) ==
    oa::kingdoms::present::live::input_pointer_move
);
static_assert(
    static_cast<int>(oa::app::automation::InputKind::button_down) ==
    oa::kingdoms::present::live::input_button_down
);
static_assert(
    static_cast<int>(oa::app::automation::InputKind::button_up) ==
    oa::kingdoms::present::live::input_button_up
);
static_assert(
    static_cast<int>(oa::app::automation::InputKind::wheel) ==
    oa::kingdoms::present::live::input_wheel
);
static_assert(
    static_cast<int>(oa::app::automation::InputKind::pad_down) ==
    oa::kingdoms::present::live::input_pad_down
);
static_assert(
    static_cast<int>(oa::app::automation::InputKind::pad_up) ==
    oa::kingdoms::present::live::input_pad_up
);
static_assert(
    static_cast<int>(oa::app::automation::InputKind::finger_down) ==
    oa::kingdoms::present::live::input_finger_down
);
static_assert(
    static_cast<int>(oa::app::automation::InputKind::finger_move) ==
    oa::kingdoms::present::live::input_finger_move
);
static_assert(
    static_cast<int>(oa::app::automation::InputKind::finger_up) ==
    oa::kingdoms::present::live::input_finger_up
);
static_assert(
    static_cast<int>(oa::app::automation::PointerButton::left) ==
    oa::kingdoms::present::live::button_left
);
static_assert(
    static_cast<int>(oa::app::automation::PointerButton::middle) ==
    oa::kingdoms::present::live::button_middle
);
static_assert(
    static_cast<int>(oa::app::automation::PointerButton::right) ==
    oa::kingdoms::present::live::button_right
);
static_assert(oa::app::automation::scancode_limit == oa::kingdoms::present::live::scancode_limit);

/// The menu's event for a device event of a run without a window, whose
/// points are in the game's space; false for one the menu does not take.
bool headless_event(
    Runtime& runtime, const oa::app::automation::InputEvent& event, MenuEvent& made
) {
    namespace automation = oa::app::automation;
    namespace live = oa::kingdoms::present::live;
    if (event.kind == automation::InputKind::text) {
        made.kind = MenuEvent::Kind::text;
        made.text = event.text;
        return true;
    }
    const bool rejected = live::headless_point_rejected(
        event.has_point,
        static_cast<int>(event.space),
        static_cast<int>(automation::PointSpace::game)
    );
    if (rejected)
        fail(runtime, "A run without a window takes points in the game's space only.");
    if (rejected)
        return false;
    const auto filled = live::map_headless(
        live::HeadlessIn{
            .kind = static_cast<int>(event.kind),
            .scancode = event.scancode,
            .keycode = live::headless_code(
                static_cast<int>(event.kind),
                live::input_pad_down,
                event.keycode,
                static_cast<uint32_t>(event.pad)
            ),
            .has_point = event.has_point,
            .x = event.x,
            .y = event.y,
            .button = static_cast<int>(event.button),
            .clicks = static_cast<int>(event.clicks),
            .wheel_y = event.wheel_y,
        },
        runtime.held_keys
    );
    if (filled.failed)
        fail(runtime, filled.problem);
    return live::store_headless(filled, made);
}

/// Reads the installed captions shared by the battle and connection screens.
bool prepare_captions(Runtime& runtime) {
    const auto text = runtime.store->read_if_present("translate/gui_text.tdf");
    oa::formats::tdf::OwnedDocument labels;
    if (text &&
        !labels.parse({reinterpret_cast<const char*>(text->bytes.data()), text->bytes.size()})) {
        fail(runtime, "The interface text could not be read.");
        return false;
    }
    for (auto& control : runtime.panel_root.children) {
        for (auto& line : control.texts) {
            auto& key = line.text.text;
            if (!labels.root() || key.size() < 2 || key.front() != '_' || key.back() != '_')
                continue;
            const auto* block = oa::formats::tdf::find_child(labels.root(), key.c_str());
            if (const auto* value = oa::formats::tdf::find_value(block, "English")) {
                key = value;
                line.text.length = static_cast<int32_t>(key.size());
            }
        }
    }
    return true;
}

/// Shows the selected instance using the list row and labels from the installed screen.
void show_listing(Runtime& runtime) {
    const auto* row = runtime.lan->selection();
    auto& controls = runtime.panel_root.children;
    std::vector<oa::formats::gui::Widget> fields;
    for (auto& control : controls) {
        if (same_name(control.name.text, "GameList") && row) {
            for (auto& entry : control.children)
                if (same_name(entry.name.text, "GameInfoTemplate"))
                    for (auto& label : entry.children) {
                        if (same_name(label.name.text, "GameName"))
                            caption(label, row->game);
                        else if (same_name(label.name.text, "HostName"))
                            caption(label, row->host);
                        else
                            continue;
                        fields.push_back(std::move(label));
                    }
        } else if (same_name(control.name.text, "GameStatus"))
            caption(control, row ? "Open" : "No games");
        else if (row) {
            if (same_name(control.name.text, "Game"))
                caption(control, row->game);
            if (same_name(control.name.text, "Host"))
                caption(control, row->host);
            if (same_name(control.name.text, "MapName"))
                caption(control, row->map);
            if (same_name(control.name.text, "NumPlayers"))
                caption(control, std::to_string(row->current_players));
        }
    }
    for (auto& label : fields)
        controls.push_back(std::move(label));
}

/// List internal map names, including packages whose file name differs from the map.
/// Leave the packages out of the unit and artwork search.
bool list_maps(Runtime& runtime) {
    constexpr std::string_view extension = ".ota";
    constexpr std::string_view folder = "kmap/";
    auto& maps = runtime.maps;
    for (const auto& entry : runtime.store->find("maps\\*.ota")) {
        const auto& file = entry.name;
        if (file.size() <= extension.size())
            continue;
        const auto stem = file.substr(0, file.size() - extension.size());
        if (runtime.store->provider("maps/" + stem + ".tnt").kind != ProviderKind::none &&
            setup::map_within_played_side(*runtime.store, stem, runtime.played_side()))
            maps.push_back(stem);
    }
    for (const auto& root : runtime.store->loose_roots()) {
        for (const auto& path : kingdoms_map_packages(root)) {
            const auto opened = open_hpi_file(path);
            if (!opened.ok())
                continue;
            for (const auto& entry : opened.value->entries()) {
                const auto& file = entry.path;
                if (file.size() <= folder.size() + extension.size() ||
                    !same_archive_file_name(file.substr(0, folder.size()), folder) ||
                    !same_name(file.substr(file.size() - extension.size()), extension))
                    continue;
                const auto name =
                    file.substr(folder.size(), file.size() - folder.size() - extension.size());
                const auto ground = "kmap/" + name + ".tnt";
                const auto index = opened.value->lookup(ground);
                if (!index)
                    continue;
                const auto& node = opened.value->nodes()[*index];
                if (!node.directory() && setup::package_map_within_played_side(
                                             *opened.value, ground, node.size, runtime.played_side()
                                         ))
                    maps.push_back(name);
            }
        }
    }
    std::sort(maps.begin(), maps.end(), [](const auto& a, const auto& b) {
        return formats::tdf::compare_nocase(a.c_str(), b.c_str()) < 0;
    });
    maps.erase(std::unique(maps.begin(), maps.end(), same_name), maps.end());
    if (maps.empty() || maps.size() > INT32_MAX) {
        fail(runtime, "Could not list the installed skirmish maps.");
        return false;
    }
    auto& list = runtime.map_list;
    list.item_count = static_cast<int32_t>(maps.size());
    const auto start =
        std::ranges::find_if(maps, [](const auto& name) { return same_name(name, kSkirmishMap); });
    if (start != maps.end()) {
        *start = kSkirmishMap;
        list.selection = static_cast<int32_t>(start - maps.begin());
    }
    return true;
}

/// Both setup routes keep the chosen rules until the player leaves the room.
KingdomsMatchSettings& solo_rules(Runtime& runtime) {
    return runtime.room ? runtime.room->settings : runtime.skirmish_rules;
}

/// Fills the two seats and the match rules of the network room and of the room
/// a finished match returns to. The screen gives their positions in panel
/// coordinates, even inside a group or the map list.
bool prepare_setup(Runtime& runtime) {
    const auto* room = runtime.in_room ? runtime.lan.get() : nullptr;
    const auto rules = room ? room->settings() : solo_rules(runtime);
    const auto source = runtime.store->read_if_present("gamedata/sidedata.tdf");
    data::defs_sides::SideTable sides;
    if (!source || source->bytes.size() > UINT32_MAX ||
        !data::defs_sides::load_text(
            reinterpret_cast<const char*>(source->bytes.data()),
            static_cast<uint32_t>(source->bytes.size()),
            &sides,
            nullptr
        ) ||
        rules.side < 0 || rules.side >= sides.count || rules.enemy_side < 0 ||
        rules.enemy_side >= sides.count) {
        fail(runtime, "The two skirmish sides could not be read.");
        return false;
    }

    if (!room && runtime.maps.empty() && !list_maps(runtime))
        return false;
    if (runtime.playable_sides.empty()) {
        for (int32_t i = 0; i < sides.count; ++i)
            if (sides.sides[i].commander[0])
                runtime.playable_sides.emplace_back(static_cast<uint8_t>(i), sides.sides[i].name);
        runtime.seats = {sides.sides[rules.side].name, sides.sides[rules.enemy_side].name};
        if (runtime.room) {
            const auto selected = std::ranges::find_if(runtime.maps, [&](const auto& name) {
                return same_name(name, runtime.room->map);
            });
            if (selected == runtime.maps.end()) {
                fail(runtime, "The completed skirmish map is missing.");
                return false;
            }
            runtime.map_list.selection = static_cast<int32_t>(selected - runtime.maps.begin());
        }
    }

    if (runtime.room) {
        // The lobby already populated these controls, including the players' own
        // names and colours.
        runtime.room->show_choices(
            runtime.panel_root, runtime.maps.at(runtime.map_list.selection), runtime.seats, sides
        );
    }
    auto& controls = runtime.panel_root.children;
    std::vector<oa::formats::gui::Widget> fields;
    for (auto& control : controls) {
        if (room &&
            same_name(
                control.name.text, room->info(room->game().local_seat).host ? "ViewMap" : "Map"
            ))
            continue;
        if (room && same_name(control.name.text, "MapName"))
            caption(control, room->host_info().map_name);
        if (room && same_name(control.name.text, "MapDescription"))
            caption(control, room->host_info().map_name);
        if ((!room || runtime.choosing_map()) && same_name(control.name.text, "MapList")) {
            if (auto error = append_list_rows(
                    control,
                    runtime.choosing_map() ? "MapName" : "MapNameTemplate",
                    runtime.map_list,
                    fields,
                    [&](size_t index) -> const std::string& { return runtime.maps.at(index); }
                );
                !error.empty()) {
                fail(runtime, std::move(error));
                return false;
            }
            append_list_bar(control, fields, &runtime.map_list);
            continue;
        }
        if (runtime.room && control.kind == oa::formats::gui::Kind::check_box) {
            if (const auto value = setup_rule(control.name.text, rules)) {
                namespace face = oa::boneyards::ops::face;
                control.state = *value ? face::checked_up : face::unchecked_up;
            } else
                control.kind = oa::formats::gui::Kind::window;
        }
        if (runtime.room || control.kind != oa::formats::gui::Kind::group_box) {
            fields.push_back(std::move(control));
            continue;
        }
        const bool first = control.name.text == "0";
        const bool second = control.name.text == "1";
        const uint8_t slot = first ? 0 : 1;
        const auto colour = std::ranges::find_if(control.children, [](const auto& child) {
            return same_name(child.name.text, "PlayerColor");
        });
        bool show_labels = false;
        for (const auto& child : control.children)
            if (same_name(child.name.text, "NumberOfUnits") ||
                (child.kind == oa::formats::gui::Kind::check_box &&
                 setup_rule(child.name.text, rules)))
                show_labels = true;
        for (auto& child : control.children) {
            if (same_name(child.name.text, "PlayerName") && (first || second))
                caption(child, room->game().players[slot].name);
            else if (same_name(child.name.text, "PlayerSide") && (first || second)) {
                const std::string side = sides.sides[first ? rules.side : rules.enemy_side].name;
                // The room has a narrower side column. Use the gap up to the colour swatch.
                if (colour != control.children.end() && colour->x > child.x)
                    child.width = colour->x - child.x;
                caption(child, side);
                if (child.state >= 0 && static_cast<size_t>(child.state) < child.texts.size()) {
                    const auto text = child.texts[static_cast<size_t>(child.state)].text;
                    for (auto& line : child.texts)
                        line.text = text;
                }
            } else if (same_name(child.name.text, "PlayerReady") && (first || second)) {
                namespace face = oa::boneyards::ops::face;
                child.hittable = first && !room->info(slot).host;
                constexpr uint8_t ready_flag = 0x20;
                child.state = (room->info(slot).session_flags & ready_flag) ? face::checked_up
                                                                            : face::unchecked_up;
            } else if (room && same_name(child.name.text, "PlayerTeam") && (first || second)) {
                child.enabled = true;
                child.hittable = first;
                const uint8_t clamped = std::min(room->seat_team(slot), ui::multiplayer::no_team);
                child.state = ui::multiplayer::team_stage_base + static_cast<int32_t>(clamped);
            } else if (same_name(child.name.text, "NumberOfUnits"))
                caption(child, std::to_string(rules.unit_modulus));
            else if (child.kind == oa::formats::gui::Kind::check_box) {
                const auto value = setup_rule(child.name.text, rules);
                if (!value)
                    continue;
                namespace face = oa::boneyards::ops::face;
                child.state = *value ? face::checked_up : face::unchecked_up;
            } else if (!show_labels || child.kind != oa::formats::gui::Kind::static_widget)
                continue;
            fields.push_back(std::move(child));
        }
    }
    controls = std::move(fields);
    return true;
}

/// Names the battle room's panel: a battle the War Room launched meets in
/// the online room, every other network game in the plain one.
///
/// @param runtime the run
/// @return the panel's file name without its folder
const char* room_panel(const Runtime& runtime) {
    return runtime.war_room_launch_active ? "bybattlemenumulti" : "battlemenumulti";
}

/// Opens a panel from the mounted installation, preserving the main menu.
bool open_panel(
    Runtime& runtime,
    const char* name,
    Destination next = Destination::pause,
    oa::formats::gui::Widget* prepared = nullptr
) {
    if (runtime.room && same_name(name, kSkirmishScreen))
        runtime.panel_root = runtime.room->panel;
    else if (prepared) {
        // The menu has already loaded and initialized these controls.
        runtime.panel_root = std::move(*prepared);
    } else if (auto error = read_panel(*runtime.store, name, runtime.panel_root); !error.empty()) {
        fail(runtime, std::move(error));
        return false;
    }
    runtime.single_player = std::string_view(name) == "f2menusingleplayer";
    runtime.in_setup = same_name(name, kSkirmishScreen);
    runtime.map_picture.reset();
    runtime.viewing_map = same_name(name, "viewmap");
    const bool choosing_map = same_name(name, "choosemap");
    const bool map_dialog = choosing_map || runtime.viewing_map;
    const bool address = same_name(name, "entertcpipaddress");
    if (!map_dialog && !address)
        runtime.lan_background.reset();
    const bool opening = !runtime.lan_background && (map_dialog || address);
    if (opening)
        runtime.lan_background = runtime.composed;
    if (opening && choosing_map) {
        const auto current = std::ranges::find_if(runtime.maps, [&](const auto& item) {
            return same_name(item, runtime.lan->host_info().map_name);
        });
        if (current != runtime.maps.end())
            runtime.map_list.selection = static_cast<int32_t>(current - runtime.maps.begin());
    }
    runtime.in_room = map_dialog || same_name(name, room_panel(runtime));
    runtime.in_multiplayer = runtime.in_room || address || same_name(name, "selectgame");
    if ((runtime.in_setup || runtime.in_multiplayer) && !prepare_captions(runtime))
        return false;
    if (runtime.in_multiplayer && !runtime.in_room && !address && runtime.lan &&
        runtime.lan->stage() <= LanStage::listed)
        show_listing(runtime);
    if ((runtime.in_setup || runtime.in_room) && !prepare_setup(runtime))
        return false;
    if (map_dialog)
        runtime.map_picture.emplace().read(
            *runtime.store,
            runtime.viewing_map ? std::string(runtime.lan->host_info().map_name)
                                : runtime.maps.at(runtime.map_list.selection),
            runtime.played_side()
        );
    if (!runtime.in_setup && !runtime.in_multiplayer && next == Destination::pause &&
        runtime.binding && runtime.pause_mode == SaveMode::multiplayer &&
        !runtime.binding->control_enabled()) {
        for (auto& widget : runtime.panel_root.children) {
            if (widget.name.text == "Control") {
                widget.state = 0;
                widget.enabled = false;
                widget.hittable = false;
            }
        }
    }
    if (next == Destination::confirm_exit) {
        auto& children = runtime.panel_root.children;
        const auto message = std::find_if(children.begin(), children.end(), [](const auto& child) {
            return child.name.text == "Message";
        });
        if (message == children.end() ||
            static_cast<size_t>(message->state) >= message->texts.size()) {
            fail(runtime, "The exit question has no message field.");
            return false;
        }
        auto& caption = message->texts[static_cast<size_t>(message->state)];
        set_hover_text(
            caption,
            cross_platform_caption(ui::language::wording(nullptr, "SURRENDER_BATTLE_TO_WINDOWS"))
        );
        runtime.pending.push_back(caption.text.text);
    }
    runtime.dialog = next;
    // The room's panel is made again whenever the other player changes a setting.
    const auto chat = runtime.menu && runtime.menu->chatting() ? runtime.menu->edit_text() : "";
    // A panel can replace another over the same covered menu. The pointer is
    // where the last live panel left it. A paused battle has neither menu.
    const auto* previous = runtime.menu ? runtime.menu.get() : runtime.covered_menu.get();
    MenuEvent pointer{MenuEvent::Kind::move};
    if (previous) {
        pointer.x = previous->pointer_x();
        pointer.y = previous->pointer_y();
    }
    if (!runtime.covered_menu)
        runtime.covered_menu = std::move(runtime.menu);
    if (map_dialog)
        runtime.menu = std::make_unique<MenuInput>(
            runtime.panel_root,
            nullptr,
            nullptr,
            runtime.sound.get(),
            false,
            runtime.lan->host_info().map_name,
            runtime.viewing_map ? std::string_view{}
                                : std::string_view(runtime.maps.at(runtime.map_list.selection))
        );
    else
        runtime.menu =
            std::make_unique<MenuInput>(runtime.panel_root, nullptr, nullptr, runtime.sound.get());
    if (!chat.empty())
        runtime.menu->set_chat(chat, {});
    if (runtime.in_setup)
        runtime.menu->bind_skirmish(solo_rules(runtime));
    if (address) {
        if (!runtime.lan) {
            runtime.lan = std::make_unique<LanRoom>(false, std::cout);
            runtime.lan->set_loadout(
                runtime.profile.get(), runtime.mutators, runtime.mutators_folder
            );
        }
        if (const auto given = oa::platform::environment_value("OA_KINGDOMS_JOIN_ADDRESS"))
            runtime.menu->set_address_text(*given);
        else
            runtime.menu->exchange_address(runtime.lan->state().game, runtime.options, true);
    }
    // A battle's own menu handles its Options and Game Information buttons.
    if (!runtime.in_setup && !runtime.in_multiplayer && runtime.options_installed &&
        !runtime.binding)
        runtime.menu->enable_options();
    if (runtime.in_setup || runtime.in_multiplayer) {
        (void)runtime.menu->handle(pointer);
        runtime.pending.push_back(
            runtime.in_multiplayer ? std::string("Multiplayer screen ") + name
                                   : "Skirmish setup: " + runtime.seats.player + " against " +
                                         runtime.seats.computer + "."
        );
    }
    runtime.overlay.open_menu(name, {runtime.screen.width, runtime.screen.height});
    return true;
}

bool launch_failed(Runtime& runtime, std::string problem);

/// Opens the battle room's panel, or opens it again after a choice in the
/// room. The online room comes from the lobby, with the line the player is
/// typing kept in its chat field.
///
/// @param[in,out] runtime the run
/// @return false when the panel cannot be opened; an installation without the
///         online room ends the launch and shows the War Room instead
bool open_room(Runtime& runtime) {
    if (!runtime.war_room_launch_active)
        return open_panel(runtime, room_panel(runtime));
    auto& panels = *runtime.panels;
    constexpr int32_t network_game = 1;
    constexpr uint32_t online = 1;
    panels.open(
        menu::Destination::machine,
        panels.reserve(sizeof(netgame::lobby::BattleRoomMenu)),
        network_game,
        online
    );
    // The panel is shown from here, not from a click on the main menu.
    (void)panels.take();
    if (!panels.problem.empty() || !panels.root) {
        auto problem = std::exchange(panels.problem, {});
        if (problem.empty())
            problem = "This installation has no online battle room.";
        return launch_failed(runtime, std::move(problem));
    }
    for (auto& control : panels.root->children)
        if (same_name(control.name.text, "Chat"))
            control.edit_text.text = runtime.room_chat.typed;
    return open_panel(runtime, room_panel(runtime), Destination::pause, &*panels.root);
}

/// Opens what lies under a map or address dialog.
///
/// @param[in,out] runtime the run
/// @return false when the panel cannot be opened
bool close_room_dialog(Runtime& runtime) {
    return runtime.in_room ? open_room(runtime) : open_panel(runtime, "selectgame");
}

/// Only the preview uses the play button under the pointer to select a panel.
bool open_pause(Runtime& runtime) {
    if (runtime.showing_battle)
        runtime.binding.emplace(live_battle_menus(*runtime.battle, *runtime.launch));
    if (runtime.binding) {
        if (!runtime.binding->open(runtime.pause_mode)) {
            fail(runtime, "The battle desktop could not open F2.");
            return false;
        }
    } else {
        const auto hover = runtime.menu->hover_name();
        runtime.pause_mode = runtime.saves                      ? runtime.saves->mode
                             : same_name(hover, "PlayComputer") ? SaveMode::skirmish
                             : same_name(hover, "PlayPlayer")   ? SaveMode::multiplayer
                                                                : SaveMode::campaign;
    }
    if (runtime.showing_battle)
        runtime.paused = std::make_unique<PausedBattle>(runtime);
    return open_panel(runtime, menus::resource(runtime.pause_mode, Destination::pause));
}

/// Opens the battle that plays the readied recording.
/// @param[in,out] runtime the run, which keeps the recording while its battle is open
/// @param watch the recording
/// @return why the battle could not start, empty when it is on screen
std::string
start_watch(Runtime& runtime, std::unique_ptr<oa::kingdoms::session::demo::Watch> watch) {
    release_menu_pictures(runtime);
    auto battle = begin_battle(runtime.options, true, live_pace(runtime));
    std::string report;
    const auto problem = check_terrain(
        runtime.keyboard,
        *runtime.store,
        watch->map,
        false,
        std::size_t{0},
        runtime.frame,
        report,
        runtime.match_completed,
        runtime.seed,
        runtime.trace_digest,
        nullptr,
        false,
        &runtime.ground,
        battle.get(),
        nullptr,
        nullptr,
        runtime.sound.get(),
        nullptr,
        runtime.options.language(),
        nullptr,
        runtime.profile.get(),
        {},
        runtime.mutators_folder,
        true,
        {},
        runtime.user_folder,
        watch->map,
        {},
        watch.get(),
        options::show_blood(runtime.options)
    );
    if (!report.empty())
        runtime.pending.push_back(std::move(report));
    if (!problem.empty())
        return problem;
    if (!runtime.match_completed)
        return "The recorded battle did not start.";
    runtime.watch = std::move(watch);
    enter_battle(runtime, std::move(battle));
    runtime.overlay.open_menu(
        battle_parent(runtime), {runtime.screen.width, runtime.screen.height}
    );
    return {};
}

/// Fills a row of the Recordings screen from its file.
/// @param[in,out] item the row, whose file is set
void describe_listed(multiplayer::Recording& item) {
    namespace recording = oa::kingdoms::session::recording;
    recording::Summary seen;
    if (!recording::summarise_game(item.file, seen)) {
        const auto read = recording::read_file(item.file);
        recording::describe_recording(read, seen.players, seen.length, seen.refusal);
        seen.map = read.map;
        seen.game = read.game;
        seen.player = read.player;
        seen.relayed = read.relayed;
    }
    item.map = std::move(seen.map);
    item.players = std::move(seen.players);
    item.length = std::move(seen.length);
    item.refusal = std::move(seen.refusal);
    item.relay = seen.relayed;
    if (seen.relayed && !seen.game.empty())
        item.title =
            "Core Prime: game " + seen.game + (seen.player.empty() ? "" : ", " + seen.player);
}

/// Fills in the map picture of the recording the Recordings screen shows.
/// @param context the run, as the session's owner
/// @param[in,out] item the recording, whose map is named
void picture_listed(void* context, multiplayer::Recording& item) {
    const auto& runtime = *static_cast<const Runtime*>(context);
    if (!runtime.store)
        return;
    ui::screens_skirmish::Preview map;
    map.read(*runtime.store, item.map, runtime.played_side());
    if (map.image.palette_indices.empty())
        return;
    formats::gui::Widget card{};
    card.width = 140;
    card.height = 90;
    Frame drawn(card.width, card.height);
    map.draw(drawn, card);
    item.width = static_cast<uint32_t>(card.width);
    item.height = static_cast<uint32_t>(card.height);
    item.thumbnail.clear();
    for (const auto sample :
         std::span(drawn.pixels(), static_cast<std::size_t>(drawn.pixel_count()))) {
        const auto colour = present::output::expand_sample(sample);
        item.thumbnail.insert(
            item.thumbnail.end(), {colour.red, colour.green, colour.blue, UINT8_MAX}
        );
    }
}

/// Starts the recording chosen on the Recordings screen.
/// @param context the run, as the session's owner
/// @param path recording chosen on the Recordings screen
/// @return why the recording could not be played, empty when its battle is open
std::string watch_recording(void* context, const std::filesystem::path& path) {
    auto& runtime = *static_cast<Runtime*>(context);
    if (!runtime.store)
        return "Playback is unavailable.";
    auto file = path;
    if (path.extension() == ".cgr1") {
        auto made = oa::kingdoms::session::recorder::import_relay_log(path, OA_ENGINE_VERSION);
        if (!made.problem.empty())
            return made.problem;
        if (made.logs != 0)
            runtime.pending.push_back(
                "Imported " + std::to_string(made.logs) + " relay logs into " +
                oa::platform::path_to_utf8(made.file.filename()) + "."
            );
        file = std::move(made.file);
    }
    std::unique_ptr<oa::kingdoms::session::demo::Watch> watch;
    if (auto problem = ready_watch(runtime, file, watch); !problem.empty())
        return problem;
    if (auto problem = start_watch(runtime, std::move(watch)); !problem.empty())
        return problem;
    // The battle draws and reads its own menus until the player stops watching.
    runtime.recordings = std::move(runtime.opponents);
    runtime.covered_menu.reset();
    return {};
}

/// Leaves the recording. The Recordings screen returns when it started the
/// battle, and the main menu otherwise.
/// @param[in,out] runtime the run whose battle plays the recording
/// @param problem why the recording stopped by itself, for the Recordings screen to show
bool stop_watching(Runtime& runtime, std::string problem = {}) {
    runtime.pending.emplace_back("Stop watching");
    if (runtime.battle)
        runtime.pending.push_back(watched_units(*runtime.battle));
    runtime.playback_menu = false;
    if (runtime.paused) {
        const auto paused = std::move(runtime.paused);
        paused->restore(runtime);
    }
    runtime.covered_menu.reset();
    runtime.dialog = Destination::pause;
    release_battle(runtime);
    runtime.watch.reset();
    if (!runtime.recordings)
        return open_main_menu(runtime, runtime.script.earlier_menu);
    runtime.opponents = std::move(runtime.recordings);
    runtime.in_multiplayer = true;
    runtime.pending.emplace_back("Multiplayer screen " + std::string(runtime.opponents->current()));
    if (!problem.empty()) {
        runtime.pending.push_back(problem);
        runtime.opponents->refuse(std::move(problem));
    }
    runtime.overlay.open_menu("selectgame", {runtime.screen.width, runtime.screen.height});
    if (!compose_menu(runtime))
        return false;
    return draw_pointer(runtime);
}

/// Draws the playback menu over the frozen battle and routes its buttons.
bool open_playback_menu(Runtime& runtime) {
    if (!runtime.paused) {
        if (!runtime.frame) {
            fail(runtime, "The playback menu has no battle picture.");
            return false;
        }
        auto underneath = runtime.menu;
        runtime.paused = std::make_unique<PausedBattle>(runtime);
        if (!runtime.covered_menu)
            runtime.covered_menu = std::move(underneath);
    }
    if (auto error = read_panel(*runtime.store, battle_screens::playback_art(), runtime.panel_root);
        !error.empty()) {
        fail(runtime, std::move(error));
        return false;
    }
    if (!battle_screens::prepare_replay(runtime.panel_root)) {
        fail(runtime, "The playback menu is missing a button.");
        return false;
    }
    // The session owner sits between the asset store and the mixer.
    runtime.menu =
        std::make_shared<MenuInput>(runtime.panel_root, nullptr, nullptr, runtime.sound.get());
    if (!runtime.covered_menu)
        runtime.covered_menu = runtime.menu;
    runtime.dialog = Destination::pause;
    runtime.playback_menu = true;
    runtime.in_setup = false;
    runtime.in_multiplayer = false;
    runtime.pending.emplace_back(std::string("Playback menu ") + battle_screens::playback_name());
    const auto size = oa::ui::kit::Point{runtime.frame->width(), runtime.frame->height()};
    runtime.overlay.open_menu(battle_screens::playback_name(), size);
    return compose_menu(runtime) && draw_pointer(runtime);
}

/// Ends a battle the War Room launched, wherever it stands: the search for
/// its host, its open room or the battle itself. Every way out of a launch
/// comes through here, so none leaves a room or a route behind.
///
/// @param[in,out] runtime the run
/// @return what the launch's route reports as it is removed
WarRoomLaunchEnd end_launch(Runtime& runtime) {
    runtime.lan.reset();
    runtime.in_room = false;
    runtime.war_room_launch_active = false;
    runtime.launch_opening = false;
    runtime.launch_plan.reset();
    runtime.room_chat = {};
    WarRoomLaunchEnd end{};
    end_war_room_launch(runtime.online_table, &end);
    return end;
}

/// Leaves the War Room and any battle it launched.
///
/// @param[in,out] runtime the run
void leave_online(Runtime& runtime) {
    if (runtime.war_room_launch_active) {
        (void)end_launch(runtime);
        std::cout << "Kingdoms war room launch: cancelled with the War Room\n" << std::flush;
    }
    if (std::exchange(runtime.in_war_room, false))
        leave_war_room(runtime.online_table);
}

/// Shows the War Room again after a launched battle or its room.
///
/// @param[in,out] runtime the run
void show_war_room(Runtime& runtime) {
    runtime.in_war_room = true;
    runtime.lan_background.reset();
    if (!runtime.opponents)
        runtime.opponents = std::make_unique<multiplayer::Screens>(*runtime.store, runtime.session);
    runtime.opponents->open("byupdateconsole");
    runtime.pending.emplace_back("Multiplayer screen byupdateconsole");
}

/// Ends a launched battle that could not be played and shows the player
/// the reason in the War Room. A scripted run fails with it instead.
///
/// @param[in,out] runtime the run
/// @param problem the reason the battle could not be played
/// @return true when the frame changed
bool launch_failed(Runtime& runtime, std::string problem) {
    (void)end_launch(runtime);
    if (runtime.headless && !runtime.opponents) {
        fail(runtime, std::move(problem));
        return false;
    }
    show_war_room(runtime);
    runtime.opponents->refuse(std::move(problem));
    runtime.pending.emplace_back(runtime.opponents->notice());
    return true;
}

/// Restores the main menu after Previous or Resume.
void close_panel(Runtime& runtime) {
    leave_online(runtime);
    if (runtime.in_setup || runtime.story || runtime.in_multiplayer)
        runtime.sound->prepare_menu();
    if (runtime.in_setup || runtime.in_multiplayer || runtime.story) {
        runtime.story.reset();
        runtime.in_setup = false;
        runtime.playable_sides.clear();
        runtime.maps.clear();
        runtime.map_list = {};
        runtime.lan_background.reset();
        runtime.in_multiplayer = false;
        runtime.in_room = false;
        runtime.lan.reset();
        runtime.covered_menu = std::make_unique<MenuInput>(
            runtime.root, nullptr, runtime.panels.get(), runtime.sound.get()
        );
        if (runtime.options_installed)
            runtime.covered_menu->enable_options();
        // A score panel returns to a fresh main menu, including its pointer.
        if (runtime.room)
            runtime.room.reset();
        else
            (void)runtime.covered_menu->handle(
                {MenuEvent::Kind::move, runtime.menu->pointer_x(), runtime.menu->pointer_y()}
            );
    }
    runtime.menu = std::move(runtime.covered_menu);
    runtime.panel_root = oa::formats::gui::Widget{};
    runtime.overlay.open_menu(
        runtime.script.earlier_menu ? "mainmenu" : "mainmenu1",
        {runtime.screen.width, runtime.screen.height}
    );
}

/// Keeps the previous desktop until the player returns from the panel.
void enter_panel(Runtime& runtime) {
    auto& panels = *runtime.panels;
    runtime.covered_menu = std::move(runtime.menu);
    runtime.menu = std::make_unique<MenuInput>(*panels.root, nullptr, nullptr, runtime.sound.get());
}

/// A name or an answer typed with the click. Escape still skips the film.
bool typed_for_the_next_screen(const MenuEvent& event) {
    if (event.kind != MenuEvent::Kind::key || event.system)
        return false;
    constexpr int32_t last_character = 0x10ffff;
    constexpr int32_t escape = 0x1b;
    const bool surrogate = event.key >= 0xd800 && event.key <= 0xdfff;
    return event.key > 0 && event.key <= last_character && !surrogate && event.key != escape;
}

/// Plays the film the menu session selected and records how it ended.
bool play_menu_film(Runtime& runtime, const menu::Selection& choice) {
    if (choice.movie.empty())
        return true;
    runtime.hover.reset();
    // The film stops on Escape. Letters and Enter belong to the screen it opens.
    std::deque<MenuEvent> typed;
    std::deque<MenuEvent> during;
    for (const auto& event : runtime.cinema.input) {
        if (typed_for_the_next_screen(event))
            typed.push_back(event);
        else
            during.push_back(event);
    }
    runtime.cinema.input = std::move(during);
    auto movies = runtime.cinema.screens(*runtime.store);
    (void)movies.video_play_bink(choice.movie);
    if (!typed.empty()) {
        typed.insert(typed.end(), runtime.cinema.input.begin(), runtime.cinema.input.end());
        runtime.cinema.input = std::move(typed);
    }
    if (runtime.panels)
        runtime.panels->finish_movie();
    if (runtime.cinema.failure)
        std::rethrow_exception(runtime.cinema.failure);
    if (runtime.cinema.quit)
        return false;
    runtime.pending.push_back(
        runtime.cinema.film.empty() ? "Cannot play " + std::string(choice.movie)
                                    : runtime.cinema.film + " finished."
    );
    return true;
}

/// The profile dialog the open book asked for.
const char* campaign_chooser(const Runtime& runtime) {
    const bool several = runtime.story && runtime.story->books.size() > 1;
    const bool combined = runtime.store->file_size("guis/playercampaigndialogue.gui") != 0;
    const bool single = runtime.store->file_size("guis/playerdialogue.gui") != 0;
    return (several && combined) || !single ? "guis/playercampaigndialogue.gui"
                                            : "guis/playerdialogue.gui";
}

/// Open the selected resource above the menu. Keep the previous desktop
/// until the player returns, including the first visit to the book.
bool open_choice(Runtime& runtime, const menu::Selection& choice) {
    auto& panels = *runtime.panels;
    if (!choice.panel.empty()) {
        if (!panels.problem.empty()) {
            fail(runtime, panels.problem);
            return false;
        }
        if (!panels.root) {
            runtime.pending.push_back("Missing screen " + std::string(choice.panel));
        } else {
            runtime.pending.push_back("Opened " + std::string(choice.panel));
            if (choice.destination == menu::Destination::machine)
                return open_setup(runtime, kSkirmishScreen);
            if (choice.destination == menu::Destination::opponent)
                return open_panel(runtime, "selectgame", Destination::pause, &*panels.root);
            runtime.destination = choice.destination;
        }
    }
    if (!choice.movie.empty()) {
        runtime.hover.reset();
        auto& cinema = runtime.cinema;
        auto movies = cinema.screens(*runtime.store);
        const bool credits = choice.movie == media::video::credits_movie;
        // The menu session paused its own stream before handing us the film.
        (void)movies.video_play_bink(choice.movie);
        panels.finish_movie();
        if (cinema.failure)
            std::rethrow_exception(cinema.failure);
        if (cinema.quit)
            return false;
        if (credits) {
            runtime.pending.emplace_back(
                cinema.film.empty()
                    ? "Credits could not be displayed."
                    : cinema.film + " finished. " +
                          (runtime.script.earlier_menu ? "MainMenu.gui" : "MainMenu1.gui")
            );
            return true;
        }
        runtime.pending.push_back(
            cinema.film.empty() ? "Cannot play " + std::string(choice.movie)
                                : cinema.film + " finished."
        );
    }
    if (runtime.destination == menu::Destination::none)
        return false;
    enter_panel(runtime);
    return true;
}

void release_battle(Runtime& runtime);

const char* battle_parent(const Runtime& runtime) {
    if (runtime.in_room)
        return room_panel(runtime);
    return runtime.story ? "bod" : kSkirmishScreen;
}

/// Delivers the choice after the desktop has released the clicked button.
bool follow_dialog(Runtime& runtime, std::string_view button) {
    if (runtime.playback_menu) {
        if (button == "Exit")
            return stop_watching(runtime);
        if (button == "OAButton")
            return runtime.overlay.handle(settings::Action::open_settings);
        if (button == "Diplomacy" || button == "Control")
            return false;
    }
    if (runtime.paused && !runtime.binding && !runtime.playback_menu) {
        // The native desktop still owns both dialogs and the original click.
        if (button != "Yes" && button != "No")
            return false;
        auto paused = std::move(runtime.paused);
        paused->restore(runtime);
        const MenuEvent answer{
            button == "Yes" ? MenuEvent::Kind::accept_exit : MenuEvent::Kind::decline_exit
        };
        if (battle_input(*runtime.battle, answer, runtime.pending) == BattleAction::quit) {
            release_battle(runtime);
            runtime.pending.emplace_back("Exit confirmed: the game ends.");
            runtime.dialog = Destination::quit;
        } else {
            runtime.dialog = Destination::exit;
            runtime.overlay.open_menu(
                menus::resource(runtime.pause_mode, runtime.dialog),
                {runtime.frame->width(), runtime.frame->height()}
            );
        }
        return true;
    }
    const auto next = runtime.binding ? runtime.binding->activate(runtime.dialog, button)
                                      : menus::preview(runtime.pause_mode, runtime.dialog, button);
    if (next == runtime.dialog)
        return false;
    if (next == Destination::resume && runtime.paused) {
        if (runtime.playback_menu) {
            runtime.playback_menu = false;
            runtime.covered_menu.reset();
        }
        auto paused = std::move(runtime.paused);
        paused->restore(runtime);
        runtime.binding.reset();
        runtime.overlay.open_menu(
            battle_parent(runtime), {runtime.screen.width, runtime.screen.height}
        );
        return true;
    }
    switch (next) {
    case Destination::quit:
        runtime.pending.emplace_back("Exit confirmed: the game ends.");
        runtime.dialog = next;
        break;
    case Destination::restart:
        if (!runtime.binding)
            runtime.pending.emplace_back(
                "Restart requested. The preview has no battle to restart."
            );
        [[fallthrough]];
    case Destination::main_menu:
    case Destination::resume:
        // The match and the frontend now own the next frame.
        if (runtime.binding)
            runtime.dialog = next;
        else
            close_panel(runtime);
        break;
    default:
        if (runtime.playback_menu && next == Destination::pause)
            return open_playback_menu(runtime);
        return open_panel(runtime, menus::resource(runtime.pause_mode, next), next);
    }
    return true;
}

/// Keep the live session and the saved profile on the same sound and mouse choices.
void set_game_options(
    platform::Options& options, const oa::ui::engine_settings::EngineSettings& chosen
) {
    // Controls has one effects slider. Leave a disabled profile's stored level alone
    // until the player raises that slider.
    const bool enabled = options.flag("SoundOptions", "SoundMode", true);
    if (enabled || chosen.effects_volume) {
        options.set_dword("SoundOptions", "SoundVolume", chosen.effects_volume);
        if (!enabled)
            options.set_flag("SoundOptions", "SoundMode", true);
    }
    options.set_dword("MusicOptions", "MusicVolume", chosen.music_volume);
    options.set_flag("MusicOptions", "MusicOn", chosen.music_enabled);
    options.set_flag("SoundOptions", "SpeechFXOn", chosen.unit_speech);
    options.set_flag("InterfaceOptions", "UseLeftClickIface", chosen.left_click_orders);
}

/// Writes this game's own options into the player's profile. The options
/// were read with the whole profile when the game started, so the settings
/// both games share are left as the profile has them now.
void save_game_options(const Runtime& runtime) {
    if (!runtime.preferences_file)
        return;
    auto entries = prefs::load(*runtime.preferences_file);
    for (const auto& [name, value] : runtime.options.preference_entries())
        if (!name.starts_with("open-annihilation.") && name.find('|') == std::string::npos)
            entries[name] = value;
    prefs::save(*runtime.preferences_file, entries);
}

/// Gives the overlay first use of its navigation keys, pad buttons and taps.
bool settings_event(settings::Overlay& overlay, const MenuEvent& event, BattleKeyboard& keyboard) {
    using Button = oa::app::automation::PadButton;
    using settings::Key;
    using settings::PadButton;
    if (event.kind == MenuEvent::Kind::release)
        return overlay.release(event.x, event.y);
    if (event.kind == MenuEvent::Kind::press)
        return overlay.touch(event.x, event.y);
    if (event.kind == MenuEvent::Kind::pad) {
        // A release is not a second press. The battle overlay reads it itself.
        if (event.released)
            return false;
        switch (static_cast<Button>(event.key)) {
        case Button::a:
            return overlay.pad(PadButton::accept);
        case Button::b:
            return overlay.pad(PadButton::cancel);
        case Button::up:
            return overlay.pad(PadButton::up);
        case Button::down:
            return overlay.pad(PadButton::down);
        case Button::lb:
        case Button::left:
            return overlay.pad(PadButton::left);
        case Button::rb:
        case Button::right:
            return overlay.pad(PadButton::right);
        default:
            return false;
        }
    }
    if (event.kind == MenuEvent::Kind::key) {
        switch (event.key) {
        case menu_keys::settings:
            return event.settings_shortcut && overlay.open_settings();
        case menu_keys::left:
            return overlay.key(Key::left);
        case menu_keys::right:
            return overlay.key(Key::right);
        case menu_keys::up:
            return overlay.key(Key::up);
        case menu_keys::down:
            return overlay.key(Key::down);
        case menu_keys::tab: {
            constexpr int32_t shift_key = ui::gui::toolkit_rules::keys().shift;
            return overlay.key(keyboard.held(shift_key) ? Key::back_tab : Key::tab);
        }
        case menu_keys::page_up:
            return overlay.key(Key::page_up);
        case menu_keys::page_down:
            return overlay.key(Key::page_down);
        case menu_keys::home:
            return overlay.key(Key::home);
        case menu_keys::end:
            return overlay.key(Key::end);
        case menu_keys::escape:
            return overlay.key(Key::escape);
        case menu_keys::enter:
            return overlay.key(Key::enter);
        case ' ':
            return overlay.key(Key::space);
        default:
            return false;
        }
    }
    return false;
}

/// The F2 preview has no active map. Use the player's setup choices until
/// the battle supplies the actual settings and map name.
std::vector<options::Row> preview_settings(const Runtime& runtime) {
    const auto& profile = runtime.options;
    KingdomsMatchSettings match{};
    match.los_on = profile.flag("GameOptions", "LosOn", true);
    match.mapping_on = profile.flag("GameOptions", "MappingOn", true);
    match.random_start_locations = profile.flag("GameOptions", "RandomStartLocations", false);
    match.monarch_death = profile.flag("GameOptions", "MonarchDeath", true);
    match.unit_modulus = static_cast<int32_t>(
        profile.clamped_dword("GameOptions", "FavoriteUnitsPerPlayer", 20, 500, 150)
    );
    std::vector<options::Row> rows;
    ui::ingame_menus::settings_rows(
        match,
        runtime.single_player,
        [] { return ""; },
        [](const char* name) { return name; },
        [&](const char* key, const char* value) { rows.push_back({key, value}); }
    );
    return rows;
}

/// Dismiss the chooser while retaining the underlying battle hold.
void finish_chooser(Runtime& runtime) {
    const auto action = runtime.chooser->action();
    if (action == Chooser::Action::none)
        return;
    const auto& message = runtime.chooser->notice();
    if (!message.empty()) {
        if (runtime.story && !runtime.battle) {
            runtime.story->show_notice(message);
            runtime.pending.push_back(runtime.story->notice);
        } else
            runtime.pending.push_back(message);
    }
    runtime.chooser.reset();
    runtime.dragging = false;
    if (action == Chooser::Action::corrupt && !runtime.battle && !runtime.story &&
        !runtime.skirmish)
        close_panel(runtime);
}

/// Keep the paused menu behind the dialog, with the same pointer and no click through.
bool chooser_event(Runtime& runtime, const MenuEvent& event) {
    ui::gui::WindowMessage message{};
    if (!chooser_message(event, runtime.dragging, message))
        return false;
    if (!runtime.battle && event.kind == MenuEvent::Kind::move)
        (void)runtime.menu->handle(event);
    runtime.chooser->input(message);
    // Load replaces the battle that received the last mouse motion.
    if (runtime.chooser->action() == Chooser::Action::load && runtime.showing_battle &&
        runtime.battle)
        track_menu_pointer(*runtime.battle, runtime.battle_x, runtime.battle_y, event.focused);
    finish_chooser(runtime);
    return true;
}

bool start_chapter(Runtime& runtime, const char* saved = nullptr);
bool resume_skirmish(Runtime& runtime, const char* path);
bool return_from_battle(Runtime& runtime);

/// Opens the saved games for setup, a campaign book, a paused battle or a menu preview.
void open_chooser(Runtime& runtime, std::string_view button) {
    SaveSession session;
    if (runtime.saves) {
        session = *runtime.saves;
        session.mode = runtime.pause_mode;
    } else {
        const auto& game = oa::platform::kingdoms();
        // The demo counts its saves in its own folder (demo.cpp), so `--user-folder` moves only
        // the full game's.
        session.folder = runtime.demo
                             ? oa::platform::preferences::default_user_folder() /
                                   game.demo_bundle_id / oa::platform::application().saves_folder
                             : player_saves_folder(runtime, game.id);
        session.mode = runtime.pause_mode;
        if (runtime.in_room) {
            runtime.pending.emplace_back("This battle has no handler for " + std::string(button));
            return;
        }
        if (runtime.story) {
            session.mode = SaveMode::campaign;
            session.player = runtime.story->journal.player();
            session.chapter = [&runtime](std::string_view book, std::string_view mission) {
                return runtime.story->find_chapter(*runtime.store, book, mission).has_value();
            };
            if (session.player.empty() || session.player.front() == '.' ||
                session.player.find_first_of("/\\:") != std::string::npos) {
                runtime.pending.emplace_back("Invalid saved game profile name.");
                return;
            }
            session.folder /= oa::platform::path_from_utf8(session.player);
        } else if (runtime.battle) {
            session.mode = SaveMode::skirmish;
        }
        session.accept = [&runtime](const SaveRequest& request) {
            const auto path = oa::platform::path_to_utf8(request.path);
            if (request.loading && !resume_file_readable(path.c_str())) {
                runtime.pending.emplace_back("SAVED_GAME_CURRUPT");
                return;
            }
            if (runtime.story) {
                if (request.loading) {
                    (void)start_chapter(runtime, path.c_str());
                    return;
                }
                if (runtime.battle && save_chapter(*runtime.battle, path.c_str()))
                    runtime.pending.emplace_back("Saved chapter to " + path);
                else
                    runtime.pending.emplace_back("Could not save chapter to " + path);
                return;
            }
            if (!request.loading && runtime.battle) {
                if (save_match(*runtime.battle, path.c_str()))
                    runtime.pending.emplace_back("Saved battle to " + path);
                else
                    runtime.pending.emplace_back("Could not save battle to " + path);
                return;
            }
            if (request.loading) {
                if (runtime.showing_battle && !return_from_battle(runtime))
                    return;
                if (!resume_skirmish(runtime, path.c_str()))
                    runtime.pending.emplace_back("Choose a saved skirmish.");
                return;
            }
            const char* mode = request.mode == SaveMode::campaign      ? "campaign"
                               : request.mode == SaveMode::multiplayer ? "multiplayer"
                                                                       : "skirmish";
            runtime.pending.emplace_back(std::string("OA save ") + mode + " " + path);
            runtime.pending.emplace_back("The preview has no battle to save or resume.");
        };
    }
    // The returned room and a fresh skirmish setup load skirmish saves, even
    // when the caller supplied a session for another kind of battle.
    if (runtime.in_setup && !runtime.battle)
        session.mode = SaveMode::skirmish;
    runtime.chooser = std::make_unique<Chooser>(*runtime.store, std::move(session), button);
    if (runtime.chooser->action() == Chooser::Action::none)
        runtime.pending.emplace_back(
            button == "LoadGame" ? "OA screen loadgame" : "OA screen savegame"
        );
    finish_chooser(runtime);
}

/// Report failed connections in the browser, or in the War Room for a battle
/// it launched. Automated starts also fail the run.
bool connection_error(Runtime& runtime, std::string problem) {
    if (runtime.war_room_launch_active)
        return launch_failed(runtime, std::move(problem));
    runtime.lan.reset();
    if (runtime.headless && !runtime.opponents) {
        fail(runtime, std::move(problem));
        return false;
    }
    if (runtime.opponents) {
        runtime.opponents->open("selectgame");
        runtime.opponents->refuse(std::move(problem));
        runtime.pending.emplace_back(runtime.opponents->notice());
        return true;
    }
    runtime.pending.push_back(std::move(problem));
    if (!open_panel(runtime, "selectgame"))
        return false;
    for (auto& control : runtime.panel_root.children)
        if (same_name(control.name.text, "GameStatus"))
            caption(control, "Disconnected");
    return true;
}

/// Opens the password prompt for a locked game chosen on the plain game list,
/// which is the one shown after a room or a battle ends.
bool ask_password(Runtime& runtime, const ui::frontend::messages::ListedGame& game) {
    runtime.opponents = std::make_unique<multiplayer::Screens>(*runtime.store, runtime.session);
    auto& screens = *runtime.opponents;
    screens.discovered({&game, 1});
    const auto controls = screens.controls();
    const auto join = std::ranges::find_if(controls, [](const auto& control) {
        return same_name(control.name.text, "Join");
    });
    if (join != controls.end())
        static_cast<void>(screens.activate(static_cast<std::size_t>(join - controls.begin())));
    runtime.pending.emplace_back("Multiplayer screen " + std::string(screens.current()));
    return true;
}

/// Tells whether the next network game is recorded. A run with no window
/// records only the file `--net-record` names.
bool records_network_games(const Runtime& runtime) {
    if (!runtime.net_record.empty())
        return true;
    if (runtime.headless)
        return false;
    return oa::app::replays_record_setting(
        prefs::load(runtime.preferences_file.value_or(prefs::default_file()))
    );
}

/// Opens the recording of the game the room has just started, and leaves the
/// line the battle shows this machine's player about it.
void open_recording(Runtime& runtime, LanRoom& lan) {
    if (!lan.listening())
        return;
    const auto mod = played_mod(runtime);
    const auto& asked = runtime.recording_name;
    const auto name = oa::app::recording_file_name(
        asked.empty() ? oa::app::local_time_text("%Y-%m-%d %H%M") : std::string{},
        asked.empty() ? std::string_view(lan.host_info().map_name) : std::string_view(asked),
        oa::kingdoms::session::recorder::extension
    );
    const auto free =
        oa::app::free_file_name(name, oa::app::recordings_folder(runtime.user_folder, mod));
    const auto file = oa::app::recording_file(
        std::exchange(runtime.net_record, {}),
        runtime.user_folder,
        mod,
        oa::platform::path_from_utf8(free)
    );
    const auto problem = lan.open_recording(file, mod, OA_ENGINE_VERSION);
    auto line = problem.empty() ? "This game is being recorded as " +
                                      oa::platform::path_to_utf8(file.stem()) + "."
                                : "This game is not being recorded. " + problem;
    runtime.pending.push_back(line);
    lan.note_recording(std::move(line));
}

/// Takes the line typed in the battle room. `.record` stays on this machine.
bool take_room_line(Runtime& runtime) {
    const auto typed = runtime.menu->edit_text();
    const auto start = typed.find_first_not_of(' ');
    const auto line =
        start == std::string::npos ? std::string_view{} : std::string_view(typed).substr(start);
    const auto command = oa::netgame::parse_recorder_command(typed.c_str());
    std::string notice;
    if (command.command == oa::netgame::RecorderCommand::record) {
        runtime.recording_name = command.argument;
        notice = runtime.lan->listening() ? ui::multiplayer::recording_notice(command.argument)
                                          : "Recording of network games is off.";
        runtime.pending.push_back(notice);
    } else if (!line.empty()) {
        notice = runtime.lan->send_chat(line);
        if (notice.empty())
            notice = line;
    }
    runtime.menu->set_chat({}, std::move(notice));
    return true;
}

/// Keeps the same connection from Update through Join, and while waiting for a guest.
bool connect_room(
    Runtime& runtime,
    MenuAction action,
    std::string_view address = {},
    const multiplayer::HostedGame* hosted = nullptr
) {
    if (!runtime.in_multiplayer || runtime.in_room ||
        (runtime.lan && runtime.lan->stage() >= LanStage::waiting))
        return false;
    const bool hosting = action == MenuAction::host;
    if (hosting || !runtime.lan || runtime.lan->stage() == LanStage::idle ||
        (runtime.opponents && action == MenuAction::refresh)) {
        runtime.lan.reset();
        runtime.lan = std::make_unique<LanRoom>(hosting, std::cout);
        const auto& command = runtime.session.command;
        const std::string_view player = hosted && !hosted->player.empty()
                                            ? std::string_view(hosted->player)
                                        : command.player_set ? std::string_view(command.player)
                                                             : std::string_view{};
        const std::string_view title = hosted && !hosted->title.empty()
                                           ? std::string_view(hosted->title)
                                       : command.game_set ? std::string_view(command.game)
                                                          : std::string_view{};
        const std::string_view pass = hosted                 ? std::string_view(hosted->password)
                                      : command.password_set ? std::string_view(command.password)
                                                             : std::string_view{};
        if (!runtime.lan->name(player, title))
            return connection_error(runtime, "The player's name is longer than 12 characters.");
        if (hosting && !pass.empty() && !runtime.lan->password(pass))
            return connection_error(runtime, "The game password is longer than 15 characters.");
        runtime.lan->set_loadout(runtime.profile.get(), runtime.mutators, runtime.mutators_folder);
        runtime.lan->read_drop_rule(runtime.options);
        const auto bind = oa::platform::environment_value("OA_KINGDOMS_BIND_ADDRESS");
        const auto host = oa::platform::environment_value("OA_KINGDOMS_JOIN_ADDRESS");
        auto entered = runtime.options.text("GameOptions", "IPAddress");
        if (!hosting && runtime.join_target_set)
            entered = runtime.join_target;
        if (runtime.opponents && !hosting)
            entered = address.empty() && host ? *host : std::string(address);
        if (!hosting && runtime.join_target_set) {
            const auto& target = runtime.join_target;
            std::cout << "Kingdoms join " << (target.empty() ? "local" : target) << '\n';
        }
        const auto local = bind.value_or(hosting || entered || host ? "" : "127.0.0.1");
        const auto advertised = oa::platform::environment_value("OA_KINGDOMS_ADVERTISE_ADDRESS");
        if (!runtime.lan->addresses(local, entered.value_or(host.value_or("127.0.0.1"))) ||
            !runtime.lan->advertise(advertised.value_or("")))
            return connection_error(runtime, "Could not resolve the local or host address.");
    }
    auto& lan = *runtime.lan;
    if (!hosting && (action == MenuAction::refresh || !lan.selection())) {
        if (auto error = lan.search(); !error.empty())
            return connection_error(runtime, std::move(error));
        if (runtime.opponents)
            return true;
        if (action == MenuAction::refresh || !lan.selection())
            return open_panel(runtime, "selectgame");
    }
    if (!hosting && !runtime.opponents &&
        (lan.selection()->description.flags_hi & OA_KINGDOMS_INFO_HI_PASSWORD))
        return ask_password(runtime, *lan.selection());
    if (runtime.maps.empty() && !list_maps(runtime))
        return false;
    if (records_network_games(runtime))
        lan.listen();
    runtime.recording_name.clear();
    if (auto error = lan.connect(runtime.maps); !error.empty())
        return connection_error(runtime, std::move(error));
    for (auto& control : runtime.panel_root.children)
        if (same_name(control.name.text, "GameStatus"))
            caption(control, hosting ? "Hosting" : "Joining");
    return true;
}

} // namespace

/// Keeps the advertised instance alive between discovery and the player's choice.
void bind_lan(Runtime& runtime) {
    using ui::frontend::messages::ListedGame;
    runtime.session.context = &runtime;
    runtime.session.connected = [](void* p) {
        return war_room_network_available(static_cast<Runtime*>(p)->online_table);
    };
    runtime.session.war_room_dialogue = [](void* p) {
        return war_room_dialogue(static_cast<Runtime*>(p)->online_table);
    };
    runtime.session.discover = [](void* p,
                                  std::string_view address) -> std::span<const ListedGame> {
        auto& owner = *static_cast<Runtime*>(p);
        if (!connect_room(owner, MenuAction::refresh, address) || !owner.lan)
            return {};
        const auto* row = owner.lan->selection();
        return {row, row ? 1u : 0u};
    };
    runtime.session.join = [](void* p, const ListedGame& room, const char*) {
        auto& owner = *static_cast<Runtime*>(p);
        const auto* row = owner.lan ? owner.lan->selection() : nullptr;
        return row && !std::memcmp(&room.instance, &row->instance, sizeof room.instance);
    };
    runtime.session.host = [](void* p, const multiplayer::HostedGame& game) {
        auto& owner = *static_cast<Runtime*>(p);
        connect_room(owner, MenuAction::host, {}, &game);
    };
    runtime.session.password_code = ui::multiplayer::password_code;
    runtime.session.choose_team = [](void* p, uint8_t team) -> std::string {
        auto& owner = *static_cast<Runtime*>(p);
        return owner.lan ? owner.lan->choose_team(team) : std::string{};
    };
    runtime.session.seat_team = [](void* p, uint32_t seat) -> uint8_t {
        auto& owner = *static_cast<Runtime*>(p);
        return owner.lan ? owner.lan->seat_team(static_cast<uint8_t>(seat))
                         : ui::multiplayer::no_team;
    };
    runtime.session.chat = [](void* p, std::string_view text) {
        auto& owner = *static_cast<Runtime*>(p);
        if (owner.lan)
            static_cast<void>(owner.lan->send_chat(text));
    };
    runtime.session.record = [](void* p, std::string_view name) {
        static_cast<Runtime*>(p)->recording_name = name;
    };
    runtime.session.receive_chat = [](void* p, uint32_t& seat, std::string& text) {
        auto& owner = *static_cast<Runtime*>(p);
        if (!owner.lan)
            return false;
        return owner.lan->take_chat(seat, text);
    };
    runtime.session.player_name = [](void* p, uint32_t seat) -> std::string {
        auto& owner = *static_cast<Runtime*>(p);
        return owner.lan ? owner.lan->player_name(seat) : std::string{};
    };
}

namespace {

void take_menu_pointer(Runtime& runtime) {
    runtime.battle_x = runtime.menu->pointer_x();
    runtime.battle_y = runtime.menu->pointer_y();
}

/// Keep the loaded match and its input coordinates until the player leaves the field.
void enter_battle(Runtime& runtime, std::shared_ptr<LiveBattle> battle) {
    runtime.battle = std::move(battle);
    take_menu_pointer(runtime);
    runtime.showing_battle = true;
    // The snapshot and the overlay use this frame. Only a phone battle leaves
    // the menu's 640 by 480 canvas; a wider desktop keeps the frame it had.
    if (!runtime.ground.viewport || !runtime.frame)
        return;
    const int width = runtime.ground.viewport->first;
    const int height = runtime.ground.viewport->second;
    if (phone_battle_size(width, height) &&
        (runtime.frame->width() != width || runtime.frame->height() != height))
        runtime.frame.emplace(width, height);
}

/// Drives a battle the War Room launched: takes the launch the extension
/// hands over, opens its room at the launch's address on the interface
/// this run binds, and looks for the host when this machine joins. The
/// players make ready and start in the room themselves; only a scripted
/// match is taken to the start. The battle itself is left playing; leaving
/// it ends the launch in return_from_battle. A battle whose fixed tick
/// count ran inside the room's start leaves the same way once no live
/// battle is showing.
///
/// @param[in,out] runtime the run
/// @return true when the frame changed
bool drive_war_room_launch(Runtime& runtime) {
    if (runtime.in_war_room) {
        if (const char* notice = war_room_launch_notice(runtime.online_table)) {
            if (runtime.opponents) {
                runtime.opponents->refuse(notice);
                runtime.pending.emplace_back(runtime.opponents->notice());
            } else
                runtime.pending.emplace_back(notice);
        }
    }
    if (runtime.war_room_launch_active) {
        if (runtime.showing_battle || runtime.battle)
            return false;
        if (runtime.lan && runtime.launch_plan) {
            if (runtime.launch_opening) {
                // A run without a window has no player to keep waiting.
                if (auto error = search_launched_room(
                        *runtime.lan, runtime.launch_plan->password, runtime.maps, runtime.headless
                    );
                    !error.empty())
                    return launch_failed(runtime, std::move(error));
                if (runtime.lan->stage() == LanStage::idle)
                    return false;
                runtime.launch_opening = false;
                std::cout << "Kingdoms war room launch: the battle room is joined\n" << std::flush;
                return true;
            }
            if (runtime.match_completed && runtime.lan->stage() >= LanStage::starting)
                return return_from_battle(runtime);
            if (runtime.match_ticks) {
                if (auto error = advance_launched_room(*runtime.lan); !error.empty())
                    return launch_failed(runtime, std::move(error));
            }
        }
        return false;
    }
    if (!runtime.in_war_room)
        return false;
    WarRoomLaunch handed{};
    if (!take_war_room_launch(runtime.online_table, &handed))
        return false;
    // Taking the launch installed its route, so every end from here removes it.
    runtime.war_room_launch_active = true;
    Runtime::LaunchedBattle plan{};
    plan.hosting = handed.hosting;
    plan.session = handed.session != nullptr ? handed.session : "";
    plan.address = handed.address != nullptr ? handed.address : "";
    plan.password = handed.password != nullptr ? handed.password : "";
    plan.mission = handed.mission != nullptr ? handed.mission : "";
    plan.player = handed.player_name != nullptr ? handed.player_name : "";
    plan.has_overlay = handed.has_overlay;
    for (int i = 0; i < 4; ++i)
        plan.overlay_ip[i] = handed.overlay_ip[i];
    auto room = std::make_unique<LanRoom>(plan.hosting, std::cout);
    room->set_loadout(runtime.profile.get(), runtime.mutators, runtime.mutators_folder);
    room->read_drop_rule(runtime.options);
    if (runtime.maps.empty() && !list_maps(runtime))
        return launch_failed(runtime, "The installed maps could not be listed.");
    const auto bind = oa::platform::environment_value("OA_KINGDOMS_BIND_ADDRESS");
    const std::string local = bind.value_or("");
    std::string target, advertised;
    if (plan.has_overlay) {
        const auto& ip = plan.overlay_ip;
        advertised = std::to_string(ip[0]) + "." + std::to_string(ip[1]) + "." +
                     std::to_string(ip[2]) + "." + std::to_string(ip[3]);
        target = plan.address;
    } else {
        target = plan.address;
    }
    // A new battle starts with the last one's completion cleared, as the
    // terrain check clears it when the next battle starts.
    runtime.match_completed = false;
    if (auto error = prepare_launched_room(
            *room,
            plan.hosting,
            plan.player,
            plan.session,
            plan.password,
            plan.mission,
            local,
            target,
            advertised,
            runtime.maps
        );
        !error.empty())
        return launch_failed(runtime, std::move(error));
    runtime.launch_plan = std::move(plan);
    runtime.lan = std::move(room);
    runtime.in_room = true;
    runtime.launch_opening = !runtime.launch_plan->hosting;
    std::cout << "Kingdoms war room launch: "
              << (runtime.launch_opening ? "looking for the battle room"
                                         : "the battle room is hosted")
              << '\n'
              << std::flush;
    return true;
}

/// A scripted match spends no frame budget while waiting for the other process.
bool poll_room(Runtime& runtime) {
    if (!runtime.lan || runtime.lan->stage() < LanStage::waiting ||
        runtime.lan->stage() >= LanStage::catalogue)
        return false;
    auto& lan = *runtime.lan;
    const auto before = lan.stage();
    const auto other_side = lan.settings().enemy_side;
    const auto other_team = lan.seat_team(1);
    const std::string before_map = lan.host_info().map_name;
    const bool host = lan.info(lan.game().local_seat).host != 0;
    if (before != LanStage::starting) {
        do {
            if (auto error = lan.poll(!runtime.headless); !error.empty())
                return connection_error(runtime, std::move(error));
        } while (runtime.headless && !runtime.opponents && lan.stage() < LanStage::starting &&
                 !(host && lan.stage() == LanStage::ready) &&
                 !(!host && lan.stage() == LanStage::seated));
    }
    if (lan.stage() == LanStage::starting) {
        release_menu_pictures(runtime);
        auto battle =
            runtime.match_ticks
                ? nullptr
                : begin_battle(runtime.options, runtime.saves != nullptr, live_pace(runtime));
        runtime.ground.moves = runtime.script.moves;
        open_recording(runtime, lan);
        std::string report;
        // The host plays its own mutators; a guest plays the host's list.
        const auto room_list = lan.match_mutators();
        const std::vector<oa::data::mutators::ResolvedMutator> played(
            room_list.begin(), room_list.end()
        );
        const auto problem = check_terrain(
            runtime.keyboard,
            *runtime.store,
            lan.host_info().map_name,
            false,
            runtime.match_ticks.value_or(0),
            runtime.frame,
            report,
            runtime.match_completed,
            runtime.seed,
            runtime.trace_digest,
            nullptr,
            runtime.give_orders,
            &runtime.ground,
            battle.get(),
            nullptr,
            &lan,
            runtime.sound.get(),
            nullptr,
            runtime.options.language(),
            nullptr,
            runtime.profile.get(),
            played,
            runtime.mutators_folder,
            // The room's list is what both machines play: a guest started
            // with --no-mutators plays the host's list, which the host checked.
            false,
            {},
            {},
            {},
            {},
            nullptr,
            options::show_blood(runtime.options)
        );
        if (!problem.empty())
            return connection_error(runtime, problem);
        runtime.pending.push_back(std::move(report));
        if (battle && runtime.match_completed) {
            enter_battle(runtime, std::move(battle));
            return true;
        }
    }
    if (runtime.viewing_map)
        return before_map != lan.host_info().map_name && open_panel(runtime, "viewmap");
    if (runtime.choosing_map() || lan.stage() < LanStage::seated ||
        (before == lan.stage() && other_side == lan.settings().enemy_side &&
         other_team == lan.seat_team(1) && before_map == lan.host_info().map_name))
        return false;
    runtime.opponents.reset();
    if (!open_room(runtime))
        return false;
    if (before < LanStage::seated && runtime.in_room)
        runtime.pending.emplace_back("OA screen " + std::string(runtime.overlay.screen().id));
    return true;
}

/// Adds one line to the online room's chat.
///
/// @param[in,out] runtime the run
/// @param line the line as shown
void show_room_line(Runtime& runtime, const std::string& line) {
    const auto face =
        runtime.pictures.load_face(*runtime.store, *runtime.frame, RoomChat::font.data());
    runtime.room_chat.add(runtime.pictures, face, line);
    std::cout << "Kingdoms war room chat " << line << '\n' << std::flush;
}

/// Shows the chat lines the other players have sent to the online room.
///
/// @param[in,out] runtime the run
/// @return true when a line arrived
bool take_room_chat(Runtime& runtime) {
    if (!runtime.online_room_open())
        return false;
    uint32_t seat{};
    std::string text;
    bool arrived = false;
    while (runtime.lan->take_chat(seat, text)) {
        const auto name = runtime.lan->player_name(seat);
        show_room_line(runtime, name.empty() ? text : name + ": " + text);
        arrived = true;
    }
    return arrived;
}

/// Sends the line typed in the online room and shows it to its writer.
///
/// @param[in,out] runtime the run
/// @return true when the frame changed
bool send_room_chat(Runtime& runtime) {
    const auto text = std::exchange(runtime.room_chat.typed, {});
    if (text.find_first_not_of(' ') == std::string::npos)
        return false;
    const auto error = runtime.lan->send_chat(text);
    show_room_line(
        runtime,
        error.empty() ? runtime.lan->player_name(runtime.lan->game().local_seat) + ": " + text
                      : error
    );
    return open_room(runtime);
}

/// Leaves an open battle room by its Previous button or Escape: to the War
/// Room when the War Room launched it, otherwise to the main menu.
///
/// @param[in,out] runtime the run
void leave_panel(Runtime& runtime) {
    if (!runtime.war_room_launch_active) {
        close_panel(runtime);
        return;
    }
    (void)end_launch(runtime);
    show_war_room(runtime);
    std::cout << "Kingdoms war room launch: left the battle room\n" << std::flush;
}

/// Rebinds the desktop after a book or dialog change. Lists draw their visible rows only.
void bind_adventure(Runtime& runtime) {
    auto& state = runtime.story->journal;
    if (!state.problem.empty()) {
        if (!runtime.menu)
            runtime.menu = std::move(runtime.covered_menu);
        fail(runtime, state.problem);
        return;
    }
    const auto& previous = runtime.menu ? runtime.menu : runtime.covered_menu;
    const int x = previous->pointer_x();
    const int y = previous->pointer_y();
    if (state.screen == Screen::menu) {
        close_panel(runtime);
        return;
    } else if (state.screen == Screen::movie) {
        runtime.started = runtime.now;
        runtime.cinema.begin_chapter(state.picture(), runtime.story->mission.strings[7]);
        return;
    } else {
        if (state.screen == Screen::choice || state.screen == Screen::book)
            runtime.overlay.open_menu(
                state.screen == Screen::choice ? "playerdialogue" : "bod",
                {runtime.screen.width, runtime.screen.height}
            );
        const bool same_choice = state.screen == Screen::choice && runtime.menu &&
                                 runtime.panel_root.name.text == state.root.name.text;
        const auto shared =
            std::min(runtime.panel_root.children.size(), state.root.children.size());
        runtime.panel_root = state.root;
        auto menu = std::make_unique<MenuInput>(
            runtime.panel_root, nullptr, nullptr, runtime.sound.get(), true
        );
        // Rebuilding the visible rows must not restart the caret's blink or lose focus.
        if (same_choice) {
            for (size_t i = 0; i < shared; ++i) {
                auto* edit = menu->single_edit(i);
                if (!edit)
                    continue;
                if (auto* old = runtime.menu->single_edit(i)) {
                    edit->window.active = old->window.active;
                    edit->repeat_counter = old->repeat_counter;
                }
            }
        }
        runtime.menu = std::move(menu);
    }
    runtime.menu->handle({MenuEvent::Kind::move, x, y});
}

/// Loads the displayed chapter and its orders together.
bool show_chapter(Runtime& runtime) {
    auto& story = *runtime.story;
    story.reading = false;
    if (auto error = story.read_orders(*runtime.store); !error.empty()) {
        fail(runtime, std::move(error));
        return false;
    }
    const auto page = story.journal.page();
    runtime.pending.emplace_back(
        story.book().title + ", chapter " + std::to_string(page) + ": " +
        story.book().titles.at(page - 1)
    );
    runtime.pending.push_back("Chapter " + std::string(story.journal.mission()));
    return true;
}

/// Release the battle before its room, which owns the active match records.
void release_battle(Runtime& runtime) {
    runtime.showing_battle = false;
    if (runtime.story && runtime.battle)
        runtime.story->victory = battle_result(*runtime.battle);
    runtime.battle.reset();
    runtime.sound->prepare_menu();
    runtime.sound->menu();
    runtime.ground.pixels.clear();
}

/// Return to the connection screen, setup or the chapter book. A battle
/// the War Room launched returns to the War Room instead: its room is
/// released and the extension removes the launch's route, here, so every
/// way out of such a battle (its end, leaving it, the other player going)
/// comes through this one place.
bool return_from_battle(Runtime& runtime) {
    release_battle(runtime);
    if (runtime.in_room) {
        if (runtime.war_room_launch_active) {
            const auto end = end_launch(runtime);
            show_war_room(runtime);
            std::cout << "Kingdoms war room launch: direct packets " << end.direct_packets << '\n'
                      << "Kingdoms war room launch: returned to the War Room\n"
                      << "Kingdoms war room launch: passed\n"
                      << std::flush;
            return true;
        }
        runtime.lan.reset();
        runtime.in_room = false;
        return open_panel(runtime, "selectgame");
    }
    if (!runtime.story) {
        runtime.overlay.open_menu(
            "battlemenusingle", {runtime.screen.width, runtime.screen.height}
        );
        return true;
    }
    auto& story = *runtime.story;
    story.loading_picture.reset();
    story.journal.finish(story.victory.value_or(false));
    story.victory.reset();
    if (!show_chapter(runtime))
        return false;
    bind_adventure(runtime);
    return true;
}

/// Moves the selection in the campaign book or map list.
bool choose_row(
    Runtime& runtime, KingdomsListBox& list, std::string_view label, const MenuEvent& event
) {
    if (event.kind == MenuEvent::Kind::key) {
        // In the campaign chooser the name field owns both ends of the line.
        if (runtime.story && (event.key == menu_keys::home || event.key == menu_keys::end))
            return false;
        return runtime.menu->navigate_list(list, event, runtime.dragging);
    }
    int32_t selected = list.selection;
    if (event.kind == MenuEvent::Kind::wheel) {
        const auto& area = list.window;
        if (list.item_count < 2 || event.x < area.left || event.x >= area.left + area.width ||
            event.y < area.top || event.y >= area.top + area.height)
            return false;
        constexpr int32_t rows_per_notch = 1;
        selected = oa::ui::kit::wheel_offset(
            runtime.list_wheel, event.notches, rows_per_notch, selected, list.item_count - 1
        );
    }
    if (event.kind == MenuEvent::Kind::press) {
        int32_t row = list.first_visible;
        for (const auto& field : runtime.panel_root.children) {
            if ((runtime.in_setup || runtime.choosing_map()) && event.x >= field.x &&
                event.x - field.x < field.width && event.y >= field.y &&
                event.y - field.y < field.height) {
                if (same_name(field.name.text, "incbutton"))
                    --selected;
                if (same_name(field.name.text, "decbutton"))
                    ++selected;
            }
            if (!same_name(field.name.text, label))
                continue;
            if (event.x >= list.window.left && event.x - list.window.left < list.window.width &&
                event.y >= field.y && event.y - field.y < field.height) {
                selected = row;
            }
            ++row;
        }
    }
    if (selected >= 0 && selected < list.item_count && selected != list.selection) {
        list.selection = selected;
        return true;
    }

    return false;
}

std::string map_stem(std::string_view path) {
    const auto slash = path.find_last_of("/\\");
    auto name = slash == std::string_view::npos ? path : path.substr(slash + 1);
    if (name.size() > 4) {
        const auto ext = name.substr(name.size() - 4);
        if (ext == ".tnt" || ext == ".TNT" || ext == ".ota" || ext == ".OTA")
            name.remove_suffix(4);
    }
    return std::string(name);
}

/// Load a skirmish bank and leave the match ready at its saved tick.
bool resume_skirmish(Runtime& runtime, const char* path) {
    release_menu_pictures(runtime);
    auto battle = begin_battle(runtime.options, runtime.saves != nullptr, live_pace(runtime));
    const auto ground = prepare_skirmish_resume(*battle, path);
    if (!ground)
        return false;
    std::string report;
    const auto problem = check_terrain(
        runtime.keyboard,
        *runtime.store,
        map_stem(*ground),
        false,
        runtime.match_ticks.value_or(0),
        runtime.frame,
        report,
        runtime.match_completed,
        runtime.seed,
        runtime.trace_digest,
        nullptr,
        false,
        &runtime.ground,
        battle.get(),
        runtime.room ? &runtime.seats : nullptr,
        nullptr,
        runtime.sound.get(),
        &runtime.skirmish_rules,
        runtime.options.language(),
        nullptr,
        runtime.profile.get(),
        runtime.mutators,
        runtime.mutators_folder,
        runtime.no_mutators,
        {},
        {},
        {},
        {},
        nullptr,
        options::show_blood(runtime.options)
    );
    if (!problem.empty()) {
        runtime.pending.push_back(problem);
        return true;
    }
    runtime.pending.push_back(std::move(report));
    if (runtime.match_completed)
        enter_battle(runtime, std::move(battle));
    return true;
}

/// Load the chosen map and seats for either Play or Restart.
bool start_skirmish(Runtime& runtime) {
    release_menu_pictures(runtime);
    auto battle = begin_battle(runtime.options, runtime.saves != nullptr, live_pace(runtime));
    std::string report;
    // The edited room owns Play and Restart. A returned score room keeps the
    // map and seats the panel is showing.
    const auto* edited = runtime.skirmish && !runtime.room ? runtime.setup_battle.get() : nullptr;
    const auto problem = check_terrain(
        runtime.keyboard,
        *runtime.store,
        edited ? edited->map : runtime.maps.at(runtime.map_list.selection),
        false,
        runtime.match_ticks.value_or(0),
        runtime.frame,
        report,
        runtime.match_completed,
        runtime.seed,
        runtime.trace_digest,
        nullptr,
        false,
        &runtime.ground,
        battle.get(),
        edited ? nullptr : &runtime.seats,
        nullptr,
        runtime.sound.get(),
        &solo_rules(runtime),
        runtime.options.language(),
        edited,
        runtime.profile.get(),
        runtime.mutators,
        runtime.mutators_folder,
        runtime.no_mutators,
        {},
        runtime.user_folder,
        edited ? edited->map : runtime.maps.at(runtime.map_list.selection),
        {},
        nullptr,
        options::show_blood(runtime.options)
    );
    if (!problem.empty()) {
        runtime.pending.push_back(problem);
        return true;
    }
    runtime.pending.push_back(std::move(report));
    if (runtime.match_completed)
        enter_battle(runtime, std::move(battle));
    return true;
}

/// Ends a loaded chapter at tick 0 by opening its result panel. Proceed,
/// sent later through the menu, is what leaves that panel.
bool finish_walked_chapter(Runtime& runtime) {
    if (!runtime.battle || !arm_campaign_result(*runtime.battle, runtime.campaign_win))
        return fail(runtime, "The loaded chapter has no result screen."), false;
    const auto finish = take_battle_finish(*runtime.battle);
    std::ostringstream clock_line;
    clock_line << "Finish clock " << finish.game.finish_clock;
    runtime.pending.push_back(clock_line.str());
    begin_finish(runtime, finish);
    return true;
}

/// Hands the selected mission to the same terrain and battle owner as skirmish.
bool start_chapter(Runtime& runtime, const char* saved) {
    auto& story = *runtime.story;
    if (!story.journal.problem.empty()) {
        fail(runtime, story.journal.problem);
        return false;
    }
    if (!same_name(story.journal.launch_file(), story.mission.campaign_name)) {
        if (auto error = story.read_orders(*runtime.store); !error.empty()) {
            fail(runtime, std::move(error));
            return false;
        }
    }
    if (!runtime.match_ticks) {
        auto battle = begin_battle(runtime.options, runtime.saves != nullptr, live_pace(runtime));
        if (saved) {
            const auto chapter = prepare_chapter_resume(*battle, story, *runtime.store, saved);
            if (!chapter) {
                runtime.pending.emplace_back("Choose a saved battle from an installed campaign.");
                return true;
            }
            if (runtime.battle)
                release_battle(runtime);
            else
                take_menu_pointer(runtime);
            story.victory.reset();
            const auto& book = story.books.at(static_cast<size_t>(chapter->book));
            if (!same_name(book.file, story.journal.file()) ||
                chapter->page != story.journal.page()) {
                story.journal.resume_page(book.file, chapter->page);
                if (!story.journal.problem.empty()) {
                    fail(runtime, story.journal.problem);
                    return false;
                }
                if (!show_chapter(runtime))
                    return false;
            }
        }
        runtime.battle = std::move(battle);
    }
    release_menu_pictures(runtime);
    story.loading_picture.reset();
    runtime.pending.emplace_back("LoadScreen");
    if (!saved)
        runtime.pending.push_back(story.orders);
    std::string report;
    const auto error = check_terrain(
        runtime.keyboard,
        *runtime.store,
        story.mission_path.substr(story.mission_path.find_last_of("/\\") + 1),
        !runtime.snapshot.empty() && runtime.match_ticks.has_value(),
        runtime.match_ticks.value_or(0),
        runtime.frame,
        report,
        runtime.match_completed,
        runtime.seed,
        runtime.trace_digest,
        &story,
        runtime.give_orders,
        &runtime.ground,
        runtime.battle.get(),
        nullptr,
        nullptr,
        runtime.sound.get(),
        nullptr,
        runtime.options.language(),
        nullptr,
        runtime.profile.get(),
        runtime.mutators,
        runtime.mutators_folder,
        runtime.no_mutators,
        {},
        {},
        {},
        {},
        nullptr,
        options::show_blood(runtime.options)
    );
    runtime.showing_battle = error.empty() && runtime.match_completed && runtime.match_ticks &&
                             !runtime.snapshot.empty();
    if (!error.empty() || !runtime.match_completed)
        runtime.battle.reset();
    if (runtime.battle && saved)
        runtime.showing_battle = true;
    else if (runtime.battle)
        runtime.pending.emplace_back("Press Enter to play or Escape to return to the book.");
    if (error.empty() && !runtime.showing_battle)
        story.loading_picture = runtime.frame;
    if (!error.empty())
        story.notice = error;
    runtime.pending.push_back(error.empty() ? std::move(report) : error);
    if (error.empty() && story.victory)
        return return_from_battle(runtime);
    if (runtime.campaign_walk && error.empty() && runtime.match_completed && runtime.battle)
        return finish_walked_chapter(runtime);
    bind_adventure(runtime);
    return true;
}

/// Gives the adventure its keys and the toolkit's completed button clicks.
bool adventure_input(Runtime& runtime, const MenuEvent& event) {
    auto& state = runtime.story->journal;
    auto& story = *runtime.story;
    const auto before = state.screen;
    const auto mission = std::string(state.mission());
    const bool key = event.kind == MenuEvent::Kind::key;
    const bool escape = key && event.key == menu_keys::escape;
    using Event = MenuEvent::Kind;
    using Action = campaign::ListPointer::Action;
    if (before == Screen::choice && event.kind == Event::wheel) {
        for (const auto& field : state.root.children) {
            if (field.name.text != "CampaignList" || event.x < field.x ||
                event.x - field.x >= field.width || event.y < field.y ||
                event.y - field.y >= field.height)
                continue;
            const auto book = oa::ui::kit::wheel_offset(
                runtime.list_wheel, event.notches, 1, field.selection, field.item_count - 1
            );
            if (book == field.selection)
                return false;
            state.click(book ? "IronPlague" : "BookOfDarien");
            bind_adventure(runtime);
            return true;
        }
        return false;
    }
    const auto open_briefing = [&](bool information) {
        state.brief(
            information,
            [](void* context, const auto& label, std::string& text) {
                auto& game = *static_cast<Runtime*>(context);
                wrap_briefing(*game.store, *game.composed, game.pictures, label, text);
            },
            &runtime
        );
    };
    if ((key || event.kind == Event::key_up) &&
        (event.key == menu_keys::left_shift || event.key == menu_keys::right_shift)) {
        state.shift = key;
        return false;
    }
    if (before == Screen::book) {
        bool picture = false;
        for (const auto& field : state.root.children)
            if (same_name(field.name.text, "ChapterImage") && event.x >= field.x &&
                event.x - field.x < field.width && event.y >= field.y &&
                event.y - field.y < field.height)
                picture = true;
        if ((picture && event.kind == Event::press) || (key && event.key == 'b')) {
            if (key)
                state.key(event.key);
            story.reading = !story.reading;
            story.notice.clear();
            if (story.reading)
                runtime.pending.push_back(story.orders);
            return true;
        }
        if (escape && story.reading) {
            story.reading = false;
            return true;
        }
        if (key || event.kind == Event::press)
            story.reading = false;
        if (!story.reading && event.kind == Event::move && state.playable())
            story.notice = picture ? "Click to read briefing" : "";
    }
    if (before == Screen::loading &&
        (escape || (key && event.key == menu_keys::enter) || event.kind == Event::press)) {
        if (escape || !runtime.battle)
            return return_from_battle(runtime);
        runtime.battle_x = event.x;
        runtime.battle_y = event.y;
        runtime.showing_battle = true;
        return true;
    }
    if (state.screen == Screen::movie) {
        if (!key && event.kind != Event::press)
            return false;
        runtime.cinema.end_chapter();
        state.back();
    } else if (key && before == Screen::book) {
        state.key(event.key);
    } else if (escape) {
        state.back();
    } else if (
        key && event.key == menu_keys::f2 &&
        (before == Screen::loading || before == Screen::briefing)
    ) {
        open_briefing(before == Screen::briefing);
    } else if (key && event.key == menu_keys::enter && before == Screen::choice) {
        state.click("OK");
    } else if (
        key && event.key == menu_keys::enter &&
        (before == Screen::briefing || before == Screen::information)
    ) {
        state.back();
    } else if (key && (before == Screen::choice || before == Screen::information)) {
        const auto code = state.shift && event.key >= 'a' && event.key <= 'z'
                              ? event.key - ('a' - 'A')
                              : event.key;
        state.key(code);
    } else {
        const bool pointer =
            event.kind == Event::move || event.kind == Event::press || event.kind == Event::release;
        const auto action = event.kind == Event::press     ? Action::press
                            : event.kind == Event::release ? Action::release
                                                           : Action::move;
        const bool consumed =
            pointer && (before == Screen::choice || before == Screen::information) &&
            state.lists.handle(state.root, state.choice, state.rows, action, event.x, event.y);
        if (consumed) {
            runtime.menu->handle({Event::move, event.x, event.y});
            if (!state.lists.row.empty()) {
                const std::string& name = state.lists.row;
                const auto now = runtime.now;
                constexpr uint32_t double_click_ms = 500;
                const bool twice =
                    runtime.last_row == name &&
                    (event.double_click || now - runtime.last_press < double_click_ms);
                runtime.last_row = twice ? "" : name;
                runtime.last_press = now;
                state.click(name, twice);
            }
        } else {
            if (before == Screen::information && event.kind == Event::press) {
                for (const auto& group : state.root.children)
                    for (const auto& item : group.children)
                        if (item.kind == oa::formats::gui::Kind::radio_button &&
                            item.name.text == "Briefing" && event.x >= item.x &&
                            event.y >= item.y && int64_t(event.x) - item.x < item.width &&
                            int64_t(event.y) - item.y < item.height) {
                            state.click(item.name.text);
                            bind_adventure(runtime);
                            return true;
                        }
            }
            const bool changed = runtime.menu->handle(event);
            const auto clicked = runtime.menu->take_choice();
            if (clicked.empty())
                return changed || (before == Screen::choice && event.kind == Event::move);
            runtime.last_row.clear();
            if (before == Screen::book && clicked == "LoadGame" && !runtime.match_ticks) {
                open_chooser(runtime, clicked);
                return true;
            }
            state.click(clicked);
        }
    }
    if (runtime.battle_briefing && before == Screen::information &&
        state.screen == Screen::loading) {
        // Closing the game information returns to the same battle.
        runtime.battle_briefing = false;
        story.battle_picture.reset();
        runtime.showing_battle = true;
        runtime.pending.emplace_back("Game information closed");
        return true;
    }
    if (before != state.screen || mission != state.mission()) {
        runtime.last_row.clear();
        if (state.screen == Screen::book) {
            if (!show_chapter(runtime))
                return false;
        } else if (
            state.screen == Screen::loading && before != Screen::briefing &&
            before != Screen::information
        )
            return start_chapter(runtime);
        else if (state.screen == Screen::movie)
            runtime.pending.emplace_back("Mission movie");
        else if (state.screen == Screen::menu)
            runtime.pending.emplace_back("MainMenu");
        else
            runtime.pending.push_back(state.root.name.text);
    }
    bind_adventure(runtime);
    return true;
}

/// Covers the battle with the chapter's game information, open on its briefing.
/// The battle is not stepped until the information closes.
bool open_battle_briefing(Runtime& runtime) {
    if (!runtime.story) {
        runtime.pending.emplace_back("Game information is shown only for a campaign chapter.");
        return true;
    }
    auto& story = *runtime.story;
    story.battle_picture = *runtime.frame;
    runtime.battle_briefing = true;
    runtime.showing_battle = false;
    story.journal.brief(
        true,
        [](void* context, const auto& label, std::string& text) {
            auto& game = *static_cast<Runtime*>(context);
            wrap_briefing(*game.store, *game.composed, game.pictures, label, text);
        },
        &runtime
    );
    if (!story.journal.problem.empty()) {
        fail(runtime, story.journal.problem);
        return false;
    }
    runtime.pending.push_back(story.journal.root.name.text);
    bind_adventure(runtime);
    return compose_menu(runtime) && draw_pointer(runtime);
}

void main_menu(Runtime& runtime) {
    runtime.in_setup = false;
    runtime.covered_menu.reset();
    runtime.skirmish.reset();
    runtime.behind_dialog.reset();
    runtime.caller.reset();
    runtime.overlay.open_menu(
        runtime.script.earlier_menu ? "mainmenu" : "mainmenu1",
        {runtime.screen.width, runtime.screen.height}
    );
    runtime.menu = std::make_unique<MenuInput>(
        runtime.root, nullptr, runtime.panels.get(), runtime.sound.get()
    );
    if (runtime.options_installed)
        runtime.menu->enable_options();
    runtime.pending.emplace_back("Returned to the main menu.");
}

/// Receives an installed list's second press. Headless events have a frame
/// clock, while a pointer in a window carries the device's click count.
bool double_click(Runtime& runtime, const MenuEvent& event, size_t child) {
    const auto row = runtime.skirmish->list_row(child, event.x, event.y);
    if (row < 0) {
        runtime.last_list.reset();
        return false;
    }
    constexpr size_t double_frames = 30;
    constexpr int tolerance = 4;
    const bool nearby = runtime.headless &&
                        runtime.frames_drawn - runtime.setup_press <= double_frames &&
                        std::abs(int64_t{event.x} - runtime.last_x) <= tolerance &&
                        std::abs(int64_t{event.y} - runtime.last_y) <= tolerance;
    const bool twice =
        runtime.last_list == child && runtime.setup_row == row && (event.double_click || nearby);
    runtime.setup_row = row;
    runtime.setup_press = runtime.frames_drawn;
    runtime.last_x = event.x;
    runtime.last_y = event.y;
    runtime.last_list = child;
    if (twice)
        runtime.last_list.reset();
    return twice;
}

/// Opens the installed options dialog on its first page.
void open_installed_options(Runtime& runtime) {
    runtime.options_dialog = std::make_unique<options::Screen>(
        *runtime.store,
        runtime.options,
        runtime.window ? runtime.window->display() : options::Display{},
        runtime.window && runtime.window->size() != runtime.opened_size ? runtime.window->size()
                                                                        : options::Size{},
        runtime.custom_keys
    );
    runtime.pending.push_back("Options page " + std::string(runtime.options_dialog->page()));
}

/// Opens the key bindings page requested from Settings. The read failure, if
/// any, is reported here because Settings already consumed the click.
void open_key_bindings(Runtime& runtime) {
    runtime.options_dialog = std::make_unique<options::Screen>(
        *runtime.store, runtime.custom_keys, runtime.options.language()
    );
    runtime.pending.push_back("Options page " + std::string(runtime.options_dialog->page()));
    if (auto note = runtime.options_dialog->take_note(); !note.empty())
        runtime.pending.push_back(std::move(note));
}

/// Routes one event to the open options dialog and closes it on OK or Cancel.
bool take_options_dialog(Runtime& runtime, const MenuEvent& event) {
    using Button = oa::app::automation::PadButton;
    auto& screen = *runtime.options_dialog;
    const auto before = screen.page();
    const bool key = event.kind == MenuEvent::Kind::key;
    const bool pad = event.kind == MenuEvent::Kind::pad;
    if (event.kind == MenuEvent::Kind::move || event.kind == MenuEvent::Kind::press ||
        event.kind == MenuEvent::Kind::release)
        runtime.menu->point(event.x, event.y);
    if (event.kind == MenuEvent::Kind::move)
        screen.move(event.x, event.y);
    else if (event.kind == MenuEvent::Kind::press)
        screen.press(event.x, event.y);
    else if (event.kind == MenuEvent::Kind::release)
        screen.release(event.x, event.y);
    else if (key && (event.key == menu_keys::right || event.key == menu_keys::up))
        screen.arrow(true);
    else if (key && (event.key == menu_keys::left || event.key == menu_keys::down))
        screen.arrow(false);
    else if (key)
        screen.key(event.key, event.shift, event.primary, event.system);
    else if (pad && !event.released && event.key == static_cast<int32_t>(Button::b))
        screen.finish(true);
    else if (pad && !event.released && event.key == static_cast<int32_t>(Button::a))
        screen.finish(false);
    if (auto note = screen.take_note(); !note.empty())
        runtime.pending.push_back(std::move(note));
    if (screen.closed()) {
        // A file written while this store was already built is invisible until
        // the loose listings are dropped. The keys folder was a root from the start.
        if (screen.wrote_keys() && runtime.store)
            runtime.store->mark_loose_shadows();
        if (screen.accepted()) {
            save_game_options(runtime);
            if (runtime.window) {
                runtime.window->resize(screen.size());
                runtime.opened_size = runtime.window->size();
            }
            runtime.hardware_cursor = screen.hardware_cursor();
            // Play and Restart read the saved sound settings from this session.
            if (runtime.skirmish && runtime.sound)
                runtime.sound->apply(runtime.options);
        }
        if (runtime.information)
            runtime.pending.emplace_back("Game information closed");
        else
            runtime.pending.emplace_back(screen.accepted() ? "Options saved" : "Options cancelled");
        runtime.information = false;
        runtime.options_dialog.reset();
    } else if (before != screen.page())
        runtime.pending.push_back("Options page " + std::string(screen.page()));
    return true;
}

/// Gives ordinary desktop events to the room. Only a notification changes page.
bool take_setup_input(Runtime& runtime, const MenuEvent& event) {
    if (runtime.options_dialog)
        return take_options_dialog(runtime, event);
    auto& screen = *runtime.skirmish;
    const auto before = screen.page();
    if ((event.kind == MenuEvent::Kind::wheel || event.kind == MenuEvent::Kind::key) &&
        screen.navigate_maps([&](KingdomsListBox& list) {
            return choose_row(runtime, list, "MapNameTemplate", event);
        })) {
        runtime.last_list.reset();
        bind_setup(runtime);
        return true;
    }
    setup::Outcome result{};
    if (event.kind == MenuEvent::Kind::key) {
        runtime.last_list.reset();
        result = screen.key(setup_key(event.key));
    } else {
        const bool changed = runtime.menu->handle(event);
        const auto child = runtime.menu->take_setup_child();
        if (event.kind == MenuEvent::Kind::move && screen.move(event.x, event.y)) {
            bind_setup(runtime);
            return true;
        }
        if (event.kind == MenuEvent::Kind::release && screen.release()) {
            bind_setup(runtime);
            return true;
        }
        if (!child)
            return changed;
        // The installed options dialog owns this button when its screen is present.
        if (screen.page() == setup::Page::room && runtime.options_installed &&
            *child < screen.panel().children.size() &&
            screen.panel().children[*child].name.text == "Options") {
            open_installed_options(runtime);
            return true;
        }
        const bool twice = double_click(runtime, event, *child);
        if (event.kind != MenuEvent::Kind::press || !screen.press(*child, event.x, event.y))
            result = screen.click(*child, event.x, event.y, twice);
    }
    if (result == setup::Outcome::failed) {
        fail(runtime, "Could not load the selected dialog.");
        return false;
    }
    if (result == setup::Outcome::back || result == setup::Outcome::accepted ||
        result == setup::Outcome::cancelled) {
        if (result == setup::Outcome::accepted) {
            runtime.pending.push_back("Selected " + screen.selection() + ".");
            if (before == setup::Page::choose_map)
                runtime.network_map = screen.selection();
        }
        runtime.skirmish.reset();
        runtime.behind_dialog.reset();
        if (runtime.caller && result != setup::Outcome::back) {
            bind_caller(runtime);
            runtime.pending.push_back("Returned to " + runtime.caller->name.text + ".");
        } else {
            main_menu(runtime);
        }
        return true;
    }
    if (result == setup::Outcome::play)
        return start_skirmish(runtime);
    if (result == setup::Outcome::load) {
        open_chooser(runtime, "LoadGame");
        return true;
    }
    if (result == setup::Outcome::applied) {
        runtime.sound->apply(runtime.options);
        runtime.pending.emplace_back("Applied options.");
    }
    if (before != screen.page()) {
        if (screen.page() == setup::Page::room)
            runtime.behind_dialog.reset();
        else
            runtime.behind_dialog = runtime.composed;
        runtime.pending.push_back("Opened " + screen.panel().name.text + ".");
    }
    bind_setup(runtime);
    return true;
}

/// Shows the menu's words in the language the player chose. Open menus are
/// built again, since their captions were looked up when they opened.
void change_interface_language(Runtime& runtime, const std::string& choice) {
    runtime.options.set_text("", oa::ui::engine_settings::key::language, choice);
    show_interface_language(runtime);
    runtime.sound->set_language(runtime.options.language());
    runtime.pending.push_back("Interface language " + std::string(ui::language::active_word()));
    runtime.note_help = true;
    if (runtime.battle)
        set_battle_language(*runtime.battle, *runtime.store, runtime.options.language().c_str());
    if (!runtime.menu || runtime.showing_battle || runtime.in_setup || runtime.in_multiplayer)
        return;
    const auto rebuild = [&](std::shared_ptr<MenuInput>& menu, bool main) {
        const MenuEvent pointer{MenuEvent::Kind::move, menu->pointer_x(), menu->pointer_y()};
        menu = std::make_shared<MenuInput>(
            main ? runtime.root : runtime.panel_root,
            nullptr,
            main ? runtime.panels.get() : nullptr,
            runtime.sound.get()
        );
        if (runtime.options_installed && !runtime.binding)
            menu->enable_options();
        (void)menu->handle(pointer);
    };
    rebuild(runtime.menu, !runtime.covered_menu);
    if (runtime.covered_menu)
        rebuild(runtime.covered_menu, true);
}

/// Applies the accepted settings once, when the player closes Settings on OK.
bool take_settings_input(Runtime& runtime, const MenuEvent& event) {
    if (!settings_event(runtime.overlay, event, runtime.keyboard))
        return false;
    if (const auto* chosen = runtime.overlay.take_game_settings()) {
        set_game_options(runtime.options, *chosen);
        runtime.sound->apply(runtime.options);
        if (runtime.battle)
            set_battle_order_button(*runtime.battle, chosen->left_click_orders);
        runtime.touch_left = chosen->touch_left_handed;
        runtime.pad_left = chosen->pad_left_handed;
        if (runtime.overlay.take_language_change())
            change_interface_language(runtime, chosen->language);
    }
    return true;
}

bool take_menu_input(Runtime& runtime, const MenuEvent& event);

/// Presses Play the Adventure. The menu action opens the campaign chooser.
bool open_adventure(Runtime& runtime) {
    HitBox box{};
    if (!movie_hit_box("PlayStory", box))
        return false;
    MenuEvent event{};
    event.kind = MenuEvent::Kind::press;
    event.x = box.x;
    event.y = box.y;
    return take_menu_input(runtime, event);
}

/// Records the orders the briefing draws for the chapter now on the page.
void log_orders(Runtime& runtime) {
    std::string line("Orders ");
    line.append(runtime.story->orders);
    runtime.pending.push_back(std::move(line));
}

/// Names the screen the overlay is showing.
void log_screen(Runtime& runtime) {
    std::string line("OA screen ");
    line.append(runtime.overlay.screen().id);
    runtime.pending.push_back(std::move(line));
}

/// Records the Iron Plague's last page so the book opens there.
void arm_final_chapter(Runtime& runtime) {
    if (!runtime.campaign_final || !runtime.story)
        return;
    const auto& player = runtime.story->journal.choice.player;
    if (player.empty())
        return;
    for (const auto& book : runtime.story->books) {
        if (!same_name(book.file, "the iron plague.tdf"))
            continue;
        runtime.progress[{player, "the iron plague.tdf"}] = static_cast<uint32_t>(book.table.count);
        return;
    }
}

/// Presses and releases Proceed. A chapter played again opens a new result
/// panel, which is success. The same panel still open is a missed press.
bool press_proceed(Runtime& runtime) {
    const auto* button = runtime.menu->battle_panel("Proceed", "Button");
    MenuEvent event{};
    event.x = button->left + button->width / 2;
    event.y = button->top + button->height / 2;
    std::ostringstream point;
    point << "Proceed at " << event.x << ' ' << event.y;
    runtime.pending.push_back(point.str());
    const auto opened = runtime.match_opens;
    event.kind = MenuEvent::Kind::press;
    (void)take_menu_input(runtime, event);
    if (!runtime.problem.empty())
        return false;
    if (runtime.match && runtime.match_opens == opened) {
        event.kind = MenuEvent::Kind::release;
        (void)take_menu_input(runtime, event);
        if (!runtime.problem.empty())
            return false;
    }
    if (runtime.match && runtime.match_opens == opened) {
        std::ostringstream missed;
        missed << "Proceed left the result panel open at " << event.x << ' ' << event.y << '.';
        return fail(runtime, missed.str()), false;
    }
    return true;
}

/// Opens one book and ends each loaded chapter at tick 0 through Proceed.
bool open_selected_book(Runtime& runtime, bool iron) {
    runtime.options.set_text(
        "GameOptions", "FavoriteCampaign", iron ? "The Iron Plague" : "Book of Darien"
    );
    runtime.pending.emplace_back(
        iron ? "Campaign walk The Iron Plague" : "Campaign walk Book of Darien"
    );
    if (!runtime.story) {
        if (!open_adventure(runtime))
            return false;
        if (!runtime.story)
            return false;
    }
    auto& journal = runtime.story->journal;
    // Play the Adventure leaves the chooser up until the favorite player is
    // accepted. Accept that player so the book is showing, then Change User
    // opens the dialogue. The book is recorded before the dialogue.
    if (journal.screen == Screen::choice) {
        journal.click(iron ? "IronPlague" : "BookOfDarien");
        if (iron)
            arm_final_chapter(runtime);
        journal.click("OK");
        bind_adventure(runtime);
        if (!runtime.problem.empty())
            return false;
    }
    // The second book is chosen from the campaign list, which the open book
    // reaches through Change User.
    if (journal.screen == Screen::book) {
        log_screen(runtime);
        journal.click("ChangeUser");
        bind_adventure(runtime);
    }
    if (journal.screen == Screen::choice) {
        log_screen(runtime);
        for (const auto& name : journal.choice.profiles)
            runtime.pending.emplace_back("Campaign profile " + name);
        journal.click(iron ? "IronPlague" : "BookOfDarien");
        bind_adventure(runtime);
        // OK submits the name already in the edit, which is the favorite user.
        if (iron)
            arm_final_chapter(runtime);
        journal.click("OK");
        bind_adventure(runtime);
    }
    runtime.pending.emplace_back("Campaign player " + std::string(journal.player()));
    log_screen(runtime);
    if (!show_chapter(runtime))
        return false;
    log_orders(runtime);
    if (runtime.campaign_open_only)
        return true;
    const int limit = runtime.campaign_chapters;
    int played = 0;
    for (;;) {
        if (limit > 0 && played >= limit)
            break;
        const auto mission = std::string(journal.mission());
        runtime.campaign_win = !(runtime.campaign_defeat && limit > 0 && played + 1 == limit);
        if (!start_chapter(runtime))
            return false;
        if (!press_proceed(runtime))
            return false;
        if (!runtime.story)
            return true;
        log_orders(runtime);
        ++played;
        if (journal.mission() == mission)
            return true;
    }
    if (!iron && runtime.campaign_revisit) {
        while (journal.page() > 1) {
            const auto before = journal.page();
            journal.click("PreviousPage");
            if (journal.page() == before) {
                fail(runtime, "The book did not return to the first chapter.");
                return false;
            }
        }
        bind_adventure(runtime);
        if (!show_chapter(runtime))
            return false;
        log_orders(runtime);
        runtime.campaign_win = true;
        if (!start_chapter(runtime))
            return false;
        if (!press_proceed(runtime))
            return false;
    }
    return true;
}

/// Walks the selected book, then the Iron Plague when both books are requested.
bool walk_campaigns(Runtime& runtime) {
    // Aaron sorts ahead of Walker, so the favorite user is the name OK submits.
    std::filesystem::create_directories(runtime.profiles / "SavedGames" / "Aaron");
    std::filesystem::create_directories(runtime.profiles / "SavedGames" / "Walker");
    runtime.options.set_text("GameOptions", "FavoriteUser", "Walker");
    if (runtime.campaign_iron)
        return open_selected_book(runtime, true);
    if (!open_selected_book(runtime, false))
        return false;
    if (runtime.campaign_open_only)
        return true;
    if (!runtime.story->journal.expansion_available()) {
        fail(runtime, "The Iron Plague is not available for the campaign walk.");
        // create returns before the frame loop, which is what usually prints these lines.
        write_pending(runtime);
        return false;
    }
    if (runtime.campaign_chapters)
        return true;
    return open_selected_book(runtime, true);
}

/// Reads the two left-handed preferences once. "1" is on.
void read_touch_hands(Runtime& runtime) {
    if (runtime.touch_hand_read)
        return;
    runtime.touch_hand_read = true;
    if (!runtime.preferences_file)
        return;
    const oa::platform::preferences::Values values =
        oa::platform::preferences::load(*runtime.preferences_file);
    namespace key = oa::ui::engine_settings::key;
    const auto on = [&](std::string_view name) {
        const auto found = values.find(std::string(name));
        return found != values.end() && found->second == "1";
    };
    runtime.touch_left = on(key::touch_left_handed);
    runtime.pad_left = on(key::pad_left_handed);
}

/// Rewrites an event into an installed key. True when the overlay keeps it.
bool issue_command(Runtime& runtime, MenuEvent& event, const char* command) {
    if (command == nullptr || runtime.battle == nullptr)
        return true;
    const int32_t code = installed_key_for_command(*runtime.battle, command);
    if (code == 0)
        return true;
    event.kind = MenuEvent::Kind::key;
    event.key = code;
    event.finger = false;
    event.right = false;
    event.primary = false;
    event.shift = false;
    event.released = false;
    return false;
}

/// Shows the touch or pad overlay and rewrites a hit into the battle's input.
/// @return true when the overlay consumed the event
bool route_battle_touch(Runtime& runtime, MenuEvent& event) {
    namespace touch = oa::kingdoms::ui::touch;
    if (runtime.battle == nullptr || !runtime.frame)
        return false;
    const bool finger = event.finger;
    const bool pad = event.kind == MenuEvent::Kind::pad;
    if (finger)
        runtime.touch_finger = true;
    // A grip key does not open the pad HUD. F13–F16 are grips only once a pad is open.
    if (pad)
        runtime.touch_pad = true;
    if (!runtime.touch_finger && !runtime.touch_pad)
        return false;
    read_touch_hands(runtime);
    const bool left = runtime.touch_finger ? runtime.touch_left : runtime.pad_left;
    const touch::View view{
        runtime.frame->width(),
        runtime.frame->height(),
        left,
        runtime.touch_finger,
        runtime.touch_pad,
        battle_faction_screen(*runtime.battle)
    };
    touch::refresh(runtime.touch, view);
    touch::set_orders(runtime.touch, battle_order_availability(*runtime.battle));
    touch::Decision decision{};
    const int x = event.kind == MenuEvent::Kind::pad ? runtime.battle_x : event.x;
    const int y = event.kind == MenuEvent::Kind::pad ? runtime.battle_y : event.y;
    if (pad)
        decision = touch::on_pad(runtime.touch, event.key, !event.released, x, y);
    else if (event.kind == MenuEvent::Kind::key || event.kind == MenuEvent::Kind::key_up)
        decision = touch::on_key(runtime.touch, event.key, event.kind == MenuEvent::Kind::key);
    else if (
        event.kind == MenuEvent::Kind::move || event.kind == MenuEvent::Kind::press ||
        event.kind == MenuEvent::Kind::release
    ) {
        const int phase = event.kind == MenuEvent::Kind::move    ? 0
                          : event.kind == MenuEvent::Kind::press ? 1
                                                                 : 2;
        decision = finger ? touch::on_finger(runtime.touch, phase, 0, event.x, event.y)
                          : touch::on_pointer(runtime.touch, phase, event.x, event.y);
    }
    touch::refresh(runtime.touch, view);
    if (runtime.touch.screen != nullptr && runtime.touch.screen[0] == 'o' &&
        (runtime.touch_screen != runtime.touch.screen ||
         runtime.touch_scale != runtime.touch.scale_milli)) {
        runtime.touch_screen = runtime.touch.screen;
        runtime.touch_scale = runtime.touch.scale_milli;
        runtime.pending.push_back(
            std::string("OA screen ") + runtime.touch.screen + " scale " +
            std::to_string(runtime.touch.scale_milli)
        );
        runtime.pending.push_back(
            touch::pinch_zooms() ? "Touch pinch zoom on" : "Touch pinch zoom off"
        );
    }
    const bool pass_modifiers = decision.effect != touch::Effect::key;
    const auto& latches = runtime.touch.hud.latches;
    namespace hud = oa::ui::touch_hud;
    const bool queued = latches.active(hud::Latch::queue) || latches.active(hud::Latch::times_five);
    const bool order_shift = pass_modifiers && queued;
    const bool select_shift = pass_modifiers && latches.active(hud::Latch::add);
    const bool control = pass_modifiers && decision.control;
    // With no latch and no FORCE, Shift and Ctrl stay the keyboard's.
    if (order_shift || select_shift || control || runtime.touch_modifiers_held) {
        set_battle_modifiers(*runtime.battle, order_shift, select_shift, control);
        runtime.touch_modifiers_held = order_shift || select_shift || control;
    }
    if (decision.effect == touch::Effect::consume)
        return true;
    if (decision.effect == touch::Effect::key)
        return issue_command(runtime, event, decision.command);
    if (decision.effect == touch::Effect::click) {
        event.kind = decision.down ? MenuEvent::Kind::press : MenuEvent::Kind::release;
        event.right = decision.right;
        event.finger = false;
        event.x = runtime.battle_x;
        event.y = runtime.battle_y;
        return false;
    }
    return false;
}

/// The controls the gamepad's focus walks on the screen that takes input now:
/// its panel's, then the marks Open Annihilation adds over the menu.
std::vector<pad_menus::Stop> pad_stops(Runtime& runtime) {
    std::vector<pad_menus::Stop> stops;
    if (runtime.requester && runtime.behind_dialog) {
        pad_menus::add_stops(runtime.message_box.root, stops);
        return stops;
    }
    if (runtime.match) {
        pad_menus::add_stops(runtime.match->view(), stops);
        return stops;
    }
    if (runtime.chooser) {
        pad_menus::add_stops(runtime.chooser->panel(), stops);
        return stops;
    }
    if (runtime.options_dialog) {
        pad_menus::add_stops(runtime.options_dialog->drawing(), stops);
        return stops;
    }
    const bool marks = !setup_visible(runtime) && !runtime.in_setup && !runtime.in_multiplayer &&
                       runtime.destination == menu::Destination::none && !runtime.story &&
                       !runtime.opponents;
    if (runtime.skirmish && !runtime.paused)
        pad_menus::add_stops(runtime.skirmish->panel(), stops);
    else if (runtime.caller && !runtime.paused)
        pad_menus::add_stops(*runtime.caller, stops);
    else if (runtime.story)
        pad_menus::add_stops(runtime.story->journal.root, stops);
    else if (
        runtime.destination != menu::Destination::none && runtime.panels && runtime.panels->root
    )
        pad_menus::add_stops(*runtime.panels->root, stops);
    else if (runtime.opponents)
        for (const auto& panel : runtime.opponents->panels())
            pad_menus::add_stops(panel, stops);
    else
        pad_menus::add_stops(
            runtime.paused || runtime.covered_menu ? runtime.panel_root : runtime.root, stops
        );
    if (marks)
        for (const auto& mark : runtime.overlay.controls().controls)
            stops.push_back(
                {"oa." + mark.name,
                 mark.rect.x,
                 mark.rect.y,
                 mark.rect.width,
                 mark.rect.height,
                 formats::gui::Kind::button}
            );
    return stops;
}

/// Gives a menu a key as the keyboard does: pressed, then let go.
bool pad_key(Runtime& runtime, int32_t key) {
    MenuEvent press{};
    press.kind = MenuEvent::Kind::key;
    press.key = key;
    const bool changed = take_menu_input(runtime, press);
    MenuEvent release = press;
    release.kind = MenuEvent::Kind::key_up;
    return take_menu_input(runtime, release) || changed;
}

/// Takes a gamepad button on a menu, as on Total Annihilation's 640x480
/// menus: the D-pad and the bumpers move the focus, which brings the pointer
/// to the control as a mouse would, A clicks the focused control (with none,
/// it focuses the first), B is Escape and Start is Enter. A list takes up and
/// down on its rows and a slider left and right on its steps, as the
/// keyboard's arrows do.
///
/// @return what the menu did, or none for a button or a screen left to the
///     existing handling (the battle, the open Open Annihilation dialogs)
std::optional<bool> take_pad_menu(Runtime& runtime, const MenuEvent& event) {
    using pad_menus::Move;
    if (event.kind != MenuEvent::Kind::pad || runtime.overlay.modal() ||
        (runtime.showing_battle && !runtime.chooser))
        return std::nullopt;
    const Move chosen = pad_menus::move_of(event.key);
    if (chosen == Move::none)
        return std::nullopt;
    if (event.released)
        return false;
    const auto stops = pad_stops(runtime);
    // A mark the keys or the pointer focused is where the pad goes on from.
    const auto& marks = runtime.overlay.screen();
    if (marks.focus >= 0 && marks.focus < marks.control_count &&
        (!runtime.pad_focus || runtime.pad_focus->name.starts_with("oa."))) {
        const std::string name = std::string("oa.") + marks.controls[marks.focus].id;
        for (const auto& stop : stops)
            if (stop.name == name)
                runtime.pad_focus = stop;
    }
    const pad_menus::Stop* focused = nullptr;
    if (runtime.pad_focus)
        for (const auto& stop : stops)
            if (stop.name == runtime.pad_focus->name && stop.x == runtime.pad_focus->x &&
                stop.y == runtime.pad_focus->y)
                focused = &stop;
    if (!focused)
        runtime.pad_focus.reset();
    const auto kind = focused ? focused->kind : formats::gui::Kind::window;
    const bool list = kind == formats::gui::Kind::list_box;
    const bool slider = kind == formats::gui::Kind::slider;
    switch (chosen) {
    case Move::back:
        return pad_key(runtime, menu_keys::escape);
    case Move::default_button:
        return pad_key(runtime, menu_keys::enter);
    case Move::press: {
        if (!focused)
            break;
        const int32_t x = focused->x + focused->width / 2;
        const int32_t y = focused->y + focused->height / 2;
        MenuEvent click{};
        click.kind = MenuEvent::Kind::press;
        click.x = x;
        click.y = y;
        bool changed = take_menu_input(runtime, click);
        click.kind = MenuEvent::Kind::release;
        changed = take_menu_input(runtime, click) || changed;
        return changed;
    }
    case Move::up:
    case Move::down:
        if (list)
            return pad_key(runtime, chosen == Move::up ? menu_keys::up : menu_keys::down);
        break;
    case Move::left:
    case Move::right:
        if (slider)
            return pad_key(runtime, chosen == Move::left ? menu_keys::left : menu_keys::right);
        break;
    default:
        break;
    }
    const bool backwards = chosen == Move::up || chosen == Move::left || chosen == Move::previous;
    const auto next = pad_menus::step(stops, runtime.pad_focus, backwards);
    if (!next)
        return false;
    const auto& stop = stops[*next];
    runtime.pad_focus = stop;
    // The menu's own control takes the focus from a mark.
    if (!stop.name.starts_with("oa."))
        (void)runtime.overlay.handle(settings::Action::cancel);
    runtime.pending.push_back("Pad focus " + stop.name);
    MenuEvent point{};
    point.kind = MenuEvent::Kind::move;
    point.x = stop.x + stop.width / 2;
    point.y = stop.y + stop.height / 2;
    (void)take_menu_input(runtime, point);
    return true;
}

/// Gives the War Room's screens an event that only they take: the secondary
/// button, the wheel or typed text.
/// @return true when the screen is to be drawn again
bool take_war_room_input(Runtime& runtime, const MenuEvent& event) {
    if (!runtime.in_war_room || !runtime.opponents || runtime.overlay.modal() || runtime.match)
        return false;
    auto& screens = *runtime.opponents;
    const auto before = screens.current();
    if (event.kind == MenuEvent::Kind::wheel) {
        constexpr float rows_per_notch = 3;
        return screens.wheel(event.x, event.y, -static_cast<int>(event.notches * rows_per_notch));
    }
    if (event.kind == MenuEvent::Kind::text)
        screens.type(event.text);
    else if (event.kind == MenuEvent::Kind::press || event.kind == MenuEvent::Kind::release)
        static_cast<void>(
            screens.pointer(event.x, event.y, event.kind == MenuEvent::Kind::press, true)
        );
    else
        return false;
    if (screens.current() != before)
        runtime.pending.emplace_back("Multiplayer screen " + std::string(screens.current()));
    return true;
}

bool take_menu_input(Runtime& runtime, const MenuEvent& event) {
    using Button = oa::app::automation::PadButton;
    // Settings lists Touch and Controller once the player has used one.
    runtime.overlay.devices.touch = runtime.overlay.devices.touch || event.finger;
    runtime.overlay.devices.pad = runtime.overlay.devices.pad || event.kind == MenuEvent::Kind::pad;
    if (event.kind == MenuEvent::Kind::wheel) {
        if (runtime.overlay.modal())
            return runtime.overlay.wheel(event.x, event.y, event.notches);
        if (runtime.showing_battle || runtime.chooser)
            return false;
        if (runtime.in_war_room)
            return take_war_room_input(runtime, event);
    } else if (event.kind == MenuEvent::Kind::press || event.kind == MenuEvent::Kind::key) {
        runtime.list_wheel = {};
    }
    if (event.kind == MenuEvent::Kind::text || (event.right && !runtime.showing_battle))
        return take_war_room_input(runtime, event);
    if (const auto taken = take_pad_menu(runtime, event))
        return *taken;
    if (runtime.requester && runtime.behind_dialog) {
        const bool changed = runtime.menu->handle(event);
        if (!runtime.menu->closed())
            return changed;
        runtime.pending.push_back("Message answer " + std::to_string(runtime.message_box.choice));
        const MenuEvent pointer{
            MenuEvent::Kind::move, runtime.menu->pointer_x(), runtime.menu->pointer_y()
        };
        runtime.menu = std::move(runtime.requester);
        runtime.composed = std::move(runtime.behind_dialog);
        runtime.behind_dialog.reset();
        return runtime.menu->handle(pointer);
    }
    const bool key = event.kind == MenuEvent::Kind::key;
    if (key || event.kind == MenuEvent::Kind::key_up) {
        runtime.keyboard.update(event.key, key);
        if (event.key == menu_keys::left_command) {
            runtime.left_command = key;
            return false;
        }
        if (event.key == menu_keys::right_command) {
            runtime.right_command = key;
            return false;
        }
    }
    // A held Escape takes back one thing, and never closes the menu it opened.
    if (key && event.key == menu_keys::escape && event.repeat &&
        (runtime.showing_battle || runtime.paused))
        return false;
    if (runtime.match) {
        const bool changed = runtime.match->handle(event);
        if (runtime.story && runtime.match->result_closed()) {
            const bool menu = runtime.match->finished();
            const bool replay = runtime.match->replaying_chapter();
            runtime.match.reset();
            runtime.battle.reset();
            runtime.frozen.reset();
            runtime.showing_battle = false;
            runtime.sound->menu();
            runtime.ground.pixels.clear();
            if (menu) {
                if (!open_main_menu(runtime, false))
                    return false;
                log_screen(runtime);
                return true;
            }
            runtime.story->victory.reset();
            runtime.story->loading_picture.reset();
            // A loss plays the chapter again. A win returns to the book.
            if (replay)
                return start_chapter(runtime);
            if (!show_chapter(runtime))
                return false;
            bind_adventure(runtime);
            log_screen(runtime);
            return true;
        }
        if (!runtime.match->finished()) {
            runtime.room = runtime.match->take_room();
            if (!runtime.room)
                return changed;
        }
        runtime.match.reset();
        runtime.battle.reset();
        runtime.position.reset();
        runtime.frozen.reset();
        if (!open_main_menu(runtime, false))
            return false;
        return !runtime.room || open_panel(runtime, kSkirmishScreen);
    }
    if (runtime.showing_battle && runtime.battle &&
        (event.kind == MenuEvent::Kind::move || event.kind == MenuEvent::Kind::press ||
         event.kind == MenuEvent::Kind::release)) {
        runtime.battle_x = event.x;
        runtime.battle_y = event.y;
        if (battle_menu_open(*runtime.battle))
            track_menu_pointer(*runtime.battle, event.x, event.y, event.focused);
    }
    if (runtime.chooser)
        return !event.right && chooser_event(runtime, event);
    const bool pad = event.kind == MenuEvent::Kind::pad && !event.released;
    const bool pause = (key && event.key == menu_keys::f2) ||
                       (pad && event.key == static_cast<int32_t>(Button::start));
    const bool shortcut =
        key && event.key == ',' &&
        (runtime.keyboard.held(0x199) || runtime.left_command || runtime.right_command);
    if (runtime.showing_battle) {
        MenuEvent play = event;
        if (runtime.battle && !battle_menu_open(*runtime.battle) &&
            route_battle_touch(runtime, play))
            return true;
        const bool held = runtime.battle && battle_menu_open(*runtime.battle);
        // F1, the installed battle menu key, and Start open the menus, and so
        // does Escape with nothing left to take back. F2 is the installed
        // briefing key.
        const bool start = pad && event.key == static_cast<int32_t>(Button::start);
        const bool escape_menu =
            key && event.key == menu_keys::escape && !held && runtime.battle &&
            battle_escape_step(*runtime.battle, runtime.overlay.escape_opens_menu()) ==
                oa::ui::engine_settings::EscapeStep::open_menu;
        const bool menu_key = start || escape_menu || (key && event.key == menu_keys::f1);
        // The battle menu key while a recording is open draws the playback menu.
        if (runtime.watch && menu_key && !held)
            return open_playback_menu(runtime);
        if (!held && runtime.battle && runtime.launch && runtime.launch->live_menus && menu_key)
            return open_pause(runtime);
        if (held) {
            if (shortcut)
                return runtime.overlay.settings_shortcut();
            if (event.kind == MenuEvent::Kind::move)
                runtime.overlay.hover(event.x, event.y);
            if ((!event.right && take_settings_input(runtime, event)) || runtime.overlay.modal())
                return true;
        }
        // A run of --match-ticks is over before its picture shows: no battle
        // is left to play, and Escape leaves the picture.
        if (key && event.key == menu_keys::escape && !runtime.battle)
            return return_from_battle(runtime);
        if (runtime.battle) {
            // Start runs the installed battle menu command and closes the open menu as F1 does.
            auto routed = play;
            if (escape_menu) {
                routed.kind = MenuEvent::Kind::battle_menu;
            } else if (start && held) {
                routed.kind = MenuEvent::Kind::key;
                routed.key = menu_keys::f1;
            } else if (start) {
                (void)issue_command(runtime, routed, "F2Menu");
            }
            const auto action = battle_input(*runtime.battle, routed, runtime.pending);
            if (action == BattleAction::information)
                return open_battle_briefing(runtime);
            if (action == BattleAction::save || action == BattleAction::load) {
                open_chooser(runtime, action == BattleAction::save ? "SaveGame" : "LoadGame");
                return true;
            }
            if (action == BattleAction::settings)
                return runtime.overlay.handle(settings::Action::open_settings);
            if (action == BattleAction::confirm_exit) {
                runtime.paused = std::make_unique<PausedBattle>(runtime);
                return open_panel(
                    runtime,
                    menus::resource(runtime.pause_mode, Destination::confirm_exit),
                    Destination::confirm_exit
                );
            }
            if (action == BattleAction::restart || action == BattleAction::main_menu) {
                if (action == BattleAction::restart && runtime.story) {
                    release_battle(runtime);
                    runtime.story->victory.reset();
                    return start_chapter(runtime);
                }
                if (!return_from_battle(runtime))
                    return false;
                if (action == BattleAction::restart)
                    return runtime.story ? start_chapter(runtime) : start_skirmish(runtime);
                if (runtime.skirmish) {
                    runtime.skirmish.reset();
                    main_menu(runtime);
                } else
                    close_panel(runtime);
                return true;
            }
            const bool opened = battle_menu_open(*runtime.battle);
            const auto size = oa::ui::kit::Point{runtime.frame->width(), runtime.frame->height()};
            if (action == BattleAction::exit_dialog) {
                runtime.overlay.open_menu(
                    menus::resource(runtime.pause_mode, Destination::exit), size
                );
            } else if (opened != held || action == BattleAction::cancel) {
                if (opened) {
                    runtime.pause_mode = runtime.in_room ? SaveMode::multiplayer
                                         : runtime.story ? SaveMode::campaign
                                                         : SaveMode::skirmish;
                    const auto [dx, dy] = battle_menu_shift(*runtime.battle);
                    runtime.overlay.open_menu(
                        menus::resource(runtime.pause_mode, Destination::pause), size, {dx, dy}
                    );
                } else {
                    runtime.overlay.open_menu(battle_parent(runtime), size);
                }
            }
        }
        return false;
    }
    // The pause dialog is a different menu from the setup that started the match.
    if (runtime.skirmish && !runtime.paused)
        return take_setup_input(runtime, event);
    if (runtime.caller && !runtime.paused) {
        const bool changed = runtime.menu->handle(event);
        const auto child = runtime.menu->take_setup_child();
        const auto name = child ? runtime.caller->children[*child].name.text : std::string{};
        if (name == "ChangeUser")
            return open_setup(runtime, "playerdialogue");
        if (name == "Map" || name == "ViewMap")
            return open_setup(runtime, name == "Map" ? "choosemap" : "viewmap");
        if (name == "Previous" ||
            (event.kind == MenuEvent::Kind::key && event.key == menu_keys::escape)) {
            main_menu(runtime);
            return true;
        }
        return changed;
    }
    if (runtime.story)
        return adventure_input(runtime, event);
    const bool panel = runtime.in_setup || runtime.in_multiplayer;
    if ((runtime.in_setup || runtime.choosing_map()) && !runtime.overlay.modal() &&
        choose_row(
            runtime, runtime.map_list, runtime.choosing_map() ? "MapName" : "MapNameTemplate", event
        ))
        return open_panel(runtime, runtime.choosing_map() ? "choosemap" : kSkirmishScreen);
    // A dialog takes its own navigation keys before the menu checks accelerators.
    if (runtime.overlay.modal() && key)
        return take_settings_input(runtime, event);
    const bool chatting = runtime.online_room_open();
    const bool room_line = runtime.in_room && runtime.menu->chatting();
    const bool typing = (runtime.opponents || chatting) && event.key >= ' ' && event.key <= '~';
    if (key || event.kind == MenuEvent::Kind::key_up) {
        if (shortcut && !panel && runtime.overlay.settings_shortcut())
            return true;
        if (event.key == menu_keys::left_ctrl || event.key == menu_keys::right_ctrl)
            return false;
        // The address and chat fields use Shift and take punctuation.
        // Localized Options prompts also use keys outside the menu accelerators.
        if (!typing && !chatting && !room_line && !runtime.entering_address() &&
            !runtime.options_dialog &&
            (event.key == menu_keys::left_shift || event.key == menu_keys::right_shift ||
             (!event.settings_shortcut && !menu_key(static_cast<uint32_t>(event.key)))))
            return false;
    }
    if (runtime.destination != menu::Destination::none) {
        const bool changed = runtime.menu->handle(event);
        if (runtime.menu->take_action() == MenuAction::previous ||
            (key && event.key == menu_keys::escape) ||
            (pad && event.key == static_cast<int32_t>(Button::b))) {
            close_panel(runtime);
            runtime.destination = menu::Destination::none;
            return true;
        }
        return changed;
    }
    if (key && event.key == ',' && event.primary)
        return !runtime.overlay.modal() && runtime.overlay.handle(settings::Action::open_settings);
    if (runtime.options_dialog && !runtime.overlay.modal())
        return take_options_dialog(runtime, event);
    if (runtime.opponents) {
        auto& screens = *runtime.opponents;
        const auto before = screens.current();
        auto action = multiplayer::Action::none;
        // The window gives the letters of these keys as typed text.
        if (key && typing && runtime.window && screens.takes_text())
            return false;
        if (key) {
            constexpr int32_t shift = 0x198;
            auto code = event.key;
            if (typing && runtime.keyboard.held(shift)) {
                if (code == '=')
                    code = '+';
                else if (code >= 'a' && code <= 'z')
                    code -= 'a' - 'A';
            }
            action = screens.key(code);
        } else if (event.kind == MenuEvent::Kind::press || event.kind == MenuEvent::Kind::release)
            action = screens.pointer(event.x, event.y, event.kind == MenuEvent::Kind::press);
        if (event.kind == MenuEvent::Kind::move || event.kind == MenuEvent::Kind::press ||
            event.kind == MenuEvent::Kind::release) {
            if (event.kind == MenuEvent::Kind::move)
                screens.hover(event.x, event.y);
            auto move = event;
            move.kind = MenuEvent::Kind::move;
            runtime.menu->handle(move);
        }
        if (action == multiplayer::Action::main_menu) {
            runtime.opponents.reset();
            runtime.searching = false;
            close_panel(runtime);
            runtime.pending.emplace_back("Multiplayer closed.");
        } else {
            if (before == "battlemenumulti" && screens.current() == "selectgame")
                runtime.lan.reset();
            if (runtime.in_war_room && !screens.in_war_room())
                leave_online(runtime);
            auto& owner = runtime.session;
            using multiplayer::Action;
            switch (action) {
            case Action::online:
                if (runtime.launch->multiplayer == nullptr) {
                    const WarRoomEntryResult entry = offer_war_room(runtime.online_table);
                    if (entry.opened) {
                        runtime.in_war_room = true;
                    } else {
                        screens.open("selectgame");
                        screens.refuse(entry.notice);
                    }
                }
                break;
            case Action::search:
                runtime.searching = true;
                break;
            case Action::host:
                if (owner.host)
                    owner.host(owner.context, screens.hosted());
                else
                    screens.refuse("Hosting is unavailable.");
                break;
            case Action::join:
                if (runtime.lan)
                    connect_room(runtime, MenuAction::join);
                break;
            case Action::play:
                if (owner.play)
                    owner.play(owner.context, screens.value());
                else
                    screens.refuse("Starting a network game is unavailable.");
                break;
            case Action::watch: {
                const auto path = oa::platform::path_from_utf8(screens.value());
                const auto error = owner.watch ? owner.watch(owner.context, path)
                                               : std::string("Playback is unavailable.");
                if (!error.empty())
                    screens.refuse(error);
                break;
            }
            default:
                break;
            }
            if (screens.current() != before)
                runtime.pending.emplace_back(
                    "Multiplayer screen " + std::string(screens.current())
                );
            if (!screens.notice().empty())
                runtime.pending.emplace_back(screens.notice());
        }
        return true;
    }
    if (!runtime.overlay.modal()) {
        const bool resume = (key && event.key == menu_keys::escape) ||
                            (pad && event.key == static_cast<int32_t>(Button::b));
        if (resume && runtime.lan_background)
            return close_room_dialog(runtime);
        if (panel && resume) {
            leave_panel(runtime);
            return true;
        }
        if ((runtime.covered_menu || runtime.paused) && !panel && (pause || resume))
            return follow_dialog(runtime, menus::dismissal(runtime.dialog));
        if (!panel &&
            (pause || (key && event.key == menu_keys::escape &&
                       runtime.overlay.screen().focus < 0 && runtime.overlay.escape_opens_menu())))
            return open_pause(runtime);
    }
    if (event.kind == MenuEvent::Kind::move) {
        const bool highlight =
            (!panel || runtime.overlay.modal()) && runtime.overlay.hover(event.x, event.y);
        const bool notice_hit = runtime.overlay.notice_button_hovered();
        if (notice_hit) {
            runtime.pending.emplace_back("Notice hit");
        }
        if (runtime.overlay.modal()) {
            runtime.menu->point(event.x, event.y);
            return highlight;
        }
        return runtime.menu->handle(event) || highlight;
    }
    if ((!panel || runtime.overlay.modal()) && take_settings_input(runtime, event))
        return true;
    if (runtime.overlay.modal())
        return false;
    if (chatting && key && event.key == menu_keys::enter)
        return send_room_chat(runtime);
    if (chatting && event.kind == MenuEvent::Kind::wheel)
        return runtime.room_chat.scroll(runtime.panel_root, event);
    const bool changed = runtime.menu->handle(event);
    if (chatting)
        runtime.room_chat.typed = runtime.menu->edit_text();
    if (runtime.menu->take_information()) {
        runtime.information = true;
        runtime.options_dialog = std::make_unique<options::Screen>(
            *runtime.store, preview_settings(runtime), runtime.options.language()
        );
        runtime.pending.emplace_back("Game information preview page gamesettings");
        return true;
    }
    if (runtime.menu->take_options()) {
        open_installed_options(runtime);
        return true;
    }
    const auto action = runtime.menu->take_action();
    switch (action) {
    case MenuAction::host:
    case MenuAction::refresh:
    case MenuAction::join:
        return connect_room(runtime, action);
    case MenuAction::multiplayer:
        if (runtime.covered_menu || runtime.menu->quit())
            break;
        {
            const auto selection = runtime.menu->take_selection();
            // Without its connection screen the menu stays open and names the missing file.
            if (!runtime.panels->root)
                return open_choice(runtime, selection);
            if (!selection.panel.empty())
                runtime.pending.push_back("Opened " + std::string(selection.panel));
            if (!open_panel(runtime, "selectgame", Destination::pause, &*runtime.panels->root))
                return false;
            if (!runtime.cinema.input.empty() &&
                runtime.cinema.input.front().kind == MenuEvent::Kind::release)
                runtime.cinema.input.pop_front();
        }
        // Scripted matches use the fixed two-seat setup and start directly.
        // A War Room battle is the exception: its entry lives on the
        // connection screen, so the screens open for it either way.
        if (!runtime.match_ticks || war_room_battle_requested(runtime.online_table)) {
            if (runtime.session.context == &runtime)
                runtime.session.expansion = campaign::expansion_installed(
                    *runtime.store, runtime.options.flag("", "PretendNoExpansion", false)
                );
            if (runtime.session.command.player_set || runtime.session.command.game_set ||
                runtime.session.command.password_set) {
                const auto saved = [&](std::string_view key) {
                    for (const auto& spec : platform::text_rules)
                        if (spec.name == key)
                            return platform::text_value(runtime.options, spec, "");
                    return std::string{};
                };
                ui::multiplayer::keep_saved_host_texts(
                    runtime.session.command,
                    saved("PlayerName"),
                    saved("GameName"),
                    saved("GamePassword")
                );
            }
            runtime.opponents =
                std::make_unique<multiplayer::Screens>(*runtime.store, runtime.session);
            if (runtime.opponents->current().empty()) {
                // Leave the panel up so the key that follows can return to the menu.
                runtime.opponents.reset();
                runtime.pending.emplace_back("This installation has no connection screen.");
            }
        }
        return true;
    case MenuAction::story: {
        const auto selection = runtime.menu->take_selection();
        runtime.game = std::make_unique<KingdomsGame>();
        runtime.story = std::make_unique<Campaign>(*runtime.store, *runtime.game);
        runtime.story->moves = runtime.script.moves;
        if (runtime.window)
            runtime.story->present_loading = [&runtime](const Frame& frame) {
                runtime.pace.sample();
                runtime.window->present(frame, true, nullptr);
            };
        auto& options = runtime.options;
        if (runtime.headless && !runtime.preferences_file) {
            namespace prefs = oa::platform::preferences;
            options.restore(prefs::load(prefs::default_file()));
        }
        const campaign::BookOptions settings{
            options.language(),
            options.flag("", "PretendNoExpansion", false),
            options.flag("GameOptions", "CrusadesBalance", false),
            options.text("GameOptions", "FavoriteUser").value_or(""),
            options.text("GameOptions", "FavoriteCampaign").value_or(""),
            &runtime.progress
        };
        if (auto error = runtime.story->open(
                *runtime.store,
                runtime.pending,
                runtime.profiles.empty() ? runtime.folder : runtime.profiles,
                settings
            );
            !error.empty()) {
            runtime.story.reset();
            runtime.game.reset();
            return open_choice(runtime, selection);
        }
        // The chapter list is already recorded. The intro plays once, then the chooser.
        if (!selection.panel.empty())
            runtime.pending.push_back("Opened " + std::string(selection.panel));
        if (!play_menu_film(runtime, selection))
            return false;
        if (runtime.story->journal.screen == Screen::choice) {
            // A saved account keeps the spelling in the progress table when the
            // favourite was stored in another case and has no save directory yet.
            const auto& favorite = settings.favorite_user;
            auto& picked = runtime.story->journal.choice;
            if (!favorite.empty() && !same_name(picked.player, favorite)) {
                const auto saved = std::find_if(
                    runtime.progress.begin(), runtime.progress.end(), [&](const auto& entry) {
                        return same_name(entry.first.first, favorite);
                    }
                );
                if (saved != runtime.progress.end()) {
                    // The dialog is already open. A non-character redraws the edit
                    // from this spelling and leaves the typed text alone.
                    picked.player = saved->first.first;
                    runtime.story->journal.key(0);
                }
            }
            runtime.pending.push_back(std::string("Requested ") + campaign_chooser(runtime));
        }
        runtime.covered_menu = std::move(runtime.menu);
        bind_adventure(runtime);
        // The release belongs to the button that opened the book, not the chooser.
        if (!runtime.cinema.input.empty() &&
            runtime.cinema.input.front().kind == MenuEvent::Kind::release)
            runtime.cinema.input.pop_front();
        runtime.pending.emplace_back("Opened campaign choice.");
        return true;
    }
    case MenuAction::accept:
        if (runtime.entering_address()) {
            runtime.join_target = runtime.menu->edit_text();
            runtime.join_target_set = true;
            runtime.lan.reset();
            return connect_room(runtime, MenuAction::refresh);
        }
        if (runtime.choosing_map()) {
            if (auto error = runtime.lan->choose_map(runtime.menu->take_choice()); !error.empty())
                return connection_error(runtime, std::move(error));
            return open_room(runtime);
        }
        if ((runtime.covered_menu || runtime.paused) && !panel)
            return follow_dialog(runtime, "Ok") || changed;
        break;
    case MenuAction::choose:
    case MenuAction::next_page:
    case MenuAction::prior_page:
        break;
    case MenuAction::player_side:
    case MenuAction::computer_side:
        if (runtime.in_setup || (runtime.in_room && action == MenuAction::player_side)) {
            auto& side =
                action == MenuAction::player_side ? runtime.seats.player : runtime.seats.computer;
            const auto& names = runtime.playable_sides;
            auto selected = std::ranges::find_if(names, [&](const auto& entry) {
                return runtime.in_room ? entry.first == runtime.lan->settings().side
                                       : entry.second == side;
            });
            if (selected == names.end())
                break;
            if (++selected == names.end())
                selected = names.begin();
            if (runtime.in_room) {
                if (auto error = runtime.lan->choose_side(selected->first); !error.empty())
                    return connection_error(runtime, std::move(error));
                return open_room(runtime);
            }
            side = selected->second;
            return open_panel(runtime, kSkirmishScreen);
        }
        break;
    case MenuAction::player_team:
        if (runtime.in_room && runtime.lan) {
            const auto next = ui::multiplayer::next_team(runtime.lan->seat_team(0));
            if (auto error = runtime.lan->choose_team(next); !error.empty())
                return connection_error(runtime, std::move(error));
            return open_room(runtime);
        }
        break;
    case MenuAction::setup:
        if (!runtime.covered_menu && !runtime.menu->quit()) {
            (void)runtime.menu->take_choice();
            return open_choice(runtime, runtime.menu->take_selection());
        }
        break;
    case MenuAction::previous:
        if (runtime.lan_background)
            return close_room_dialog(runtime);
        if ((runtime.covered_menu || runtime.paused) && !panel)
            return follow_dialog(runtime, menus::dismissal(runtime.dialog)) || changed;
        if (panel) {
            leave_panel(runtime);
            return true;
        }
        break;
    case MenuAction::play:
        if (runtime.in_setup)
            return start_skirmish(runtime);
        if (runtime.in_room && runtime.lan->start_host()) {
            if (runtime.war_room_launch_active)
                std::cout << "Kingdoms war room launch: the host pressed Play\n" << std::flush;
            return true;
        }
        [[fallthrough]];
    case MenuAction::toggle_ready:
        if (runtime.in_room && !runtime.lan->info(runtime.lan->game().local_seat).host &&
            (runtime.lan->stage() == LanStage::seated || action == MenuAction::toggle_ready)) {
            if (auto error = runtime.lan->toggle_guest_ready(); !error.empty())
                return connection_error(runtime, std::move(error));
            if (runtime.war_room_launch_active)
                std::cout << "Kingdoms war room launch: the guest pressed "
                          << (action == MenuAction::play ? "Play" : "Ready") << '\n'
                          << std::flush;
            return open_room(runtime);
        }
        break;
    case MenuAction::chat:
        if (runtime.in_room)
            return take_room_line(runtime);
        break;
    case MenuAction::none:
        break;
    }
    const auto choice = runtime.menu->take_choice();
    const bool covering = runtime.covered_menu || runtime.paused;
    if (runtime.in_multiplayer && !runtime.in_room && same_name(choice, "EnterTCPIPAddress") &&
        (!runtime.lan || runtime.lan->stage() < LanStage::waiting))
        return open_panel(runtime, "entertcpipaddress") || changed;
    if (runtime.in_room && same_name(choice, "Map") &&
        runtime.lan->info(runtime.lan->game().local_seat).host)
        return open_panel(runtime, "choosemap") || changed;
    if (runtime.in_room && same_name(choice, "ViewMap") &&
        !runtime.lan->info(runtime.lan->game().local_seat).host)
        return open_panel(runtime, "viewmap") || changed;
    if (covering && !runtime.binding && !runtime.showing_battle && !runtime.story &&
        (choice == "LoadGame" || choice == "SaveGame")) {
        open_chooser(runtime, choice);
        return true;
    }
    if (runtime.in_setup && same_name(choice, "LoadSkirmish")) {
        runtime.pause_mode = SaveMode::skirmish;
        open_chooser(runtime, "LoadGame");
        return true;
    }
    if (panel && same_name(choice, "Options"))
        return runtime.overlay.handle(settings::Action::open_settings) || changed;
    if (covering && !runtime.in_setup && !runtime.in_multiplayer && !runtime.story &&
        !runtime.showing_battle && !choice.empty())
        return follow_dialog(runtime, choice) || changed;
    if (!runtime.covered_menu && !runtime.menu->quit() && !choice.empty())
        return open_choice(runtime, runtime.menu->take_selection()) || changed;
    return changed;
}

/// Gives a recording's scripted keys and clicks to the menu, one frame at a time.
bool deliver_playback_input(Runtime& runtime) {
    if (runtime.next_step >= runtime.script.steps.size() ||
        runtime.script.steps[runtime.next_step].frame != runtime.frames_drawn + 1)
        return true;
    const InputStep& step = runtime.script.steps[runtime.next_step++];
    MenuEvent made{};
    for (const auto& event : step.events) {
        if (!headless_event(runtime, event, made)) {
            if (!runtime.problem.empty()) {
                runtime.failed = true;
                return false;
            }
            continue;
        }
        const auto* id_before = runtime.overlay.screen().id;
        const std::string_view before = id_before == nullptr ? std::string_view{} : id_before;
        (void)take_menu_input(runtime, made);
        if (!runtime.problem.empty()) {
            runtime.failed = true;
            return false;
        }
        // Resume clears the menu inside the key handler. Exit and the OA
        // square leave a choice for the dialog that follows.
        if (runtime.menu) {
            const auto choice = runtime.menu->take_choice();
            const auto action = runtime.menu->take_action();
            const bool menu_click = runtime.covered_menu && !runtime.showing_battle &&
                                    !runtime.in_setup && !runtime.in_multiplayer;
            if (menu_click && !choice.empty())
                (void)follow_dialog(runtime, choice);
            else if (menu_click && action == MenuAction::previous)
                (void)follow_dialog(runtime, menus::dismissal(runtime.dialog));
            if (!runtime.problem.empty()) {
                runtime.failed = true;
                return false;
            }
        }
        const auto* id_now = runtime.overlay.screen().id;
        const std::string_view now = id_now == nullptr ? std::string_view{} : id_now;
        if (before != now) {
            std::string line = "OA screen ";
            line.append(now);
            if (runtime.overlay.screen().locked != nullptr)
                line.append(" ").append(runtime.overlay.screen().locked);
            runtime.pending.push_back(std::move(line));
        }
    }
    return true;
}

/// Ends the run on a main menu exit, a confirmed battle exit or a game switch.
bool finished(const Runtime& runtime) {
    return runtime.menu->quit() || runtime.dialog == Destination::quit ||
           runtime.dialog == Destination::restart || runtime.dialog == Destination::main_menu ||
           runtime.dialog == Destination::resume || runtime.overlay.switching();
}

bool receive_input(void* context) {
    auto& runtime = *static_cast<Runtime*>(context);
    runtime.sound->update();
    if (runtime.cinema.quit ||
        !another_frame(runtime.frame_limit, runtime.frames_drawn, runtime.window != nullptr))
        return false;
    if (runtime.check_map_side)
        return true;
    if (!runtime.terrain_map.empty())
        return runtime.play_demo.empty() ? true : deliver_playback_input(runtime);
    runtime.now = runtime.clock_ms();
    if (!runtime.behind_dialog && runtime.messages.next) {
        ui::screens_dialogs::Request request;
        if (runtime.messages.next(runtime.messages.context, runtime.overlay.screen().id, request) &&
            (!show_message(runtime, request) || !draw_pointer(runtime))) {
            runtime.failed = true;
            return false;
        }
    }
    std::vector<MenuEvent> events;
    // The input file's step for the frame about to be drawn.
    if (runtime.next_step < runtime.script.steps.size() &&
        runtime.script.steps[runtime.next_step].frame == runtime.frames_drawn + 1) {
        const InputStep& step = runtime.script.steps[runtime.next_step++];
        if (runtime.window) {
            std::string problem = runtime.window->push(step.events);
            if (!problem.empty()) {
                fail(runtime, std::move(problem));
                runtime.failed = true;
                return false;
            }
        } else {
            // A press without a point uses the last move, including a move
            // earlier in this step that the menu has not seen yet.
            MenuEvent made;
            made.x = runtime.showing_battle ? runtime.battle_x : runtime.menu->pointer_x();
            made.y = runtime.showing_battle ? runtime.battle_y : runtime.menu->pointer_y();
            for (const auto& event : step.events) {
                if (headless_event(runtime, event, made))
                    events.push_back(made);
                else if (!runtime.problem.empty()) {
                    runtime.failed = true;
                    return false;
                }
            }
        }
    }
    const bool open =
        !runtime.window || runtime.window->pump(runtime.overlay.frame_wait_ms(), events);
    const int32_t x = runtime.menu->pointer_x();
    const int32_t y = runtime.menu->pointer_y();
    const bool had_dialog = runtime.behind_dialog.has_value();
    bool changed = !had_dialog && (runtime.match ? runtime.match->advance(runtime.frames_drawn)
                                                 : runtime.overlay.update());
    if (!runtime.match && runtime.searching && runtime.opponents) {
        runtime.searching = false;
        auto& owner = runtime.session;
        auto& screens = *runtime.opponents;
        if (owner.discover)
            screens.discovered(owner.discover(owner.context, screens.value()));
        else {
            screens.key(menu_keys::escape);
            screens.refuse("Network discovery is unavailable.");
            runtime.pending.emplace_back(screens.notice());
        }
        runtime.pending.emplace_back("Multiplayer screen " + std::string(screens.current()));
        changed = true;
    }
    if (!runtime.match && runtime.opponents) {
        const auto before = runtime.opponents->current();
        changed = runtime.opponents->update() || changed;
        if (runtime.opponents->current() != before) {
            runtime.pending.emplace_back(
                "Multiplayer screen " + std::string(runtime.opponents->current())
            );
            if (!runtime.opponents->notice().empty())
                runtime.pending.emplace_back(runtime.opponents->notice());
        }
    }
    if (runtime.window)
        runtime.window->accept_text(
            runtime.in_war_room && runtime.opponents && !runtime.match &&
            !runtime.overlay.modal() && runtime.opponents->takes_text()
        );
    pump_war_room(runtime.online_table, runtime.now);
    if (!runtime.match && runtime.options_dialog && !runtime.overlay.modal())
        changed = runtime.options_dialog->pulse() || changed;
    auto& cinema = runtime.cinema;
    cinema.input.insert(cinema.input.end(), events.begin(), events.end());
    while (!cinema.input.empty()) {
        const MenuEvent event = cinema.input.front();
        cinema.input.pop_front();
        const std::string_view before = runtime.overlay.screen().id;
        changed = take_menu_input(runtime, event) || changed;
        if (cinema.quit)
            return false;
        if (!runtime.problem.empty()) {
            runtime.failed = true;
            return false;
        }
        if (runtime.overlay.take_key_bindings_request() && !runtime.options_dialog) {
            // The page needs a menu under it. A battle still being played has none.
            if (runtime.showing_battle)
                runtime.overlay.notice(
                    "oa_box_key_bindings",
                    "Key bindings",
                    "Pause the battle or return to the main menu to change the keys."
                );
            else
                open_key_bindings(runtime);
        }
        if (runtime.overlay.take_atlas_request())
            open_darien_atlas(runtime);
        if (runtime.overlay.take_folder_request() && runtime.window) {
            const auto name = runtime.overlay.folder_name();
            const auto request = settings::current_request();
            const auto* files = request.files;
            if (runtime.overlay.other_folder() && request.ta_folder)
                runtime.window->show_folder(*request.ta_folder, runtime.opener);
            else if (name.empty())
                runtime.window->show_folder(runtime.folder, runtime.opener);
            else if (files)
                runtime.window->show_folder(*files / "Kingdoms" / name, runtime.opener);
        }
        if (runtime.missing_expansion && !runtime.overlay.modal())
            installation_notices(runtime, false);
        const auto& shown = runtime.overlay.screen();
        if (before != shown.id) {
            if (before == "oa_box_iron_plague_missing") {
                runtime.options.set_text(
                    "", "IronPlagueNoticeFolder", oa::platform::path_to_utf8(runtime.folder)
                );
                save_game_options(runtime);
            }
            std::string line = "OA screen " + std::string(shown.id);
            if (shown.locked)
                line += " " + std::string(shown.locked);
            runtime.pending.push_back(std::move(line));
        }
        for (std::string& line : runtime.menu->take_reports())
            runtime.pending.push_back(std::move(line));
        if (finished(runtime))
            break;
    }
    if (runtime.story && !runtime.showing_battle) {
        auto& journal = runtime.story->journal;
        if ((journal.screen == Screen::choice || journal.screen == Screen::information) &&
            journal.lists.handle(
                journal.root,
                journal.choice,
                journal.rows,
                campaign::ListPointer::Action::pulse,
                runtime.menu->pointer_x(),
                runtime.menu->pointer_y()
            )) {
            bind_adventure(runtime);
            changed = true;
        }
    }
    if (runtime.story && runtime.story->journal.screen == Screen::movie) {
        auto& journal = runtime.story->journal;
        const auto previous = journal.picture().index;
        journal.advance(runtime.now - runtime.started);
        if (journal.screen != Screen::movie) {
            runtime.cinema.end_chapter();
            if (!start_chapter(runtime))
                return false;
        } else if (previous != journal.picture().index)
            runtime.cinema.sound(journal.picture());
        changed = true;
    }
    changed = drive_war_room_launch(runtime) || changed;
    changed = poll_room(runtime) || changed;
    changed = take_room_chat(runtime) || changed;
    if (!runtime.problem.empty()) {
        runtime.failed = true;
        return false;
    }
    if (runtime.showing_battle) {
        runtime.changed = true;
        return open;
    }
    // A text field advances its blink once per menu frame, even between key presses.
    if (runtime.entering_address() || runtime.online_room_open() ||
        (runtime.story && runtime.story->journal.screen == Screen::choice))
        changed = true;
    if (changed && !compose_menu(runtime)) {
        runtime.failed = true;
        return false;
    }
    if ((changed || runtime.hover.active() || had_dialog != runtime.behind_dialog.has_value() ||
         x != runtime.menu->pointer_x() || y != runtime.menu->pointer_y()) &&
        !draw_pointer(runtime)) {
        runtime.failed = true;
        return false;
    }
    return open && !finished(runtime);
}

/// Paints the touch or pad overlay into the battle frame, and into the ground
/// picture when that picture is what a headless snapshot writes.
void paint_touch_overlay(Runtime& runtime) {
    auto& frame = *runtime.frame;
    auto& picture = runtime.ground.pixels;
    const auto wide = static_cast<std::size_t>(frame.width());
    const auto high = static_cast<std::size_t>(frame.height());
    const bool same = picture.size() == wide * high;
    oa::kingdoms::ui::touch::paint_frame(
        runtime.touch,
        frame.pixels(),
        frame.width(),
        frame.height(),
        frame.stride(),
        same ? picture.data() : nullptr,
        same ? static_cast<int>(picture.size()) : 0
    );
}

bool step_game(void* context) {
    auto& runtime = *static_cast<Runtime*>(context);
    if (auto* pace = live_pace(runtime))
        pace->sample();
    if (!runtime.showing_battle || !runtime.battle)
        return true;
    // QUEUE, ADD and FORCE change the pointer for the events just handled.
    // The battle picture reads Shift while it draws, and that path still has
    // no order-mark hook, so the latch must be up before the picture runs.
    // Only what the overlay held is let go: a Shift on the keyboard stays down.
    if (runtime.touch_modifiers_held) {
        set_battle_modifiers(*runtime.battle, false, false, false);
        runtime.touch_modifiers_held = false;
    }
    std::optional<bool> skirmish_result;
    auto& result = runtime.story ? runtime.story->victory : skirmish_result;
    auto problem = step_battle(
        *runtime.battle, result, *runtime.store, *runtime.frame, runtime.headless, runtime.pending
    );
    if (!problem.empty() && runtime.in_room &&
        (runtime.war_room_launch_active || !runtime.headless)) {
        // A launched battle whose other player went away ends where every
        // launched battle ends, so its route is removed with its room.
        if (runtime.war_room_launch_active) {
            if (!return_from_battle(runtime)) {
                runtime.failed = true;
                return false;
            }
            if (!compose_menu(runtime) || !draw_pointer(runtime)) {
                runtime.failed = true;
                return false;
            }
            return true;
        }
        release_battle(runtime);
        if (connection_error(runtime, std::move(problem)) && compose_menu(runtime) &&
            draw_pointer(runtime))
            return true;
        runtime.failed = true;
        return false;
    }
    // The recording failed, not the game: the list shows why.
    if (!problem.empty() && runtime.recordings)
        return stop_watching(runtime, std::move(problem));
    if (problem.empty() && !result) {
        if (runtime.battle && !battle_menu_open(*runtime.battle) &&
            (runtime.touch_finger || runtime.touch_pad))
            paint_touch_overlay(runtime);
        if (runtime.chooser) {
            if (!draw_chooser(runtime, *runtime.frame)) {
                runtime.failed = true;
                return false;
            }
        } else if (battle_menu_open(*runtime.battle)) {
            draw_overlay(runtime.overlay, *runtime.frame);
        }
        if (runtime.window)
            problem = draw_cursor(
                *runtime.store,
                *runtime.frame,
                runtime.battle_x,
                runtime.battle_y,
                runtime.pictures,
                runtime.overlay.modal() ? cursor_sequence : battle_cursor(*runtime.battle),
                runtime.overlay.modal() ? 0 : battle_cursor_frame(*runtime.battle)
            );
    }
    if (!problem.empty()) {
        fail(runtime, std::move(problem));
        runtime.failed = true;
        return false;
    }
    if (!result)
        return true;
    if (runtime.in_room) {
        if (!return_from_battle(runtime)) {
            runtime.failed = true;
            return false;
        }
    } else {
        const auto finish = take_battle_finish(*runtime.battle);
        finish.desktop->move_pointer(runtime.battle_x, runtime.battle_y);
        runtime.showing_battle = false;
        runtime.in_setup = false;
        runtime.sound->menu();
        runtime.ground.pixels.clear();
        runtime.covered_menu.reset();
        begin_finish(runtime, finish);
    }
    if (!compose_menu(runtime) || !draw_pointer(runtime)) {
        runtime.failed = true;
        return false;
    }
    return true;
}

void write_report(const Runtime& runtime) {
    if (!runtime.map_side_report.empty()) {
        std::cout << runtime.map_side_report << '\n' << std::flush;
        return;
    }
    std::cout << runtime.title << '\n' << "Archives mounted: " << runtime.archives_mounted << '\n';
    if (!runtime.terrain_map.empty()) {
        std::cout << runtime.terrain_report << std::flush;
        return;
    }
    if (runtime.match)
        return;
    oa::kingdoms::ui::shell::write_menu(std::cout, runtime.screen);
    std::cout << "Background: " << runtime.background << ", " << runtime.frame->width() << 'x'
              << runtime.frame->height() << '\n';
    for (const std::string& line : runtime.controls)
        std::cout << line << '\n';
    if (main_buttons_visible(runtime))
        for (const auto& button : runtime.overlay.controls().controls)
            std::cout << "OA button oa." << button.name << " " << button.label << " "
                      << button.rect.x << "," << button.rect.y << " " << button.rect.width << "x"
                      << button.rect.height << '\n';
    if (!runtime.intro_played)
        std::cout << "The intro is not played.\n";
    if (runtime.demo)
        std::cout << "The demo can load skirmish and campaign data. The full game adds more "
                     "maps, missions, units and multiplayer.\n";
    else
        std::cout << "The main menu shows its background picture, its controls and the pointer. "
                     "Options and Exit show themselves pressed while held, the help line names the "
                     "control under the pointer, and Exit ends the game. Play the Machine opens "
                     "skirmish setup. Credits plays over the menu.\n";
    if (runtime.window)
        std::cout << "The frame is presented in the window.\n";
    else
        std::cout << "The frame is not presented: this run has no window.\n";
    std::cout << "The main menu is ready.\n" << std::flush;
}

/// Writes what clicks did since the last frame.
void write_pending(Runtime& runtime) {
    for (const std::string& line : runtime.pending)
        std::cout << line << '\n';
    std::cout << std::flush;
    runtime.pending.clear();
}

/// Writes the help line a pack or a change of language replaced, once, after
/// the menu report.
///
/// A run with neither writes nothing, so its report stays as it was.
void note_pack_help(Runtime& runtime) {
    const bool changed = runtime.note_help && !runtime.showing_battle;
    if (!runtime.menu || (!ui::language::pack_active() && !changed))
        return;
    const std::string& help = runtime.menu->help_text();
    if (help.empty() || help == runtime.reported_help)
        return;
    runtime.reported_help = help;
    std::cout << "Help line: " << help << '\n' << std::flush;
}

void produce_frame(void* context) {
    auto& runtime = *static_cast<Runtime*>(context);
    if (!runtime.reported) {
        write_report(runtime);
        runtime.reported = true;
    }
    note_pack_help(runtime);
    write_pending(runtime);
    ++runtime.frames_drawn;
    if (runtime.window) {
        // A window's snapshot is read back on the last of the frames asked
        // for, which a run with a window and a snapshot is always given.
        const bool last = runtime.frames_drawn == runtime.frame_limit;
        const std::filesystem::path* snapshot =
            runtime.snapshot.empty() ? nullptr : &runtime.snapshot;
        runtime.window->configure(window_display(runtime));
        runtime.window->present(*runtime.frame, runtime.changed, last ? snapshot : nullptr);
        if (!main_buttons_visible(runtime) || runtime.options_dialog)
            runtime.window->read_menu({}, -1);
        else
            runtime.window->read_menu(runtime.overlay.controls(), runtime.overlay.screen().focus);
        runtime.changed = false;
    }
}

void shutdown_game(void* context) {
    auto& runtime = *static_cast<Runtime*>(context);
    // A battle still playing borrows its room's records, which the snapshot
    // below may draw. The room goes with the run then.
    if (!runtime.battle)
        leave_online(runtime);
    else if (runtime.in_war_room)
        leave_war_room(runtime.online_table);
    shutdown_extensions(runtime.online_table);
    if (runtime.story && runtime.story->journal.screen == Screen::movie)
        runtime.cinema.end_chapter();
    // Exit clicked before the first frame still reports the menu it reached.
    if (!runtime.reported && runtime.menu && finished(runtime)) {
        write_report(runtime);
        runtime.reported = true;
    }
    if (runtime.reported)
        write_pending(runtime);
    if (runtime.panels) {
        runtime.panels->finish_movie();
    }
    if (runtime.window)
        runtime.window->close();
    // A window's snapshot is taken on the last of the frames asked for; a
    // run that ended before it writes none, and says so.
    if (runtime.window && runtime.reported && !runtime.snapshot.empty() && runtime.frame_limit &&
        runtime.frames_drawn < *runtime.frame_limit)
        std::cout << "The run ended after " << runtime.frames_drawn << " of "
                  << *runtime.frame_limit << " frames: no snapshot is written.\n"
                  << std::flush;
    // A run without a window writes the frame it ends on in the window's
    // colours.
    if (runtime.headless && runtime.reported && !runtime.snapshot.empty()) {
        const auto& frame = !runtime.showing_battle && setup_visible(runtime) && runtime.composed
                                ? *runtime.composed
                                : *runtime.frame;
        const auto& pixels = runtime.ground.pixels;
        const bool written = (pixels.empty() || runtime.paused ||
                              (runtime.battle && battle_menu_open(*runtime.battle)))
                                 ? output::write_snapshot(runtime.snapshot, frame)
                                 : output::write_picture(
                                       runtime.snapshot,
                                       frame.width(),
                                       frame.height(),
                                       reinterpret_cast<const uint8_t*>(pixels.data()),
                                       static_cast<std::size_t>(frame.width()) * sizeof(uint32_t)
                                   );
        if (!written) {
            fail(
                runtime,
                "The snapshot could not be written to " +
                    oa::platform::path_to_utf8(runtime.snapshot) + "."
            );
            runtime.failed = true;
        }
    }
}

void write_problem(const std::string& problem) {
    std::cerr << problem;
    if (problem.empty() || problem.back() != '\n')
        std::cerr << '\n';
}

} // namespace

/// Offers the language packs this game can use. A pack that names only
/// Total Annihilation is left out. A pack whose letters are not in the
/// code page is reported and left out. A mod's pack is offered before the
/// player's, so its wording wins. Each accepted manifest becomes a language
/// this run can choose.
void offer_language_packs(const Runtime& runtime) {
    std::vector<oa::data::languages::OfferedLanguagePack> packs;
    if (!runtime.mod_folder.empty()) {
        oa::data::languages::read_offered_packs(
            runtime.mod_folder / std::string(oa::data::languages::mod_languages_folder),
            packs,
            oa::platform::kingdoms().id
        );
    }
    const auto player = oa::platform::preferences::default_user_folder() /
                        std::string(oa::data::languages::player_languages_folder);
    oa::data::languages::read_offered_packs(player, packs, oa::platform::kingdoms().id);
    std::vector<oa::data::languages::LanguageEntry> entries;
    std::vector<const oa::data::languages::LanguagePack*> bound;
    std::vector<std::string> folders;
    for (const auto& loaded : packs) {
        const std::string refusal = ui::language::pack_refusal(loaded.pack);
        if (!refusal.empty()) {
            std::cerr << "open-annihilation: the language pack "
                      << oa::platform::path_to_utf8(loaded.folder) << " was not read: " << refusal
                      << '\n';
            continue;
        }
        entries.push_back(oa::data::languages::entry_of(loaded.pack.manifest()));
        bound.push_back(&loaded.pack);
        folders.push_back(oa::platform::path_to_utf8(loaded.folder));
    }
    oa::data::languages::set_pack_languages(entries, {});
    ui::language::bind_packs(bound, folders);
}

/// The command line wins, then a shared choice this game shows, then the
/// stored interface word. Packs are read first, so a pack can add a language
/// the installation did not ship. The shared choice is not rewritten.
settings::MenuDisplay window_display(const Runtime& runtime) {
    auto display = runtime.overlay.display();
    const bool playing = runtime.showing_battle && !runtime.paused && !runtime.overlay.modal() &&
                         !(runtime.battle && battle_menu_open(*runtime.battle));
    display.framed = display.framed || !playing;
    return display;
}

void show_interface_language(Runtime& runtime) {
    register_language_hooks();
    offer_language_packs(runtime);
    std::string shared_store;
    const char* shared = nullptr;
    const auto loaded = runtime.options.preference_entries();
    const auto found = loaded.find("open-annihilation.language");
    if (found != loaded.end()) {
        shared_store = found->second;
        shared = shared_store.c_str();
    }
    const auto stored = runtime.options.text("InterfaceOptions", "Language");
    const char* word = ui::language::resolve_run(
        runtime.interface_language.c_str(), shared, stored ? stored->c_str() : nullptr
    );
    if (runtime.options.language() != word)
        runtime.options.set_text("InterfaceOptions", "Language", word);
    ui::language::bind_word(word);
    if (runtime.store) {
        ui::language::scan_speech(*runtime.store);
        ui::language::bind_files(runtime.store.get());
    }
}

Runtime::Runtime() : skirmish_rules(skirmish_settings()) {
}

Runtime::~Runtime() {
    ui::language::bind_files(nullptr);
}

const oa::data::limits::MapSide* Runtime::played_side() const {
    return played_side_of(profile.get());
}

oa::app::GameHooks Runtime::game_hooks() {
    oa::app::GameHooks hooks;
    hooks.context = this;
    hooks.create = create_game;
    hooks.receive_input = receive_input;
    hooks.step = step_game;
    hooks.produce_frame = produce_frame;
    hooks.shutdown = shutdown_game;
    return hooks;
}

namespace {

void drive_game(Runtime& runtime) {
    oa::app::GameSession session;
    if (session.start(runtime.game_hooks()))
        session.drive();
}

/// Use the same profile sections as the mixer and battle controls.
void read_game_options(
    const settings::GameOptions::Values& values, oa::ui::engine_settings::EngineSettings& target
) {
    platform::Options options;
    options.restore(values);
    target.effects_volume = options.flag("SoundOptions", "SoundMode", true)
                                ? options.clamped_dword("SoundOptions", "SoundVolume", 0, 64, 32)
                                : 0;
    target.music_volume = options.clamped_dword("MusicOptions", "MusicVolume", 0, 127, 64);
    target.music_enabled = options.flag("MusicOptions", "MusicOn", true);
    target.unit_speech = options.flag("SoundOptions", "SpeechFXOn", true);
    target.left_click_orders = options.flag("InterfaceOptions", "UseLeftClickIface", true);
}

void write_game_options(
    settings::GameOptions::Values& values, const oa::ui::engine_settings::EngineSettings& chosen
) {
    platform::Options options;
    options.restore(values);
    set_game_options(options, chosen);
    values = options.preference_entries();
}

// The same text as oa::app::kingdoms_mod_directory_preference. Settings and
// the start both use this preference; this file does not include that header.
static_assert(
    oa::kingdoms::data::mods::folder_preference == "open-annihilation.kingdoms.mod-directory"
);

/// Resolves the mod profile for this Kingdoms run, as the shared start does.
///
/// Called from started on a full installation. The folder is the one
/// --mod-dir named, or the folder the stored preference names. Nothing here
/// writes a profile file.
void bind_played_profile(Runtime& runtime) {
    if (runtime.mod_folder.empty() && runtime.mod_file.empty())
        return;
    std::vector<std::filesystem::path> folders;
    if (!runtime.mod_folder.empty())
        folders.push_back(runtime.mod_folder);
    folders.push_back(runtime.folder);
    oa::platform::preferences::Values loaded;
    const oa::platform::preferences::Values* preferences = nullptr;
    if (runtime.preferences_file) {
        // A missing file loads no entries, the same as passing none.
        loaded = oa::platform::preferences::load(*runtime.preferences_file);
        preferences = &loaded;
    }
    const oa::app::ModChoice choice{
        runtime.mod_folder,
        runtime.mod_file,
        false,
        preferences,
        std::string(oa::data::mod_profile::kingdoms_base_game_id),
    };
    const oa::app::FolderProfile resolved = oa::app::resolve_folder_profile(folders, choice);
    if (!resolved.errors.empty()) {
        std::string message = "the mod profile cannot be used:";
        for (const auto& error : resolved.errors)
            message += "\n  " + error;
        throw std::runtime_error(message);
    }
    if (resolved.profile) {
        oa::app::report_mod_profile(*resolved.profile, resolved.warnings, std::cout);
        runtime.profile = resolved.profile;
        runtime.profile_file = resolved.file;
    } else if (!runtime.mod_folder.empty()) {
        std::cout << "Kingdoms: the mod folder " << oa::platform::path_to_utf8(runtime.mod_folder)
                  << " holds no oamod.yaml; its files are layered over the game folder.\n";
    }
}

int started(const Launch& launch, const RunningExtensions* active_extensions = nullptr) {
    if (launch.check_map_side && (!launch.headless || launch.mod_folder.empty())) {
        write_problem(
            "Kingdoms takes --check-map-side with --headless-check and a mod folder (--mod-dir)."
        );
        return 2;
    }
    if (const auto* finish = launch.finish;
        finish && (!finish->desktop || !finish->resolve || finish->game.finish_clock >= 0)) {
        write_problem("The skirmish needs its active desktop, players and a fresh finish wait.");
        return 2;
    }
    settings::bind_game_options({read_game_options, write_game_options});
    const bool single_view = launch.headless && launch.frame_limit.value_or(1) == 1;
    if (launch.give_orders && !launch.match_ticks.value_or(0)) {
        write_problem("--give-orders requires a positive --match-ticks count.");
        return 2;
    }
    // A recording names its own map, so it needs no --terrain.
    const bool watched_ticks = launch.match_ticks && !launch.play_demo.empty();
    const bool scripted_match = launch.headless && launch.terrain_map.empty() &&
                                !launch.input_events.empty() && !watched_ticks;
    if (!launch.match_ticks && ((launch.seed && !scripted_match) || !launch.trace_digest.empty())) {
        write_problem("--seed and --trace-digest require --match-ticks.");
        return 2;
    }
    if (launch.match_ticks && !scripted_match &&
        ((launch.terrain_map.empty() && !watched_ticks) || !single_view)) {
        write_problem(
            "--match-ticks needs --headless-check with either --terrain and one frame "
            "or menu --input-events."
        );
        return 2;
    }
    if (!launch.terrain_map.empty()) {
        if (!launch.match_ticks &&
            (!single_view || launch.snapshot.empty() || !launch.input_events.empty())) {
            write_problem(
                "--terrain needs --headless-check and --snapshot, one frame and no --input-events."
            );
            return 2;
        }
        if (launch.terrain_map.find_first_of("/\\:") != std::string::npos) {
            write_problem("--terrain takes a map name without a path.");
            return 2;
        }
    }
    Runtime runtime;
    runtime.opener = launch.opener;
    runtime.launch = &launch;
    if (launch.battle_menus)
        runtime.binding.emplace(*launch.battle_menus);
    if (launch.multiplayer)
        runtime.session = *launch.multiplayer;
    else
        bind_lan(runtime);
    if (!launch.host_player.empty() || !launch.host_game.empty() || !launch.host_password.empty()) {
        ui::multiplayer::HostCommand command;
        const auto refused = ui::multiplayer::accept_host_texts(
            launch.host_player, launch.host_game, launch.host_password, command
        );
        if (!refused.empty()) {
            write_problem(refused);
            return 2;
        }
        runtime.session.command = command;
        std::cout << "Host form " << runtime.session.command.player << ' '
                  << runtime.session.command.game << ' ' << runtime.session.command.password
                  << '\n';
    }
    runtime.session.chat_font = [&runtime](const char* name) {
        auto& cache = runtime.pictures;
        const auto slot = cache.load_face(*runtime.store, *runtime.frame, name);
        return multiplayer::ChatFont{cache.font_handler(), cache.font_store(), slot};
    };
    runtime.session.text_width = [&runtime](const char* font, const std::string& text) {
        present::surface::Frame frame(1, 1);
        return runtime.pictures.text_width(*runtime.store, frame, font, text);
    };
    runtime.session.picture_frames = [&runtime](const multiplayer::DialogueIcon& icon) {
        formats::gui::Frame named;
        named.gaf.text = icon.file;
        named.sequence.text = icon.sequence;
        return picture_count(*runtime.store, runtime.pictures, named);
    };
    const auto folder = launch.user_folder.empty()
                            ? oa::platform::preferences::default_user_folder() / "Kingdoms"
                            : launch.user_folder;
    // This directory holds Keys.tdf alone, so a loose root here cannot shadow a save.
    runtime.custom_keys = folder / "keys" / "Keys.tdf";
    runtime.session.folder = oa::app::recordings_folder(folder, launch.mod_id);
    if (runtime.session.describe == nullptr) {
        runtime.session.describe = [](oa::kingdoms::ui::screens_multiplayer::Recording& item) {
            describe_listed(item);
        };
    }
    if (runtime.session.watch == nullptr)
        runtime.session.watch = watch_recording;
    if (runtime.session.context == &runtime)
        runtime.session.picture = picture_listed;
    CommandMutators command_mutators = resolve_command_mutators(launch, folder);
    if (!command_mutators.error.empty()) {
        write_problem(command_mutators.error);
        return 2;
    }
    if (!command_mutators.refused.empty())
        write_problem(command_mutators.refused);
    runtime.mutators = std::move(command_mutators.chosen);
    runtime.user_folder = folder;
    runtime.mutators_folder = folder / std::string(oa::data::mutator_library::mutators_folder_name);
    if (launch.no_mutators)
        runtime.no_mutators = true;
    runtime.saves = launch.saves;
    runtime.finish = launch.finish;
    runtime.messages = launch.messages;
    if (launch.match_width || launch.match_height) {
        ui::hud::HudSize size{};
        ui::hud::reset_hud_size(size);
        constexpr int limit = oa::app::GroundView::texture_limit;
        const int short_side = std::min(launch.match_width, launch.match_height);
        const int long_side = std::max(launch.match_width, launch.match_height);
        const bool phone = short_side < oa::ui::touch_hud::phone_short_side_points;
        // A phone window may be shorter than the 640x480 tablet, as 852x393 is.
        // A tablet stays at least 640 by 480. Both stay inside the texture limit.
        const bool phone_ok =
            phone_battle_size(launch.match_width, launch.match_height) && long_side <= limit;
        const bool tablet_ok = !phone && launch.match_width >= static_cast<int>(size.width) &&
                               launch.match_height >= static_cast<int>(size.height) &&
                               launch.match_width <= limit && launch.match_height <= limit;
        if (!launch.match_ticks || (!phone_ok && !tablet_ok)) {
            write_problem("A skirmish takes --resolution from 640x480 to 2048x2048.");
            return 2;
        }
        runtime.frame.emplace(launch.match_width, launch.match_height);
    }
    runtime.terrain_map = launch.terrain_map;
    runtime.match_ticks = launch.match_ticks;
    runtime.seed = launch.seed;
    runtime.trace_digest = launch.trace_digest;
    runtime.give_orders = launch.give_orders;
    runtime.ground.presenter = launch.ground;
    runtime.play_demo = launch.play_demo;
    runtime.net_record = launch.net_record;
    runtime.folder = launch.folder;
    runtime.mod_file = launch.mod_file;
    runtime.check_map_side = launch.check_map_side;
    if (!launch.mod_folder.empty()) {
        std::error_code absolute_error;
        const auto absolute = std::filesystem::absolute(launch.mod_folder, absolute_error);
        runtime.mod_folder = (absolute_error ? launch.mod_folder : absolute).lexically_normal();
    }
    runtime.profiles = launch.profiles;
    if (launch.clock_ms)
        runtime.clock_ms = launch.clock_ms;
    runtime.preferences_file = launch.preferences_file;
    runtime.interface_language = launch.interface_language;
    runtime.headless = launch.headless;
    runtime.campaign_walk = launch.campaign_walk;
    runtime.campaign_chapters = launch.campaign_chapters;
    runtime.campaign_defeat = launch.campaign_defeat;
    runtime.campaign_revisit = launch.campaign_revisit;
    runtime.campaign_open_only = launch.campaign_open_only;
    runtime.campaign_iron = launch.campaign_iron;
    runtime.campaign_final = launch.campaign_final;
    runtime.skip_intro = launch.skip_intro;
    runtime.cinema.muted = launch.mute;
    runtime.snapshot = launch.snapshot;
    runtime.frame_limit = launch.frame_limit;
    if (!launch.input_events.empty()) {
        std::ifstream file(launch.input_events, std::ios::binary);
        if (!file) {
            write_problem(
                "The input file " + oa::platform::path_to_utf8(launch.input_events) +
                " could not be read."
            );
            return 1;
        }
        const std::string text{
            std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()
        };
        runtime.script = read_input_script(text);
        if (!runtime.script.problem.empty()) {
            write_problem(runtime.script.problem);
            return 1;
        }
        if ((runtime.script.sides || runtime.script.random_start_locations) &&
            launch.terrain_map.empty()) {
            write_problem("Skirmish settings need --terrain and --match-ticks.");
            return 2;
        }
        if (!runtime.script.moves.empty() &&
            ((!scripted_match && launch.terrain_map.empty()) || launch.give_orders ||
             runtime.script.moves.back().tick >= launch.match_ticks.value_or(0))) {
            write_problem(
                "Match moves need headless ticks after the last order and no --give-orders."
            );
            return 2;
        }
    }
    if ((runtime.script.view_unit || runtime.script.show_damage || runtime.script.select_visible) &&
        (!launch.match_ticks || launch.snapshot.empty())) {
        write_problem("Battle display settings need --match-ticks and --snapshot.");
        return 2;
    }
    runtime.ground.view_unit = runtime.script.view_unit;
    runtime.ground.show_damage = runtime.script.show_damage;
    runtime.ground.select_visible = runtime.script.select_visible;
    if (launch.match_ticks && scripted_match) {
        // Battle steps reach the match the menus start, at their ticks.
        MenuEvent point{};
        for (const auto& step : runtime.script.battle) {
            if (step.frame > *launch.match_ticks) {
                write_problem("A battle step is after the requested match.");
                return 2;
            }
            for (const auto& event : step.events) {
                if (!headless_event(runtime, event, point) || point.kind == MenuEvent::Kind::pad ||
                    point.kind == MenuEvent::Kind::wheel) {
                    write_problem("A battle step takes a mouse or keyboard event in game space.");
                    return 2;
                }
                runtime.ground.input.emplace_back(step.frame, point);
            }
        }
    }
    if (launch.match_ticks && !scripted_match && !launch.input_events.empty()) {
        runtime.ground.moves = runtime.script.moves;
        const bool setup = runtime.script.sides || runtime.script.random_start_locations;
        if ((!setup || !runtime.script.steps.empty() || !runtime.script.moves.empty()) &&
            (!runtime.frame || launch.snapshot.empty())) {
            write_problem("Skirmish input needs --resolution and --snapshot.");
            return 2;
        }
        MenuEvent point{};
        for (const auto& step : runtime.script.steps) {
            if (step.frame > 1 && step.frame > *launch.match_ticks) {
                write_problem("The input frame is after the requested skirmish.");
                return 2;
            }
            for (const auto& event : step.events) {
                if (step.frame > 1) {
                    const bool accepted = headless_event(runtime, event, point);
                    const bool taken = oa::kingdoms::present::live::battle_frame_takes(
                        static_cast<int>(point.kind)
                    );
                    const bool rejected =
                        oa::kingdoms::present::live::frame_rejected(accepted, taken);
                    if (rejected)
                        write_problem(
                            "A battle frame takes a mouse, keyboard or wheel event in game space."
                        );
                    if (rejected)
                        return 2;
                    runtime.ground.input.emplace_back(step.frame, point);
                    if (point.kind == MenuEvent::Kind::move || event.has_point)
                        runtime.ground.pointer.emplace(point.x, point.y);
                    continue;
                }
                using oa::app::automation::InputKind;
                if (!launch.play_demo.empty()) {
                    const bool typed = event.kind == InputKind::key_down;
                    const bool pointed = event.kind == InputKind::button_down ||
                                         event.kind == InputKind::button_up ||
                                         event.kind == InputKind::pointer_move;
                    if (typed) {
                        if (!headless_event(runtime, event, point) || point.key != menu_keys::f1) {
                            write_problem("A playback picture takes F1 to open the playback menu.");
                            return 2;
                        }
                        continue;
                    }
                    if (!pointed || !event.has_point || !headless_event(runtime, event, point) ||
                        point.right || point.x < 0 || point.y < 0 ||
                        point.x >= runtime.frame->width() || point.y >= runtime.frame->height()) {
                        write_problem("A playback picture takes F1 and clicks inside the picture.");
                        return 2;
                    }
                    continue;
                }
                const bool press = event.kind == InputKind::button_down;
                if ((!press && event.kind != InputKind::pointer_move) || !event.has_point ||
                    !headless_event(runtime, event, point) ||
                    (press && (point.right || runtime.ground.drag_start))) {
                    write_problem(
                        "A skirmish snapshot takes pointer moves and one held left press in game "
                        "space."
                    );
                    return 2;
                }
                if (press)
                    runtime.ground.drag_start.emplace(point.x, point.y);
                if (point.x < 0 || point.y < 0 || point.x >= runtime.frame->width() ||
                    point.y >= runtime.frame->height()) {
                    write_problem("The pointer is outside the skirmish desktop.");
                    return 2;
                }
                runtime.ground.pointer.emplace(point.x, point.y);
            }
        }
    }
    if (runtime.folder.empty()) {
        if (const auto named = oa::platform::environment_value("OA_KINGDOMS_GAME_DIR"))
            runtime.folder = *named;
    }
    if (runtime.folder.empty())
        runtime.problem =
            "Kingdoms needs a game folder. Pass --game-dir, or set OA_KINGDOMS_GAME_DIR.";
    else if (!std::filesystem::exists(runtime.folder))
        runtime.problem =
            "The folder " + oa::platform::path_to_utf8(runtime.folder) + " does not exist.";
    else if (!oa::inspect_kingdoms_install(runtime.folder).present) {
        if (runtime.check_map_side)
            runtime.problem = "The map side check needs the full Kingdoms installation.";
        else {
            runtime.demo = true;
            drive_game(runtime);
        }
    } else {
        // Active for this run. An empty registration leaves the printed report unchanged.
        std::optional<RunningExtensions> owned_online;
        const RunningExtensions& online =
            active_extensions != nullptr ? *active_extensions : owned_online.emplace();
        runtime.online_table = online.table();
        const std::string install_utf8 = oa::platform::path_to_utf8(runtime.folder);
        const std::string player_utf8 = oa::platform::path_to_utf8(folder);
        notify_run_paths(runtime.online_table, RunPaths{install_utf8.c_str(), player_utf8.c_str()});
        const auto placed = oa::app::list_mods_in(folder / "Mods");
        const auto installed = oa::kingdoms::data::mods::publish_installed(placed);
        oa::ui::settings::set_kingdoms_mod_choices(
            {installed.ids, installed.names, installed.details, installed.folders}
        );
        bind_played_profile(runtime);
        runtime.session.folder = oa::app::recordings_folder(folder, played_mod(runtime));
        drive_game(runtime);
    }
    if (!runtime.reported || runtime.failed) {
        write_problem(
            runtime.problem.empty() ? "Kingdoms did not reach the main menu." : runtime.problem
        );
        return 1;
    }
    return launch.match_ticks && !runtime.match_completed ? 2 : 0;
}

} // namespace

CommandMutators
resolve_command_mutators(const Launch& launch, const std::filesystem::path& user_folder) {
    CommandMutators out;
    if (launch.no_mutators) {
        std::string named;
        for (std::size_t index = 0; index != launch.mutators.size(); ++index) {
            if (index != 0)
                named.append(", ");
            named.append(launch.mutators[index]);
        }
        if (!named.empty()) {
            out.refused.append("open-annihilation: mutators: --no-mutators refused ");
            out.refused.append(named);
        }
        return out;
    }
    if (launch.mutators.empty())
        return out;
    const oa::data::mutator_library::Listing listing = oa::data::mutator_library::list_installed(
        user_folder / std::string(oa::data::mutator_library::mutators_folder_name)
    );
    std::vector<oa::data::mutators::PipelineMutator> listed;
    std::vector<std::string> installed;
    for (std::size_t index = 0; index != launch.mutators.size(); ++index) {
        const std::string& value = launch.mutators[index];
        std::string version;
        if (index < launch.mutator_versions.size())
            version = launch.mutator_versions[index];
        std::string error;
        const std::optional<oa::data::mutators::ResolvedMutator> found =
            oa::data::mutators::resolve_run_choice(value, version, listing, &error);
        if (!found) {
            out.error = "open-annihilation: --mutator: " + value + ": " + error;
            return out;
        }
        oa::data::mutators::PipelineMutator entry;
        entry.package = found->package_folder;
        entry.manifest = found->manifest;
        entry.options = found->options;
        installed.push_back(oa::formats::oamut::version_text(found->manifest.version));
        listed.push_back(std::move(entry));
        out.chosen.push_back(*found);
    }
    // A list the manifests refuse, as Total Annihilation refuses it: one id
    // twice, a prerequisite that is not above it, or two that conflict.
    const std::string refusal = oa::data::mutators::list_refusal(listed, installed);
    if (!refusal.empty()) {
        out.chosen.clear();
        out.error = "open-annihilation: --mutator: " + refusal;
    }
    return out;
}

namespace {

int run_with_extensions(const Launch& launch, const RunningExtensions* active_extensions) {
    try {
        return started(launch, active_extensions);
    } catch (const std::exception& error) {
        std::string message("Kingdoms could not start: ");
        message.append(error.what());
        write_problem(message);
        return 1;
    }
}

} // namespace

int run(const Launch& launch) {
    return run_with_extensions(launch, nullptr);
}

namespace {

constexpr std::array<std::string_view, 33> kHonouredOptions{
    "--game",
    "--game-dir",
    "--skip-intro",
    "--mute",
    "--preferences-file",
    "--headless-check",
    "--frames",
    "--snapshot",
    "--input-events",
    "--terrain",
    "--match-ticks",
    "--seed",
    "--trace-digest",
    "--give-orders",
    "--resolution",
    "--play-demo",
    "--net-record",
    "--mutator",
    "--no-mutators",
    "--user-folder",
    "--host",
    "--join",
    "--player-name",
    "--game-name",
    "--game-password",
    "--mod",
    "--mod-dir",
    "--check-map-side",
    "--brain-match",
    "--brain-levels",
    "--brain-sides",
    "--brain-map",
    "--language",
};

} // namespace

std::span<const std::string_view> honoured_options() noexcept {
    return kHonouredOptions;
}

int start_from_command_line(const oa::app::GameStartFacts& facts) {
    std::string interface_language;
    std::string_view refused;
    std::optional<RunningExtensions> early_online;
    for (std::size_t index = 0; index < facts.command_words.size(); ++index) {
        const std::string& word = facts.command_words[index];
        // The word is kept as given. Packs are read later, so a language the
        // installation did not ship can still be chosen here.
        if (word == "--language") {
            if (index + 1 >= facts.command_words.size() || facts.command_words[index + 1].empty()) {
                write_problem("Kingdoms takes --language with the language's word.");
                return 2;
            }
            interface_language = facts.command_words[++index];
            continue;
        }
        if (const char* language = ui::language::command_word(word)) {
            interface_language = language;
            continue;
        }
        bool honoured = false;
        for (const std::string_view option : kHonouredOptions) {
            if (word == option) {
                honoured = true;
                break;
            }
        }
        if (!honoured) {
            if (!early_online)
                early_online.emplace();
            honoured = extension_honours_option(early_online->table(), word.c_str());
        }
        if (!honoured) {
            refused = word;
            break;
        }
    }
    if (!refused.empty()) {
        std::string message("Kingdoms cannot do what ");
        message.append(refused);
        message.append(
            " asks yet. This start takes only --game, --game-dir, --skip-intro, --mute, "
            "--preferences-file, --headless-check, --frames, --snapshot, --input-events, "
            "--terrain, --match-ticks, --seed, --trace-digest, --give-orders, --resolution, "
            "--play-demo, --net-record, --mutator, --no-mutators, --user-folder, --host, --join, "
            "--player-name, --game-name, --game-password, --mod, --mod-dir, "
            "--check-map-side, --brain-match, --brain-levels, --brain-sides, "
            "--brain-map and --language."
        );
        write_problem(message);
        return 2;
    }
    if (facts.frame_limit && *facts.frame_limit == 0) {
        write_problem("Kingdoms draws at least one frame: --frames 0 asks for none.");
        return 2;
    }
    if (!facts.headless && !facts.snapshot.empty() && !facts.frame_limit) {
        write_problem(
            "Kingdoms takes a snapshot of its window on the last of the frames --frames asks "
            "for: give --frames, or --headless-check."
        );
        return 2;
    }
    {
        ui::multiplayer::HostCommand command;
        const auto host_refusal = ui::multiplayer::accept_host_texts(
            facts.player_name, facts.game_name, facts.game_password, command
        );
        if (!host_refusal.empty()) {
            write_problem(host_refusal);
            return 2;
        }
    }
    const bool host = std::ranges::find(facts.command_words, "--host") != facts.command_words.end();
    const bool join = std::ranges::find(facts.command_words, "--join") != facts.command_words.end();
    const bool check_map_side =
        std::ranges::find(facts.command_words, "--check-map-side") != facts.command_words.end();
    if (check_map_side && (host || join)) {
        write_problem("Kingdoms takes --check-map-side on its own, not with --host or --join.");
        return 2;
    }
    if (host || join) {
        if (!facts.headless || host == join || (join && facts.join_address.empty()) ||
            facts.frame_limit || !facts.input_events.empty() || !facts.snapshot.empty() ||
            !facts.terrain_map.empty() || facts.match_ticks || facts.seed || facts.give_orders ||
            !facts.trace_digest.empty() || facts.match_width || facts.match_height ||
            !facts.brain_match.empty() || !facts.brain_map.empty()) {
            write_problem(
                "Kingdoms takes --host or --join ADDRESS alone with --headless-check for the "
                "opening exchange."
            );
            return 2;
        }
        auto folder = facts.folder;
        if (folder.empty()) {
            if (const auto installed = oa::platform::environment_value("OA_KINGDOMS_GAME_DIR"))
                folder = *installed;
        }
        if (folder.empty() || !oa::inspect_kingdoms_install(folder).present) {
            write_problem("Network play needs the full Kingdoms installation.");
            return 1;
        }
        const auto bind = oa::platform::environment_value("OA_KINGDOMS_BIND_ADDRESS");
        const auto error = exchange_lan_setup(
            host,
            std::cout,
            bind.value_or("127.0.0.1"),
            facts.join_address,
            facts.player_name,
            facts.game_name,
            oa::platform::environment_value("OA_KINGDOMS_ADVERTISE_ADDRESS").value_or("")
        );
        if (!error.empty()) {
            write_problem(error);
            return 1;
        }
        return 0;
    }
    Launch launch;
    launch.folder = facts.folder;
    launch.headless = facts.headless;
    launch.skip_intro =
        std::ranges::find(facts.command_words, "--skip-intro") != facts.command_words.end();
    launch.preferences_file = facts.preferences_file;
    launch.mute = std::ranges::find(facts.command_words, "--mute") != facts.command_words.end();
    launch.snapshot = facts.snapshot;
    launch.frame_limit = facts.frame_limit;
    launch.input_events = facts.input_events;
    launch.terrain_map = facts.terrain_map;
    launch.ground = facts.ground;
    launch.match_ticks = facts.match_ticks;
    launch.seed = facts.seed;
    launch.trace_digest = facts.trace_digest;
    launch.give_orders = facts.give_orders;
    launch.match_width = facts.match_width;
    launch.match_height = facts.match_height;
    if (std::ranges::find(facts.command_words, "--play-demo") != facts.command_words.end())
        launch.play_demo = facts.play_demo;
    launch.net_record = facts.net_record;
    launch.mutators = facts.mutators;
    launch.mutator_versions = facts.mutator_versions;
    if (facts.no_mutators)
        launch.no_mutators = true;
    if (facts.user_folder) {
        if (!facts.user_folder->empty())
            launch.user_folder = *facts.user_folder;
    }
    launch.host_player = facts.player_name;
    launch.host_game = facts.game_name;
    launch.host_password = facts.game_password;
    launch.mod_folder = facts.mod_folder;
    launch.mod_file = facts.mod_file;
    launch.check_map_side = check_map_side;
    launch.brain_match = facts.brain_match;
    launch.brain_levels = facts.brain_levels;
    launch.brain_sides = facts.brain_sides;
    launch.brain_map = facts.brain_map;
    if (launch.terrain_map.empty() && !launch.brain_map.empty())
        launch.terrain_map = launch.brain_map;
    launch.interface_language = std::move(interface_language);
    return run_with_extensions(launch, early_online ? &*early_online : nullptr);
}

int start_program(const oa::app::GameStartFacts& facts) {
    // The machine's row of budgets, so a run shows which one it took.
    const auto& budget =
        present::terrain_cache::budget_for(present::terrain_cache::host_platform());
    std::cerr << "open-annihilation: device budget: " << budget.name << " (terrain cache "
              << budget.cache_units << " units)\n";
    return start_from_command_line(facts);
}

} // namespace oa::kingdoms::app
