// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Darien Crusades' meta console over the territory map the Crusades
// module holds, and its leave box. Its war room is the War Room console,
// which the owner opens on the Crusades' panels when asked.
#include "oa/boneyards/kingdoms_ui_screens_by_meta.hpp"

#include "oa/base/game_loop.hpp"
#include "oa/base/rand15.hpp"
#include "oa/base/text/line_break.hpp"
#include "oa/boneyards/shown_text.hpp"
#include "oa/formats/fnt.hpp"
#include "oa/formats/gui.hpp"
#include "oa/kingdoms/ui/gui.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/screens_skirmish.hpp"

#include "capture_scale.hpp"
#include "map_view.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <deque>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace oa::boneyards::kingdoms_ui_screens_by_meta {
namespace {

using formats::gui::Widget;
using kingdoms_crusades::MarkerMode;
namespace shown = oa::kingdoms::ui::screens_multiplayer;
namespace panels = oa::kingdoms::ui::gui::panel;
namespace skirmish = oa::kingdoms::ui::screens_skirmish;

constexpr std::string_view kMetaScreen = "bymetaconsole";
constexpr std::string_view kLeaveScreen = "bymetaleave";
constexpr std::string_view kMapControl = "LargeMap0";
constexpr std::string_view kSmallMapControl = "MiniMap0";
constexpr std::string_view kFrameControl = "MapBorder";
constexpr const char* kMapCaption = "Map:"; ///< static4's
/// The control the capture scale hangs under, and how far.
constexpr std::string_view kScaleControl = "TimeC";
constexpr int32_t kScaleBelow = 22;
/// The menus a territory's press opens, by the number of their lines.
constexpr std::string_view kMenuScreens[] = {"rc1line", "rc2line", "rc3line"};
constexpr int32_t kTicked = 4;
/// The states of a button that is off, and of one that can be pressed.
constexpr int32_t kDisabled = 0;
constexpr int32_t kRaised = 2;
/// The leave box's tick, which has words in its own faces.
constexpr std::string_view kLeaveTick = "DontShow";
/// The map's clock: ticks in a second, and the most one frame makes up for.
constexpr uint32_t kTicksPerSecond = 30;
constexpr uint32_t kMostTicks = 5;
/// The labels and the capture scale beside the map, as one place to press.
constexpr int32_t kLabelsLeft = 450, kLabelsTop = 232, kLabelsWidth = 160, kLabelsHeight = 150;
/// The colour of the frame's art that shows what is under it.
constexpr uint8_t kClearIndex = 9;

constexpr const char* kChecking = "Checking Crusade Status...";
// The hints keep these lines in every language. The first starts
// at the margin and each following one stands two spaces further in.
constexpr std::string_view kBegunAnewHelp[] = {
    "The Darien Crusades has",
    "begun anew since your last",
    "visit. Click this button to",
    "see what you missed."
};
constexpr std::string_view kContestedHelp[] = {
    "This is a contested territory. This is the",
    "only place where battles may be fought.",
    "Your victories and defeats will count for",
    "control of this land. Right click on the",
    "territory to battle here. The ~ key will",
    "cycle through additional information",
    "about the territories."
};
constexpr std::string_view kHeldHelp[] = {
    "This is an uncontested territory. You may",
    "not fight here this day. Green and blue",
    "territories are controlled by the Order of",
    "Honor. Brown and beige lands are",
    "controlled by the Council of Terror."
};
constexpr std::string_view kStandingHelp[] = {
    "This gives additional information about the contested",
    "territory you have selected. The scale at the bottom",
    "measures how close the territory is from being",
    "captured by Honor (green) or Terror (brown)."
};
constexpr MapPlace kStandingOrigin{550, 350};
/// Darien History's button, which the hint about a new war speaks of.
constexpr MapPlace kBegunAnewOrigin{388, 417};
constexpr int32_t kLandWidth = 275, kStandingWidth = 350, kBegunAnewWidth = 200;
using shown::HintOpening;
constexpr const char* kUnavailable = "The Crusades service is not available in this build.";

} // namespace

enum class View : uint8_t { meta, leave, menu, help };

/// What a line of a territory's menu does.
enum class MenuLine : uint8_t { enter, details, battles };

/// A line's words.
const char* caption_of(MenuLine line) {
    switch (line) {
    case MenuLine::enter:
        return "Enter Territory";
    case MenuLine::details:
        return "Details";
    case MenuLine::battles:
        break;
    }
    return "Go to Battles";
}

/// The menu of a territory, and where it opens.
struct TerritoryMenu {
    int territory{}; ///< its place in the map
    int32_t x{}, y{};
    std::vector<MenuLine> lines{};
};

/// What the capture scale was made from.
struct ScaleState {
    int32_t side{};
    int32_t count{};
    float part{};
    bool operator==(const ScaleState&) const = default;
};

/// What the console's pictures were last made from.
struct Painted {
    MapPlace view{};
    int32_t selected{-1};
    std::vector<kingdoms_crusades::Owner> owners{};
    const uint16_t* pixels{};
    bool lit{};
    ScaleState scale{};
    MarkerMode mode{};
    std::vector<ScaleState> activity{};
    std::vector<kingdoms_crusades::NeededTerritory> needed{};
    std::vector<int32_t> mini_fires{};
    bool operator==(const Painted&) const = default;
};

struct MetaConsole::State {
    bool open{};
    View view{View::meta};
    bool war_room_wanted{};
    std::optional<WarRoomAsked> war_console_wanted{};
    std::optional<kingdoms_ui_screens_by_nni::ContentsKind> contents_wanted{};
    bool leaving{}; ///< Back was pressed: the player leaves the Boneyards
    const kingdoms_crusades::CrusadesData* data{};
    MetaActions actions{};
    std::deque<std::string> notices{};
    std::string notice{};
    MapPlace view_at{};            ///< the map's place at the window's corner
    bool placed{};                 ///< the window was put over the selected territory
    MapPlace frame{};              ///< columns and rows of the window's frame
    std::optional<Painted> made{}; ///< what the pictures show; nothing without pictures
    MapFlash flash{false, true, kFlashChanges, kOpeningFlashWait};
    float pan_speed{kFirstPanSpeed};
    MapPlace pointer{kPanelWidth / 2, kPanelHeight / 2};
    std::optional<uint32_t> tick{}; ///< the clock's reading at the last pump
    bool in_front{};                ///< the console was the screen in front since the last pump
    TerritoryMenu menu{};
    bool begun_anew{};        ///< the hint about a new war waits for the map to be in front
    std::string last_event{}; ///< the change of hands already shown
    std::vector<std::string_view> event_lines{}; ///< lines into last_event
    int32_t event_ticks{};                       ///< ticks left of a centred notice
    MapPlace help_origin{};
    int32_t help_width{};
    std::span<const std::string_view> help_lines{};
    int32_t help_tick{};  ///< the map's ticks since the hint opened, up to its last picture
    int32_t help_shown{}; ///< the tick the panel shows
    CaptureScale scale{};
    MarkerMode mode{MarkerMode::fires};
    uint32_t marker_tick{1};
    kingdoms_crusades::ColourPicture tinted{}, thumbnail{};
    bool burnt{}; ///< the scale changed since the pictures were last shown
    kingdoms_crusades::ColourPicture window{}, small{}, frame_art{};
    std::vector<shown::DialoguePicture> pictures{};

    /// Returns the selected territory's place in the map; the first for one past its end.
    [[nodiscard]] std::size_t selected() const {
        const int at = actions.selected != nullptr ? actions.selected(actions.user) : 0;
        return at >= 0 && static_cast<std::size_t>(at) < data->map.territories.size()
                   ? static_cast<std::size_t>(at)
                   : 0;
    }

    [[nodiscard]] const kingdoms_crusades::Territory* territory() const {
        if (data == nullptr || data->map.territories.empty())
            return nullptr;
        return &data->map.territories[selected()];
    }

    void tell(std::string_view text) { notices.push_back(worded(text)); }

    bool show_meta(Widget& panel) {
        bool enabled = false;
        for (const char* button :
             {"Back", "WarRoom", "News", "Help", "Details", "MetaWarConsole", "Overview", "Movie"})
            if (Widget* w = panels::find(panel, button); w != nullptr && w->state == kDisabled) {
                w->state = kRaised;
                enabled = true;
            }
        if (enabled)
            return true;
        const auto* t = territory();
        bool differs = false;
        // Until it is known who holds what, no land is chosen and the labels are empty.
        if (t != nullptr && !data->map.owners_known) {
            for (const char* label :
                 {"TName", "PChat", "GForm", "GProgress", "MapN", "MapT", "TimeC"})
                differs |= panels::recaption(panel, label, "");
        } else if (t != nullptr) {
            differs |= panels::recaption(panel, "TName", worded(t->name));
            differs |= panels::recaption(panel, "PChat", std::to_string(t->players_chatting));
            differs |= panels::recaption(panel, "GForm", std::to_string(t->games_forming));
            differs |=
                panels::recaption(panel, "GProgress", std::to_string(t->battles_in_progress));
            // A pack names a map by its file's name, in small letters.
            differs |= panels::recaption(
                panel, "MapN", skirmish::packed_map_name(t->map_name).value_or(t->map_name)
            );
            differs |= panels::recaption(panel, "MapT", worded(t->map_type));
            differs |= panels::recaption(panel, "TimeC", t->contest_line);
        }
        std::string_view status = notice;
        if (status.empty()) {
            if (data == nullptr || !data->map.entered)
                status = kChecking;
            else if (data->map.war_over)
                status = data->map.event_line;
        }
        differs |= panels::recaption(panel, "Static0", worded(status));
        differs |= show_map(panel);
        return differs;
    }

    /// Puts the map window over the selected territory.
    void centre() {
        const auto* t = territory();
        if (t == nullptr)
            return;
        const auto& map = data->painted;
        if (const auto at = aim_view(map, frame, on_small_map(map, {t->fire_x, t->fire_y})))
            view_at = *at;
    }

    /// Makes the map's pictures again when what they show has changed, and
    /// puts the window's frame on the small map; true when it did. The map
    /// is shown once its owners are known: a service may tell them without ever
    /// confirming that the player is in.
    bool show_map(Widget& panel) {
        const auto* t = territory();
        if (t == nullptr || !data->map.owners_known || data->painted.pixels.empty() ||
            data->painted.width <= 0) {
            pictures.clear();
            return std::exchange(made, std::nullopt).has_value();
        }
        const auto& map = data->painted;
        Widget* border = panels::find(panel, kFrameControl);
        if (border != nullptr)
            frame = {border->width, border->height};
        if (!std::exchange(placed, true))
            centre();
        const auto chosen = static_cast<int32_t>(selected());
        Painted now{view_at, chosen, {}, map.pixels.data(), flash.lit};
        now.scale = {t->activity_side, t->activity_count, t->activity_scale};
        now.mode = mode;
        if (mode == MarkerMode::points)
            now.needed = data->map.needed;
        if (mode == MarkerMode::fires)
            now.mini_fires = data->map.mini_fires;
        now.owners.reserve(data->map.territories.size());
        if (mode != MarkerMode::points)
            now.activity.reserve(data->map.territories.size());
        for (const auto& each : data->map.territories) {
            now.owners.push_back(each.owner);
            if (mode != MarkerMode::points)
                now.activity.push_back(
                    {each.activity_side, each.activity_count, each.activity_scale}
                );
        }
        const Widget* corner = panels::find(panel, kSmallMapControl);
        if (border != nullptr && corner != nullptr) {
            const MapPlace at = on_small_map(map, view_at);
            border->x = corner->x - kFrameEdge + at.x;
            border->y = corner->y - kFrameEdge + at.y;
        }
        const bool changed = std::exchange(burnt, false);
        if (!changed && made == now)
            return false;
        if (!made || made->selected != chosen || made->scale != now.scale)
            scale = scale_picture(*t, kScaleWidth, kScaleHeight);
        const bool repaint = !made || made->selected != chosen || made->pixels != now.pixels ||
                             made->owners != now.owners;
        if (repaint)
            thumbnail = small_map(map, chosen, kSmallMapWidth, kSmallMapHeight);
        if (repaint || made->view != view_at || made->lit != flash.lit) {
            tinted = map_window(map, view_at);
            if (flash.lit)
                tint_territory(tinted, map, view_at, *t, kLitTint);
        }
        window = tinted;
        small = thumbnail;
        draw_markers(*data, {view_at.x, view_at.y, chosen, marker_tick, mode}, window, small);
        pictures = {{kMapControl, window.width, window.height, window.pixels}};
        if (!small.pixels.empty())
            pictures.push_back({kSmallMapControl, small.width, small.height, small.pixels});
        pictures.push_back(
            {kScaleControl, kScaleWidth, kScaleHeight, scale.shown.pixels, 0, kScaleBelow}
        );
        make_frame_art();
        if (!frame_art.pixels.empty())
            pictures.push_back(
                {kFrameControl, frame_art.width, frame_art.height, frame_art.pixels}
            );
        made = std::move(now);
        return true;
    }

    /// Makes the window's frame from its art; it is drawn over the small map.
    void make_frame_art() {
        const auto& art = data->map_frame;
        if (!frame_art.pixels.empty() || art.frames.empty())
            return;
        const auto& from = art.frames.front();
        frame_art.width = from.width;
        frame_art.height = from.height;
        for (const uint8_t index : from.pixels) {
            const auto& colour = art.palette[index];
            frame_art.pixels.push_back(
                index == kClearIndex
                    ? shown::dialogue_clear_sample
                    : kingdoms_crusades::picture_colour16(colour[0], colour[1], colour[2])
            );
        }
    }

    /// Returns the place in the map of the territory pressed in the map window.
    [[nodiscard]] std::optional<int> pressed_territory(Widget& panel, int32_t x, int32_t y) const {
        const Widget* corner = panels::find(panel, kMapControl);
        if (corner == nullptr)
            return std::nullopt;
        const auto found = territory_at(data->painted, view_at, {x - corner->x, y - corner->y});
        if (!found || *found >= data->map.territories.size())
            return std::nullopt;
        return *found;
    }

    [[nodiscard]] bool contested(std::size_t index) const {
        return data->map.territories[index].owner == kingdoms_crusades::Owner::contested;
    }

    /// Opens a hint that grows from a place on the screen.
    void open_help(MapPlace at, int32_t width, std::span<const std::string_view> lines) {
        view = View::help;
        event_ticks = 0;
        help_tick = help_shown = 0;
        help_origin = at;
        help_width = width;
        help_lines = lines;
    }

    /// Fits a sentence to a hint. The first row has the whole
    /// measure, subsequent ones have an extra margin on each side.
    static std::vector<std::string_view> fit_help(
        const kingdoms_crusades::MarkerPictures& markers, std::string_view rest, int32_t width
    ) {
        constexpr int32_t inset = 20, indent = 10, row_height = 18;
        constexpr std::size_t most_lines = kPanelHeight / row_height;
        std::vector<std::string_view> lines;
        const auto& font = markers.help_font;
        while (!rest.empty() && lines.size() < most_lines) {
            const int32_t room = width - inset - (lines.empty() ? 0 : 2 * indent);
            const auto row = oa::base::text::first_row(rest, [&](std::string_view text) {
                return !font || formats::fnt::layout_width(*font, text) <= room;
            });
            lines.push_back(rest.substr(0, row.bytes));
            rest.remove_prefix(row.next);
        }
        return lines;
    }

    /// A change of hands names both the land and the player.
    void show_event() {
        constexpr int32_t width = 300, ticks_left = 100;
        last_event = data->map.event_line;
        if (last_event.empty() || data->map.war_over)
            return;
        event_lines = fit_help(data->markers, last_event, width);
        open_help({kPanelWidth / 2, kPanelHeight / 2}, width, event_lines);
        event_ticks = ticks_left;
        help_tick = help_shown = HintOpening::full;
    }

    /// Opens a hint beside the press, or beside the standing's scale.
    void help_once(MapHelp help, MapPlace at) {
        if (actions.first_help == nullptr || !actions.first_help(actions.user, help))
            return;
        if (help == MapHelp::standing)
            open_help(at, kStandingWidth, kStandingHelp);
        else if (help == MapHelp::contested)
            open_help(at, kLandWidth, kContestedHelp);
        else
            open_help(at, kLandWidth, kHeldHelp);
    }

    /// Grows the panel from the pointer, then fades its lettering into view.
    static void prepare_help(
        Widget& panel,
        MapPlace origin,
        int32_t width,
        std::span<const std::string_view> lines,
        int32_t shown_tick,
        bool centred
    ) {
        using formats::gui::Kind;
        constexpr int32_t gap = 30, above = 50;
        constexpr int32_t row = 17, row_room = 18, padding = 5, inset = 3, indent = 10, left = 1;
        const int32_t height = row_room * static_cast<int32_t>(lines.size()) + padding;
        const int32_t across = origin.x + gap + width < kPanelWidth ? gap : -width - gap;
        const HintOpening opening{shown_tick};
        const int32_t x = origin.x + (centred ? -width / 2 : opening.distance(across));
        const int32_t y = origin.y - (centred ? height / 2 : opening.distance(above));
        const int32_t w = opening.distance(width), h = opening.distance(height);
        const int32_t opacity = opening.opacity();
        panel.x = x;
        panel.y = y;
        panel.width = w;
        panel.height = h;
        panel.children.clear();
        const auto shade = [&](int32_t dx,
                               int32_t dy,
                               int32_t columns,
                               int32_t rows,
                               formats::gui::Colour colour) {
            auto& patch = panel.children.emplace_back();
            patch.kind = Kind::framed_window;
            patch.fill_client = 1;
            patch.x = x + dx;
            patch.y = y + dy;
            patch.width = columns;
            patch.height = rows;
            patch.colour = colour;
        };
        constexpr int32_t rgba = 3;
        shade(0, 0, w, h, {rgba, {0, 0, 0, opacity}});
        // Keep the capture at the same index throughout a press, even if
        // the words come into view between pressing and letting go.
        int32_t top = y + inset;
        int32_t margin = 2 * inset;
        for (const auto line : lines) {
            auto& label = panel.children.emplace_back();
            label.kind = Kind::static_widget;
            label.enabled = 1;
            label.x = x + margin;
            label.y = top;
            label.width = width - margin;
            label.height = row;
            label.font.name.text = "B_Times New Roman (100).gaf";
            label.text_colour = {rgba, {231, 206, 148, 255}};
            if (shown_tick >= HintOpening::growth)
                panels::caption(label, worded(line), left);
            top += row;
            margin = 2 * inset + indent;
        }
        shade(0, 0, w, h, {rgba, {0, 0, 0, HintOpening::shade - opacity}});
        const formats::gui::Colour edge{rgba, {99, 82, 66, opacity}};
        shade(0, 0, w, 1, edge);
        shade(0, h, w, 1, edge);
        shade(0, 0, 1, h, edge);
        shade(w, 0, 1, h, edge);

        // The next primary press and release belong to the hint anywhere on
        // the screen. The button has no face, sound or keyboard shortcut.
        auto& capture = panel.children.emplace_back();
        capture.kind = Kind::button;
        capture.name.text = "DismissHelp";
        capture.state = kRaised;
        capture.width = kPanelWidth;
        capture.height = kPanelHeight;
    }

    /// Begins the selected territory's flash again.
    void start_flash() {
        flash.left = kFlashChanges;
        flash.wait = kFlashWait;
    }

    void select(int index) {
        if (actions.select != nullptr)
            (void)actions.select(actions.user, index);
        start_flash();
    }

    /// Takes a press on a territory: a contested one is chosen. The first
    /// press on each kind of territory tells what it is.
    void press_territory(int index, MapPlace at) {
        const bool fought_over = contested(static_cast<std::size_t>(index));
        help_once(fought_over ? MapHelp::contested : MapHelp::held, at);
        if (fought_over)
            select(index);
    }

    /// Opens a page about a territory.
    void show_page(std::size_t index, TerritoryPage page) const {
        if (actions.show_page != nullptr)
            actions.show_page(actions.user, static_cast<int>(index), page);
    }

    /// Returns the page of a territory's details.
    [[nodiscard]] TerritoryPage details_of(std::size_t index) const {
        return contested(index) ? TerritoryPage::contested : TerritoryPage::held;
    }

    /// Opens a territory's details, then asks for its history, status and map.
    ///
    /// @param index the territory's place in the map
    /// @param page the page to open
    /// @param recon whether its reconnaissance is asked for too
    void show_details(std::size_t index, TerritoryPage page, bool recon) const {
        show_page(index, page);
        if (actions.request == nullptr)
            return;
        const int32_t terr_id = data->map.territories[index].terr_id;
        for (const char* kind : {"history", "status", "mapinfo"})
            (void)actions.request(actions.user, terr_id, kind);
        if (recon)
            (void)actions.request(actions.user, terr_id, "recon");
    }

    /// Opens the menu of a territory. A held one has only its details, and
    /// the selected one is not entered again.
    void open_menu(int index, int32_t x, int32_t y) {
        menu = {index, x, y, {MenuLine::details}};
        if (contested(static_cast<std::size_t>(index))) {
            menu.lines.push_back(MenuLine::battles);
            if (static_cast<std::size_t>(index) != selected())
                menu.lines.insert(menu.lines.begin(), MenuLine::enter);
        }
        view = View::menu;
    }

    [[nodiscard]] std::string_view menu_screen() const {
        return kMenuScreens[menu.lines.size() - 1];
    }

    void prepare_menu(Widget& panel) const {
        std::vector<std::string> captions;
        for (const MenuLine line : menu.lines)
            captions.push_back(worded(caption_of(line)));
        panels::fill_menu(panel, menu.x, menu.y, captions);
    }

    /// Runs a line of the menu, named by its number.
    void press_menu(std::string_view control) {
        const auto line = control.size() == 1 ? static_cast<std::size_t>(control.front() - '1')
                                              : menu.lines.size();
        if (line >= menu.lines.size())
            return;
        view = View::meta;
        const auto index = static_cast<std::size_t>(menu.territory);
        switch (menu.lines[line]) {
        case MenuLine::enter:
            select(menu.territory);
            break;
        case MenuLine::details:
            show_details(index, details_of(index), contested(index));
            break;
        case MenuLine::battles:
            war_console_wanted = WarRoomAsked{menu.territory, true};
            break;
        }
    }

    /// Moves the map window to a press on the small map; false for one beside it.
    bool press_small_map(Widget& panel, int32_t x, int32_t y) {
        const Widget* corner = panels::find(panel, kSmallMapControl);
        if (corner == nullptr)
            return false;
        const auto at = aim_view(
            data->painted, frame, {x - corner->x + kFrameEdge, y - corner->y + kFrameEdge}
        );
        if (at)
            view_at = *at;
        return at.has_value();
    }

    /// Takes one of the map's keys; false for a key the map does not have.
    bool press_key(int32_t code) {
        constexpr auto keys = oa::kingdoms::ui::gui::toolkit_rules::keys();
        if (code == '~' || code == '`') {
            switch (mode) {
            case MarkerMode::fires:
                mode = MarkerMode::bars;
                break;
            case MarkerMode::bars:
                mode = MarkerMode::points;
                break;
            case MarkerMode::points:
                mode = MarkerMode::fires;
                break;
            }
            return true;
        }
        if (code == 's' || code == 'S') {
            flash.kept = !flash.kept;
            flash.lit = flash.kept;
            if (actions.remember_lit != nullptr)
                actions.remember_lit(actions.user, flash.kept);
            return true;
        }
        const int32_t across = (code == keys.right) - (code == keys.left);
        const int32_t down = (code == keys.down) - (code == keys.up);
        const bool centres = code == 'c' || code == 'C';
        if (!centres && across == 0 && down == 0)
            return false;
        if (!made)
            return true;
        if (centres) {
            start_flash();
            centre();
        } else
            (void)step_view(data->painted, view_at, across, down, pan_speed);
        return true;
    }

    /// Takes the map one tick on.
    ///
    /// @param pans the window moves with the pointer: nothing stands over the map
    void run_tick(bool pans) {
        ++marker_tick;
        if (pans)
            (void)pan_view(data->painted, view_at, pointer, pan_speed);
        (void)step_flash(flash);
        if (const auto* t = territory()) {
            burn_scale(scale, *t, data->scale_mask, oa::base::rand15::rand15_source, nullptr);
            burnt = true;
        }
    }

    /// Keeps House Information unavailable on the map.
    static void prepare_buttons(Widget& panel) {
        (void)panels::set_face(panel, "House", kDisabled);
        if (Widget* house = panels::find(panel, "House"); house != nullptr)
            house->help.text.text = worded("Houses (Coming Soon)");
    }

    /// Shows the words of the leave box's tick.
    static void prepare_leave(Widget& panel) {
        const Widget* found = panels::find(panel, kLeaveTick);
        if (found == nullptr)
            return;
        const Widget tick = *found;
        const auto face = static_cast<std::size_t>(std::max(tick.state, 0));
        if (face < tick.texts.size())
            panels::label_tick(panel, tick, "DontShowCaption", worded(tick.texts[face].text.text));
    }

    /// Leaves for the public War Room, remembering the leave box's tick.
    void leave_now(Widget& panel) {
        if (Widget* leave_tick = panels::find(panel, kLeaveTick);
            leave_tick != nullptr && leave_tick->state == kTicked &&
            actions.remember_dont_show != nullptr)
            actions.remember_dont_show(actions.user);
        if (actions.leave != nullptr)
            (void)actions.leave(actions.user);
        view = View::meta;
        war_room_wanted = true;
    }
};

MetaConsole::MetaConsole() : state_(std::make_unique<State>()) {
}

MetaConsole::~MetaConsole() = default;

void MetaConsole::open(const kingdoms_crusades::CrusadesData& data, const MetaActions& actions) {
    state_ = std::make_unique<State>();
    State& s = *state_;
    s.data = &data;
    s.last_event = data.map.event_line;
    s.actions = actions;
    s.open = true;
    s.flash.kept = actions.stays_lit != nullptr && actions.stays_lit(actions.user);
    if (actions.enter != nullptr && actions.enter(actions.user) == ServiceResult::not_connected)
        s.tell(s.notice = kUnavailable);
}

void MetaConsole::close() {
    state_ = std::make_unique<State>();
}

bool MetaConsole::is_open() const noexcept {
    return state_->open;
}

void MetaConsole::pump(uint32_t clock_ms) {
    namespace clock = oa::base::game_loop;
    State& s = *state_;
    const uint32_t now = clock::scaled_clock(clock_ms, kTicksPerSecond);
    const uint32_t passed = s.tick ? clock::scaled_clock_elapsed(now, *s.tick) : 0;
    s.tick = now;
    // A menu or box opened since the last frame holds the window from here on.
    const bool pans = std::exchange(s.in_front, false) && s.view == View::meta;
    const uint32_t ticks = std::min(passed, kMostTicks);
    if (s.view == View::help) {
        s.help_tick = std::min(s.help_tick + static_cast<int32_t>(ticks), HintOpening::full);
        if (s.event_ticks > 0) {
            s.event_ticks = std::max(0, s.event_ticks - static_cast<int32_t>(ticks));
            if (s.event_ticks == 0)
                s.view = View::meta;
        }
    }
    if (pans && s.notices.empty() && std::exchange(s.begun_anew, false))
        s.open_help(kBegunAnewOrigin, kBegunAnewWidth, kBegunAnewHelp);
    if (pans && s.view == View::meta && s.data && s.last_event != s.data->map.event_line)
        s.show_event();
    if (!s.made)
        return;
    for (uint32_t i = 0; i < ticks; ++i)
        s.run_tick(pans);
}

void MetaConsole::follow_contest() {
    state_->placed = false;
    state_->start_flash();
}

void MetaConsole::show_again() {
    State& s = *state_;
    s.placed = false;
    // The time away is not made up.
    s.tick.reset();
    s.flash.left = kFlashChanges;
    s.flash.wait = kOpeningFlashWait;
    s.flash.lit = true;
}

void MetaConsole::set_notice(std::string_view notice, bool anew, bool warning) {
    State& s = *state_;
    if (warning)
        s.tell(std::string(notice));
    s.begun_anew |= anew;
    s.notice = warning ? std::string_view{} : notice;
}

bool MetaConsole::prepare_invitation(
    Widget& panel, const kingdoms_crusades::MarkerPictures& markers, uint32_t elapsed_ms
) {
    constexpr MapPlace button{140, 430};
    constexpr int32_t width = 200;
    const auto words = worded(
        "The epic battle of honor and terror, the Darien Crusades, is now ready for action. "
        "Come and get it!"
    );
    const auto lines = State::fit_help(markers, words, width);
    constexpr uint32_t last = HintOpening::full;
    const auto tick = oa::base::game_loop::scaled_clock(elapsed_ms, kTicksPerSecond);
    panel.frames.clear();
    panel.enter_key.clear();
    panel.escape_key.clear();
    State::prepare_help(
        panel, button, width, lines, static_cast<int32_t>(std::min(tick, last)), false
    );
    return tick >= last;
}

bool MetaConsole::war_room_wanted() {
    return std::exchange(state_->war_room_wanted, false);
}

std::optional<kingdoms_ui_screens_by_nni::ContentsKind> MetaConsole::takes_contents() {
    return std::exchange(state_->contents_wanted, std::nullopt);
}

std::optional<WarRoomAsked> MetaConsole::war_console_wanted() {
    return std::exchange(state_->war_console_wanted, std::nullopt);
}

std::string_view MetaConsole::screen() const {
    const State& s = *state_;
    if (!s.open)
        return {};
    if (s.view == View::help)
        return kMenuScreens[0];
    if (s.view == View::menu)
        return s.menu_screen();
    return s.view == View::leave ? kLeaveScreen : kMetaScreen;
}

void MetaConsole::opened(Widget& panel, const oa::AssetStore& /*files*/) {
    State& s = *state_;
    if (s.open && s.view == View::help) {
        panel.frames.clear();
        panel.enter_key.clear();
        panel.escape_key.clear();
        s.prepare_help(
            panel, s.help_origin, s.help_width, s.help_lines, s.help_shown, s.event_ticks > 0
        );
    } else if (s.open && s.view == View::menu)
        s.prepare_menu(panel);
    else if (s.open && s.view == View::leave)
        State::prepare_leave(panel);
    else if (s.open && s.view == View::meta) {
        State::prepare_buttons(panel);
        // The standing has a centred heading and time, with five values
        // against the right edge between them. Later replies keep this style.
        constexpr int32_t right = 2;
        for (const char* name : {"PChat", "GForm", "GProgress", "MapN", "MapT"})
            if (Widget* value = panels::find(panel, name))
                panels::caption(*value, {}, right);
        // "Map:" stands in a narrow box. A pack's word for it takes some of its value's.
        constexpr int32_t more = 18;
        Widget* const map = panels::find(panel, "static4");
        Widget* const value = panels::find(panel, "MapN");
        if (map != nullptr && value != nullptr && worded(kMapCaption) != kMapCaption) {
            map->width += more;
            value->x += more;
            value->width -= more;
        }
        (void)s.show_meta(panel);
    }
}

bool MetaConsole::refresh(Widget& panel, const oa::AssetStore& /*files*/) {
    State& s = *state_;
    if (s.view == View::help) {
        if (s.help_shown == s.help_tick)
            return false;
        s.help_shown = s.help_tick;
        s.prepare_help(panel, s.help_origin, s.help_width, s.help_lines, s.help_shown, false);
        return true;
    }
    if (s.view == View::leave) {
        bool enabled = false;
        for (const char* button : {"Ok", "Cancel"})
            if (Widget* w = panels::find(panel, button); w != nullptr && w->state == 0) {
                w->state = 2;
                enabled = true;
            }
        return enabled;
    }
    if (s.view == View::menu)
        return false;
    s.in_front = true;
    return s.show_meta(panel);
}

bool MetaConsole::refresh_under(std::string_view scr, Widget& panel) {
    State& s = *state_;
    return s.open && scr == kMetaScreen && s.show_meta(panel);
}

void MetaConsole::press(Widget& panel, std::string_view control) {
    State& s = *state_;
    if (s.view == View::help) {
        s.view = View::meta;
        return;
    }
    if (s.view == View::leave) {
        if (control == "Ok")
            s.leave_now(panel);
        else if (control == "Cancel")
            s.view = View::meta;
        return;
    }
    if (s.view == View::menu) {
        s.press_menu(control);
        return;
    }
    const auto* t = s.territory();
    if (control == "MetaWarConsole")
        s.war_console_wanted = WarRoomAsked{static_cast<int>(s.selected()), false};
    else if (control == "Back")
        s.leaving = true;
    else if (control == "WarRoom") {
        // The public War Room is reached through the leave box, unless the
        // player's settings remember it away.
        if (s.actions.dont_show != nullptr && s.actions.dont_show(s.actions.user))
            s.leave_now(panel);
        else
            s.view = View::leave;
    } else if (control == "Overview") {
        if (t != nullptr)
            s.show_page(s.selected(), TerritoryPage::overview);
        if (t != nullptr && s.actions.request != nullptr)
            (void)s.actions.request(s.actions.user, t->terr_id, "overview");
    } else if (control == "Details") {
        s.start_flash();
        s.flash.lit = true;
        s.centre();
        // @quirk The button opens the page of a contested territory for one a
        // side holds too.
        if (t != nullptr)
            s.show_details(s.selected(), TerritoryPage::contested, s.contested(s.selected()));
    } else if (control == "Movie") {
        if (s.actions.show_history == nullptr)
            oa::kingdoms::ui::gui::not_implemented("MetaActions::show_history");
        s.actions.show_history(s.actions.user);
    } else if (control == "News")
        s.contents_wanted = kingdoms_ui_screens_by_nni::ContentsKind::news;
    else if (control == "Help")
        s.contents_wanted = kingdoms_ui_screens_by_nni::ContentsKind::help;
}

void MetaConsole::pressed_away(Widget& panel, int32_t x, int32_t y, bool secondary) {
    State& s = *state_;
    if (s.view == View::menu || (s.view == View::help && !secondary))
        s.view = View::meta;
    else if (s.view == View::meta) {
        if (!secondary && x >= kLabelsLeft && x < kLabelsLeft + kLabelsWidth && y >= kLabelsTop &&
            y < kLabelsTop + kLabelsHeight)
            s.help_once(MapHelp::standing, kStandingOrigin);
        if (!s.made || s.press_small_map(panel, x, y))
            return;
        const auto index = s.pressed_territory(panel, x, y);
        if (index && secondary)
            s.open_menu(*index, x, y);
        else if (index)
            s.press_territory(*index, {x, y});
    }
}

void MetaConsole::pressed_twice(Widget& panel, int32_t x, int32_t y) {
    State& s = *state_;
    const auto index =
        s.view == View::meta && s.made ? s.pressed_territory(panel, x, y) : std::nullopt;
    if (!index) {
        pressed_away(panel, x, y, false);
        return;
    }
    // @quirk The reconnaissance goes by who holds the selected territory, and
    // not the one pressed.
    const auto pressed = static_cast<std::size_t>(*index);
    s.show_details(pressed, s.details_of(pressed), s.contested(s.selected()));
}

void MetaConsole::moved(Widget& /*panel*/, int32_t x, int32_t y) {
    state_->pointer = {x, y};
}

void MetaConsole::pointed(Widget& panel, std::string_view control) {
    if (state_->view == View::menu)
        panels::point_at_line(panel, control);
}

bool MetaConsole::key(Widget& /*panel*/, int32_t code) {
    return state_->view == View::help || (state_->view == View::meta && state_->press_key(code));
}

bool MetaConsole::holds(std::string_view scr) const {
    const State& s = *state_;
    if (s.view == View::help && scr == kMenuScreens[0])
        return true;
    if (s.view == View::menu && scr == s.menu_screen())
        return true;
    return s.open && (scr == kMetaScreen || scr == kLeaveScreen);
}

void MetaConsole::dismiss() {
    State& s = *state_;
    // Escape leaves a map hint on screen.
    if (s.view == View::help)
        return;
    if (s.view != View::meta)
        s.view = View::meta;
    else
        s.open = false;
}

shown::DialogueNotice MetaConsole::take_notice() {
    State& s = *state_;
    if (s.notices.empty())
        return {};
    shown::DialogueNotice notice;
    notice.text = s.notices.front();
    s.notices.pop_front();
    s.in_front = false; // the box it opens stands over the map
    return notice;
}

void MetaConsole::agree() {
}

std::size_t MetaConsole::text_limit(std::string_view /*control*/) const {
    return 255;
}

bool MetaConsole::masked(std::string_view /*control*/) const {
    return false;
}

std::span<const shown::DialoguePicture> MetaConsole::pictures() const {
    return state_->pictures;
}

shown::DialogueScroll MetaConsole::scroll() const {
    return {};
}

void MetaConsole::scroll_to(int32_t /*position*/) {
}

bool MetaConsole::leaves() {
    return std::exchange(state_->leaving, false);
}

} // namespace oa::boneyards::kingdoms_ui_screens_by_meta
