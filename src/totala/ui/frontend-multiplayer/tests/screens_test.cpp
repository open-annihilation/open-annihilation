// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Navigation through the multiplayer screens with the installed game's GUI
// data and the loopback network: SELPROV -> TCP -> SELGAME -> NEWMULTI ->
// BATTLEROOM, the battleroom dialogs, and joining the hosted game as a client.
// The battle room's rows, option lamps, doors and sliders are checked pixel
// by pixel against the installed game's art, START against a real pointer
// click, and the sliders and RESTRICT2's count sliders against real pointer
// presses, drags and holds. The lists' scroll bars on SELPROV, SELMAP,
// SELGAME and RESTRICT2 are checked against their art and against the
// pointer, the keys and the wheel. The map pictures of SELMAP and VIEWMAP are
// checked pixel by pixel against the installed maps' minimaps.
#include "oa/data/defs/asset_files.hpp"
#include "oa/data/defs/locale.hpp"
#include "oa/data/defs/unit_header.hpp"
#include "oa/data/languages.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/ota.hpp"
#include "oa/formats/tnt.hpp"
#include "oa/netgame/presence.hpp"
#include "oa/netgame/records.hpp"
#include "oa/present/game_text.hpp"
#include "oa/present/palette_tables.hpp"
#include "oa/ui/frontend/savegame_dialogs.hpp"
#include "oa/ui/frontend_dialogs.hpp"
#include "oa/ui/frontend_renderer.hpp"
#include "oa/ui/gui_layout/gui_gadget.hpp"
#include "oa/ui/frontend_multiplayer/get_map.hpp"
#include "oa/ui/frontend_multiplayer/presence_card.hpp"
#include "oa/ui/frontend_multiplayer/map_list.hpp"
#include "oa/ui/frontend_multiplayer/screens.hpp"
#include "oa/data/unit_definitions.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_assets.hpp"
#include "oa/test/scratch_directory.hpp"
#include "oa/platform/system.hpp"
#include "oa/platform/files.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <variant>
#include <vector>

namespace mp = oa::ui::frontend_multiplayer;
namespace renderer = oa::ui::frontend_renderer;
namespace gaf = oa::formats::gaf;
using oa::app::ScreenId;

namespace {

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAILED: %s\n", what);
        ++oa::test::failed_checks();
    }
}

struct Host {
    std::optional<ScreenId> requested;
    std::map<std::string, std::string> strings;
    std::string status;
    std::vector<std::string> sounds;
    int frontend_state = -1;
    int frontend_signal = -1;
    int frontend_passes = 0;
    /// The family's ring, as the layer would report it before this key.
    bool ring_shown = false;
    /// The host remembers a deliberate choice after Return hides the ring.
    bool chosen = false;
    /// The pixel the pointer last rested on, counted as the layer counts it.
    bool pointer_known = false;
    int32_t pointer_x = 0;
    int32_t pointer_y = 0;
    /// A focus action a key fires instead of the game's own. An empty value
    /// fires none. A key that is absent keeps the game's own.
    std::map<uint64_t, std::string> focus_overrides;
    /// The screen asked about the last key, and the action it was given:
    /// empty when none fired or it asked only for the ring. The ring
    /// follows that answer, as the layer's does.
    bool focus_asked = false;
    std::string focus_given;
};

void note_screen_opened(Host& host);
void note_pointer_ring(Host& host, float x, float y);
void note_key_ring(Host& host, uint32_t key, uint16_t modifiers);
int bound_focus_action(
    void* host,
    const oa::app::ScreenInput* input,
    char* action,
    std::size_t capacity,
    int* ring_shown
);

void request_screen(void* host, ScreenId id) {
    static_cast<Host*>(host)->requested = id;
}

void play_sound(void* host, const char* name) {
    static_cast<Host*>(host)->sounds.emplace_back(name);
}

int read_number(void*, const char*, const char*, uint32_t*) {
    return 0;
}

void write_number(void*, const char*, const char*, uint32_t) {
}

int read_string(void* host, const char* section, const char* key, char* out, std::size_t capacity) {
    if (host == nullptr || key == nullptr || out == nullptr || capacity == 0)
        return 0;
    // A null section is the preference key whole, as the screens read
    // Always show focus. Any other lookup is section|key.
    const std::string id = section == nullptr ? std::string(key) : std::string(section) + "|" + key;
    const auto& strings = static_cast<Host*>(host)->strings;
    const auto found = strings.find(id);
    if (found == strings.end() || found->second.size() >= capacity)
        return 0;
    std::memcpy(out, found->second.c_str(), found->second.size() + 1);
    return 1;
}

void write_string(void* host, const char* section, const char* key, const char* value) {
    static_cast<Host*>(host)->strings[std::string(section) + "|" + key] = value;
}

void set_status(void* host, const char* text) {
    static_cast<Host*>(host)->status = text;
}

void set_frontend_signal(void* host, uint8_t signal) {
    static_cast<Host*>(host)->frontend_signal = signal;
}

void set_frontend_state(void* host, uint8_t state) {
    static_cast<Host*>(host)->frontend_state = state;
}

void run_frontend(void* host) {
    ++static_cast<Host*>(host)->frontend_passes;
}

constexpr oa::app::ScreenServices kServices{
    request_screen,
    play_sound,
    read_number,
    write_number,
    read_string,
    write_string,
    set_status,
    set_frontend_signal,
    set_frontend_state,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    run_frontend,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    bound_focus_action,
    [](void* host) -> int { return static_cast<Host*>(host)->chosen; },
    [](void* host) { note_screen_opened(*static_cast<Host*>(host)); }
};

struct Driver {
    oa::app::ScreenRegistry registry{};
    Host host;
    oa::AssetStore assets;
    oa::ui::frontend_renderer::Surface surface;
    oa::app::ScreenContext ctx{};
    ScreenId current = 0;
    /// The game list's first search runs as the list is opened; a test of its box turns this off.
    bool searches_at_once = true;

    explicit Driver(const std::filesystem::path& data) : Driver(oa::test::open_game_assets(data)) {}

    /// Opens the screens over a store already mounted, such as one a mod's
    /// loose files lie over.
    explicit Driver(oa::AssetStore store) : assets(std::move(store)) {
        oa::app::register_multiplayer_screens(&registry);
        ctx = {&host, &kServices, &assets, &surface, nullptr, nullptr, 0};
    }

    const oa::app::ScreenDesc* desc(ScreenId id) { return oa::app::screen_find(&registry, id); }

    void go(ScreenId id) {
        if (const auto* previous = desc(current); previous != nullptr && previous->leave != nullptr)
            previous->leave(&ctx, previous->state);
        current = id;
        ctx.screen = id;
        host.requested.reset();
        if (const auto* next = desc(id); next != nullptr && next->enter != nullptr)
            next->enter(&ctx, next->state);
        note_screen_opened(host);
        if (id == mp::kScreenGameList && searches_at_once)
            await_search();
    }

    /// Lets the search under "Updating..." run, which begins a tenth of a second after its box opens.
    void await_search() {
        namespace dialogs = oa::ui::frontend_dialogs;
        if (dialogs::dialog_kind() != dialogs::DialogKind::message_box)
            return;
        std::this_thread::sleep_for(std::chrono::milliseconds(110));
        frame();
    }

    bool follow(ScreenId expected, const char* what) {
        const bool ok = host.requested.has_value() && *host.requested == expected;
        expect(ok, what);
        if (ok)
            go(expected);
        return ok;
    }

    void frame() {
        const auto* screen = desc(current);
        screen->tick(&ctx, screen->state);
        screen->draw(&ctx, screen->state);
    }

    bool click(const char* name) { return mp::multiplayer_click(&ctx, name); }

    /// Sends one pointer event to the current screen at a screen position.
    void pointer(oa::app::ScreenInputKind kind, int32_t x, int32_t y) {
        oa::app::ScreenInput input{};
        input.kind = kind;
        input.button = 1;
        input.clicks = 1;
        input.x = static_cast<float>(x);
        input.y = static_cast<float>(y);
        ctx.input = &input;
        const auto* screen = desc(current);
        (void)screen->event(&ctx, screen->state);
        ctx.input = nullptr;
        if (kind == oa::app::ScreenInputKind::pointer_move)
            note_pointer_ring(host, input.x, input.y);
    }

    /// Sends one pointer move to the current screen at a point between pixels.
    void move_between_pixels(float x, float y) {
        oa::app::ScreenInput input{};
        input.kind = oa::app::ScreenInputKind::pointer_move;
        input.x = x;
        input.y = y;
        ctx.input = &input;
        const auto* screen = desc(current);
        (void)screen->event(&ctx, screen->state);
        ctx.input = nullptr;
        note_pointer_ring(host, x, y);
    }

    /// Presses a key on the current screen, with the modifier keys held.
    void key(uint32_t code, uint16_t modifiers = 0) {
        oa::app::ScreenInput input{};
        input.kind = oa::app::ScreenInputKind::key_down;
        input.key = code;
        input.modifiers = modifiers;
        ctx.input = &input;
        host.focus_asked = false;
        host.focus_given.clear();
        const auto* screen = desc(current);
        (void)screen->event(&ctx, screen->state);
        ctx.input = nullptr;
        note_key_ring(host, code, modifiers);
    }

    /// Sends typed text to the current screen, as the system does after a key press types it.
    void text(const char* typed) {
        oa::app::ScreenInput input{};
        input.kind = oa::app::ScreenInputKind::text;
        input.text = typed;
        ctx.input = &input;
        const auto* screen = desc(current);
        (void)screen->event(&ctx, screen->state);
        ctx.input = nullptr;
    }

    /// Turns the mouse wheel over a screen position, by notches away from the player.
    void wheel(int32_t x, int32_t y, float notches) {
        oa::app::ScreenInput input{};
        input.kind = oa::app::ScreenInputKind::wheel;
        input.x = static_cast<float>(x);
        input.y = static_cast<float>(y);
        input.wheel_y = notches;
        ctx.input = &input;
        const auto* screen = desc(current);
        (void)screen->event(&ctx, screen->state);
        ctx.input = nullptr;
    }

    /// Moves the pointer to a screen position, presses and releases it there.
    void pointer_click(int32_t x, int32_t y) {
        pointer(oa::app::ScreenInputKind::pointer_move, x, y);
        pointer(oa::app::ScreenInputKind::pointer_down, x, y);
        pointer(oa::app::ScreenInputKind::pointer_up, x, y);
    }

    /// Tells whether the screens played a sound since the list was last cleared.
    bool played(std::string_view name) const {
        return std::find(host.sounds.begin(), host.sounds.end(), name) != host.sounds.end();
    }

    // Frames go to $OA_MULTIPLAYER_SNAPSHOTS/<name>.ppm when that is set.
    void snapshot(const char* name) const {
        const auto directory = oa::platform::environment_value("OA_MULTIPLAYER_SNAPSHOTS");
        if (!directory || surface.width == 0)
            return;
        const auto path = std::filesystem::path(*directory) / (std::string(name) + ".ppm");
        if (FILE* file = oa::platform::open_file(path, "wb")) {
            std::fprintf(file, "P6\n%u %u\n255\n", surface.width, surface.height);
            std::fwrite(surface.rgb.data(), 1, surface.rgb.size(), file);
            std::fclose(file);
        }
    }

    bool drawn() const {
        if (surface.width != 640 || surface.height != 480)
            return false;
        std::size_t lit = 0;
        for (std::size_t index = 0; index < surface.rgb.size(); index += 3)
            if (surface.rgb[index] != 0 || surface.rgb[index + 1] != 0 ||
                surface.rgb[index + 2] != 0)
                ++lit;
        return lit > surface.rgb.size() / 30;
    }
};

/// Counts the installed units without norestrict, from their unit headers.
///
/// @param assets the installed game's store
/// @return the count
int32_t restrictable_units(oa::AssetStore& assets) {
    const auto files = oa::data::defs::asset_store_files(&assets);
    oa::data::defs::WeaponTdfSet weapons{};
    oa::data::defs::weapon_tdf_set_init(&weapons);
    const oa::data::defs::UnitHeaderSources sources{"", &weapons, 3, 1, false, false};
    int32_t count = 0;
    for (const auto& path : assets.list_effective("units", ".fbi")) {
        auto header = std::make_unique<oa::UnitDef>();
        bool refused = false;
        if (oa::data::defs::load_unit_header(&files, path.c_str(), *header, sources, &refused) &&
            (header->abilities & OA_UNIT_DEF_ABILITY_NO_RESTRICT) == 0)
            ++count;
    }
    return count;
}

/// The battle room's art as the renderer loads it, and the palette it draws in.
struct Art {
    renderer::ScreenResources screen;
    oa::PaletteBytes palette{};
};

/// Loads a screen's art as the screen does: the battle room's unless told another.
Art load_art(
    oa::AssetStore& assets,
    const char* layout = "guis/lounge2.gui",
    const char* background = "bitmaps/battleroom.pcx",
    const char* sprites = "anims/lounge2.gaf"
) {
    Art art;
    art.screen = renderer::load_screen(
        assets, {layout, background, "palettes/guipal.pal", sprites, "anims/commongui.gaf"}
    );
    art.palette = art.screen.background.palette.value_or(art.screen.gui_palette);
    return art;
}

/// Finds a sequence by name, ignoring ASCII case; null when there is none.
const gaf::Sequence* sequence(const gaf::Archive& archive, std::string_view name) {
    for (const auto& candidate : archive.sequences)
        if (candidate.name.size() == name.size() &&
            std::equal(name.begin(), name.end(), candidate.name.begin(), [](char a, char b) {
                return std::toupper(static_cast<unsigned char>(a)) ==
                       std::toupper(static_cast<unsigned char>(b));
            }))
            return &candidate;
    return nullptr;
}

/// Finds a control of the front panel by name; null when there is none.
const mp::Control* control(const std::string& name) {
    return mp::panel_control(mp::multiplayer_panel(), name);
}

/// Screen pixels a comparison leaves out, one byte per pixel of the 640x480 screen.
using Mask = std::vector<uint8_t>;

/// What part of a frame a comparison looks at, and how the frame is lit.
struct Compare {
    int32_t first_column = 0;
    int32_t first_row = 0;
    int32_t end_row = std::numeric_limits<int32_t>::max();
    const Mask* skip = nullptr;
    std::span<const uint8_t> light; // one light-table row; empty draws the frame unlit
};

struct Comparison {
    std::size_t compared = 0;
    std::size_t differing = 0;
};

/// Tells whether a comparison looked at some pixels and found them all as expected.
bool shows(const Comparison& comparison) {
    return comparison.compared > 0 && comparison.differing == 0;
}

/// Compares the drawn pixels of a frame, its top-left corner at (x, y) and
/// stretched to width x height as the renderer stretches a picture, with the screen.
Comparison compare_frame(
    const renderer::Surface& surface,
    const oa::PaletteBytes& palette,
    const gaf::Frame& source,
    int32_t x,
    int32_t y,
    int32_t width,
    int32_t height,
    const Compare& part = {}
) {
    Comparison result;
    const auto rendered = gaf::render_normal(source);
    if (!rendered.ok() || width <= 0 || height <= 0) {
        result.differing = 1;
        return result;
    }
    const auto& frame = *rendered.frame;
    for (int32_t row = part.first_row; row < std::min(height, part.end_row); ++row)
        for (int32_t column = part.first_column; column < width; ++column) {
            const auto from = static_cast<std::size_t>(row * frame.height / height) * frame.width +
                              static_cast<std::size_t>(column * frame.width / width);
            if (frame.coverage[from] == 0)
                continue;
            const int32_t px = x + column;
            const int32_t py = y + row;
            if (px < 0 || py < 0 || px >= static_cast<int32_t>(surface.width) ||
                py >= static_cast<int32_t>(surface.height))
                continue;
            const auto at =
                static_cast<std::size_t>(py) * surface.width + static_cast<std::size_t>(px);
            if (part.skip != nullptr && (*part.skip)[at] != 0)
                continue;
            std::size_t index = frame.pixels[from];
            if (!part.light.empty())
                index = part.light[index];
            ++result.compared;
            if (std::memcmp(&surface.rgb[at * 3], &palette[index * 4], 3) != 0)
                ++result.differing;
        }
    return result;
}

/// Tells whether a frame is drawn at its own size with its top-left corner at a control's.
bool shows_frame(
    const Driver& d,
    const Art& art,
    const gaf::Sequence* sequence,
    std::size_t frame,
    const mp::Control* at,
    const Compare& part = {}
) {
    if (sequence == nullptr || frame >= sequence->frames.size() || at == nullptr)
        return false;
    const auto& shown = sequence->frames[frame];
    return shows(
        compare_frame(d.surface, art.palette, shown, at->x, at->y, shown.width, shown.height, part)
    );
}

/// Tells whether a frame is drawn at its own size with its top-left corner at (x, y).
bool shows_at(
    const Driver& d,
    const Art& art,
    const gaf::Sequence* sequence,
    std::size_t frame,
    int32_t x,
    int32_t y
) {
    if (sequence == nullptr || frame >= sequence->frames.size())
        return false;
    const auto& shown = sequence->frames[frame];
    return shows(compare_frame(d.surface, art.palette, shown, x, y, shown.width, shown.height));
}

/// Tells whether a frame is drawn at its own size from (x, y) grayed and
/// shaded, as a grayed control is: each of its pixels, lit when the
/// comparison says so, through the game palette's gray table, then through
/// the shade table's row for level -0x14, the row before it for entries from
/// 0x80.
bool shows_grayed(
    const Driver& d,
    const Art& art,
    const gaf::Frame& source,
    int32_t x,
    int32_t y,
    const Compare& part = {}
) {
    if (!art.screen.game_palette.has_value() || art.screen.shade_table.size() != 32 * 256)
        return false;
    oa::Palette game{};
    for (std::size_t index = 0; index < 256; ++index)
        game.entries[index] = {
            (*art.screen.game_palette)[index * 4],
            (*art.screen.game_palette)[index * 4 + 1],
            (*art.screen.game_palette)[index * 4 + 2],
            0
        };
    std::vector<uint8_t> gray(256);
    oa::present::DisplayContext display{};
    display.flags = oa::present::display_flag_gray_table;
    display.gray_table = gray.data();
    (void)oa::present::build_gray_table(display, game);
    const auto rendered = gaf::render_normal(source);
    if (!rendered.ok())
        return false;
    const auto& image = *rendered.frame;
    std::size_t compared = 0;
    for (int32_t row = part.first_row;
         row < std::min(static_cast<int32_t>(image.height), part.end_row);
         ++row)
        for (int32_t column = part.first_column; column < image.width; ++column) {
            const auto at = static_cast<std::size_t>(row) * image.width + column;
            const auto screen = static_cast<std::size_t>(y + row) * 640 + x + column;
            if (image.coverage[at] == 0 || (part.skip != nullptr && (*part.skip)[screen] != 0))
                continue;
            std::size_t index = image.pixels[at];
            if (!part.light.empty())
                index = part.light[index];
            const auto grayed = gray[index];
            const std::size_t shade_row = grayed >= 0x80 ? 11 : 12;
            const auto shaded = art.screen.shade_table[shade_row * 256 + grayed];
            ++compared;
            if (std::memcmp(&d.surface.rgb[screen * 3], &art.palette[shaded * 4U], 3) != 0)
                return false;
        }
    return compared > 0;
}

/// Tells whether a frame of a sequence is drawn grayed and shaded at its own size from (x, y).
bool shows_grayed_at(
    const Driver& d,
    const Art& art,
    const gaf::Sequence* sequence,
    std::size_t frame,
    int32_t x,
    int32_t y
) {
    return sequence != nullptr && frame < sequence->frames.size() &&
           shows_grayed(d, art, sequence->frames[frame], x, y);
}

/// Tells whether a line of text is drawn in a font with its top-left corner at (x, y).
///
/// @param d the driver, its frame drawn
/// @param art the screen's art, whose palette and light table the text is drawn through
/// @param font the font
/// @param text the text
/// @param x the text's left column
/// @param y the text's top row
/// @param light the light-table level the text is drawn at; 0 for unlit
/// @return true when every pixel of the text matches
bool shows_text_in(
    const Driver& d,
    const Art& art,
    const oa::formats::fnt::Font& font,
    std::string_view text,
    int32_t x,
    int32_t y,
    std::size_t light = 0
) {
    std::vector<uint8_t> pixels(640 * 480, 0);
    std::vector<uint8_t> coverage(640 * 480, 0);
    (void)oa::formats::fnt::raster_text({640, 480, 640, pixels, coverage}, font, text, x, y);
    if (light != 0)
        for (auto& pixel : pixels)
            pixel = art.screen.light_table[light * 256 + pixel];
    std::size_t compared = 0;
    for (std::size_t at = 0; at < coverage.size(); ++at) {
        if (coverage[at] == 0)
            continue;
        ++compared;
        if (std::memcmp(&d.surface.rgb[at * 3], &art.palette[pixels[at] * 4U], 3) != 0)
            return false;
    }
    return compared > 0;
}

/// Tells whether a line of text is drawn in the screen's font with its top-left corner at (x, y).
bool shows_text(const Driver& d, const Art& art, std::string_view text, int32_t x, int32_t y) {
    return shows_text_in(d, art, art.screen.font, text, x, y);
}

/// Tells whether a screen rectangle shows the screen's background image unchanged.
bool shows_background(
    const Driver& d, const Art& art, int32_t x, int32_t y, int32_t width, int32_t height
) {
    const auto& image = art.screen.background;
    if (image.width != d.surface.width || image.height != d.surface.height)
        return false;
    for (int32_t row = y; row < y + height; ++row)
        for (int32_t column = x; column < x + width; ++column) {
            const auto at =
                (static_cast<std::size_t>(row) * image.width + static_cast<std::size_t>(column)) *
                3U;
            if (std::memcmp(&d.surface.rgb[at], &image.rgb[at], 3) != 0)
                return false;
        }
    return true;
}

/// Marks the screen pixels a frame drawn at its own size from (x, y) covers.
Mask frame_mask(const gaf::Frame& source, int32_t x, int32_t y) {
    Mask mask(640 * 480, 0);
    const auto rendered = gaf::render_normal(source);
    if (!rendered.ok())
        return mask;
    const auto& frame = *rendered.frame;
    for (int32_t row = 0; row < frame.height; ++row)
        for (int32_t column = 0; column < frame.width; ++column)
            if (frame.coverage[static_cast<std::size_t>(row) * frame.width + column] != 0 &&
                x + column >= 0 && x + column < 640 && y + row >= 0 && y + row < 480)
                mask
                    [static_cast<std::size_t>(y + row) * 640 +
                     static_cast<std::size_t>(x + column)] = 1;
    return mask;
}

/// The version text a colour square carries: its glyph pixels, centred on the
/// square's rectangle, whose right and bottom edges are its last column and row.
struct VersionText {
    std::vector<uint8_t> pixels = std::vector<uint8_t>(640 * 480, 0);
    Mask coverage = Mask(640 * 480, 0);
};

/// Lays out a colour square's version text in the label font.
VersionText version_text(const Art& art, const mp::Control& logo, std::string_view text) {
    VersionText version;
    const auto& font = art.screen.label_font;
    const auto width = static_cast<int32_t>(oa::formats::fnt::measure_text(font, text));
    const auto height = static_cast<int32_t>(oa::formats::fnt::line_height(font));
    const int32_t x = (logo.x + logo.x + logo.width - 1 - width) / 2;
    const int32_t y = (logo.y + logo.y + logo.height - 1 - height) / 2;
    std::vector<uint8_t> pixels(640 * 480, 0);
    std::vector<uint8_t> coverage(640 * 480, 0);
    (void)oa::formats::fnt::raster_text({640, 480, 640, pixels, coverage}, font, text, x, y);
    for (int32_t row = std::max(0, y); row < std::min(480, y + height); ++row)
        for (int32_t column = std::max(0, x); column < std::min(640, x + width); ++column) {
            const auto at = static_cast<std::size_t>(row) * 640 + static_cast<std::size_t>(column);
            version.pixels[at] = pixels[at];
            version.coverage[at] = coverage[at];
        }
    return version;
}

/// Tells whether a colour square carries its player's version text.
bool shows_version(
    const Driver& d, const Art& art, const std::string& logo_name, std::string_view text
) {
    const auto* logo = control(logo_name);
    if (logo == nullptr)
        return false;
    const auto version = version_text(art, *logo, text);
    std::size_t compared = 0;
    for (std::size_t at = 0; at < version.coverage.size(); ++at) {
        if (version.coverage[at] == 0)
            continue;
        ++compared;
        if (std::memcmp(&d.surface.rgb[at * 3], &art.palette[version.pixels[at] * 4U], 3) != 0)
            return false;
    }
    return compared > 0;
}

void stretch_model(
    std::vector<uint8_t>& target,
    int32_t target_width,
    int32_t target_height,
    const std::vector<uint8_t>& texels,
    int32_t texel_width,
    int32_t left,
    int32_t top,
    int32_t right,
    int32_t bottom,
    int32_t u0,
    int32_t v0,
    int32_t u1,
    int32_t v1
);

/// Tells whether a colour square shows a colour around its version text:
/// 32xlogos stretched from one texel in over all of its rectangle but the last
/// column and row, which keep the room's picture.
bool shows_color(
    const Driver& d,
    const Art& art,
    const std::string& logo_name,
    uint8_t color,
    std::string_view text
) {
    const auto* logo = control(logo_name);
    const auto* colors = sequence(art.screen.global_sprites, "32xlogos");
    if (logo == nullptr || colors == nullptr || color >= colors->frames.size())
        return false;
    const auto version = version_text(art, *logo, text);
    const auto& texels = colors->frames[color];
    const int32_t width = logo->width;
    const int32_t height = logo->height;
    std::vector<uint8_t> face(static_cast<std::size_t>(width * height), 0);
    stretch_model(
        face,
        width,
        height,
        texels.pixels,
        texels.width,
        0,
        0,
        width - 1,
        height - 1,
        1,
        1,
        texels.width - 1,
        texels.height - 1
    );
    const auto& under = art.screen.background;
    for (int32_t row = 0; row < height; ++row)
        for (int32_t column = 0; column < width; ++column) {
            const auto at = static_cast<std::size_t>(logo->y + row) * 640 +
                            static_cast<std::size_t>(logo->x + column);
            if (version.coverage[at] != 0)
                continue;
            const bool edge = row == height - 1 || column == width - 1;
            const uint8_t* expected =
                edge ? &under.rgb[at * 3]
                     : &art.palette[face[static_cast<std::size_t>(row * width + column)] * 4U];
            if (std::memcmp(&d.surface.rgb[at * 3], expected, 3) != 0)
                return false;
        }
    return true;
}

/// Each option button and the shared stage art LOUNGE2.GUI's attributes and
/// stage counts give it.
struct OptionArt {
    const char* button{};
    const char* art{};
};

constexpr OptionArt kOptionArt[] = {
    {"COMMANDER", "stagebuttn3"},
    {"FIXEDLOC", "stagebuttn2"},
    {"LOSTYPE", "stagebuttn3"},
    {"MAPPING", "stagebuttn1"},
    {"CHEATING", "stagebuttn1"},
    {"WATCHING", "stagebuttn1"},
    {"GAMEOPEN", "stagebuttn1"},
};

/// The lamps sit right of this column of the 120-pixel stage art, clear of every caption.
constexpr int32_t kLampColumn = 88;

/// Tells whether an option button shows a frame of its stage art right of its caption.
bool lamp_shows(const Driver& d, const Art& art, const OptionArt& option, std::size_t frame) {
    Compare part;
    part.first_column = kLampColumn;
    return shows_frame(
        d, art, sequence(art.screen.shared_sprites, option.art), frame, control(option.button), part
    );
}

/// Tells whether an option button's lamp shows its stage and no other.
bool lamp_follows_stage(const Driver& d, const Art& art, const OptionArt& option) {
    const auto* button = control(option.button);
    if (button == nullptr || button->stages < 2)
        return false;
    const auto other = static_cast<std::size_t>((button->stage + 1) % button->stages);
    return lamp_shows(d, art, option, button->stage) && !lamp_shows(d, art, option, other);
}

/// Tells whether a grayed option button shows the lamp of a stage, grayed and
/// shaded, right of its caption.
bool lamp_shows_grayed(
    const Driver& d, const Art& art, const OptionArt& option, std::size_t stage
) {
    const auto* button = control(option.button);
    const auto* stages = sequence(art.screen.shared_sprites, option.art);
    if (button == nullptr || stages == nullptr || stage >= stages->frames.size())
        return false;
    Compare part;
    part.first_column = kLampColumn;
    return shows_grayed(d, art, stages->frames[stage], button->x, button->y, part);
}

/// Hosts a game from the provider list as a player does and opens its battle room.
bool host_battleroom(Driver& d, const char* game, const char* nickname) {
    d.go(mp::kScreenProviders);
    auto* dplay = mp::panel_control(mp::multiplayer_panel(), "DPLAY");
    if (dplay == nullptr)
        return false;
    dplay->list_selection = 1;
    if (!d.click("SELECT") || !d.follow(mp::kScreenTcp, "the TCP/IP provider is chosen again"))
        return false;
    mp::panel_set_text(mp::multiplayer_panel(), "ADDRESS", "127.0.0.1");
    if (!d.click("OK") || !d.follow(mp::kScreenGameList, "the game list opens again"))
        return false;
    if (!d.click("STARTNEW") || !d.follow(mp::kScreenNewGame, "NEWMULTI opens again"))
        return false;
    mp::panel_set_text(mp::multiplayer_panel(), "GAMENAME", game);
    mp::panel_set_text(mp::multiplayer_panel(), "NICKNAME", nickname);
    return d.click("OK") && d.follow(mp::kScreenBattleroom, "hosting opens the battle room again");
}

/// Whether Developer Mode is on, as the engine's line the test binds says.
bool banner_developer_mode = false;

/// Whether the game may be remote-controlled, as the engine's line the test binds says.
bool banner_remote_controlled = false;

/// Returns the engine's line the test binds.
///
/// @return the line, at version v9.8.7
std::string banner_line(void*) {
    return mp::engine_banner_line("v9.8.7", banner_developer_mode, banner_remote_controlled);
}

/// Counts the battle room's chat lines that read as a text.
///
/// @param lobby the lobby
/// @param text the line
/// @return how many lines of the chat ring read so
int32_t chat_lines(mp::Lobby& lobby, std::string_view text) {
    int32_t count = 0;
    for (std::size_t index = 0; index < mp::kChatLines; ++index)
        if (std::string_view{mp::lobby_chat_line(*lobby.game, index)} == text)
            ++count;
    return count;
}

/// Counts the chat records the loopback keeps that read as a text.
///
/// @param text the record's text
/// @return how many kept records do
int32_t chat_records(std::string_view text) {
    const auto& loopback = mp::multiplayer_loopback();
    int32_t count = 0;
    for (int32_t index = 0; index < loopback.sent_count; ++index) {
        oa::netgame::ChatRecord record{};
        if (oa::netgame::decode_record(loopback.sent[index], loopback.sent_size[index], &record) !=
            oa::netgame::WireError::ok)
            continue;
        if (std::string_view{record.text, ::strnlen(record.text, sizeof record.text)} == text)
            ++count;
    }
    return count;
}

/// The battle room says the engine's line, as the local player's chat line,
/// once as it is entered and again whenever the line changes there.
void check_engine_banner(Driver& d) {
    expect(
        mp::engine_banner_line("v9.8.7", false, false) == "[Engine: OpenAnnihilation v9.8.7]",
        "the engine's line names the engine and its version"
    );
    expect(
        mp::engine_banner_line("v9.8.7", true, false) ==
            "[Engine: OpenAnnihilation v9.8.7 DEV MODE]",
        "the engine's line says when Developer Mode is on"
    );
    expect(
        mp::engine_banner_line("v9.8.7", false, true) ==
            "[Engine: OpenAnnihilation v9.8.7 REMOTED]",
        "the engine's line says when the game may be remote-controlled"
    );
    expect(
        mp::engine_banner_line("v9.8.7", true, true) ==
            "[Engine: OpenAnnihilation v9.8.7 DEV MODE REMOTED]",
        "the engine's line says both, Developer Mode first"
    );
    banner_developer_mode = false;
    banner_remote_controlled = false;
    mp::multiplayer_bind_engine_banner({nullptr, banner_line});
    if (!host_battleroom(d, "Banner", "Host")) {
        mp::multiplayer_bind_engine_banner({});
        return;
    }
    auto& lobby = mp::multiplayer_lobby();
    const std::string plain = "<Host> [Engine: OpenAnnihilation v9.8.7]";
    const std::string developer = "<Host> [Engine: OpenAnnihilation v9.8.7 DEV MODE]";
    d.frame();
    expect(chat_lines(lobby, plain) == 1, "the battle room says the engine's line as it opens");
    const auto box_shows = [](const std::string& line) {
        const auto* output = mp::panel_control(mp::multiplayer_panel(), "OUTPUT");
        return output != nullptr && !output->items.empty() && output->items.back() == line;
    };
    lobby.game->gui_flags |= 1U;
    d.frame();
    expect(box_shows(plain), "the message box shows the engine's line");
    expect(chat_records(plain) == 1, "the engine's line goes out as a chat record");
    d.frame();
    d.frame();
    expect(
        chat_lines(lobby, plain) == 1 && chat_records(plain) == 1,
        "the engine's line is said once while it stays the same"
    );
    banner_developer_mode = true;
    d.frame();
    expect(
        chat_lines(lobby, developer) == 1 && chat_records(developer) == 1,
        "the engine's line is said again as Developer Mode turns on"
    );
    banner_developer_mode = false;
    d.frame();
    expect(
        chat_lines(lobby, plain) == 2 && chat_records(plain) == 2,
        "the engine's line is said again as Developer Mode turns off"
    );
    const std::string remoted = "<Host> [Engine: OpenAnnihilation v9.8.7 REMOTED]";
    banner_remote_controlled = true;
    d.frame();
    expect(
        chat_lines(lobby, remoted) == 1 && chat_records(remoted) == 1,
        "the battle room says the line of a game that may be remote-controlled"
    );
    lobby.game->gui_flags |= 1U;
    d.frame();
    expect(box_shows(remoted), "the message box shows remote control");
    banner_remote_controlled = false;
    d.frame();
    // A battle room entered again says it again, at the chat ring's head.
    if (host_battleroom(d, "Banner again", "Host")) {
        auto& again = mp::multiplayer_lobby();
        const uint16_t head = mp::lobby_chat_head(*again.game);
        d.frame();
        expect(
            static_cast<uint16_t>(mp::lobby_chat_head(*again.game)) ==
                    (head + 1U) % mp::kChatLines &&
                std::string_view{mp::lobby_chat_line(*again.game, head)} == plain,
            "a battle room entered again says the engine's line"
        );
    }
    mp::multiplayer_bind_engine_banner({});
}

/// The screen size the test binds as the one the game plays at.
mp::DisplayMode bound_screen_size{};

/// Returns the screen size the test binds.
mp::DisplayMode screen_size_bound(void*) {
    return bound_screen_size;
}

/// The local player's RES shows the size the game plays at each time the
/// battle room opens, so a size the settings chose between two rooms shows
/// in the second, and a click on RES0 only sounds.
void check_screen_size_shown(Driver& d) {
    bound_screen_size = {1920, 1080, 8};
    mp::multiplayer_bind_display_modes({nullptr, screen_size_bound});
    if (!host_battleroom(d, "Sizes", "Host")) {
        mp::multiplayer_bind_display_modes({});
        return;
    }
    d.frame();
    const auto& info = mp::local_info(mp::multiplayer_lobby());
    expect(
        info.screen_width == 1920 && info.screen_height == 1080 &&
            mp::panel_text(mp::multiplayer_panel(), "RES0") == "1920x1080",
        "RES0 shows the size the game plays at"
    );
    const auto* res = control("RES0");
    d.host.sounds.clear();
    if (res != nullptr)
        d.pointer_click(res->x + res->width / 2, res->y + res->height / 2);
    expect(
        res != nullptr && d.played("Multi") && info.screen_width == 1920 &&
            mp::panel_text(mp::multiplayer_panel(), "RES0") == "1920x1080",
        "a click on RES0 sounds and changes nothing"
    );
    bound_screen_size = {1280, 720, 8};
    if (host_battleroom(d, "Sizes again", "Host")) {
        d.frame();
        const auto& again = mp::local_info(mp::multiplayer_lobby());
        expect(
            again.screen_width == 1280 && again.screen_height == 720 &&
                mp::panel_text(mp::multiplayer_panel(), "RES0") == "1280x720",
            "a battle room opened again shows the size the settings chose since"
        );
    }
    mp::multiplayer_bind_display_modes({});
}

int starts = 0;

/// Counts the games the battle room starts.
void count_start(void*, mp::Lobby&) {
    ++starts;
}

/// The 30 Hz tick the lobby's clock gives while the test steps it.
uint32_t stepped_tick = 0;

/// Returns the tick the test has stepped the lobby's clock to.
uint32_t stepped_clock(void*) {
    return stepped_tick;
}

/// SLIDERS frames of a horizontal bar in the shared art: its track's start,
/// middle and end, its knob, and its back and forward arrows, each followed
/// by its held face.
constexpr std::size_t kTrackStartFrame = 10;
constexpr std::size_t kTrackFrame = 11;
constexpr std::size_t kTrackEndFrame = 12;
constexpr std::size_t kKnobFrame = 13;
constexpr std::size_t kBackArrowFrame = 16;
constexpr std::size_t kForwardArrowFrame = 18;

/// Returns the column a horizontal bar's knob is drawn from: 3 into the bar
/// from its position, and at least its width and 2 before the bar's last column.
int32_t knob_column(const mp::Control& bar) {
    return std::min(bar.scroll.knob + bar.x + 3, bar.x + bar.width - 1 - 10 - 2);
}

/// A quick key's underline on the 640x480 screen: its first and last columns and its row.
struct Underline {
    int32_t left{}, right{}, row{};
};

/// The underlines 3.1c draws on SELGAME with no game listed, read from its own screen.
constexpr Underline kGameListUnderlines[] = {
    {498, 505, 342}, // New
    {490, 497, 368}, // Update
    {463, 469, 449}, // Previous Menu
};
/// The underlines 3.1c draws in the host's battle room, read from its own
/// screen: Previous Menu has none, and only the first UNUSED row has one,
/// as the letters of the others are taken.
constexpr Underline kBattleRoomUnderlines[] = {
    {510, 516, 23},  // Metal
    {510, 514, 57},  // Energy
    {313, 319, 84},  // 640x480
    {39, 44, 102},   // UNUSED on the second row
    {510, 515, 91},  // Dead Commander
    {510, 514, 131}, // Location
    {535, 538, 171}, // Mapping Mode, its i
    {519, 524, 212}, // Line of Sight, its n
    {510, 515, 252}, // Cheat Codes
    {510, 517, 292}, // Watching
    {351, 358, 321}, // Select Map
    {517, 522, 373}, // Max Units, its a
    {514, 520, 411}, // Build Restrictions
};
/// The underlines 3.1c draws on RESTRICT2, read from its own screen.
constexpr Underline kRestrictUnderlines[] = {
    {509, 514, 217}, // Load List
    {508, 515, 269}, // Save List
    {506, 512, 321}, // Reset List
    {532, 539, 396}, // OK
    {518, 525, 438}, // Cancel
};

/// Tells whether each quick key's underline is drawn where 3.1c draws it, from end to end.
///
/// @param d the driver, its frame drawn
/// @param art the screen's art, whose palette the GUI palette's entry 2 is matched to
/// @param underlines the underlines
/// @return true when every one is there and no longer than it should be
bool shows_underlines(const Driver& d, const Art& art, std::span<const Underline> underlines) {
    const auto ink =
        static_cast<std::size_t>(oa::remap_palette(art.screen.gui_palette, art.palette)[2]) * 4U;
    const auto inked = [&](int32_t x, int32_t y) {
        const auto at =
            (static_cast<std::size_t>(y) * d.surface.width + static_cast<std::size_t>(x)) * 3U;
        return at + 2 < d.surface.rgb.size() && d.surface.rgb[at] == art.palette[ink] &&
               d.surface.rgb[at + 1] == art.palette[ink + 1] &&
               d.surface.rgb[at + 2] == art.palette[ink + 2];
    };
    bool all = true;
    for (const auto& line : underlines) {
        bool whole = !inked(line.left - 1, line.row) && !inked(line.right + 1, line.row);
        for (int32_t x = line.left; x <= line.right; ++x)
            whole = whole && inked(x, line.row);
        if (!whole)
            std::fprintf(
                stderr,
                "no underline at %d to %d, row %d\n",
                static_cast<int>(line.left),
                static_cast<int>(line.right),
                static_cast<int>(line.row)
            );
        all = all && whole;
    }
    return all;
}

/// Tells whether a unit's picture is the one drawn in PICLIST's column at a row's top.
///
/// The picture is stretched over the 33 columns from 41 on and 31 rows, one
/// texel in from its edges, so each pixel shows a texel at most one from its
/// place in the picture.
///
/// @param d the driver, its frame drawn
/// @param palette the screen's palette, which the picture's indices select from
/// @param picture the unit's picture
/// @param top the row's top on the screen
/// @param bottom the first row past PICLIST
/// @return true when every pixel does
bool shows_unit_picture(
    const Driver& d,
    const oa::PaletteBytes& palette,
    const oa::Image& picture,
    int32_t top,
    int32_t bottom
) {
    constexpr int32_t left = 41;
    constexpr int32_t columns = 33;
    constexpr int32_t rows = 31;
    const auto width = static_cast<int32_t>(picture.width);
    const auto height = static_cast<int32_t>(picture.height);
    if (width < 2 || height < 2 || picture.indices.empty())
        return false;
    for (int32_t row = 0; row < rows && top + row < bottom; ++row)
        for (int32_t column = 0; column < columns; ++column) {
            const auto* drawn = &d.surface.rgb
                                     [(static_cast<std::size_t>(top + row) * d.surface.width +
                                       static_cast<std::size_t>(left + column)) *
                                      3U];
            const int32_t u = 1 + column * (width - 2) / columns;
            const int32_t v = 1 + row * (height - 2) / rows;
            bool found = false;
            for (int32_t y = std::max(0, v - 1); y <= std::min(height - 1, v + 1) && !found; ++y)
                for (int32_t x = std::max(0, u - 1); x <= std::min(width - 1, u + 1) && !found; ++x)
                    found = std::memcmp(
                                drawn,
                                &palette
                                    [static_cast<std::size_t>(
                                         picture.indices[static_cast<std::size_t>(y * width + x)]
                                     ) *
                                     4U],
                                3
                            ) == 0;
            if (!found)
                return false;
        }
    return true;
}

/// Checks that each row RESTRICT2 shows belongs to one unit.
///
/// The name and cost DESCLIST holds for the row, the unit's own picture in
/// PICLIST's column and the count slider are all within the row's 32 pixels,
/// and the line that parts two rows runs through no text.
///
/// @param d the driver
/// @param art RESTRICT2's art
/// @param where the scroll position, for a failure
void check_restriction_rows(Driver& d, const Art& art, const char* where) {
    d.frame();
    const auto* modal = mp::multiplayer_modal();
    const auto& restrict = mp::multiplayer_restrict();
    const auto& lobby = mp::multiplayer_lobby();
    const auto* names = modal != nullptr ? mp::panel_control(*modal, "DESCLIST") : nullptr;
    const auto* pictures = modal != nullptr ? mp::panel_control(*modal, "PICLIST") : nullptr;
    const auto fail = [&](const char* what, int32_t slider) {
        std::fprintf(
            stderr, "%s, row %d of the screen: %s\n", where, static_cast<int>(slider), what
        );
        expect(false, "a row of RESTRICT2 belongs to one unit");
    };
    if (names == nullptr || pictures == nullptr || names->list_item_height != 32 ||
        pictures->list_item_height != 32 || names->list_first != restrict.first_visible ||
        pictures->list_first != restrict.first_visible) {
        fail("the lists show the units the sliders are bound to, 32 pixels each", 0);
        return;
    }
    for (int32_t slider = 0; slider < mp::kRestrictSliders; ++slider) {
        const int32_t row = restrict.first_visible + slider;
        const int32_t top = names->y + 2 + slider * 32;
        if (row >= restrict.count) {
            fail("no unit", slider);
            return;
        }
        const auto& entry = restrict.entries[row];
        const auto& unit = lobby.units[entry.unit];
        const std::string text = std::string(unit.name) + "\r" + unit.side + " ";
        if (static_cast<std::size_t>(row) >= names->items.size() ||
            names->items[static_cast<std::size_t>(row)].rfind(text, 0) != 0)
            fail("its text is another unit's", slider);
        const auto* bar = mp::panel_control(*modal, "SLIDER" + std::to_string(slider));
        if (bar == nullptr || bar->active == 0 || bar->y + bar->height / 2 < top ||
            bar->y + bar->height / 2 >= top + 32)
            fail("its slider is beside another unit", slider);
        try {
            const auto decoded = oa::decode_pcx(
                d.assets.read("unitpics/" + std::string(unit.unit_name) + ".pcx").bytes
            );
            if (!decoded.ok() || !shows_unit_picture(d, art.palette, *decoded.value, top, 440))
                fail("its picture is not the unit's", slider);
        } catch (const std::exception&) {
            fail("the unit has no picture", slider);
        }
        // Both lines of text are drawn between the row's top and the line below it.
        const auto differs = [&](int32_t from, int32_t to) {
            for (int32_t y = from; y < to; ++y)
                if (std::memcmp(
                        &d.surface.rgb[(static_cast<std::size_t>(y) * d.surface.width + 82U) * 3U],
                        &art.screen.background
                             .rgb[(static_cast<std::size_t>(y) * d.surface.width + 82U) * 3U],
                        200U * 3U
                    ) != 0)
                    return true;
            return false;
        };
        if (!differs(top, top + 13) || !differs(top + 15, top + 28))
            fail("its name or its cost is missing", slider);
        if (differs(top + 29, std::min(top + 32, 441)))
            fail("text runs over the line below it", slider);
    }
}

/// SLIDERS frames of a vertical bar in the shared art: its knob's first
/// frame and its up and down arrows.
constexpr std::size_t kVerticalKnobFrame = 3;
constexpr std::size_t kUpArrowFrame = 6;
constexpr std::size_t kDownArrowFrame = 8;

/// Returns the first row a list's scroll bar shows: (count - visible) * knob / (range - 1), truncated.
int32_t knob_first_row(int32_t count, int32_t visible, const mp::Control& bar) {
    if (bar.scroll.range < 2)
        return 0;
    return static_cast<int32_t>(
        static_cast<double>(count - visible) * bar.scroll.knob / (bar.scroll.range - 1)
    );
}

/// Returns the knob step a list's first row puts its bar at: first * range / last page's first row, truncated.
int32_t first_row_knob(const mp::Control& list, const mp::Control& bar) {
    if (list.list_last_first == 0)
        return 0;
    return static_cast<int32_t>(
        static_cast<double>(list.list_first) * bar.scroll.range / list.list_last_first
    );
}

constexpr uint32_t kKeyTab = 0x09;
constexpr uint32_t kKeyRight = 0x4000004F;
constexpr uint32_t kKeyLeft = 0x40000050;
constexpr uint32_t kKeyDown = 0x40000051;
constexpr uint32_t kKeyUp = 0x40000052;
constexpr uint32_t kKeyReturn = 0x0d;
constexpr uint32_t kKeySpace = 0x20;
constexpr uint16_t kKeyShift = 0x0001;
constexpr uint32_t kKeyEscape = 0x1b;
constexpr uint32_t kKeyHome = 0x4000004A;
constexpr uint32_t kKeyEnd = 0x4000004D;
constexpr uint32_t kKeyPageUp = 0x4000004B;
constexpr uint32_t kKeyPageDown = 0x4000004E;
constexpr uint32_t kKeyF6 = 0x4000003F;
constexpr uint32_t kKeyF7 = 0x40000040;
constexpr uint32_t kKeyN = 'n';
constexpr uint32_t kKeyY = 'y';
/// Either Shift key, as the platform reports it on a key.
constexpr uint16_t kShiftBits = 0x0003;

/// The focus action the game's own layout fires for a key.
const char* default_focus_action(uint32_t key, uint16_t modifiers) {
    const bool shift = (modifiers & kShiftBits) != 0;
    if (key == kKeyTab)
        return shift ? "ui.menu-focus-previous" : "ui.menu-focus-next";
    if (shift)
        return nullptr;
    if (key == kKeyLeft)
        return "ui.menu-focus-left";
    if (key == kKeyRight)
        return "ui.menu-focus-right";
    if (key == kKeyUp)
        return "ui.menu-list-up";
    if (key == kKeyDown)
        return "ui.menu-list-down";
    if (key == kKeyHome)
        return "ui.screen-home";
    if (key == kKeyEnd)
        return "ui.screen-end";
    if (key == kKeyPageUp)
        return "ui.screen-page-up";
    if (key == kKeyPageDown)
        return "ui.screen-page-down";
    return nullptr;
}

/// The focus action this key fires, an override ahead of the game's own.
std::string focus_action_name(const Host& host, uint32_t key, uint16_t modifiers) {
    const uint64_t id = (static_cast<uint64_t>(modifiers) << 32) | key;
    const auto over = host.focus_overrides.find(id);
    if (over != host.focus_overrides.end())
        return over->second;
    const char* name = default_focus_action(key, modifiers);
    return name != nullptr ? std::string(name) : std::string();
}

/// Whether Always show focus is a whole number above zero.
bool preference_shows_focus(const Host& host) {
    const auto found = host.strings.find("open-annihilation.access.always-show-focus");
    if (found == host.strings.end())
        return false;
    bool above_zero = false;
    for (const char digit : found->second) {
        if (digit < '0' || digit > '9')
            return false;
        if (digit != '0')
            above_zero = true;
    }
    return above_zero;
}

void note_screen_opened(Host& host) {
    host.chosen = false;
    host.ring_shown = preference_shows_focus(host);
    host.pointer_known = true;
    host.pointer_x = 0;
    host.pointer_y = 0;
}

void note_pointer_ring(Host& host, float x, float y) {
    const auto column = static_cast<int32_t>(x);
    const auto row = static_cast<int32_t>(y);
    if (!host.pointer_known) {
        host.pointer_known = true;
        host.pointer_x = column;
        host.pointer_y = row;
        return;
    }
    if (column == host.pointer_x && row == host.pointer_y)
        return;
    host.pointer_x = column;
    host.pointer_y = row;
    host.chosen = false;
    host.ring_shown = false;
}

void note_key_ring(Host& host, uint32_t key, uint16_t modifiers) {
    const std::string action =
        host.focus_asked ? host.focus_given : focus_action_name(host, key, modifiers);
    if (action == "ui.menu-focus-next" || action == "ui.menu-focus-previous" || key == kKeyF6) {
        host.chosen = true;
        host.ring_shown = true;
    } else if (key == kKeyReturn)
        host.ring_shown = false;
}

int bound_focus_action(
    void* host,
    const oa::app::ScreenInput* input,
    char* action,
    std::size_t capacity,
    int* ring_shown
) {
    auto* held = static_cast<Host*>(host);
    if (ring_shown != nullptr)
        *ring_shown = held != nullptr && held->ring_shown ? 1 : 0;
    if (held == nullptr || input == nullptr || input->kind != oa::app::ScreenInputKind::key_down)
        return 0;
    held->focus_asked = true;
    held->focus_given.clear();
    if (action == nullptr || capacity == 0)
        return 0;
    const std::string name = focus_action_name(*held, input->key, input->modifiers);
    if (name.empty() || name.size() + 1 > capacity)
        return 0;
    std::memcpy(action, name.data(), name.size() + 1);
    held->focus_given = name;
    return 1;
}

/// Binds one key to a focus action. An empty action fires none.
void bind_focus(Host& host, uint32_t key, uint16_t modifiers, const char* action) {
    const uint64_t id = (static_cast<uint64_t>(modifiers) << 32) | key;
    host.focus_overrides[id] = action != nullptr ? action : "";
}

// What the launch link heard during the launch checks.
struct LaunchRecord {
    int32_t app_mode = 0;
    std::vector<bool> leaves; // each leave, with the disconnect reason or not
};

LaunchRecord g_launch;

/// Checks, on the game list after a launch, the exit confirmation a
/// request to close the window opens, and the return to the main menu.
///
/// The confirmation opens over the screen at its next tick: CHOICE2, 'n',
/// Escape and Enter (CHOICE2 has the focus) close it; Ctrl+Y answers
/// nothing; 'y', as CHOICE1, leaves the game without the disconnect reason. PREVMENU returns to the main menu through
/// the frontend: application mode 1, then state 2 with the initialize signal
/// and one frontend pass.
///
/// @param d the driver, on SELGAME
void check_launch_exit(Driver& d) {
    g_launch = LaunchRecord{};
    mp::LaunchLink link{};
    link.launch_active = [](void*) { return true; };
    link.request_app_mode = [](void*, int32_t mode) { g_launch.app_mode = mode; };
    link.leave_game = [](void*, bool with_reason) { g_launch.leaves.push_back(with_reason); };
    mp::multiplayer_bind_launch_link(link);
    expect(mp::multiplayer_showing(), "a multiplayer screen shows");
    for (const uint32_t key : {0U, kKeyN, kKeyEscape, kKeyReturn}) {
        expect(mp::multiplayer_request_exit_confirm(), "the exit confirmation is asked for");
        expect(mp::multiplayer_modal_kind() == mp::ModalKind::none, "it waits for the next tick");
        d.frame();
        expect(
            mp::multiplayer_modal_kind() == mp::ModalKind::exit_confirm,
            "the tick opens YESORNO over the screen"
        );
        auto& panel = mp::multiplayer_panel();
        expect(
            mp::panel_text(panel, "TITLE") == "Surrender this battle and exit to the system?" &&
                mp::panel_text(panel, "CHOICE1") == "Yes" &&
                mp::panel_text(panel, "CHOICE2") == "No" &&
                panel.focus == mp::panel_find(panel, "CHOICE2"),
            "it asks to surrender and exit, No in focus"
        );
        d.host.sounds.clear();
        if (key == 0)
            expect(d.click("CHOICE2"), "CHOICE2 clicked");
        else
            d.key(key);
        expect(
            mp::multiplayer_modal_kind() == mp::ModalKind::none && d.played("Exit") &&
                g_launch.leaves.empty(),
            "No closes the confirmation"
        );
    }
    // During the wait for the host the confirmation takes the input: the
    // countdown gives way to it and the wait pauses beneath it.
    auto& connect = mp::multiplayer_connect();
    connect.host_waiting = true;
    connect.host_wait_next_poll_ms = 1000000000U;
    connect.host_wait_deadline_ms = 1000000000U;
    d.frame();
    expect(!mp::multiplayer_message().empty(), "the wait shows its countdown");
    expect(mp::multiplayer_request_exit_confirm(), "the confirmation is asked for during the wait");
    d.frame();
    expect(
        mp::multiplayer_modal_kind() == mp::ModalKind::exit_confirm &&
            mp::multiplayer_message().empty(),
        "the countdown gives way to the confirmation"
    );
    d.key(kKeyEscape);
    expect(
        mp::multiplayer_modal_kind() == mp::ModalKind::none && connect.host_waiting,
        "Escape reaches the confirmation, and the wait goes on"
    );
    connect.host_waiting = false;
    d.frame();
    d.host.requested.reset();
    expect(d.click("PREVMENU"), "PREVMENU clicked");
    expect(
        g_launch.app_mode == 1 && d.host.frontend_state == 2 && d.host.frontend_signal == 0 &&
            d.host.frontend_passes == 1 && !d.host.requested.has_value(),
        "PREVMENU after a launch returns to the main menu through a frontend pass in mode 1"
    );
    expect(mp::multiplayer_request_exit_confirm(), "the confirmation is asked for again");
    d.frame();
    const auto* yes = mp::panel_control(mp::multiplayer_panel(), "CHOICE1");
    const auto* no = mp::panel_control(mp::multiplayer_panel(), "CHOICE2");
    expect(
        yes != nullptr && no != nullptr && yes->quick_key == 'Y' && no->quick_key == 'N',
        "Yes and No take Y and N"
    );
    d.key(kKeyY, oa::app::kInputModifierCtrl);
    expect(
        mp::multiplayer_modal_kind() == mp::ModalKind::exit_confirm && g_launch.leaves.empty(),
        "Ctrl+Y answers nothing"
    );
    d.key(kKeyY);
    expect(
        g_launch.leaves == std::vector<bool>({false}) &&
            (mp::multiplayer_game().outcome_flags & mp::kOutcomeLeaving) != 0,
        "Yes leaves the game without the disconnect reason, the leaving bit raised"
    );
    d.go(0);
    expect(
        !mp::multiplayer_showing() && !mp::multiplayer_request_exit_confirm(),
        "no confirmation once the multiplayer screens are left"
    );
    mp::multiplayer_bind_launch_link(mp::LaunchLink{});
}

/// A map's minimap and its size in world pixels, as the installed game holds them.
struct Minimap {
    std::vector<uint8_t> pixels;
    int32_t width = 0;
    int32_t height = 0;
    int32_t world_width = 0;
    int32_t world_height = 0;
};

/// Reads a multiplayer map's minimap from the installed game.
///
/// @param assets the installed game's store
/// @param map the map's name
/// @return the minimap; empty when the map has none
Minimap read_minimap(oa::AssetStore& assets, const std::string& map) {
    struct File {
        oa::AssetStore* assets;
        std::string path;
    } file{&assets, "maps/" + map + ".tnt"};

    const oa::formats::tnt::MapFileReader reader{
        &file, [](void* context, uint32_t offset, void* out, uint32_t size) {
            auto& open = *static_cast<File*>(context);
            try {
                return open.assets->read_chunk(
                    open.path, offset, std::span(static_cast<uint8_t*>(out), size)
                );
            } catch (const std::exception&) {
                return false;
            }
        }
    };
    oa::formats::tnt::RadarPicture radar;
    int32_t width = 0;
    int32_t height = 0;
    Minimap minimap;
    if (!oa::formats::tnt::load_radar_picture(reader, radar, &width, &height))
        return minimap;
    minimap.pixels = std::move(radar.pixels);
    minimap.width = radar.width;
    minimap.height = radar.height;
    minimap.world_width = width * 16;
    minimap.world_height = height * 16;
    return minimap;
}

/// Tells whether a map's playable part (32 world pixels short on the right
/// and 128 at the bottom) is wider or taller than it is square.
bool letterboxed(const Minimap& map) {
    return map.world_width - 32 != map.world_height - 128;
}

/// Fills rows top..bottom-1 and columns left..right-1 of a target, short of
/// its last row and column, with texels stepped in 16.16 from (u0, v0) by
/// the span's length toward (u1, v1).
void stretch_model(
    std::vector<uint8_t>& target,
    int32_t target_width,
    int32_t target_height,
    const std::vector<uint8_t>& texels,
    int32_t texel_width,
    int32_t left,
    int32_t top,
    int32_t right,
    int32_t bottom,
    int32_t u0,
    int32_t v0,
    int32_t u1,
    int32_t v1
) {
    const int32_t columns = right - left;
    const int32_t rows = bottom - top;
    if (columns <= 0 || rows <= 0)
        return;
    const int32_t du = ((u1 - u0) << 16) / columns;
    const int32_t dv = ((v1 - v0) << 16) / rows;
    for (int32_t row = 0; row < rows; ++row) {
        const int32_t y = top + row;
        if (y < 0 || y > target_height - 2)
            continue;
        const int32_t v = (v0 << 16) + row * dv;
        for (int32_t column = 0; column < columns; ++column) {
            const int32_t x = left + column;
            if (x < 0 || x > target_width - 2)
                continue;
            const int32_t u = (u0 << 16) + column * du;
            target[static_cast<std::size_t>(y * target_width + x)] =
                texels[static_cast<std::size_t>((v >> 16) * texel_width + (u >> 16))];
        }
    }
}

/// Returns what a picture box shows of a map but its last column and row, as 3.1c draws it.
///
/// The map's playable part keeps its shape, its longer side filling the box
/// and centred on palette index 0; that picture is then stretched over the
/// box from one texel in.
///
/// @param map the map's minimap
/// @param width the box's width in pixels
/// @param height the box's height in rows
/// @return (width - 1) x (height - 1) palette indices; empty for a map without a minimap
std::vector<uint8_t> preview_model(const Minimap& map, int32_t width, int32_t height) {
    if (map.pixels.empty())
        return {};
    const int32_t playable_width = map.world_width - 32;
    const int32_t playable_height = map.world_height - 128;
    int32_t shown_width = width, shown_height = height;
    int32_t used_width = map.width, used_height = map.height;
    int32_t left = 0, top = 0;
    if (playable_width >= playable_height) {
        shown_height = playable_height * height / playable_width;
        used_height = map.height * playable_height / playable_width;
        top = (height - shown_height) / 2;
    } else {
        shown_width = playable_width * width / playable_height;
        used_width = map.width * playable_width / playable_height;
        left = (width - shown_width) / 2;
    }
    std::vector<uint8_t> fitted(static_cast<std::size_t>(width * height), 0);
    stretch_model(
        fitted,
        width,
        height,
        map.pixels,
        map.width,
        left,
        top,
        left + shown_width,
        top + shown_height,
        0,
        0,
        used_width - 1,
        used_height - 1
    );
    std::vector<uint8_t> face(static_cast<std::size_t>(width * height), 0);
    stretch_model(
        face, width, height, fitted, width, 0, 0, width - 1, height - 1, 1, 1, width - 1, height - 1
    );
    std::vector<uint8_t> shown;
    for (int32_t row = 0; row < height - 1; ++row)
        for (int32_t column = 0; column < width - 1; ++column)
            shown.push_back(face[static_cast<std::size_t>(row * width + column)]);
    return shown;
}

/// Tells whether a picture box shows a map's preview, its last column and row
/// showing the screen's art as it lies under the box.
///
/// @param d the driver whose screen is read
/// @param art the dialog's art, whose palette the preview is drawn in
/// @param map the map's minimap
/// @param box the picture box
/// @param x the box's left column on the screen
/// @param y the box's top row on the screen
/// @return true when every pixel matches
bool shows_preview(
    const Driver& d,
    const Art& art,
    const Minimap& map,
    const mp::Control& box,
    int32_t x,
    int32_t y
) {
    const auto face = preview_model(map, box.width, box.height);
    if (face.empty())
        return false;
    const auto& image = art.screen.background;
    const auto pixel = [&](int32_t column, int32_t row) {
        return &d.surface.rgb
                    [(static_cast<std::size_t>(y + row) * 640 +
                      static_cast<std::size_t>(x + column)) *
                     3];
    };
    const auto under = [&](int32_t column, int32_t row) {
        return &image.rgb
                    [(static_cast<std::size_t>(box.y + row) * image.width +
                      static_cast<std::size_t>(box.x + column)) *
                     3];
    };
    for (int32_t row = 0; row < box.height; ++row)
        for (int32_t column = 0; column < box.width; ++column) {
            const bool edge = row == box.height - 1 || column == box.width - 1;
            const uint8_t* expected =
                edge ? under(column, row)
                     : &art.palette
                            [face[static_cast<std::size_t>(row * (box.width - 1) + column)] * 4U];
            if (std::memcmp(pixel(column, row), expected, 3) != 0)
                return false;
        }
    return true;
}

/// Tells whether a picture box without a picture is filled with the GUI
/// palette's colour 7 as the dialog's palette matches it.
bool shows_blank_box(
    const Driver& d, const Art& art, const mp::Control& box, int32_t x, int32_t y
) {
    const auto blank = oa::remap_palette(art.screen.gui_palette, art.palette)[7];
    for (int32_t row = 0; row < box.height; ++row)
        for (int32_t column = 0; column < box.width; ++column)
            if (std::memcmp(
                    &d.surface.rgb
                         [(static_cast<std::size_t>(y + row) * 640 +
                           static_cast<std::size_t>(x + column)) *
                          3],
                    &art.palette[blank * 4U],
                    3
                ) != 0)
                return false;
    return true;
}

/// Returns a map's summary line as 3.1c writes it: the OTA's memory and player counts.
///
/// @param assets the installed game's store
/// @param map the map's name
/// @return "<memory>  Players: <player counts>"
std::string summary_size(oa::AssetStore& assets, const std::string& map) {
    const auto bytes = assets.read("maps/" + map + ".ota").bytes;
    const auto parsed = oa::formats::ota::parse(
        std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size())
    );
    if (!parsed.metadata.has_value())
        return {};
    return parsed.metadata->memory_requirement +
           "  Players: " + parsed.metadata->permitted_player_counts;
}

/// Returns the screen offset of a dialog with its own art: its art centred on the screen.
///
/// @param art the dialog's art
/// @param root the dialog's panel record
/// @return the offset's column and row
std::pair<int32_t, int32_t> dialog_offset(const Art& art, const mp::Control& root) {
    return {
        (640 - std::min<int32_t>(static_cast<int32_t>(art.screen.background.width), root.width)) /
            2,
        (480 - std::min<int32_t>(static_cast<int32_t>(art.screen.background.height), root.height)) /
            2
    };
}

/// Counts the 0x1b records the loopback holds, or those naming one player.
///
/// @param player_id the player named, or 0 for any
/// @param reason the reject reason, checked when player_id is not 0
/// @return the count
int32_t rejects_sent(uint32_t player_id = 0, uint8_t reason = 0) {
    const auto& wire = mp::multiplayer_loopback();
    int32_t count = 0;
    for (int32_t index = 0; index < wire.sent_count; ++index) {
        oa::netgame::RejectRecord record{};
        if (wire.sent[index][0] != static_cast<uint8_t>(oa::netgame::RecordType::reject) ||
            oa::netgame::decode_record(wire.sent[index], wire.sent_size[index], &record) !=
                oa::netgame::WireError::ok)
            continue;
        if (player_id == 0 || (record.player_id == player_id && record.reason == reason))
            ++count;
    }
    return count;
}

/// Counts the 0x1b records the loopback holds that name a player, whatever the reason.
///
/// @param player_id the player named
/// @return the count
int32_t rejects_naming(uint32_t player_id) {
    const auto& wire = mp::multiplayer_loopback();
    int32_t count = 0;
    for (int32_t index = 0; index < wire.sent_count; ++index) {
        oa::netgame::RejectRecord record{};
        if (wire.sent[index][0] == static_cast<uint8_t>(oa::netgame::RecordType::reject) &&
            oa::netgame::decode_record(wire.sent[index], wire.sent_size[index], &record) ==
                oa::netgame::WireError::ok &&
            record.player_id == player_id)
            ++count;
    }
    return count;
}

/// Queues a one-byte probe (0x06) from a player for the battle room's next pump.
///
/// @param player_id the probing player
void hear_from(uint32_t player_id) {
    mp::LobbyEvent event{};
    event.kind = mp::LobbyEventKind::record;
    event.player_id = player_id;
    event.size = 1;
    event.data[0] = static_cast<uint8_t>(oa::netgame::RecordType::probe);
    expect(mp::loopback_inject(mp::multiplayer_loopback(), event), "a probe is queued");
}

/// Tells whether two drawn screens are the same outside a rectangle.
///
/// @param one the first screen's pixels, 640x480
/// @param other the second screen's
/// @param x the rectangle's left column
/// @param y its top row
/// @param width its width
/// @param height its height
/// @return true when every pixel outside it is the same
bool same_round_box(
    const std::vector<uint8_t>& one,
    const std::vector<uint8_t>& other,
    int32_t x,
    int32_t y,
    int32_t width,
    int32_t height
) {
    if (one.size() != 640U * 480U * 3U || other.size() != one.size())
        return false;
    for (int32_t row = 0; row < 480; ++row)
        for (int32_t column = 0; column < 640; ++column) {
            if (row >= y && row < y + height && column >= x && column < x + width)
                continue;
            const auto at = (static_cast<std::size_t>(row) * 640 + column) * 3;
            if (!std::equal(&one[at], &one[at] + 3, &other[at]))
                return false;
        }
    return true;
}

/// Checks the battle room round the boxes that open over it.
///
/// The places are 3.1c's: Reject Join is centred on the screen and leaves the
/// room as it was, the question about leaving is centred right of the
/// battle's side strip, and TIMEOUT.GUI darkens the whole room and types its
/// line on black. The pointer is an hourglass over each and the arrow after.
///
/// @param d the driver
/// @return false when the battle room cannot be hosted
bool check_room_round_boxes(Driver& d) {
    constexpr uint32_t kGuest = 0x5432;
    mp::multiplayer_reset();
    if (!host_battleroom(d, "Boxes", "Host"))
        return false;
    std::vector<mp::ScreenPointer> pointers;
    mp::multiplayer_bind_pointer(&pointers, [](void* shown, mp::ScreenPointer pointer) {
        static_cast<std::vector<mp::ScreenPointer>*>(shown)->push_back(pointer);
    });
    const auto pointer_is = [&](mp::ScreenPointer pointer) {
        return !pointers.empty() && pointers.back() == pointer;
    };
    auto& lobby = mp::multiplayer_lobby();
    lobby.services.tick = stepped_clock;
    stepped_tick = 100000;
    lobby.next_stats_tick = stepped_tick + 1'000'000; // no periodic block
    expect(mp::lobby_add_player(lobby, kGuest, "Join"), "a guest joins");
    hear_from(kGuest);
    d.frame();

    // The row pressed takes the focus. Behind the question the light stays
    // where it was before the press, and it is on the row once that is
    // answered, as in 3.1c. The chat line, below, loses its cursor at once.
    const auto row = "PLAYER" + std::to_string(mp::slot_for_player_id(lobby, kGuest));
    const auto unlit = d.surface.rgb;
    expect(d.click(row.c_str()), "the guest's row clicked");
    d.frame();
    expect(
        same_round_box(d.surface.rgb, unlit, 0, 190, 640, 290),
        "the row pressed is not lit behind Reject Join"
    );
    d.key(kKeyN);
    hear_from(kGuest);
    d.frame();
    const auto room = d.surface.rgb;
    expect(room != unlit, "the row is lit once the question is answered");
    expect(d.click("COMMANDER"), "Dead Commander clicked");
    d.frame();
    const auto elsewhere = d.surface.rgb;
    expect(d.click(row.c_str()), "the guest's row clicked with the light on Dead Commander");
    d.frame();
    expect(
        same_round_box(d.surface.rgb, elsewhere, 120, 190, 400, 100),
        "behind Reject Join the light stays on Dead Commander"
    );
    d.key(kKeyN);
    hear_from(kGuest);
    for (int32_t press = 0; press < 2; ++press)
        expect(d.click("COMMANDER"), "Dead Commander clicked back");
    expect(d.click(row.c_str()), "the guest's row clicked");
    d.key(kKeyN);
    hear_from(kGuest);
    d.frame();
    expect(d.surface.rgb == room, "the room is as it was, the row lit");
    expect(d.click(row.c_str()), "the guest's row clicked again");
    d.frame();
    d.snapshot("battleroom-reject");
    expect(mp::multiplayer_modal_kind() == mp::ModalKind::confirm, "Reject Join opens");
    expect(
        same_round_box(d.surface.rgb, room, 120, 190, 400, 100),
        "the room stays whole and bright round Reject Join, centred on the screen"
    );
    expect(pointer_is(mp::ScreenPointer::hourglass), "Reject Join shows the hourglass");
    // Yes has the focus, and the light round it.
    {
        auto* question = mp::multiplayer_modal();
        const auto lit = d.surface.rgb;
        const auto focus = std::exchange(question->focus, mp::kNoControl);
        d.frame();
        expect(
            focus == mp::panel_find(*question, "CHOICE1") && lit != d.surface.rgb,
            "Yes is lit round its edge"
        );
        question->focus = focus;
    }
    d.pointer_click(392, 254);
    expect(
        mp::multiplayer_modal_kind() == mp::ModalKind::none &&
            mp::slot_for_player_id(lobby, kGuest) >= 0,
        "a press where 3.1c draws No answers it"
    );
    expect(pointer_is(mp::ScreenPointer::normal), "the arrow is back after Reject Join");

    expect(mp::multiplayer_request_exit_confirm(), "the window is asked to close");
    hear_from(kGuest);
    d.frame();
    d.frame();
    d.snapshot("battleroom-exit");
    expect(mp::multiplayer_modal_kind() == mp::ModalKind::exit_confirm, "the question opens");
    expect(
        same_round_box(d.surface.rgb, room, 184, 190, 400, 100),
        "the room stays whole and bright round the question about leaving"
    );
    d.key(kKeyN);
    expect(mp::multiplayer_modal_kind() == mp::ModalKind::none, "No closes it");

    // A guest silent past the timeout, first over the room and then over
    // Reject Join, whose rectangle alone it darkens.
    const Art art = load_art(d.assets);
    const auto darken = [&](
                            std::vector<uint8_t> pixels, int32_t x, int32_t y, int32_t w, int32_t h
                        ) {
        oa::ui::frontend_renderer::Surface dark = d.surface;
        dark.rgb = std::move(pixels);
        renderer::shade_panel_below(dark, x, y, w, h, art.palette, art.screen.shade_table.data());
        return dark.rgb;
    };
    expect(!art.screen.shade_table.empty(), "the shade table loads");
    pointers.clear();
    stepped_tick += 30 * 30 + 1;
    d.frame();
    d.frame();
    d.snapshot("battleroom-silent");
    const auto* dialog = mp::multiplayer_modal();
    expect(
        mp::multiplayer_modal_kind() == mp::ModalKind::timeout && dialog != nullptr,
        "the silent guest's box opens"
    );
    if (dialog == nullptr)
        return false;
    const auto& root = dialog->controls[0];
    expect(
        same_round_box(
            d.surface.rgb, darken(room, 0, 0, 640, 480), root.x, root.y, root.width, root.height
        ),
        "the room stays whole and goes dark round the silent guest's box"
    );
    expect(pointer_is(mp::ScreenPointer::hourglass), "the silent guest's box shows the hourglass");
    const auto* line = mp::panel_control(*dialog, "TALK");
    bool black = line != nullptr;
    // The cursor stands at the left end of the empty line.
    for (int32_t y = 0; black && y < line->height; ++y)
        for (int32_t x = 8; x < line->width; ++x)
            for (int32_t channel = 0; channel < 3; ++channel)
                black = black && d.surface.rgb
                                         [static_cast<std::size_t>(
                                              (root.y + line->y + y) * 640 + root.x + line->x + x
                                          ) * 3 +
                                          static_cast<std::size_t>(channel)] == 0;
    expect(black, "the line one types stands on black");
    hear_from(kGuest);
    d.frame();
    expect(
        mp::multiplayer_modal_kind() == mp::ModalKind::none &&
            pointer_is(mp::ScreenPointer::normal),
        "the box goes, and the arrow is back"
    );
    d.frame();
    expect(d.surface.rgb == room, "and the room is as it was");
    expect(d.click(row.c_str()), "the guest's row clicked before it falls silent");
    d.frame();
    const auto asked = d.surface.rgb;
    stepped_tick += 30 * 30 + 1;
    d.frame();
    d.frame();
    expect(
        mp::multiplayer_modal_kind() == mp::ModalKind::timeout &&
            same_round_box(
                d.surface.rgb,
                darken(asked, 120, 190, 400, 100),
                root.x,
                root.y,
                root.width,
                root.height
            ),
        "over Reject Join it darkens that box alone"
    );
    mp::multiplayer_bind_pointer(nullptr, nullptr);
    return true;
}

/// Returns the words of the game's own message box.
///
/// @return its lines in one, or nothing when no message box is in front
std::string box_text() {
    namespace dialogs = oa::ui::frontend_dialogs;
    std::string words;
    if (dialogs::dialog_kind() != dialogs::DialogKind::message_box)
        return words;
    for (const auto& gadget : dialogs::dialog_resources()->layout.gadgets)
        if (const auto* label = std::get_if<oa::ui::gui_layout::LabelFields>(&gadget.fields))
            words += label->text;
    return words;
}

/// Checks what the game list tells in the game's own message box: "Updating..."
/// after Update, and why the host turned a guest away. Then the letters the
/// name and password boxes take, as counted in 3.1c.
///
/// @param d the driver
/// @return false when the game list cannot be opened
bool check_game_list_boxes(Driver& d) {
    namespace dialogs = oa::ui::frontend_dialogs;
    dialogs::reset_dialogs();
    mp::multiplayer_reset();
    if (!host_battleroom(d, "Refusal", "Host"))
        return false;

    // Reason 1: the host turned the guest away. Reason 2: it left by itself.
    mp::local_player(mp::multiplayer_lobby()).reject_reason = 1;
    d.go(mp::kScreenGameList);
    expect(
        box_text() == "You were rejected from the game" && mp::multiplayer_message().empty(),
        "the game's own box tells a guest it was rejected"
    );
    dialogs::reset_dialogs();
    mp::local_player(mp::multiplayer_lobby()).reject_reason = 2;
    d.go(mp::kScreenGameList);
    expect(dialogs::dialog_count() == 0, "a guest who left is told nothing");

    static uint32_t held;
    held = 5000;
    const auto kept = mp::multiplayer_clock();
    mp::multiplayer_bind_clock({&held, [](void* now) { return *static_cast<uint32_t*>(now); }});
    std::vector<mp::ScreenPointer> pointers;
    mp::multiplayer_bind_pointer(&pointers, [](void* shown, mp::ScreenPointer pointer) {
        static_cast<std::vector<mp::ScreenPointer>*>(shown)->push_back(pointer);
    });
    // The list is drawn first, and its first search is under the box too.
    static int32_t searches;
    static bool covered;
    static mp::LobbyNet stock;
    auto& net = mp::multiplayer_lobby().net;
    const auto watch_searches = [&net] {
        searches = 0;
        covered = false;
        stock = net;
        net.enumerate = [](void* context, mp::SessionEntry* out, int32_t capacity) {
            ++searches;
            covered = dialogs::dialog_kind() == dialogs::DialogKind::message_box;
            held += 700;
            return stock.enumerate(context, out, capacity);
        };
    };
    d.searches_at_once = false;
    d.go(mp::kScreenGameList);
    d.searches_at_once = true;
    watch_searches();
    d.frame();
    d.snapshot("games-opening");
    expect(
        box_text() == "Updating..." && searches == 0 && d.drawn() && !pointers.empty() &&
            pointers.back() == mp::ScreenPointer::hourglass,
        "the game list opens with Updating... and the hourglass, before it searches"
    );
    held += 100;
    d.frame();
    d.frame();
    net = stock;
    expect(searches == 1 && covered, "the list searches once as it opens, under the box");
    expect(
        dialogs::dialog_count() == 0 && pointers.back() == mp::ScreenPointer::normal &&
            mp::multiplayer_panel().focus == mp::panel_find(mp::multiplayer_panel(), "GAMENAME"),
        "then the box goes, and the list has the focus"
    );
    expect(d.click("UPDATE"), "UPDATE clicked");
    d.frame();
    expect(
        box_text() == "Updating..." && !pointers.empty() &&
            pointers.back() == mp::ScreenPointer::hourglass,
        "Update shows Updating... and the hourglass"
    );
    const auto listed = control("GAMENAME")->items.size();
    mp::SessionEntry late{};
    late.instance_guid[0] = 0x77;
    std::snprintf(late.name, sizeof(late.name), "%-16.16s%-15.15s", "Late", "Seven Islands");
    late.max_players = 10;
    expect(mp::loopback_add_session(mp::multiplayer_loopback(), late), "a game answers late");
    held += 99;
    d.frame();
    expect(
        box_text() == "Updating..." && control("GAMENAME")->items.size() == listed,
        "the box is seen before the search begins"
    );
    // The search takes 700 ms here, and the box stands for all of it.
    watch_searches();
    held += 1;
    d.frame();
    d.frame();
    net = stock;
    expect(searches == 1 && covered, "Update searches once, under the box");
    expect(
        dialogs::dialog_count() == 0 && !pointers.empty() &&
            pointers.back() == mp::ScreenPointer::normal &&
            control("GAMENAME")->items.size() == listed + 1,
        "then the box goes, and the game that answered is listed"
    );
    expect(d.click("UPDATE"), "UPDATE clicked again");
    d.go(mp::kScreenProviders);
    expect(dialogs::dialog_count() == 0, "the box goes with the game list");
    mp::multiplayer_bind_pointer(nullptr, nullptr);
    mp::multiplayer_bind_clock(kept);

    const auto typed = [&d](const char* box, char letter) {
        auto& panel = mp::multiplayer_panel();
        mp::panel_set_text(panel, box, "");
        panel.focus = mp::panel_find(panel, box);
        mp::multiplayer_type(&d.ctx, std::string(20, letter).c_str());
        return mp::panel_text(panel, box).size();
    };
    d.go(mp::kScreenGameList);
    mp::panel_set_active(mp::multiplayer_panel(), "PASSWORD", true);
    expect(
        typed("NICKNAME", 'i') == 10 && typed("PASSWORD", 'i') == 10,
        "Your Name and the password take 10 letters on the game list"
    );
    d.go(mp::kScreenNewGame);
    expect(typed("PASSWORD", 'i') == 10, "a new game's password takes 10 letters");
    expect(
        typed("NICKNAME", 'i') == 16 && typed("NICKNAME", 'w') == 9,
        "Your Name on a new game takes 16 narrow letters, and 9 wide ones fill its box"
    );
    expect(typed("GAMENAME", 'i') == 16, "the game's name takes 16 letters");
    return true;
}

/// Checks TIMEOUT.GUI over the host's battle room, on a clock the test steps.
///
/// A remote player silent past the 30 s timeout opens TIMEOUT.GUI naming
/// it, over a dialog already open, which is back in front once a record
/// from the player closes TIMEOUT.GUI again. Still silent at the timeout
/// plus 120 s, the player is rejected once with reason 6 and its slot
/// opens; REJECT does the same at once. The question to reject a player
/// takes N as No and Y or Return as Yes. Escape and Ctrl+Y leave it open.
/// The letter that answers it never reaches the chat line underneath.
/// This machine's computer player is never named or rejected.
///
/// @param d the driver
/// @return false when the battle room cannot be hosted
bool check_player_timeout(Driver& d) {
    constexpr uint32_t kTimeoutTicks = 30 * 30;
    constexpr uint32_t kDropTicks = (30 + 120) * 30;
    constexpr uint32_t kSilent = 0x2345;
    constexpr uint32_t kLate = 0x3456;
    constexpr uint32_t kAsked = 0x4567;
    mp::multiplayer_reset();
    if (!host_battleroom(d, "Silence", "Host"))
        return false;
    auto& lobby = mp::multiplayer_lobby();
    auto& wire = mp::multiplayer_loopback();
    lobby.services.tick = stepped_clock;
    stepped_tick = 100000;
    lobby.next_stats_tick = stepped_tick + 1'000'000; // no periodic block
    expect(lobby.game->player_timeout_seconds == 30, "the battle room's player timeout is 30 s");

    // A computer player of this machine, seated as its arrival is applied.
    mp::lobby_add_computer(lobby, 1);
    d.frame();
    const auto computer_id = mp::slot_player(lobby, 1).player_id;
    const auto computer_seated = [&] {
        const auto slot = mp::slot_for_player_id(lobby, computer_id);
        return slot >= 0 && mp::slot_player(lobby, slot).status == mp::kSlotComputer;
    };
    expect(computer_seated(), "a computer player is seated");
    // Its setup block reports the machine's memory, as the local player's
    // does, so other machines do not mark it short of the map's memory.
    {
        const auto* computer_info = mp::player_info(lobby, mp::slot_player(lobby, 1));
        expect(
            computer_info != nullptr && mp::local_info(lobby).memory_mb != 0 &&
                computer_info->memory_mb == mp::local_info(lobby).memory_mb,
            "a computer player's block reports the local player's memory"
        );
    }

    expect(mp::lobby_add_player(lobby, kSilent, "Silent"), "a remote player joins");
    auto heard = stepped_tick;
    stepped_tick = heard + kTimeoutTicks;
    d.frame();
    expect(mp::multiplayer_modal_kind() == mp::ModalKind::none, "30 s of silence opens nothing");
    stepped_tick = heard + kTimeoutTicks + 1;
    d.frame();
    auto* dialog = mp::multiplayer_modal();
    expect(
        mp::multiplayer_modal_kind() == mp::ModalKind::timeout && dialog != nullptr &&
            mp::panel_text(*dialog, "NAME") == "Silent",
        "past 30 s TIMEOUT.GUI opens naming the silent player"
    );
    d.frame();
    expect(
        dialog != nullptr &&
            mp::panel_text(*dialog, "TIMETEXT") == "will be rejected in 120 seconds",
        "its countdown runs to the timeout plus 120 s"
    );
    expect(d.drawn(), "TIMEOUT.GUI drawn");
    d.snapshot("battleroom-timeout");
    // The countdown is the game's own text in the language shown, the
    // seconds where its %d stands.
    mp::multiplayer_bind_translation({nullptr, [](void*, std::string_view text) {
                                          return std::string(
                                              text == "will be rejected in %d seconds"
                                                  ? "wirn in %d Sekunden ausgeschlossen"
                                                  : text
                                          );
                                      }});
    d.frame();
    expect(
        dialog != nullptr &&
            mp::panel_text(*dialog, "TIMETEXT") == "wirn in 120 Sekunden ausgeschlossen",
        "the countdown follows the language shown"
    );
    mp::multiplayer_bind_translation({});
    hear_from(kSilent);
    d.frame();
    expect(
        mp::multiplayer_modal_kind() == mp::ModalKind::none,
        "a record from the player closes TIMEOUT.GUI"
    );

    // Over another dialog, which is back once TIMEOUT.GUI closes.
    const auto row = std::to_string(mp::slot_for_player_id(lobby, kSilent));
    expect(d.click(("PLAYER" + row).c_str()), "the host clicks the remote player");
    expect(mp::multiplayer_modal_kind() == mp::ModalKind::confirm, "YESORNO asks to reject it");
    heard = stepped_tick;
    stepped_tick = heard + kTimeoutTicks + 1;
    d.frame();
    expect(
        mp::multiplayer_modal_kind() == mp::ModalKind::timeout, "TIMEOUT.GUI opens over YESORNO"
    );
    hear_from(kSilent);
    d.frame();
    dialog = mp::multiplayer_modal();
    expect(
        mp::multiplayer_modal_kind() == mp::ModalKind::confirm && dialog != nullptr &&
            mp::panel_text(*dialog, "TITLE") == "Reject Silent?",
        "YESORNO is back once the player is heard from"
    );
    const auto rejects_before = rejects_sent();
    d.key(kKeyN);
    expect(
        mp::multiplayer_modal_kind() == mp::ModalKind::none, "'n' answers No and closes YESORNO"
    );
    auto& room_panel = mp::multiplayer_panel();
    // The 'n' the key types after it reaches nothing; the next key's
    // character reaches the chat line MESSAGE from the row pressed last.
    expect(
        room_panel.focus == mp::panel_find(room_panel, "PLAYER" + row),
        "the row pressed last has the focus again"
    );
    d.text("n");
    expect(mp::panel_text(room_panel, "MESSAGE").empty(), "the answer's 'n' is not typed");
    d.key(kKeyN);
    d.text("n");
    expect(mp::panel_text(room_panel, "MESSAGE") == "n", "the next 'n' is typed");
    mp::panel_set_text(room_panel, "MESSAGE", "");
    expect(d.click(("PLAYER" + row).c_str()), "the host clicks the remote player again");
    d.key(kKeyY, oa::app::kInputModifierCtrl);
    expect(
        mp::multiplayer_modal_kind() == mp::ModalKind::confirm && rejects_sent() == rejects_before,
        "Ctrl+Y answers nothing"
    );
    d.key(kKeyEscape);
    for (char letter = 'a'; letter <= 'z'; ++letter)
        if (letter != 'y' && letter != 'n')
            d.key(static_cast<uint32_t>(letter));
    expect(
        mp::multiplayer_modal_kind() == mp::ModalKind::confirm && rejects_sent() == rejects_before,
        "Escape and letters other than Y and N leave Reject Join open"
    );
    d.key(kKeyN);

    // Silent until the timeout plus 120 s: rejected once, with reason 6.
    heard = stepped_tick;
    stepped_tick = heard + kTimeoutTicks + 1;
    d.frame();
    expect(mp::multiplayer_modal_kind() == mp::ModalKind::timeout, "TIMEOUT.GUI opens again");
    wire.sent_count = 0;
    stepped_tick = heard + kDropTicks - 1;
    d.frame();
    dialog = mp::multiplayer_modal();
    expect(
        mp::multiplayer_modal_kind() == mp::ModalKind::timeout && dialog != nullptr &&
            mp::panel_text(*dialog, "TIMETEXT") == "will be rejected in 1 seconds" &&
            rejects_sent() == 0,
        "a second short of the timeout plus 120 s, no one is rejected"
    );
    stepped_tick = heard + kDropTicks;
    d.frame();
    expect(
        rejects_sent() == 1 && rejects_sent(kSilent, 6) == 1,
        "at the timeout plus 120 s one 0x1b {id, 6} goes out"
    );
    expect(
        mp::slot_for_player_id(lobby, kSilent) < 0 &&
            mp::multiplayer_modal_kind() == mp::ModalKind::none,
        "the silent player's slot opens and TIMEOUT.GUI closes"
    );
    stepped_tick += kDropTicks;
    d.frame();
    d.frame();
    expect(rejects_sent() == 1, "nothing more is sent");

    // REJECT drops the player at once.
    expect(mp::lobby_add_player(lobby, kLate, "Late"), "another remote player joins");
    heard = stepped_tick;
    stepped_tick = heard + kTimeoutTicks + 1;
    d.frame();
    dialog = mp::multiplayer_modal();
    expect(
        mp::multiplayer_modal_kind() == mp::ModalKind::timeout && dialog != nullptr &&
            mp::panel_text(*dialog, "NAME") == "Late",
        "TIMEOUT.GUI names the new silent player"
    );
    wire.sent_count = 0;
    d.key(kKeyEscape);
    expect(mp::multiplayer_modal_kind() == mp::ModalKind::timeout, "Escape leaves TIMEOUT open");
    for (char letter = 'a'; letter <= 'z'; ++letter) {
        d.key(static_cast<uint32_t>(letter));
        d.text(std::string(1, letter).c_str());
    }
    expect(
        dialog != nullptr && !mp::panel_text(*dialog, "TALK").empty() && rejects_sent() == 0,
        "letters in TALK do not reject a player"
    );
    d.key(kKeyReturn);
    expect(
        dialog != nullptr && mp::panel_text(*dialog, "TALK").empty() && rejects_sent() == 0,
        "Return sends the line and leaves TIMEOUT open"
    );
    d.key(kKeyTab);
    d.key('r');
    expect(mp::multiplayer_modal_kind() == mp::ModalKind::none, "Tab then R rejects at once");
    if (mp::multiplayer_modal_kind() == mp::ModalKind::timeout)
        expect(d.click("REJECT"), "REJECT clicked");
    expect(
        rejects_sent() == 1 && rejects_sent(kLate, 6) == 1 &&
            mp::slot_for_player_id(lobby, kLate) < 0 &&
            mp::multiplayer_modal_kind() == mp::ModalKind::none,
        "REJECT sends 0x1b {id, 6} at once, opens the slot and closes the dialog"
    );
    d.frame();
    expect(rejects_sent() == 1, "and sends nothing more");

    // 'y' answers the question to reject a player Yes, as CHOICE1 does.
    expect(mp::lobby_add_player(lobby, kAsked, "Asked"), "a third remote player joins");
    hear_from(kAsked);
    d.frame();
    const auto asked_row = std::to_string(mp::slot_for_player_id(lobby, kAsked));
    expect(d.click(("PLAYER" + asked_row).c_str()), "the host clicks the third player");
    expect(mp::multiplayer_modal_kind() == mp::ModalKind::confirm, "YESORNO asks to reject it");
    wire.sent_count = 0;
    d.key(kKeyY);
    expect(
        rejects_sent() == 1 && rejects_sent(kAsked, 1) == 1 &&
            mp::multiplayer_modal_kind() == mp::ModalKind::none,
        "'y' rejects the player with reason 1 and closes YESORNO"
    );
    d.text("Y");
    expect(mp::panel_text(room_panel, "MESSAGE").empty(), "the answer's 'Y' is not typed");

    expect(mp::lobby_add_player(lobby, kAsked, "Asked"), "the third player rejoins");
    hear_from(kAsked);
    d.frame();
    expect(d.click(("PLAYER" + asked_row).c_str()), "the host asks again");
    wire.sent_count = 0;
    d.key(kKeyReturn);
    expect(
        rejects_sent() == 1 && rejects_sent(kAsked, 1) == 1 &&
            mp::multiplayer_modal_kind() == mp::ModalKind::none,
        "the first Return says Yes to Reject Join"
    );

    // This machine's computer player, never heard from, stays.
    stepped_tick += 10 * kDropTicks;
    d.frame();
    d.frame();
    expect(
        computer_seated() && rejects_naming(computer_id) == 0 &&
            mp::multiplayer_modal_kind() == mp::ModalKind::none,
        "this machine's computer player is never named or rejected"
    );
    return true;
}

/// One installed pack map the battle room lists beside the base maps.
struct PackProbe {
    static constexpr const char* kName = "isle_of_ashes@archipelago";
    oa::AssetStore* assets = nullptr;
    std::filesystem::path folder;
    bool mount = false;
    bool refuse = false;
    const char* reason = "too many features";
    const char* index_title = nullptr;
    int prepares = 0;
    int releases = 0;

    mp::LobbyMapSource source() { return {this, count, at, prepare, release}; }

    static int32_t count(void*) { return 1; }

    static bool at(void* context, int32_t index, mp::LobbyPackMap* out) {
        if (index != 0 || out == nullptr)
            return false;
        const auto* self = static_cast<const PackProbe*>(context);
        *out = {kName, "A ring of cinders", "16x16", 16, self->index_title};
        return true;
    }

    static bool prepare(void* context, const char* name, char* reason, std::size_t capacity) {
        auto* self = static_cast<PackProbe*>(context);
        ++self->prepares;
        if (name == nullptr || std::strcmp(name, kName) != 0)
            return false;
        if (self->refuse) {
            if (reason != nullptr && capacity > 0) {
                const auto count = std::min(std::strlen(self->reason), capacity - 1);
                std::memcpy(reason, self->reason, count);
                reason[count] = '\0';
            }
            return false;
        }
        if (!self->mount || self->assets == nullptr)
            return true;
        if (self->assets->pack_layer_mounted())
            return true;
        oa::PackLayerSpec spec;
        spec.kind = oa::PackLayerKind::folder;
        spec.location = self->folder;
        spec.label = "archipelago";
        spec.files.push_back({"maps/isle_of_ashes@archipelago.ota", "maps/isle_of_ashes.ota"});
        spec.files.push_back({"maps/isle_of_ashes@archipelago.tnt", "maps/isle_of_ashes.tnt"});
        std::string error;
        if (!self->assets->mount_pack_layer(std::move(spec), &error)) {
            std::fprintf(stderr, "pack layer: %s\n", error.c_str());
            return false;
        }
        return true;
    }

    static void release(void* context) {
        auto* self = static_cast<PackProbe*>(context);
        ++self->releases;
        if (self->assets != nullptr && self->assets->pack_layer_mounted())
            (void)self->assets->unmount_pack_layer();
    }
};

/// Writes the pack map's files into a folder the test mounts.
bool write_pack_folder(const std::filesystem::path& folder) {
    std::error_code error;
    if (!std::filesystem::create_directories(folder / "maps", error))
        return false;
    const char* ota = "[GlobalHeader]\n"
                      "{\n"
                      "missionname=Isle of Ashes;\n"
                      "missiondescription=A ring of cinders;\n"
                      "[Schema 0]\n"
                      "    {\n"
                      "    Type=Network 1;\n"
                      "    [specials]\n"
                      "        {\n"
                      "        [special0]\n"
                      "            {\n"
                      "            specialwhat=StartPos1;\n"
                      "            }\n"
                      "        [special1]\n"
                      "            {\n"
                      "            specialwhat=StartPos2;\n"
                      "            }\n"
                      "        }\n"
                      "    }\n"
                      "}\n";
    {
        std::ofstream out(folder / "maps" / "isle_of_ashes.ota", std::ios::binary);
        out << ota;
        if (!out)
            return false;
    }
    std::vector<uint8_t> terrain(0x44, 0);
    const auto put = [&](std::size_t offset, uint32_t value) {
        terrain[offset] = static_cast<uint8_t>(value);
        terrain[offset + 1] = static_cast<uint8_t>(value >> 8);
        terrain[offset + 2] = static_cast<uint8_t>(value >> 16);
        terrain[offset + 3] = static_cast<uint8_t>(value >> 24);
    };
    put(0, 0x2000);
    put(4, 1);
    put(8, 1);
    put(0x10, 0x40);
    terrain[0x40] = 0x11;
    terrain[0x41] = 0x22;
    terrain[0x42] = 0x33;
    terrain[0x43] = 0x44;
    std::ofstream out(folder / "maps" / "isle_of_ashes.tnt", std::ios::binary);
    out.write(
        reinterpret_cast<const char*>(terrain.data()), static_cast<std::streamsize>(terrain.size())
    );
    return static_cast<bool>(out);
}

/// The name a map row chooses: its key when the list has one per row, else its text.
const std::string& map_row_key(const mp::Control& list, std::size_t row) {
    if (list.item_keys.size() == list.items.size())
        return list.item_keys[row];
    return list.items[row];
}

/// The words a map list shows, and choosing a row by those words or by its name.
void check_map_list_words() {
    const mp::MapListFact rows[] = {
        {"comet@sample-comet", "Comet Catcher", {}, "Maps from the developer", true},
        {"Comet Catcher", {}, {}, {}, false},
        {"ponds@sample-ponds", "A Plethora of Ponds", {}, "Sample Ponds", true},
        {"ashes@archipelago", {}, "Isle of Ashes", "Archipelago Pack", true},
        {"bare@archipelago", {}, {}, "Archipelago Pack", true},
        {"ridge@sample", "Ridge Pond", {}, "Ridge Pack", true, "for ridge"},
    };
    const std::vector<std::string> texts = mp::map_list_texts(rows);
    const std::vector<std::string> keys{
        "comet@sample-comet",
        "Comet Catcher",
        "ponds@sample-ponds",
        "ashes@archipelago",
        "bare@archipelago",
        "ridge@sample",
    };
    expect(texts.size() == keys.size(), "every row has words");
    if (texts.size() != keys.size())
        return;
    expect(texts[0] == "Comet Catcher (Maps from the developer)", "a shared title names the pack");
    expect(texts[1] == "Comet Catcher", "a base map keeps its file name");
    expect(texts[2] == "A Plethora of Ponds", "a pack map shows its index title");
    expect(texts[3] == "Isle of Ashes", "a pack map with no index name shows the map file's title");
    expect(texts[4] == "bare", "a pack map with no title shows its own name");
    expect(texts[5] == "Ridge Pond  for ridge", "a greyed row shows why");
    for (std::size_t index = 0; index < texts.size(); ++index) {
        if (!rows[index].pack)
            continue;
        expect(
            texts[index].find('@') == std::string::npos,
            ("a pack map's shown name has no '@': " + texts[index]).c_str()
        );
    }
    const int32_t by_words = mp::map_list_row(texts, keys, texts[0]);
    const int32_t by_name = mp::map_list_row(texts, keys, keys[0]);
    expect(
        by_words == 0 && by_name == 0,
        "the marked words and the pack map's name choose the same map"
    );
    expect(mp::map_list_row(texts, keys, "Comet Catcher") == 1, "the base map's words choose it");
    expect(mp::map_list_row(texts, keys, "") == -1, "an empty choice matches nothing");
    expect(mp::map_list_row(texts, keys, "Missing") == -1, "an unknown choice matches nothing");

    // A greyed row names an expansion or a game in the language shown; a
    // mod's name, which the catalogue does not hold, stays as it is.
    oa::data::languages::InterfaceText catalogue;
    expect(
        catalogue.add(
            "[needs {name}]\n{\nde=braucht {name};\n}\n"
            "[for {name}]\n{\nde=für {name};\n}\n"
            "[Units from the developer]\n{\nde=Einheiten des Entwicklers;\n}\n"
        ),
        "the catalogue reads"
    );
    const oa::data::languages::Language* german = oa::data::languages::find_by_tag("de");
    expect(german != nullptr, "German is known");
    if (german == nullptr)
        return;
    oa::data::languages::set_interface_language(&catalogue, *german);
    const mp::MapListFact greyed[] = {
        {"moon@sample", "Moon Pond", {}, "Moon Pack", true, "needs Units from the developer"},
        {"ridge@sample", "Ridge Pond", {}, "Ridge Pack", true, "for ridge"},
    };
    const std::vector<std::string> german_texts = mp::map_list_texts(greyed);
    oa::data::languages::set_interface_language(nullptr, oa::data::languages::english());
    expect(german_texts.size() == 2, "every greyed row has words");
    if (german_texts.size() != 2)
        return;
    expect(
        german_texts[0] == "Moon Pond  braucht Einheiten des Entwicklers",
        ("an expansion's name is translated: " + german_texts[0]).c_str()
    );
    expect(
        german_texts[1] == "Ridge Pond  für ridge",
        ("a mod's name stays as it is: " + german_texts[1]).c_str()
    );
}

/// The keys `map_list_order` puts first.
std::vector<std::string> ordered_keys(const mp::MapListFact* rows, std::size_t count) {
    const std::vector<std::size_t> order = mp::map_list_order({rows, count});
    std::vector<std::string> keys;
    keys.reserve(order.size());
    for (const std::size_t index : order)
        keys.emplace_back(rows[index].key);
    return keys;
}

/// Base maps, a pack map and a downloadable map are one name order. A greyed
/// map keeps its place. Case, punctuation and equal names follow the game's
/// own map list.
void check_map_list_order() {
    const mp::MapListFact mixed[] = {
        {"Yerrot Mountains", {}, {}, {}, false},
        {"Wretched Ridges", {}, {}, {}, false},
        {"abysmal_lake@downloads", "Abysmal Lake", {}, "Downloads", true},
        {"ancient_issaquah@downloads", "Ancient Issaquah", {}, "Downloads", true, "doesn't fit"},
    };
    expect(
        ordered_keys(mixed, 4) ==
            std::vector<std::string>{
                "abysmal_lake@downloads",
                "ancient_issaquah@downloads",
                "Wretched Ridges",
                "Yerrot Mountains",
            },
        "base, pack and downloadable maps are one shown-name order"
    );
    const mp::MapListFact grey_first[] = {
        {"grey@id", "B", {}, "Only", true, "doesn't fit"},
        {"B ", {}, {}, {}, false},
    };
    expect(
        ordered_keys(grey_first, 2) == std::vector<std::string>{"grey@id", "B "},
        "a grey reason does not move the row"
    );
    const mp::MapListFact letters[] = {
        {"z", {}, {}, {}, false},
        {"Alpha", {}, {}, {}, false},
        {"alpha", {}, {}, {}, false},
        {"B", {}, {}, {}, false},
    };
    expect(
        ordered_keys(letters, 4) == std::vector<std::string>{"Alpha", "alpha", "B", "z"},
        "letters fold and equal folds keep their order"
    );
    const mp::MapListFact marks[] = {
        {"Coast_To", {}, {}, {}, false},
        {"Coast-To", {}, {}, {}, false},
        {"Coast To Coast", {}, {}, {}, false},
    };
    expect(
        ordered_keys(marks, 3) ==
            std::vector<std::string>{"Coast To Coast", "Coast-To", "Coast_To"},
        "punctuation keeps its byte"
    );
    const mp::MapListFact same[] = {
        {"b@one", "Alpha", {}, "Same", true},
        {"a@two", "Alpha", {}, "Same", true},
    };
    expect(
        ordered_keys(same, 2) == std::vector<std::string>{"b@one", "a@two"},
        "equal shown names keep the order they were gathered in"
    );
    const mp::MapListFact split[] = {
        {"z", {}, {}, {}, false},
        {"B", {}, {}, {}, false},
        {"\\folder", {}, {}, {}, false},
        {"d", {}, {}, {}, false},
        {"A", {}, {}, {}, false},
    };
    expect(
        ordered_keys(split, 5) == std::vector<std::string>{"\\folder", "B", "z", "A", "d"},
        "a name that starts with a backslash splits the list as the game's own list does"
    );
    bool caught = false;
    try {
        std::vector<mp::MapListFact> too_many(3001, mp::MapListFact{"x", {}, {}, {}, false});
        (void)mp::map_list_order(too_many);
    } catch (const std::invalid_argument&) {
        caught = true;
    }
    expect(caught, "a list past the sorting limit is refused");
}

/// Clicks a map row, scrolling it onto the page first.
void click_map_row(Driver& d, mp::Control& names, int32_t row, int32_t ox, int32_t oy) {
    const int32_t visible =
        names.list_item_height > 0 ? std::max(names.height / names.list_item_height, 1) : 1;
    if (row < names.list_first || row >= names.list_first + visible)
        names.list_first = static_cast<int16_t>(std::max(row, int32_t{0}));
    d.pointer_click(
        ox + names.x + 20,
        oy + names.y + 2 + (row - names.list_first) * names.list_item_height +
            names.list_item_height / 2
    );
}

/// Base maps supplied by the bound source, and no scan of the installed maps.
///
/// One of them is an installed map, so the battle room can select it. Its
/// description is not the one in its map file.
struct BoundBaseMaps {
    static constexpr const char* kReal = "Coast To Coast";
    static constexpr const char* kRidge = "ridge";
    static constexpr const char* kDescription = "Bound by the one start scan.";

    static int32_t count(void*) { return 1; }

    static bool at(void*, int32_t index, mp::LobbyPackMap* out) {
        if (index != 0 || out == nullptr)
            return false;
        *out = {PackProbe::kName, "A ring of cinders", "16x16", 16};
        return true;
    }

    static bool prepare(void*, const char*, char*, std::size_t) { return true; }

    static void release(void*) {}

    static int32_t base_count(void*) { return 2; }

    static bool base_at(void*, int32_t index, mp::LobbyPackMap* out) {
        if (out == nullptr)
            return false;
        if (index == 0) {
            *out = {kReal, kDescription, "12 x 12", 16};
            return true;
        }
        if (index == 1) {
            *out = {kRidge, "A high ridge", "20 x 20", 24};
            return true;
        }
        return false;
    }

    mp::LobbyMapSource source() {
        mp::LobbyMapSource bound{};
        bound.context = this;
        bound.count = count;
        bound.at = at;
        bound.prepare = prepare;
        bound.release = release;
        bound.base_count = base_count;
        bound.base_at = base_at;
        return bound;
    }
};

/// Select Map lies over the battle room as the room was drawn before it
/// opened, its rows, words and buttons in sight, darkened. The colours are those
/// 3.1c's battle room has in its own picture, and what each is there with
/// Select Map open.
void check_room_behind_select_map(Driver& d) {
    struct Guard {
        ~Guard() { mp::multiplayer_bind_map_source({}); }
    } guard;

    BoundBaseMaps bound;
    mp::multiplayer_bind_map_source(bound.source());
    mp::multiplayer_reset();
    if (!host_battleroom(d, "Ridge", "Host"))
        return;
    d.frame();
    const auto room = d.surface;
    expect(d.click("MAP"), "MAP opens Select Map over the room");
    auto* modal = mp::multiplayer_modal();
    expect(modal != nullptr, "Select Map is in front");
    if (modal == nullptr)
        return;
    d.frame();
    const Art map_art =
        load_art(d.assets, "guis/selmap.gui", "bitmaps/dselectmap2.pcx", "anims/skirmish.gaf");
    const auto& root = modal->controls[0];
    const auto [left, top] = dialog_offset(map_art, root);

    struct Darkened {
        std::array<uint8_t, 3> room;
        std::array<uint8_t, 3> behind;
    };

    constexpr std::array<Darkened, 12> colours{{
        {{35, 31, 19}, {15, 15, 15}},
        {{43, 43, 43}, {23, 19, 15}},
        {{23, 19, 15}, {11, 11, 7}},
        {{155, 155, 155}, {91, 91, 91}},
        {{59, 59, 59}, {31, 31, 31}},
        {{7, 15, 0}, {0, 0, 0}},
        {{0, 19, 11}, {0, 19, 11}},
        {{15, 15, 15}, {11, 11, 7}},
        {{75, 75, 75}, {43, 43, 43}},
        {{91, 91, 91}, {43, 43, 43}},
        {{31, 31, 31}, {15, 15, 15}},
        {{107, 107, 107}, {59, 59, 59}},
    }};
    std::array<std::size_t, colours.size()> met{};
    std::size_t outside = 0;
    std::size_t alike = 0;
    for (int32_t y = 0; y < static_cast<int32_t>(room.height); ++y)
        for (int32_t x = 0; x < static_cast<int32_t>(room.width); ++x) {
            if (x >= left && x < left + root.width && y >= top && y < top + root.height)
                continue;
            const std::size_t at =
                (static_cast<std::size_t>(y) * room.width + static_cast<std::size_t>(x)) * 3U;
            const auto known = std::find_if(colours.begin(), colours.end(), [&](const auto& c) {
                return std::equal(c.room.begin(), c.room.end(), &room.rgb[at]);
            });
            if (known == colours.end())
                continue;
            ++outside;
            ++met[static_cast<std::size_t>(known - colours.begin())];
            alike += std::equal(known->behind.begin(), known->behind.end(), &d.surface.rgb[at])
                         ? 1U
                         : 0U;
        }
    // Select Map's own button is drawn pressed until the pointer leaves it,
    // and the chat line's cursor blinks, so a few points may differ.
    expect(
        outside > 40000 && alike * 100 >= outside * 98,
        "the room round Select Map is the room as it was, darkened as 3.1c darkens it"
    );
    expect(
        std::count(met.begin(), met.end(), std::size_t{0}) == 0,
        "the room shows every colour its darkening is known for"
    );
}

/// The battle room's map list is the bound base maps plus the pack map, and
/// not the installed maps. The binding is cleared when the check ends.
void check_bound_base_maps(Driver& d) {
    struct Guard {
        ~Guard() { mp::multiplayer_bind_map_source({}); }
    } guard;

    BoundBaseMaps bound;
    mp::multiplayer_bind_map_source(bound.source());
    mp::multiplayer_reset();
    if (!host_battleroom(d, "Ridge", "Host"))
        return;
    expect(d.click("MAP"), "MAP opens on the bound base maps");
    auto* modal = mp::multiplayer_modal();
    auto* names = modal != nullptr ? mp::panel_control(*modal, "MAPNAMES") : nullptr;
    expect(names != nullptr, "SELMAP lists the bound maps");
    if (names == nullptr)
        return;
    const std::vector<std::string> listed(names->items.begin(), names->items.end());
    const std::vector<std::string> keys(names->item_keys.begin(), names->item_keys.end());
    std::vector<std::string> expected{
        BoundBaseMaps::kReal, PackProbe::kName, BoundBaseMaps::kRidge
    };
    std::sort(expected.begin(), expected.end());
    const bool other = std::find(listed.begin(), listed.end(), "Two Continents") != listed.end() ||
                       std::find(listed.begin(), listed.end(), "two continents") != listed.end();
    // A pack map's row shows its own name; its key keeps the package.
    std::vector<std::string> shown_names;
    for (const std::string& key : keys)
        shown_names.push_back(mp::multiplayer_shown_map_name(key.c_str()));
    expect(
        listed == shown_names && keys == expected && !other,
        "the bound list is the supplied maps and no other installed map"
    );
    expect(
        mp::panel_text(*modal, "DESCRIPTION") == BoundBaseMaps::kDescription,
        "the selected map's description is the one the source supplied"
    );
}

/// A new room starts on the first map found, as 3.1c's does, though its list
/// is sorted by name and a pack map is listed ahead of it.
void check_room_starts_on_first_map_found(Driver& d) {
    struct Guard {
        ~Guard() { mp::multiplayer_bind_map_source({}); }
    } guard;

    struct FoundMaps {
        static int32_t count(void*) { return 1; }

        static bool at(void*, int32_t index, mp::LobbyPackMap* out) {
            if (index != 0 || out == nullptr)
                return false;
            *out = {"acorn@sample-acorn", "Oaks", "16x16", 8, "Acorn"};
            return true;
        }

        static bool prepare(void*, const char*, char*, std::size_t) { return true; }

        static void release(void*) {}

        static int32_t base_count(void*) { return 3; }

        static bool base_at(void*, int32_t index, mp::LobbyPackMap* out) {
            // The first has no map file, so the room cannot start on it.
            static constexpr const char* names[] = {
                "No Such Map", "Two Continents", BoundBaseMaps::kReal
            };
            if (out == nullptr || index < 0 || index >= 3)
                return false;
            *out = {names[index], "A map", "16x16", 8};
            return true;
        }
    };

    FoundMaps found;
    mp::multiplayer_bind_map_source(
        {&found,
         FoundMaps::count,
         FoundMaps::at,
         FoundMaps::prepare,
         FoundMaps::release,
         FoundMaps::base_count,
         FoundMaps::base_at}
    );
    mp::multiplayer_reset();
    if (!host_battleroom(d, "First", "Host"))
        return;
    mp::BattleRoomMap room;
    expect(
        mp::multiplayer_battle_room_map(&room) && room.host_map == "Two Continents",
        "the room starts on the first map found that it can read"
    );
    expect(d.click("MAP"), "Select Map opens on the found maps");
    auto* modal = mp::multiplayer_modal();
    auto* names = modal != nullptr ? mp::panel_control(*modal, "MAPNAMES") : nullptr;
    expect(
        names != nullptr && names->items.size() == 4 && names->list_selection == 3 &&
            names->items[1] == BoundBaseMaps::kReal,
        "the list is sorted, and its last row is the room's map"
    );
}

/// Select Map shows a base map and two pack maps, one titled like the base map.
/// Choosing that pack map by its words or by its name is the same row.
void check_pack_map_titles(Driver& d) {
    struct Guard {
        ~Guard() { mp::multiplayer_bind_map_source({}); }
    } guard;

    struct TitledMaps {
        static int32_t count(void*) { return 2; }

        static bool at(void*, int32_t index, mp::LobbyPackMap* out) {
            if (out == nullptr)
                return false;
            if (index == 0) {
                *out = {
                    "comet@sample-comet",
                    "A catch",
                    "16x16",
                    8,
                    "Comet Catcher",
                    "Maps from the developer"
                };
                return true;
            }
            if (index == 1) {
                *out = {
                    "ponds@sample-ponds",
                    "Many ponds",
                    "32x32",
                    12,
                    "A Plethora of Ponds",
                    "Sample Ponds"
                };
                return true;
            }
            return false;
        }

        static bool prepare(void*, const char*, char*, std::size_t) { return true; }

        static void release(void*) {}

        static int32_t base_count(void*) { return 2; }

        static bool base_at(void*, int32_t index, mp::LobbyPackMap* out) {
            if (out == nullptr)
                return false;
            if (index == 0) {
                *out = {"Coast To Coast", "A shore", "12 x 12", 16};
                return true;
            }
            if (index == 1) {
                *out = {"Comet Catcher", "The original", "16x16", 8};
                return true;
            }
            return false;
        }

        mp::LobbyMapSource source() {
            return {this, count, at, prepare, release, base_count, base_at};
        }
    };

    TitledMaps titled;
    mp::multiplayer_bind_map_source(titled.source());
    mp::multiplayer_reset();
    if (!host_battleroom(d, "Titles", "Host"))
        return;
    expect(d.click("MAP"), "MAP opens on the titled pack maps");
    auto* modal = mp::multiplayer_modal();
    auto* names = modal != nullptr ? mp::panel_control(*modal, "MAPNAMES") : nullptr;
    expect(names != nullptr, "SELMAP lists the titled maps");
    if (names == nullptr)
        return;
    const std::vector<std::string> want_keys{
        "ponds@sample-ponds", "Coast To Coast", "Comet Catcher", "comet@sample-comet"
    };
    const std::vector<std::string> want_text{
        "A Plethora of Ponds",
        "Coast To Coast",
        "Comet Catcher",
        "Comet Catcher (Maps from the developer)",
    };
    const std::vector<std::string> shown(names->items.begin(), names->items.end());
    const std::vector<std::string> keys(names->item_keys.begin(), names->item_keys.end());
    expect(
        shown == want_text && keys == want_keys,
        "the rows are one name order, and the names stay with their titles"
    );
    const int32_t by_text = mp::map_list_row(names->items, names->item_keys, want_text[3]);
    const int32_t by_key = mp::map_list_row(names->items, names->item_keys, "comet@sample-comet");
    const int32_t base = mp::map_list_row(names->items, names->item_keys, "Comet Catcher");
    expect(
        by_text == by_key && by_text == 3 && base == 2 &&
            map_row_key(*names, static_cast<std::size_t>(by_key)) == "comet@sample-comet",
        "the pack map's words and its name choose it, and the base map's words choose the base map"
    );
}

/// A pack map past Select Map's first page is reached by paging the down
/// arrow, then chosen. A player's click on that arrow still steps the knob once.
void check_pack_map_page(Driver& d) {
    struct Guard {
        ~Guard() { mp::multiplayer_bind_map_source({}); }
    } guard;

    struct PageSource {
        static int32_t count(void*) { return 1; }

        static bool at(void*, int32_t index, mp::LobbyPackMap* out) {
            if (index != 0 || out == nullptr)
                return false;
            *out = {"isle_one@oa-test-isles", "One isle", "16x16", 16};
            return true;
        }

        static bool prepare(void*, const char*, char*, std::size_t) { return true; }

        static void release(void*) {}

        // One real installed map, so the battle room has a map file selected.
        // Select Map stays closed when the selected map has no file. Its name
        // sorts ahead of the generated names, and the pack map stays past the
        // page. The generated names start with d, which sorts after Coast and
        // before the pack map's own name.
        static int32_t base_count(void*) { return 37; }

        static bool base_at(void*, int32_t index, mp::LobbyPackMap* out) {
            if (out == nullptr || index < 0 || index >= 37)
                return false;
            if (index == 0) {
                *out = {BoundBaseMaps::kReal, "A shore", "12 x 12", 16};
                return true;
            }
            static char names[36][4]{};
            static bool filled = false;
            if (!filled) {
                for (int place = 0; place < 36; ++place) {
                    names[place][0] = 'd';
                    names[place][1] = static_cast<char>('0' + place / 10);
                    names[place][2] = static_cast<char>('0' + place % 10);
                    names[place][3] = '\0';
                }
                filled = true;
            }
            *out = {names[index - 1], "A plain", "8x8", 8};
            return true;
        }

        mp::LobbyMapSource source() {
            mp::LobbyMapSource bound{};
            bound.context = this;
            bound.count = count;
            bound.at = at;
            bound.prepare = prepare;
            bound.release = release;
            bound.base_count = base_count;
            bound.base_at = base_at;
            return bound;
        }
    };

    PageSource pages;
    mp::multiplayer_bind_map_source(pages.source());
    mp::multiplayer_reset();
    if (!host_battleroom(d, "Isles", "Host"))
        return;
    expect(d.click("MAP"), "MAP opens on a list longer than one page");
    auto* modal = mp::multiplayer_modal();
    auto* names = modal != nullptr ? mp::panel_control(*modal, "MAPNAMES") : nullptr;
    auto* bar = modal != nullptr ? mp::panel_control(*modal, "SLIDER") : nullptr;
    expect(
        names != nullptr && bar != nullptr && mp::multiplayer_modal_kind() == mp::ModalKind::selmap,
        "SELMAP lists the maps and its scroll bar"
    );
    if (names == nullptr || bar == nullptr)
        return;
    int32_t pack_row = -1;
    for (int32_t row = 0; row < static_cast<int32_t>(names->items.size()); ++row) {
        if (map_row_key(*names, static_cast<std::size_t>(row)) == "isle_one@oa-test-isles")
            pack_row = row;
    }
    const int32_t shown =
        names->list_item_height > 0 ? std::max(names->height / names->list_item_height, 1) : 1;
    expect(
        pack_row >= shown && names->list_first == 0,
        "the pack map is listed and starts off the first page"
    );
    if (pack_row < shown)
        return;
    const auto& down = bar->scroll.forward_arrow;
    const auto& up = bar->scroll.back_arrow;
    expect(down.width > 0 && up.width > 0, "SELMAP's scroll arrows are shown");
    if (down.width <= 0 || up.width <= 0)
        return;

    const Art map_art =
        load_art(d.assets, "guis/selmap.gui", "bitmaps/dselectmap2.pcx", "anims/skirmish.gaf");
    const auto [ox, oy] = dialog_offset(map_art, modal->controls[0]);
    const int32_t down_x = ox + down.x + down.width / 2;
    const int32_t down_y = oy + down.y + down.height / 2;
    const int32_t up_x = ox + up.x + up.width / 2;
    const int32_t up_y = oy + up.y + up.height / 2;
    expect(
        mp::multiplayer_list_page_arrow(down_x, down_y) &&
            mp::multiplayer_list_page_arrow(up_x, up_y) &&
            !mp::multiplayer_list_page_arrow(ox + down.x - 1, down_y),
        "the arrows page a list, and a point beside one does not"
    );

    const int32_t knob = bar->scroll.knob;
    d.pointer_click(down_x, down_y);
    expect(
        bar->scroll.knob == knob + 1 && names->list_first == 0,
        "a player's click on the down arrow steps the knob once"
    );

    const int32_t before = names->list_first;
    expect(
        mp::multiplayer_scroll_list_page(down_x, down_y) && names->list_first == before + shown,
        "an endpoint click moves one page, the rows the list shows"
    );
    int steps = 1;
    while (pack_row < names->list_first || pack_row >= names->list_first + shown) {
        if (steps >= 8 || !mp::multiplayer_scroll_list_page(down_x, down_y))
            break;
        ++steps;
    }
    expect(
        pack_row >= names->list_first && pack_row < names->list_first + shown,
        "paging brings the pack map onto the page"
    );
    if (pack_row < names->list_first || pack_row >= names->list_first + shown)
        return;
    const int32_t paged = names->list_first;
    expect(
        mp::multiplayer_scroll_list_page(up_x, up_y) && names->list_first == paged - shown,
        "the up arrow moves one page toward the start"
    );
    int back = 0;
    while (pack_row < names->list_first || pack_row >= names->list_first + shown) {
        if (back >= 8 || !mp::multiplayer_scroll_list_page(down_x, down_y))
            break;
        ++back;
    }
    click_map_row(d, *names, pack_row, ox, oy);
    expect(
        names->list_selection == pack_row &&
            map_row_key(*names, static_cast<std::size_t>(pack_row)) == "isle_one@oa-test-isles" &&
            names->items[static_cast<std::size_t>(pack_row)] ==
                mp::multiplayer_shown_map_name("isle_one@oa-test-isles"),
        "the pack map's row can be chosen once it is on the page"
    );
}

/// The battle room lists an installed pack map, mounts it, refuses one, and a
/// joiner without it sees the name the host sent.
void check_pack_maps(Driver& d) {
    const auto folder = oa::test::make_scratch_directory("oa-p13-isle-of-ashes@archipelago");

    struct Guard {
        std::filesystem::path folder;
        oa::AssetStore* assets = nullptr;

        ~Guard() {
            if (assets != nullptr) {
                assets->observe_lookups({});
                if (assets->pack_layer_mounted())
                    (void)assets->unmount_pack_layer();
            }
            std::error_code error;
            std::filesystem::remove_all(folder, error);
            mp::multiplayer_bind_map_source({});
        }
    } guard{folder, &d.assets};

    expect(write_pack_folder(folder), "the pack map's files are written");

    std::vector<std::string> lookups;
    d.assets.observe_lookups(
        {&lookups, [](void* context, std::string_view path) {
             static_cast<std::vector<std::string>*>(context)->emplace_back(path);
         }}
    );
    PackProbe probe;
    probe.assets = &d.assets;
    probe.folder = folder;
    probe.mount = true;
    mp::multiplayer_bind_map_source(probe.source());
    mp::multiplayer_reset();
    if (!host_battleroom(d, "Ashes", "Host"))
        return;
    expect(d.click("MAP"), "MAP opens on the pack map's list");
    auto* modal = mp::multiplayer_modal();
    auto* names = modal != nullptr ? mp::panel_control(*modal, "MAPNAMES") : nullptr;
    expect(
        names != nullptr && mp::multiplayer_modal_kind() == mp::ModalKind::selmap,
        "SELMAP lists the maps"
    );
    if (names == nullptr)
        return;
    int32_t listed = 0;
    int32_t pack_row = -1;
    int32_t base_row = -1;
    for (int32_t row = 0; row < static_cast<int32_t>(names->items.size()); ++row) {
        if (map_row_key(*names, static_cast<std::size_t>(row)) != PackProbe::kName)
            continue;
        ++listed;
        pack_row = row;
    }
    for (int32_t row = 0; row < static_cast<int32_t>(names->items.size()); ++row) {
        if (map_row_key(*names, static_cast<std::size_t>(row)) != PackProbe::kName) {
            base_row = row;
            break;
        }
    }
    const bool looked_up = std::any_of(lookups.begin(), lookups.end(), [](const std::string& path) {
        return path.find(PackProbe::kName) != std::string::npos;
    });
    expect(listed == 1 && pack_row >= 0, "MAPNAMES lists the pack map once, among the base maps");
    expect(
        pack_row >= 0 && names->items[static_cast<std::size_t>(pack_row)] ==
                             mp::multiplayer_shown_map_name(PackProbe::kName),
        "a pack map with no title shows its name"
    );
    expect(!looked_up, "the pack map's files are not read while the list is built");
    if (pack_row < 0 || base_row < 0)
        return;

    const Art map_art =
        load_art(d.assets, "guis/selmap.gui", "bitmaps/dselectmap2.pcx", "anims/skirmish.gaf");
    const auto [ox, oy] = dialog_offset(map_art, modal->controls[0]);
    probe.prepares = 0;
    probe.releases = 0;
    click_map_row(d, *names, pack_row, ox, oy);
    expect(
        names->list_selection == pack_row && probe.prepares == 1,
        "choosing the pack map mounts its files"
    );
    const bool read_on_choice =
        std::any_of(lookups.begin(), lookups.end(), [](const std::string& path) {
            return path.find(PackProbe::kName) != std::string::npos;
        });
    expect(read_on_choice, "the pack map's files are read once it is chosen");
    click_map_row(d, *names, base_row, ox, oy);
    expect(
        names->list_selection == base_row && probe.releases == 1,
        "choosing a base map unmounts the pack map"
    );
    click_map_row(d, *names, pack_row, ox, oy);
    expect(d.click("LOAD"), "LOAD chooses the pack map");
    d.frame();
    expect(
        mp::panel_text(mp::multiplayer_panel(), "MAPNAME") == "Isle of Ashes",
        "the battle room names the pack map by the title its OTA gives"
    );
    const auto& chosen = mp::local_info(mp::multiplayer_lobby());
    const auto length = ::strnlen(chosen.map_name, sizeof chosen.map_name);
    expect(
        length == std::strlen(PackProbe::kName) &&
            std::memcmp(chosen.map_name, PackProbe::kName, length) == 0 &&
            length < sizeof chosen.map_name && chosen.map_name[length] == '\0' &&
            chosen.map_hash != 0,
        "LOAD writes the pack map's whole name, terminated, and its hash"
    );

    // The index's name and the map file's title are different words. The
    // battle room shows the index's.
    probe.index_title = "Cinder Atoll";
    mp::multiplayer_bind_map_source(probe.source());
    mp::multiplayer_reset();
    if (!host_battleroom(d, "Atoll", "Host"))
        return;
    expect(d.click("MAP"), "MAP opens on the pack map again");
    modal = mp::multiplayer_modal();
    names = modal != nullptr ? mp::panel_control(*modal, "MAPNAMES") : nullptr;
    if (names == nullptr)
        return;
    pack_row = -1;
    for (int32_t row = 0; row < static_cast<int32_t>(names->items.size()); ++row)
        if (map_row_key(*names, static_cast<std::size_t>(row)) == PackProbe::kName)
            pack_row = row;
    if (pack_row < 0)
        return;
    expect(
        names->items[static_cast<std::size_t>(pack_row)] == "Cinder Atoll",
        "the pack map's row shows the name its index gives"
    );
    const auto [ax, ay] = dialog_offset(map_art, modal->controls[0]);
    click_map_row(d, *names, pack_row, ax, ay);
    expect(d.click("LOAD"), "LOAD chooses the pack map by its index name");
    d.frame();
    expect(
        mp::panel_text(mp::multiplayer_panel(), "MAPNAME") == "Cinder Atoll",
        "the battle room names the pack map by the name its index gives, not the map file's title"
    );
    probe.index_title = nullptr;

    probe.mount = false;
    probe.refuse = true;
    mp::multiplayer_bind_map_source(probe.source());
    mp::multiplayer_reset();
    if (!host_battleroom(d, "Refused", "Host"))
        return;
    const std::string kept(
        mp::local_info(mp::multiplayer_lobby()).map_name,
        ::strnlen(
            mp::local_info(mp::multiplayer_lobby()).map_name,
            sizeof mp::local_info(mp::multiplayer_lobby()).map_name
        )
    );
    expect(d.click("MAP"), "MAP opens on a map the game will not play");
    modal = mp::multiplayer_modal();
    names = modal != nullptr ? mp::panel_control(*modal, "MAPNAMES") : nullptr;
    if (names == nullptr)
        return;
    pack_row = -1;
    for (int32_t row = 0; row < static_cast<int32_t>(names->items.size()); ++row)
        if (map_row_key(*names, static_cast<std::size_t>(row)) == PackProbe::kName)
            pack_row = row;
    if (pack_row < 0)
        return;
    const auto [rx, ry] = dialog_offset(map_art, modal->controls[0]);
    click_map_row(d, *names, pack_row, rx, ry);
    auto* picture = mp::panel_control(*modal, "MAPPIC");
    expect(
        names->list_selection == pack_row &&
            map_row_key(*names, static_cast<std::size_t>(pack_row)) == PackProbe::kName &&
            names->items[static_cast<std::size_t>(pack_row)] ==
                mp::multiplayer_shown_map_name(PackProbe::kName) &&
            mp::panel_text(*modal, "DESCRIPTION") == "Doesn't fit this game: too many features" &&
            picture != nullptr && picture->active == 0,
        "a refused map shows its name, why it does not fit, and no picture"
    );
    expect(d.click("LOAD"), "LOAD on the refused map");
    expect(
        mp::multiplayer_message() == probe.reason &&
            mp::multiplayer_modal_kind() == mp::ModalKind::selmap &&
            std::string(
                mp::local_info(mp::multiplayer_lobby()).map_name,
                ::strnlen(
                    mp::local_info(mp::multiplayer_lobby()).map_name,
                    sizeof mp::local_info(mp::multiplayer_lobby()).map_name
                )
            ) == kept,
        "the refusal is shown and the host's map stays"
    );

    mp::multiplayer_bind_map_source({});
    mp::multiplayer_reset();
    if (!host_battleroom(d, "Missing", "Host"))
        return;
    expect(d.click("PREVMENU"), "the host leaves for the joiner");
    if (!d.follow(mp::kScreenGameList, "the joiner returns to the game list"))
        return;
    mp::panel_set_text(mp::multiplayer_panel(), "NICKNAME", "Guest");
    expect(d.click("JOINGAME"), "the joiner joins");
    if (!d.follow(mp::kScreenBattleroom, "the joiner opens the battle room"))
        return;
    auto& lobby = mp::multiplayer_lobby();
    d.frame();
    const std::string own(
        mp::local_info(lobby).map_name,
        ::strnlen(mp::local_info(lobby).map_name, sizeof mp::local_info(lobby).map_name)
    );
    mp::local_info(lobby).options |= mp::option::ready;
    const auto& player = mp::local_player(lobby);
    const std::string who(player.name, ::strnlen(player.name, sizeof player.name));
    const std::string line = "<" + who + "> does not have this map";
    const auto said = chat_lines(lobby, line);
    mp::LobbyEvent joined{};
    joined.kind = mp::LobbyEventKind::player_joined;
    joined.player_id = 0x7700;
    std::snprintf(joined.name, sizeof joined.name, "%s", "Host");
    mp::PlayerSetupInfo host{};
    host.role = mp::kRoleHost;
    host.version_major = 3;
    host.version_minor = 1;
    host.state = mp::kInfoStatePlaying;
    host.map_hash = mp::local_info(lobby).map_hash ^ 0x01010101U;
    std::snprintf(host.map_name, sizeof host.map_name, "%s", PackProbe::kName);
    oa::netgame::PlayerInfoRecord record{};
    std::memcpy(record.info_head, &host, sizeof record.info_head);
    record.player_id = joined.player_id;
    std::memcpy(
        record.info_tail,
        reinterpret_cast<const uint8_t*>(&host) + oa::netgame::player_info_tail_offset,
        sizeof record.info_tail
    );
    mp::LobbyEvent info{};
    info.kind = mp::LobbyEventKind::record;
    info.player_id = joined.player_id;
    std::size_t written = 0;
    (void)oa::netgame::encode_record(record, info.data, sizeof info.data, &written);
    info.size = static_cast<uint16_t>(written);
    auto& loopback = mp::multiplayer_loopback();
    expect(
        mp::loopback_inject(loopback, joined) && mp::loopback_inject(loopback, info),
        "the host's pack map is queued"
    );
    d.frame();
    expect(
        mp::panel_text(mp::multiplayer_panel(), "MAPNAME") ==
                mp::multiplayer_shown_map_name(PackProbe::kName) &&
            chat_lines(lobby, line) == said + 1,
        "the line a 3.1c joiner sees names isle_of_ashes@archipelago, since it receives the same "
        "name"
    );
    expect(
        (mp::local_info(lobby).options & mp::option::ready) == 0 &&
            std::string(
                mp::local_info(lobby).map_name,
                ::strnlen(mp::local_info(lobby).map_name, sizeof mp::local_info(lobby).map_name)
            ) == own,
        "the joiner is not ready and still names its own map"
    );
    d.frame();
    expect(chat_lines(lobby, line) == said + 1, "the missing map is said once");
}

/// A colour of the drawn screen: red, green and blue.
using Rgb = std::array<uint8_t, 3>;

/// The OA badge's border, #7d6a2c, and its amber, #e2b23d, as the design gives them.
constexpr Rgb kBadgeBorder{0x7d, 0x6a, 0x2c};
constexpr Rgb kBadgeAmber{0xe2, 0xb2, 0x3d};

/// A rectangle of the drawn 640x480 screen.
struct Box {
    int32_t x{}, y{}, width{}, height{};
};

/// Returns a control's rectangle on the screen: its own, moved by the panel's offset.
Box badge_box(const mp::Control& control) {
    const auto offset = mp::multiplayer_panel_offset();
    return {control.x + offset.x, control.y + offset.y, control.width, control.height};
}

/// Tells whether a badge the battle room lists lies at a rectangle.
bool same_box(const mp::PresenceBadgeSpot& spot, const Box& box) {
    return spot.x == box.x && spot.y == box.y && spot.width == box.width &&
           spot.height == box.height;
}

/// Tells whether a pixel of the drawn screen has a colour.
bool pixel_is(const Driver& d, int32_t x, int32_t y, const Rgb& color) {
    if (x < 0 || y < 0 || x >= static_cast<int32_t>(d.surface.width) ||
        y >= static_cast<int32_t>(d.surface.height))
        return false;
    const auto at =
        (static_cast<std::size_t>(y) * d.surface.width + static_cast<std::size_t>(x)) * 3U;
    return d.surface.rgb[at] == color[0] && d.surface.rgb[at + 1] == color[1] &&
           d.surface.rgb[at + 2] == color[2];
}

/// Tells whether a badge's text shows: some pixel inside its border is amber.
bool shows_badge_text(const Driver& d, const Box& box) {
    for (int32_t y = box.y + 1; y < box.y + box.height - 1; ++y)
        for (int32_t x = box.x + 1; x < box.x + box.width - 1; ++x)
            if (pixel_is(d, x, y, kBadgeAmber))
                return true;
    return false;
}

/// Returns a presence record with an engine line and a sim hash of 32 equal bytes.
std::vector<uint8_t> presence_with_hash(uint8_t hash_byte) {
    oa::netgame::PresenceRecord record;
    record.engine = oa::netgame::PresenceEngine{"0.8.0", "macOS", "arm64"};
    record.sim_hash = oa::netgame::PresenceDigest{};
    record.sim_hash->fill(hash_byte);
    std::vector<uint8_t> bytes(oa::netgame::presence_record_max_bytes);
    std::size_t written = 0;
    expect(
        oa::netgame::encode_presence(record, bytes.data(), bytes.size(), &written) ==
            oa::netgame::WireError::ok,
        "a test presence record encodes"
    );
    bytes.resize(written);
    return bytes;
}

/// The battle room draws the OA badge on each OA player's row, and the dot on
/// a guest's whose presence record carries another sim hash than the host's,
/// and lists both badges where it draws them.
void check_presence_badges(Driver& d) {
    struct Guard {
        ~Guard() { mp::multiplayer_bind_presence_record(nullptr, 0); }
    } guard;

    mp::multiplayer_reset();
    const auto host_record = presence_with_hash(0x5a);
    mp::multiplayer_bind_presence_record(host_record.data(), host_record.size());
    if (!host_battleroom(d, "Badges", "Host"))
        return;
    auto& lobby = mp::multiplayer_lobby();
    constexpr uint32_t kGuest = 0x4321;
    expect(mp::lobby_add_player(lobby, kGuest, "Guest"), "an OA guest joins");
    const auto slot = mp::slot_for_player_id(lobby, kGuest);
    auto* guest = slot >= 0 ? mp::slot_info(lobby, slot) : nullptr;
    expect(guest != nullptr, "the guest has a slot");
    if (guest == nullptr)
        return;
    guest->state = mp::kInfoStatePlaying;
    guest->color = 1;
    guest->version_major = 3;
    guest->version_minor = 1;
    guest->engine_signature[0] = oa::netgame::engine_signature_first;
    guest->engine_signature[1] = oa::netgame::engine_signature_second;
    const auto guest_record = presence_with_hash(0x77);
    mp::LobbyEvent event{};
    event.kind = mp::LobbyEventKind::record;
    event.player_id = kGuest;
    std::copy(guest_record.begin(), guest_record.end(), event.data);
    event.size = static_cast<uint16_t>(guest_record.size());
    expect(mp::lobby_apply_event(lobby, event), "the guest's record is kept");
    d.frame();
    expect(d.drawn(), "the battle room is drawn with the guest");
    d.snapshot("battleroom-badges");

    const auto* host_disc = control("CD0");
    const auto* guest_disc = control("CD" + std::to_string(slot));
    expect(
        host_disc != nullptr && guest_disc != nullptr, "the host's and the guest's CD rectangles"
    );
    if (host_disc == nullptr || guest_disc == nullptr)
        return;
    const auto host_box = badge_box(*host_disc);
    const auto guest_box = badge_box(*guest_disc);
    expect(guest_disc->active == 0, "the OA guest's row shows no CD icon");
    expect(
        pixel_is(d, guest_box.x, guest_box.y, kBadgeBorder) && shows_badge_text(d, guest_box),
        "the OA guest's row shows the OA badge"
    );
    expect(
        pixel_is(d, guest_box.x + guest_box.width - 1, guest_box.y, kBadgeAmber),
        "the guest's badge carries the dot: its rules differ from the host's"
    );
    expect(
        pixel_is(d, host_box.x + host_box.width - 1, host_box.y, kBadgeBorder),
        "the host's badge still carries no dot"
    );
    mp::PresenceBadgeSpot spots[mp::kSlotCount]{};
    const auto count = mp::multiplayer_presence_badges(spots, mp::kSlotCount);
    expect(
        count == 2 && spots[0].slot == 0 && same_box(spots[0], host_box) &&
            !spots[0].rules_differ && spots[1].slot == slot && same_box(spots[1], guest_box) &&
            spots[1].rules_differ,
        "multiplayer_presence_badges lists both badges, the guest's with the dot"
    );
    expect(
        mp::multiplayer_presence_badges(spots, 1) == 1 && spots[0].slot == 0,
        "a list of one takes the first badge"
    );
}

/// Draws the current screen again, without a tick.
void redraw(Driver& d) {
    const auto* screen = d.desc(d.current);
    screen->draw(&d.ctx, screen->state);
}

/// A colour of one pixel of the drawn screen.
Rgb pixel_at(const Driver& d, int32_t x, int32_t y) {
    if (x < 0 || y < 0 || x >= static_cast<int32_t>(d.surface.width) ||
        y >= static_cast<int32_t>(d.surface.height))
        return {};
    const auto at =
        (static_cast<std::size_t>(y) * d.surface.width + static_cast<std::size_t>(x)) * 3U;
    return {d.surface.rgb[at], d.surface.rgb[at + 1], d.surface.rgb[at + 2]};
}

/// One stop Tab reached, and whether that control is a list or a player's row.
struct FocusStop {
    std::string name;
    bool list = false;
    int32_t slot = -1;
};

/// The name of the focused control, or empty when nothing is focused.
std::string focused_name() {
    const auto& panel = mp::multiplayer_panel();
    if (panel.focus <= 0 || panel.focus >= panel.count)
        return {};
    return std::string(mp::control_name(panel.controls[static_cast<std::size_t>(panel.focus)]));
}

/// The slot whose OA badge the battle room would hand to the information key.
///
/// @return the focused row's slot when that row shows a badge; otherwise none
int32_t focused_badge_slot() {
    const int32_t slot = mp::multiplayer_focused_player_slot();
    if (slot < 0)
        return mp::presence_card_no_slot;
    mp::PresenceBadgeSpot spots[mp::kSlotCount]{};
    const auto count = mp::multiplayer_presence_badges(spots, mp::kSlotCount);
    for (int32_t index = 0; index < count; ++index)
        if (spots[index].slot == slot)
            return slot;
    return mp::presence_card_no_slot;
}

/// Seats a remote player and, when a record is given, marks the row as OA.
///
/// @param lobby the battle room
/// @param player_id the player's id
/// @param name the name the row shows
/// @param record the presence record; empty leaves a player with no OA badge
/// @return the slot, or -1 when the player is not seated
int32_t seat_remote(
    mp::Lobby& lobby, uint32_t player_id, const char* name, const std::vector<uint8_t>& record
) {
    if (!mp::lobby_add_player(lobby, player_id, name))
        return -1;
    const auto slot = mp::slot_for_player_id(lobby, player_id);
    auto* info = slot >= 0 ? mp::slot_info(lobby, slot) : nullptr;
    if (info == nullptr)
        return -1;
    info->state = mp::kInfoStatePlaying;
    info->color = static_cast<uint8_t>(slot);
    info->version_major = 3;
    info->version_minor = 1;
    if (record.empty())
        return slot;
    info->engine_signature[0] = oa::netgame::engine_signature_first;
    info->engine_signature[1] = oa::netgame::engine_signature_second;
    mp::LobbyEvent event{};
    event.kind = mp::LobbyEventKind::record;
    event.player_id = player_id;
    std::copy(record.begin(), record.end(), event.data);
    event.size = static_cast<uint16_t>(record.size());
    if (!mp::lobby_apply_event(lobby, event))
        return -1;
    return slot;
}

/// Presses Tab until the focused control has a name, or the walk is exhausted.
///
/// @param d the screens
/// @param name the control's name
/// @return true when that control is focused
bool tab_until_name(Driver& d, std::string_view name) {
    for (int guard = 0; guard < 64; ++guard) {
        if (focused_name() == name)
            return true;
        d.key(kKeyTab);
    }
    return focused_name() == name;
}

/// Moves along the battle room's old arrow walk until a control is focused.
///
/// Down leaves the chat line. Right leaves every other control, including a
/// list, where Down would change the selection instead.
///
/// @param d the screens
/// @param name the control's name
/// @return true when that control is focused
bool arrow_until_name(Driver& d, std::string_view name) {
    for (int guard = 0; guard < 64; ++guard) {
        if (focused_name() == name)
            return true;
        if (focused_name() == "MESSAGE")
            d.key(kKeyDown);
        else
            d.key(kKeyRight);
    }
    return focused_name() == name;
}

/// Moves along the old arrow walk until a remote player's row is focused.
///
/// @param d the screens
/// @param slot the row's slot
/// @return true when that row is focused
bool arrow_until_slot(Driver& d, int32_t slot) {
    for (int guard = 0; guard < 64; ++guard) {
        if (mp::multiplayer_focused_player_slot() == slot)
            return true;
        if (focused_name() == "MESSAGE")
            d.key(kKeyDown);
        else
            d.key(kKeyRight);
    }
    return mp::multiplayer_focused_player_slot() == slot;
}

/// Tells whether Tab may stop on a control, by the same rules as the screens.
bool control_is_tab_stop(const mp::Control& control) {
    if (control.active == 0 || control.grayed)
        return false;
    if ((control.attributes & oa::ui::gui_layout::attribute::no_focus) != 0)
        return false;
    if (control.width <= 0 || control.height <= 0)
        return false;
    switch (control.type) {
    case mp::ControlType::label:
    case mp::ControlType::image:
    case mp::ControlType::panel:
        return false;
    case mp::ControlType::hot_surface:
        if (!control.hot)
            return false;
        break;
    case mp::ControlType::slider:
        if (control.height > control.width)
            return false;
        break;
    default:
        break;
    }
    return true;
}

/// The battle room's Tab stops, in order, as the panel is now.
std::vector<std::string> battle_tab_stops() {
    std::vector<std::string> names;
    const auto add = [&](const std::string& name) {
        const mp::Control* found = control(name);
        if (found != nullptr && control_is_tab_stop(*found))
            names.push_back(std::string(mp::control_name(*found)));
    };
    if (mp::multiplayer_lobby().game != nullptr) {
        const auto slot =
            std::to_string(static_cast<int>(mp::multiplayer_lobby().game->local_player_index));
        add("READY" + slot);
        add("SIDE" + slot);
        add("LOGO" + slot);
        add("TEAMICONS" + slot);
    }
    for (const char* name : {
             "COMMANDER",
             "FIXEDLOC",
             "MAPPING",
             "LOSTYPE",
             "CHEATING",
             "WATCHING",
             "GAMEOPEN",
             "RESTRICTIONS",
             "MAP",
             "METAL",
             "ENERGY",
             "MAXUNITS",
             "OUTPUT",
             "MESSAGE",
             "START",
             "PREVMENU",
         })
        add(name);
    return names;
}

/// One full Tab cycle, starting at the stop the first Tab lands on.
std::vector<std::string> tab_cycle(Driver& d) {
    const std::string origin = focused_name();
    d.key(kKeyTab);
    const std::string first = focused_name();
    std::vector<std::string> names{first};
    if (first == origin)
        return names;
    for (int guard = 0; guard < 64; ++guard) {
        d.key(kKeyTab);
        const std::string name = focused_name();
        if (name == first)
            break;
        names.push_back(name);
    }
    return names;
}

/// Joins control names for a failure line.
std::string join_names(const std::vector<std::string>& names) {
    std::string out;
    for (const auto& name : names) {
        if (!out.empty())
            out.push_back(' ');
        out += name.empty() ? std::string("?") : name;
    }
    return out;
}

/// Tells whether `wanted` appears in `names` in that order, wrapping once.
bool cyclic_order(const std::vector<std::string>& names, const std::vector<std::string>& wanted) {
    if (wanted.empty())
        return true;
    const auto start = std::find(names.begin(), names.end(), wanted.front());
    if (start == names.end())
        return false;
    std::vector<std::string> rotated(start, names.end());
    rotated.insert(rotated.end(), names.begin(), start);
    std::size_t from = 0;
    for (const auto& name : wanted) {
        const auto found =
            std::find(rotated.begin() + static_cast<std::ptrdiff_t>(from), rotated.end(), name);
        if (found == rotated.end())
            return false;
        from = static_cast<std::size_t>(found - rotated.begin()) + 1;
    }
    return true;
}

/// Shift+Tab undoes one Tab, and Tab does it again.
void expect_shift_tab(Driver& d, const char* what) {
    const auto here = focused_name();
    d.key(kKeyTab);
    const auto next = focused_name();
    d.key(kKeyTab, kKeyShift);
    expect(focused_name() == here, what);
    d.key(kKeyTab);
    expect(focused_name() == next, what);
}

/// Tab and the arrow keys reach each remote player's row, skip the local
/// row, and F1 on a focused OA row opens its card.
void check_player_row_focus(Driver& d) {
    struct Guard {
        ~Guard() { mp::multiplayer_bind_presence_record(nullptr, 0); }
    } guard;

    mp::multiplayer_reset();
    const auto host_record = presence_with_hash(0x11);
    mp::multiplayer_bind_presence_record(host_record.data(), host_record.size());
    if (!host_battleroom(d, "Rows", "Host"))
        return;
    auto& lobby = mp::multiplayer_lobby();
    const auto local = lobby.game->local_player_index;
    const auto* own = control("PLAYER" + std::to_string(local));
    expect(own != nullptr && own->type == mp::ControlType::label, "the local row stays a label");
    const auto first_oa = presence_with_hash(0x21);
    const auto second_oa = presence_with_hash(0x22);
    const int32_t kirby = seat_remote(lobby, 0x4321, "Kirby", first_oa);
    const int32_t mira = seat_remote(lobby, 0x4322, "Mira", second_oa);
    const int32_t classic = seat_remote(lobby, 0x4323, "OldSchool", {});
    expect(
        kirby >= 0 && mira >= 0 && classic >= 0 && kirby != local && mira != local &&
            classic != local,
        "two OA players and one without a badge join other rows"
    );
    if (kirby < 0 || mira < 0 || classic < 0)
        return;
    d.frame();
    expect(focused_name() == "MESSAGE", "the chat line keeps the focus as the room opens");
    expect(mp::multiplayer_focused_player_slot() < 0, "no player's row is focused yet");

    const auto* kirby_row = control("PLAYER" + std::to_string(kirby));
    expect(kirby_row != nullptr, "the first OA player's row is a control");
    if (kirby_row == nullptr)
        return;
    const auto kirby_box = badge_box(*kirby_row);
    redraw(d);
    const Rgb ring_before = pixel_at(d, kirby_box.x - 1, kirby_box.y);
    const auto sent_before = mp::multiplayer_loopback().sent_count;

    std::vector<FocusStop> walked;
    bool back_at_chat = false;
    for (int press = 0; press < 64 && !back_at_chat; ++press) {
        // Before any Tab the arrows keep the old walk. Down leaves the chat
        // line; Right leaves a list, where Down would change its selection.
        if (focused_name() == "MESSAGE")
            d.key(kKeyDown);
        else
            d.key(kKeyRight);
        FocusStop stop;
        stop.name = focused_name();
        const auto& panel = mp::multiplayer_panel();
        if (panel.focus > 0 && panel.focus < panel.count) {
            const auto& focused = panel.controls[static_cast<std::size_t>(panel.focus)];
            stop.list = focused.type == mp::ControlType::list_box;
        }
        stop.slot = mp::multiplayer_focused_player_slot();
        if (stop.name == "MESSAGE")
            back_at_chat = true;
        else
            walked.push_back(stop);
    }
    if (!back_at_chat) {
        std::fprintf(stderr, "arrow walk:");
        for (const auto& stop : walked)
            std::fprintf(stderr, " %s", stop.name.c_str());
        std::fprintf(stderr, "\n");
    }
    expect(back_at_chat, "Down and Right return to the chat line");
    bool saw_local = false;
    bool saw_kirby = false;
    bool saw_mira = false;
    bool saw_classic = false;
    bool lists_before_rows = true;
    bool seen_row = false;
    for (const auto& stop : walked) {
        if (stop.slot == local)
            saw_local = true;
        if (stop.slot == kirby)
            saw_kirby = true;
        if (stop.slot == mira)
            saw_mira = true;
        if (stop.slot == classic)
            saw_classic = true;
        if (stop.list && seen_row)
            lists_before_rows = false;
        if (stop.slot >= 0)
            seen_row = true;
    }
    expect(
        saw_kirby && saw_mira && saw_classic && !saw_local && lists_before_rows,
        "before Tab, the arrows reach each remote row after the lists and skip the local row"
    );
    expect(mp::multiplayer_loopback().sent_count == sent_before, "moving the focus sends nothing");

    d.key(kKeyUp);
    expect(
        mp::multiplayer_focused_player_slot() == classic,
        "Up from the chat line focuses the last remote row, and names its slot"
    );
    d.key(kKeyDown);
    expect(focused_name() == "MESSAGE", "Down from the last remote row returns to the chat line");
    d.key(kKeyLeft);
    d.key(kKeyRight);
    expect(focused_name() == "MESSAGE", "Left and Right stay in the chat line");
    d.key(kKeyUp);
    expect(
        mp::multiplayer_focused_player_slot() == classic,
        "the pad's Up from the chat line focuses the last remote row"
    );
    d.key(kKeyLeft);
    expect(
        mp::multiplayer_focused_player_slot() == mira,
        "the pad's Left moves to the remote row above"
    );

    bool stayed_in_list = true;
    for (const auto& stop : walked) {
        if (!stop.list)
            continue;
        if (focused_name() != stop.name && !arrow_until_name(d, stop.name))
            stayed_in_list = false;
        const auto& panel = mp::multiplayer_panel();
        const auto* list = panel.focus > 0 && panel.focus < panel.count
                               ? &panel.controls[static_cast<std::size_t>(panel.focus)]
                               : nullptr;
        if (list == nullptr || list->list_item_height == 0) {
            if (focused_name() == stop.name)
                d.key(kKeyRight);
            continue;
        }
        const auto selection = list->list_selection;
        d.key(kKeyDown);
        d.key(kKeyUp);
        if (focused_name() != stop.name || list->list_selection != selection)
            stayed_in_list = false;
        d.key(kKeyRight);
    }
    expect(stayed_in_list, "Up and Down stay inside a list and move its selection");
    expect(arrow_until_name(d, "MESSAGE"), "the arrows return to the chat line after the lists");

    expect(
        arrow_until_slot(d, kirby) && mp::multiplayer_focused_player_slot() == kirby,
        "the focused OA row's slot is the one multiplayer_focused_player_slot names"
    );
    redraw(d);
    const Rgb ring_focused = pixel_at(d, kirby_box.x - 1, kirby_box.y);
    expect(
        ring_focused != ring_before, "a focused row is drawn with the battle room's focus marker"
    );
    mp::PresenceCardTrigger trigger;
    expect(trigger.key_info(focused_badge_slot()), "F1 on the focused OA row is taken");
    expect(trigger.open_slot() == kirby, "F1 opens that player's card");
    expect(
        arrow_until_slot(d, mira) && trigger.focus(focused_badge_slot()),
        "the card follows the focus to the other OA row"
    );
    expect(trigger.open_slot() == mira, "the card is now the other player's");
    expect(arrow_until_slot(d, classic), "the arrows reach the row with no OA badge");
    mp::PresenceCardTrigger classic_key;
    expect(
        focused_badge_slot() == mp::presence_card_no_slot &&
            !classic_key.key_info(focused_badge_slot()),
        "F1 on a focused row with no OA badge opens no card"
    );
    expect(arrow_until_name(d, "MESSAGE"), "the arrows return to the chat line again");
    redraw(d);
    expect(
        pixel_at(d, kirby_box.x - 1, kirby_box.y) == ring_before,
        "with the focus back on the chat line the row's focus marker is gone"
    );

    // Return and the pad's A are the information key on a focused row.
    mp::PresenceCardTrigger row_key;

    struct RowKeyGuard {
        ~RowKeyGuard() { mp::multiplayer_bind_row_key(nullptr); }
    } row_key_guard;

    mp::multiplayer_bind_row_key(&row_key);
    const auto kirby_status = mp::slot_player(lobby, kirby).status;
    const auto kirby_used = mp::slot_player(lobby, kirby).in_use;
    const auto kirby_id = mp::slot_player(lobby, kirby).player_id;
    const auto mira_status = mp::slot_player(lobby, mira).status;
    const auto classic_status = mp::slot_player(lobby, classic).status;
    const auto sent_at_keys = mp::multiplayer_loopback().sent_count;
    expect(arrow_until_slot(d, classic), "the row with no badge is focused for Return");
    d.key(kKeyReturn);
    expect(
        row_key.open_slot() == mp::presence_card_no_slot &&
            mp::multiplayer_modal_kind() == mp::ModalKind::none &&
            mp::slot_player(lobby, classic).status == classic_status &&
            mp::multiplayer_loopback().sent_count == sent_at_keys,
        "Return on a focused row with no OA badge does nothing and sends nothing"
    );
    expect(arrow_until_slot(d, kirby), "the first OA row is focused for Return");
    d.key(kKeyReturn);
    expect(
        row_key.open_slot() == kirby && mp::multiplayer_modal_kind() == mp::ModalKind::none &&
            mp::slot_player(lobby, kirby).status == kirby_status &&
            mp::slot_player(lobby, kirby).in_use == kirby_used &&
            mp::slot_player(lobby, kirby).player_id == kirby_id &&
            mp::slot_player(lobby, mira).status == mira_status &&
            mp::multiplayer_loopback().sent_count == sent_at_keys,
        "Return on a focused OA row opens its card and does not reject the player"
    );

    int32_t computer = -1;
    for (int32_t slot = 0; slot < mp::kSlotCount; ++slot) {
        if (mp::slot_player(lobby, slot).status == mp::kSlotOpen) {
            computer = slot;
            break;
        }
    }
    expect(computer >= 0, "an open slot can hold an AI");
    if (computer >= 0) {
        mp::lobby_add_computer(lobby, computer);
        d.frame();
        const auto sent_at_ai = mp::multiplayer_loopback().sent_count;
        const auto ai_status = mp::slot_player(lobby, computer).status;
        expect(
            arrow_until_slot(d, computer) && ai_status == mp::kSlotComputer,
            "the AI's row can take the focus"
        );
        d.key(kKeyReturn);
        expect(
            row_key.open_slot() == kirby &&
                mp::slot_player(lobby, computer).status == mp::kSlotComputer &&
                mp::multiplayer_modal_kind() == mp::ModalKind::none &&
                mp::multiplayer_loopback().sent_count == sent_at_ai,
            "Return on a focused AI row does not cycle it, close the card or send anything"
        );
    }

    const auto rejects_before = rejects_sent();
    expect(arrow_until_slot(d, kirby), "the OA row is focused again before the click");
    expect(d.click(("PLAYER" + std::to_string(kirby)).c_str()), "the host clicks that row");
    expect(
        mp::multiplayer_modal_kind() == mp::ModalKind::confirm &&
            mp::slot_for_player_id(lobby, kirby_id) == kirby && rejects_sent() == rejects_before,
        "a click on the row still asks before rejecting, and sends no reject"
    );
    expect(tab_until_name(d, "CHOICE2"), "Tab reaches No");
    d.key(kKeySpace);
    expect(
        mp::multiplayer_modal_kind() == mp::ModalKind::none &&
            mp::slot_player(lobby, kirby).player_id == kirby_id &&
            mp::slot_player(lobby, kirby).status == kirby_status,
        "declining the question leaves the player in the room"
    );

    // The row is not a Tab stop, so the first Tab lands on the first stop and
    // shows the ring. The walk is the player's own row, then the options.
    expect(arrow_until_slot(d, kirby), "a remote row is focused before Tab");
    const auto expected = battle_tab_stops();
    const auto walked_tab = tab_cycle(d);
    if (walked_tab != expected) {
        std::fprintf(stderr, "tab: %s\n", join_names(walked_tab).c_str());
        std::fprintf(stderr, "expected: %s\n", join_names(expected).c_str());
    }
    expect(walked_tab == expected, "Tab walks the battle room and skips the other players' rows");
    for (const auto& name : walked_tab)
        expect(name.rfind("PLAYER", 0) != 0, "Tab does not stop on a player's row");
    expect_shift_tab(d, "Shift+Tab undoes one step of the battle room");

    const auto logo = "LOGO" + std::to_string(static_cast<int>(local));
    expect(tab_until_name(d, logo), "Tab reaches the player's colour");
    const auto colour_before = mp::local_info(lobby).color;
    const auto sent_at_colour = mp::multiplayer_loopback().sent_count;
    d.key(kKeyRight);
    const auto sent_by_right = mp::multiplayer_loopback().sent_count - sent_at_colour;
    const auto colour_right = mp::local_info(lobby).color;
    expect(
        colour_right != colour_before && focused_name() == logo,
        "Right moves the colour to the next one and stays on it"
    );
    d.key(kKeyLeft);
    const auto sent_by_left =
        mp::multiplayer_loopback().sent_count - sent_at_colour - sent_by_right;
    expect(
        mp::local_info(lobby).color != colour_right && sent_by_left == sent_by_right &&
            focused_name() == logo,
        "Left moves the colour on in the same way"
    );
    const auto sent_at_click = mp::multiplayer_loopback().sent_count;
    expect(d.click(logo.c_str()), "a click on the colour");
    expect(
        mp::multiplayer_loopback().sent_count - sent_at_click == sent_by_right,
        "the colour key sends what the click sends"
    );

    // A move that stays inside one pixel keeps the ring, as the layer keeps
    // the ring it draws: the pixel is the one that holds the point.
    d.move_between_pixels(20.2F, 20.2F);
    d.key(kKeyTab, kKeyShift);
    d.key(kKeyTab);
    expect(focused_name() == logo, "Shift+Tab and Tab return to the colour with the ring");
    d.move_between_pixels(20.8F, 20.8F);
    const auto colour_in_pixel = mp::local_info(lobby).color;
    d.key(kKeyRight);
    expect(
        mp::local_info(lobby).color != colour_in_pixel && focused_name() == logo,
        "a move inside one pixel keeps the ring, so Right still moves the colour"
    );

    d.pointer(oa::app::ScreenInputKind::pointer_move, 4, 4);
    d.pointer(oa::app::ScreenInputKind::pointer_move, 12, 12);
    const auto colour_held = mp::local_info(lobby).color;
    const auto sent_held = mp::multiplayer_loopback().sent_count;
    d.key(kKeyRight);
    expect(
        mp::local_info(lobby).color == colour_held &&
            mp::multiplayer_loopback().sent_count == sent_held && focused_name() != logo,
        "after the pointer moves, Right leaves the colour and sends nothing"
    );

    expect(tab_until_name(d, "METAL"), "Tab reaches Metal");
    const auto* metal = control("METAL");
    expect(metal != nullptr && !metal->grayed, "the host's Metal takes a key");
    if (metal != nullptr) {
        const auto knob = metal->scroll.knob;
        d.key(kKeyRight);
        expect(metal->scroll.knob > knob && focused_name() == "METAL", "Right steps Metal");
        d.key(kKeyHome);
        expect(
            metal->scroll.knob == 0 && focused_name() == "METAL", "Home returns Metal to its start"
        );
        d.pointer(oa::app::ScreenInputKind::pointer_move, 4, 4);
        const auto at_metal = focused_name();
        d.key(kKeyF6);
        expect(focused_name() == at_metal, "F6 leaves the focus where it is");
        const auto knob_again = metal->scroll.knob;
        d.key(kKeyRight);
        expect(
            metal->scroll.knob > knob_again && focused_name() == "METAL",
            "Right steps Metal once F6 has shown the ring"
        );
    }

    // Return on the Mutators button is taken by that button, and the layer
    // hides the ring. The room reads the layer, so the next Down walks as it
    // did before Next button and does not land on another player's row.
    expect(tab_until_name(d, "MESSAGE"), "Next button returns to the chat line");
    d.host.ring_shown = false;
    d.key(kKeyDown);
    expect(
        focused_name().rfind("PLAYER", 0) != 0,
        "Down after the ring is hidden does not stick on another player's row"
    );

    mp::panel_set_grayed(mp::multiplayer_panel(), "CHEATING", true);
    expect(
        mp::panel_find(mp::multiplayer_panel(), "CHEATING") != mp::kNoControl,
        "Cheats stays on the panel when it is greyed"
    );
    const auto without_cheats = battle_tab_stops();
    mp::multiplayer_panel().focus = mp::kNoControl;
    const auto greyed_walk = tab_cycle(d);
    if (greyed_walk != without_cheats) {
        std::fprintf(stderr, "greyed tab: %s\n", join_names(greyed_walk).c_str());
        std::fprintf(stderr, "expected: %s\n", join_names(without_cheats).c_str());
    }
    expect(
        std::find(greyed_walk.begin(), greyed_walk.end(), "CHEATING") == greyed_walk.end() &&
            greyed_walk == without_cheats,
        "Tab skips Cheats while it is greyed"
    );
    const auto sent_at_grey = mp::multiplayer_loopback().sent_count;
    mp::multiplayer_panel().focus = mp::panel_find(mp::multiplayer_panel(), "CHEATING");
    d.key(kKeyReturn);
    expect(
        mp::multiplayer_loopback().sent_count == sent_at_grey,
        "Return on greyed Cheats sends nothing"
    );

    d.host.strings["open-annihilation.access.always-show-focus"] = "1";
    mp::multiplayer_reset();
    if (!host_battleroom(d, "Shown", "Host"))
        return;
    d.frame();
    expect(focused_name() == "MESSAGE", "the chat line is focused when the ring is shown at open");
    d.key(kKeyDown);
    expect(
        focused_name() == "MESSAGE",
        "with Always show focus, Down reads other players, and none are seated"
    );
    d.pointer(oa::app::ScreenInputKind::pointer_move, 3, 3);
    d.pointer(oa::app::ScreenInputKind::pointer_move, 9, 9);
    d.key(kKeyDown);
    expect(
        focused_name() != "MESSAGE",
        "once the pointer hides the ring, Down walks on from the chat line"
    );

    // Escape is the room's way back while the ring shows, as it is without.
    d.key(kKeyTab);
    d.key(kKeyEscape);
    (void)d.follow(mp::kScreenGameList, "Escape leaves the battle room while the ring shows");
}

/// The battle room's own row, other rows, chat line and lit edge stand as in
/// 3.1c. Every place and colour is read from the original's own screen, with
/// a host named Host.
void check_room_drawn_as_original(Driver& d, const Art& art) {
    if (!host_battleroom(d, "Duel", "Host"))
        return;
    auto& panel = mp::multiplayer_panel();
    auto& lobby = mp::multiplayer_lobby();
    const auto& small = art.screen.label_font;
    d.frame();
    expect(
        shows_text_in(d, art, small, "Host", 9, 71, 24),
        "the player's own name stands at the left of its row, lit"
    );
    expect(
        shows_text_in(d, art, small, "UNUSED", 39, 91),
        "an unused row's word is in the small letters, in the middle of its button"
    );
    // The chat line's cursor: a bar at its left end that does not blink.
    const Rgb bar{144, 176, 168};
    const auto cursor_at = [&](int32_t x) {
        for (int32_t y = 444; y <= 458; ++y)
            if (!pixel_is(d, x, y, bar))
                return false;
        return shows_background(d, art, x, 443, 1, 1) && shows_background(d, art, x, 459, 1, 1);
    };
    expect(cursor_at(21), "the empty chat line has a bar for a cursor");
    expect(shows_background(d, art, 22, 444, 100, 15), "and nothing else");

    // The button pressed last is lit round its edge, and the chat line's
    // cursor goes until something is typed.
    const auto* side = control("SIDE0");
    if (side == nullptr)
        return;
    const auto edge = [&] { return pixel_at(d, side->x - 1, side->y + side->height / 2); };
    const Rgb unlit = edge();
    d.pointer_click(side->x + side->width / 2, side->y + side->height / 2);
    d.frame();
    expect(focused_name() == "SIDE0" && edge() != unlit, "the button pressed has its lit edge");
    expect(shows_background(d, art, 21, 444, 100, 15), "the chat line has no cursor then");
    d.text("hi");
    d.frame();
    expect(
        focused_name() == "MESSAGE" && mp::panel_text(panel, "MESSAGE") == "hi" && edge() == unlit,
        "what is typed after a press goes to the chat line, and the edge is dark again"
    );
    expect(
        shows_text_in(d, art, art.screen.font, "hi", 21, 444, 30),
        "what is typed is lit, from the box's left edge"
    );
    expect(
        cursor_at(21 + static_cast<int32_t>(oa::formats::fnt::measure_text(art.screen.font, "hi"))),
        "the cursor stands after what is typed"
    );
    // Backspace and a letter the layout binds to a focus command are the chat
    // line's after a press too.
    d.pointer_click(side->x + side->width / 2, side->y + side->height / 2);
    d.key(0x08);
    expect(
        focused_name() == "MESSAGE" && mp::panel_text(panel, "MESSAGE") == "h",
        "Backspace after a press takes the chat line's last character away"
    );
    d.pointer_click(side->x + side->width / 2, side->y + side->height / 2);
    bind_focus(d.host, 'n', 0, "ui.menu-focus-next");
    d.key('n');
    d.text("n");
    expect(
        focused_name() == "MESSAGE" && mp::panel_text(panel, "MESSAGE") == "hn",
        "a letter bound to Next button types in the chat line after a press"
    );
    d.host.focus_overrides.clear();
    mp::panel_set_text(panel, "MESSAGE", "");
    expect(tab_until_name(d, "SIDE0"), "Next button reaches the side");
    d.text("x");
    expect(
        focused_name() == "SIDE0" && mp::panel_text(panel, "MESSAGE").empty(),
        "a button the keys moved to keeps the focus, and typing goes nowhere"
    );

    // Another player: its size is a label where the original has it. The
    // computer player it runs has n/a there.
    expect(mp::lobby_add_player(lobby, 0x700, "Join"), "a player joins");
    auto* joined = mp::slot_info(lobby, mp::slot_for_player_id(lobby, 0x700));
    if (joined == nullptr)
        return;
    joined->state = mp::kInfoStatePlaying;
    joined->screen_width = 640;
    joined->screen_height = 480;
    lobby.game->gui_flags |= 1U;
    d.frame();
    d.frame();
    expect(
        shows_text_in(d, art, small, "640x480", 320, 91),
        "another player's resolution stands where the original has it"
    );
    expect(
        shows_text_in(d, art, small, "Join", 47, 91), "another player's name is in small letters"
    );
    joined->state = mp::kInfoStateDefeated;
    lobby.game->gui_flags |= 1U;
    d.frame();
    d.frame();
    expect(
        mp::panel_text(panel, "RES1") == "n/a" && shows_text_in(d, art, small, "n/a", 332, 91),
        "another machine's computer player has n/a under Resolution"
    );
    // The player's own Go? light holds R in the original: AI:Third underlines
    // nothing there beside players named Host and Third.
    expect(mp::lobby_add_player(lobby, 0x701, "RR"), "a player named by R alone joins");
    lobby.game->gui_flags |= 1U;
    d.frame();
    d.frame();
    const auto* named = control("PLAYER2");
    expect(
        named != nullptr && mp::panel_text(panel, "PLAYER2") == "RR" && named->quick_key == 0,
        "no row takes the letter the player's own Go? light holds"
    );
}

/// The lines the modern fonts were asked for, in order, with their sizes.
struct AskedLines {
    std::vector<std::pair<std::string, int32_t>> lines{};
};

/// Two players whose names are sixteen wide letters, alike up to the last, each
/// show every letter in their rows: the local player's label and the other's button.
void check_wide_names_shown_whole(Driver& d) {
    const std::string own = "WWWWWWWWWWWWWWWW";
    const std::string other = "WWWWWWWWWWWWWWWM";
    if (!host_battleroom(d, "Wide", "Host"))
        return;
    auto& lobby = mp::multiplayer_lobby();
    constexpr uint32_t kGuest = 0x4321;
    expect(mp::lobby_add_player(lobby, kGuest, other.c_str()), "a guest of sixteen letters joins");
    const auto slot = mp::slot_for_player_id(lobby, kGuest);
    const auto local = mp::slot_for_player_id(lobby, mp::local_player(lobby).player_id);
    expect(slot >= 0 && local >= 0, "both have a slot");
    if (slot < 0 || local < 0)
        return;
    std::snprintf(
        mp::slot_player(lobby, local).name,
        sizeof(mp::slot_player(lobby, local).name),
        "%s",
        own.c_str()
    );
    lobby.game->gui_flags |= 1U;
    AskedLines asked;
    oa::present::GameTextHooks hooks{};
    hooks.context = &asked;
    // Letters twelve pixels wide and eight high, at the game font's size.
    hooks.draw = [](void* context,
                    std::string_view text,
                    oa::present::TextFace,
                    int32_t,
                    int32_t size) -> std::shared_ptr<const oa::present::TextMask> {
        static_cast<AskedLines*>(context)->lines.emplace_back(std::string(text), size);
        auto mask = std::make_shared<oa::present::TextMask>();
        mask->advance = static_cast<int32_t>(text.size()) * 12 * size / 100;
        mask->width = mask->advance;
        for (int32_t count = 1; count <= static_cast<int32_t>(text.size()); ++count)
            mask->character_ends.push_back(count * 12 * size / 100);
        mask->height = std::max(1, 8 * size / 100);
        mask->baseline = mask->height;
        mask->alpha.assign(
            static_cast<std::size_t>(mask->width) * static_cast<std::size_t>(mask->height), 255
        );
        return mask;
    };
    const auto before = oa::present::game_text_hooks();
    oa::present::set_game_text_hooks(hooks);
    d.frame();
    d.frame();
    oa::present::set_game_text_hooks(before);
    expect(
        mp::panel_text(mp::multiplayer_panel(), "PLAYER" + std::to_string(local)) == own &&
            mp::panel_text(mp::multiplayer_panel(), "PLAYER" + std::to_string(slot)) == other,
        "the rows hold both names"
    );
    // A name's two rows are drawn one after the other, at one size.
    const auto whole = [&](const std::string& name) {
        for (std::size_t at = 1; at < asked.lines.size(); ++at)
            if (asked.lines[at - 1].second == asked.lines[at].second &&
                asked.lines[at - 1].first + asked.lines[at].first == name)
                return true;
        return false;
    };
    expect(whole(own), "the local player's name is drawn whole");
    expect(whole(other), "the other player's name is drawn whole");
}

/// Presses a player's row, says no to the question that asks, leaves the row by
/// the arrow keys and comes back, with and without the focus ring: the row then
/// keeps the focus when something is typed, as a control the keys moved to does.
void check_arrows_back_to_pressed_row(Driver& d) {
    if (!host_battleroom(d, "Back", "Host"))
        return;
    auto& panel = mp::multiplayer_panel();
    auto& lobby = mp::multiplayer_lobby();
    const auto first = seat_remote(lobby, 0x711, "Ann", {});
    const auto second = seat_remote(lobby, 0x712, "Ben", {});
    expect(first > 0 && second > first, "two players join");
    lobby.game->gui_flags |= 1U;
    d.frame();
    d.frame();
    const std::string row = "PLAYER" + std::to_string(first);
    const auto press_row = [&] {
        const auto* control_pressed = control(row);
        expect(control_pressed != nullptr, "the player has a row");
        if (control_pressed == nullptr)
            return;
        d.pointer_click(
            control_pressed->x + control_pressed->width / 2,
            control_pressed->y + control_pressed->height / 2
        );
        expect(
            mp::multiplayer_modal_kind() == mp::ModalKind::confirm && d.click("CHOICE2"),
            "the host is asked whether to reject the player, and says no"
        );
    };
    for (const bool ring : {false, true}) {
        press_row();
        expect(focused_name() == row, "a press on a player's row gives it the focus");
        d.host.ring_shown = ring;
        d.key(kKeyRight);
        expect(focused_name() != row, "an arrow leaves the row pressed");
        d.key(kKeyLeft);
        expect(focused_name() == row, "the other arrow comes back to it");
        d.text("x");
        expect(
            focused_name() == row && mp::panel_text(panel, "MESSAGE").empty(),
            ring ? "with the ring, a row the arrows came back to keeps the focus"
                 : "without the ring, a row the arrows came back to keeps the focus"
        );
        mp::panel_set_text(panel, "MESSAGE", "");
    }
}

/// The client's Tab order leaves out the host's greyed controls, which stay
/// on the panel, and Return on one of them sends nothing.
void check_client_keys(Driver& d) {
    const auto expected = battle_tab_stops();
    mp::multiplayer_panel().focus = mp::kNoControl;
    const auto walked = tab_cycle(d);
    if (walked != expected) {
        std::fprintf(stderr, "client tab: %s\n", join_names(walked).c_str());
        std::fprintf(stderr, "expected: %s\n", join_names(expected).c_str());
    }
    expect(walked == expected, "Tab walks the client's battle room");
    expect_shift_tab(d, "Shift+Tab undoes one step for the client");
    for (const auto& name : walked)
        expect(name.rfind("PLAYER", 0) != 0, "the client's Tab does not stop on a player's row");
    expect(
        mp::panel_find(mp::multiplayer_panel(), "COMMANDER") != mp::kNoControl &&
            std::find(walked.begin(), walked.end(), "COMMANDER") == walked.end(),
        "the client's commander stays on the panel and out of Tab's order"
    );
    expect(
        mp::panel_find(mp::multiplayer_panel(), "METAL") != mp::kNoControl &&
            std::find(walked.begin(), walked.end(), "METAL") == walked.end(),
        "the client's Metal stays on the panel and out of Tab's order"
    );
    expect(
        std::find(walked.begin(), walked.end(), "PREVMENU") != walked.end(),
        "Tab reaches the client's Previous Menu"
    );
    const auto* metal = control("METAL");
    const auto sent_at_metal = mp::multiplayer_loopback().sent_count;
    if (metal != nullptr) {
        const auto knob = metal->scroll.knob;
        mp::multiplayer_panel().focus = mp::panel_find(mp::multiplayer_panel(), "METAL");
        d.key(kKeyRight);
        expect(
            metal->scroll.knob == knob && mp::multiplayer_loopback().sent_count == sent_at_metal,
            "Right on the client's Metal sends nothing and leaves the knob"
        );
    }
    const auto sent_at_option = mp::multiplayer_loopback().sent_count;
    mp::multiplayer_panel().focus = mp::panel_find(mp::multiplayer_panel(), "COMMANDER");
    d.key(kKeyReturn);
    expect(
        mp::multiplayer_loopback().sent_count == sent_at_option,
        "Return on the client's commander sends nothing"
    );
}

/// Tab, Shift+Tab, Up, Down and Return on the provider list, the address,
/// the game list and the new-game screen.
void check_connection_keys(Driver& d) {
    d.host.strings.erase("open-annihilation.access.always-show-focus");
    mp::multiplayer_reset();
    d.go(mp::kScreenProviders);
    expect(focused_name() == "SELECT", "Select keeps the focus as the provider list opens");
    const auto* providers = control("DPLAY");
    expect(providers != nullptr, "the provider list is on the screen");
    if (providers == nullptr)
        return;
    const auto provider_selection = providers->list_selection;
    d.key(kKeyUp);
    d.key(kKeyDown);
    expect(focused_name() == "SELECT", "Up and Down leave the provider screen's focus");
    expect(
        providers->list_selection == provider_selection,
        "the provider list stays until it is focused"
    );
    const auto provider_stops = tab_cycle(d);
    if (!cyclic_order(provider_stops, {"DPLAY", "SELECT", "PREVMENU"}))
        std::fprintf(stderr, "providers: %s\n", join_names(provider_stops).c_str());
    expect(
        cyclic_order(provider_stops, {"DPLAY", "SELECT", "PREVMENU"}),
        "Tab walks the provider list, Select and Previous Menu"
    );
    expect_shift_tab(d, "Shift+Tab undoes one step of the provider screen");
    expect(tab_until_name(d, "DPLAY"), "Tab reaches the provider list");
    const auto* provider_list = control("DPLAY");
    if (provider_list != nullptr &&
        provider_list->list_selection + 1 < static_cast<int32_t>(provider_list->items.size())) {
        const auto at = provider_list->list_selection;
        d.key(kKeyDown);
        expect(
            provider_list->list_selection == at + 1 && focused_name() == "DPLAY",
            "Down steps the provider list"
        );
        d.key(kKeyUp);
        expect(
            provider_list->list_selection == at && focused_name() == "DPLAY",
            "Up steps back on the provider list"
        );
        // Each press is one step. A held Down is handed to the screen as one
        // press per repeat, at the player's delay and rate.
        if (at + 3 < static_cast<int32_t>(provider_list->items.size())) {
            d.key(kKeyDown);
            d.key(kKeyDown);
            d.key(kKeyDown);
            expect(
                provider_list->list_selection == at + 3 && focused_name() == "DPLAY",
                "three Downs step the provider list three rows"
            );
            d.key(kKeyUp);
            d.key(kKeyUp);
            d.key(kKeyUp);
            expect(
                provider_list->list_selection == at && focused_name() == "DPLAY",
                "three Ups restore the provider list"
            );
        }
    }
    expect(tab_until_name(d, "SELECT"), "Tab returns to Select");
    // Row 1 is TCP/IP. Up and Down put the selection back where the list opened.
    if (auto* chosen = mp::panel_control(mp::multiplayer_panel(), "DPLAY"))
        chosen->list_selection = 1;
    d.host.sounds.clear();
    d.key(kKeySpace);
    expect(
        d.host.requested == mp::kScreenTcp && d.played("BigButton"),
        "Space on Select presses it, sound and all"
    );
    d.go(mp::kScreenProviders);
    if (auto* chosen = mp::panel_control(mp::multiplayer_panel(), "DPLAY"))
        chosen->list_selection = 1;
    d.key(kKeyReturn);
    if (!d.follow(mp::kScreenTcp, "Return on Select opens the address"))
        return;

    expect(focused_name() == "ADDRESS", "the address line keeps the focus");
    d.key(kKeyUp);
    d.key(kKeyDown);
    expect(focused_name() == "ADDRESS", "Up and Down leave the address line");
    const auto address_stops = tab_cycle(d);
    if (!cyclic_order(address_stops, {"ADDRESS", "OK"}))
        std::fprintf(stderr, "address: %s\n", join_names(address_stops).c_str());
    expect(cyclic_order(address_stops, {"ADDRESS", "OK"}), "Tab walks the address and OK");
    expect_shift_tab(d, "Shift+Tab undoes one step of the address");
    expect(tab_until_name(d, "OK"), "Tab reaches OK without pressing the address");
    mp::panel_set_text(mp::multiplayer_panel(), "ADDRESS", "127.0.0.1");
    d.key(kKeyReturn);
    if (!d.follow(mp::kScreenGameList, "Return on OK opens the game list"))
        return;

    expect(focused_name() == "GAMENAME", "the game list keeps the focus");
    // The host can choose a control with the pad without sending Tab.
    // Update refreshes the list, while the screen's own Return opens New.
    auto& panel = mp::multiplayer_panel();
    panel.focus = mp::panel_find(panel, "UPDATE");
    d.host.chosen = true;
    for (int press = 0; press < 2; ++press) {
        d.key(kKeyReturn);
        expect(
            !d.host.requested && focused_name() == "UPDATE",
            "the host's choice of Update survives Return"
        );
    }
    d.move_between_pixels(1.0F, 0.0F);
    d.key(kKeyReturn);
    expect(d.host.requested == mp::kScreenNewGame, "a pointer move restores New");
    d.go(mp::kScreenGameList);
    const auto game_stops = tab_cycle(d);
    if (!cyclic_order(game_stops, {"GAMENAME", "STARTNEW"}))
        std::fprintf(stderr, "games: %s\n", join_names(game_stops).c_str());
    expect(
        cyclic_order(game_stops, {"GAMENAME", "STARTNEW"}),
        "Tab walks the game list and Start a new game"
    );
    expect_shift_tab(d, "Shift+Tab undoes one step of the game list");
    auto& listed = mp::multiplayer_loopback();
    for (uint8_t game = 0; game < 2; ++game) {
        mp::SessionEntry entry{};
        entry.instance_guid[0] = static_cast<uint8_t>(70 + game);
        const auto title = "Listed " + std::to_string(game);
        std::snprintf(
            entry.name, sizeof(entry.name), "%-16.16s%-15.15s", title.c_str(), "Seven Islands"
        );
        entry.max_players = 10;
        mp::PlayerSetupInfo info{};
        info.options = 2 | mp::option::watching_allowed;
        info.version_major = 3;
        std::memcpy(
            entry.user, reinterpret_cast<const uint8_t*>(&info) + mp::kSessionUserInfoOffset, 16
        );
        expect(mp::loopback_add_session(listed, entry), "a game is listed for the keys");
    }
    d.key('u');
    d.await_search();
    expect(tab_until_name(d, "GAMENAME"), "Tab returns to the game list");
    const auto* games = control("GAMENAME");
    expect(games != nullptr && games->items.size() >= 2, "two games are listed");
    if (games != nullptr && games->items.size() >= 2) {
        d.host.requested.reset();
        const auto sent_before_step = listed.sent_count;
        const auto at = games->list_selection;
        d.key(kKeyDown);
        expect(
            games->list_selection != at && focused_name() == "GAMENAME" &&
                !d.host.requested.has_value() && listed.sent_count == sent_before_step,
            "Down selects the next game and does not join it"
        );
    }
    expect(tab_until_name(d, "STARTNEW"), "Tab reaches Start a new game");
    d.host.requested.reset();
    d.host.sounds.clear();
    d.key(kKeySpace);
    expect(
        d.host.requested == mp::kScreenNewGame && d.played("BigButton"),
        "Space on Start a new game presses it"
    );
    d.go(mp::kScreenGameList);
    expect(tab_until_name(d, "STARTNEW"), "Tab reaches Start a new game again");
    d.key(kKeyReturn);
    if (!d.follow(mp::kScreenNewGame, "Return on Start a new game opens it"))
        return;

    // No name has the keyboard as the screen opens: the light is on Next,
    // which N, Return and Space press, and P goes back.
    expect(focused_name() == "OK", "the new game opens with the light on Next");
    d.key(kKeyUp);
    d.key(kKeyDown);
    expect(focused_name() == "OK", "Up and Down leave the light on Next");
    for (const uint32_t code : {static_cast<uint32_t>('n'), kKeyReturn, kKeySpace}) {
        auto& shown = mp::multiplayer_panel();
        mp::panel_set_text(shown, "GAMENAME", "");
        shown.focus = mp::panel_find(shown, "OK");
        d.host.sounds.clear();
        d.key(code);
        expect(
            d.played("BigButton") && focused_name() == "GAMENAME",
            "N, Return and Space press Next, which asks for the missing name"
        );
        d.text(code == kKeyReturn ? "" : code == kKeySpace ? " " : "n");
        expect(
            mp::panel_text(shown, "GAMENAME").empty(), "the key that pressed Next types nothing"
        );
        oa::ui::frontend_dialogs::reset_dialogs();
    }
    for (const uint32_t code : {static_cast<uint32_t>('p'), kKeyEscape}) {
        d.go(mp::kScreenNewGame);
        d.host.requested.reset();
        d.host.sounds.clear();
        d.key(code);
        expect(
            d.host.requested == mp::kScreenGameList && d.played("Previous"),
            "P and Escape go back with Previous's sound"
        );
    }
    // Escape goes back from a name too, once a letter was typed there.
    d.go(mp::kScreenNewGame);
    expect(tab_until_name(d, "GAMENAME"), "Tab reaches the game's name");
    d.key('x');
    d.text("x");
    d.host.requested.reset();
    d.key(kKeyEscape);
    expect(d.host.requested == mp::kScreenGameList, "Escape goes back from a typed name");
    d.go(mp::kScreenNewGame);
    const auto new_stops = tab_cycle(d);
    const std::vector<std::string> new_order = {"GAMENAME", "NICKNAME", "PASSWORD", "OK", "CANCEL"};
    if (!cyclic_order(new_stops, new_order))
        std::fprintf(stderr, "new game: %s\n", join_names(new_stops).c_str());
    expect(
        cyclic_order(new_stops, new_order),
        "Tab walks the new game's name, nickname, password, OK and Cancel"
    );
    expect_shift_tab(d, "Shift+Tab undoes one step of the new game");
}

/// The bound clock reads back, and the clock's time follows it; unbinding
/// leaves the steady clock.
void check_bound_clock() {
    const mp::LobbyClock kept = mp::multiplayer_clock();
    uint32_t held = 123'456;
    mp::multiplayer_bind_clock({&held, [](void* context) {
                                    return *static_cast<const uint32_t*>(context);
                                }});
    expect(mp::multiplayer_clock().context == &held, "the bound clock reads back");
    expect(mp::multiplayer_clock_ms() == 123'456, "the clock's time is the bound clock's");
    held = 124'000;
    expect(mp::multiplayer_clock_ms() == 124'000, "the clock's time follows the bound clock");
    mp::multiplayer_bind_clock({});
    expect(mp::multiplayer_clock().now_ms == nullptr, "unbinding leaves the steady clock");
    mp::multiplayer_bind_clock(kept);
}

/// A letter bound to Next button still types, and Next button moved to F7
/// walks where Tab walked. A layout that restates Tab walks as Tab does.
void check_rebound_keys(Driver& d) {
    d.host.focus_overrides.clear();
    d.host.strings.erase("open-annihilation.access.always-show-focus");
    mp::multiplayer_reset();
    d.go(mp::kScreenProviders);
    auto* providers = mp::panel_control(mp::multiplayer_panel(), "DPLAY");
    expect(providers != nullptr, "the provider list is up for a rebound key");
    if (providers == nullptr)
        return;
    providers->list_selection = 1;
    d.key(kKeyReturn);
    if (!d.follow(mp::kScreenTcp, "Return on Select opens the address for a rebound key"))
        return;

    expect(focused_name() == "ADDRESS", "the address line is focused for a rebound key");
    mp::panel_set_text(mp::multiplayer_panel(), "ADDRESS", "");
    bind_focus(d.host, static_cast<uint32_t>('a'), 0, "ui.menu-focus-next");
    d.key(static_cast<uint32_t>('a'));
    expect(focused_name() == "ADDRESS", "a letter bound to Next button stays in the address");
    expect(!d.host.ring_shown, "a letter typed into the address shows no ring");
    d.text("a");
    expect(
        mp::panel_text(mp::multiplayer_panel(), "ADDRESS") == "a",
        "that letter is typed into the address"
    );
    d.host.focus_overrides.clear();
    mp::panel_set_text(mp::multiplayer_panel(), "ADDRESS", "127.0.0.1");
    d.key(kKeyReturn);
    if (!d.follow(mp::kScreenGameList, "the game list opens for a rebound key"))
        return;

    expect(focused_name() == "GAMENAME", "the game list is focused for a rebound key");
    bind_focus(d.host, kKeyTab, 0, "ui.menu-focus-next");
    bind_focus(d.host, kKeyTab, kKeyShift, "ui.menu-focus-previous");
    const auto listed = focused_name();
    d.key(kKeyTab);
    expect(focused_name() != listed, "Tab still walks the game list when the layout restates it");
    d.key(kKeyTab, kKeyShift);
    expect(focused_name() == listed, "Shift+Tab still steps back when the layout restates it");
    d.host.focus_overrides.clear();

    bind_focus(d.host, kKeyTab, 0, "");
    bind_focus(d.host, kKeyTab, kKeyShift, "");
    bind_focus(d.host, kKeyF7, 0, "ui.menu-focus-next");
    const auto before_list = focused_name();
    d.key(kKeyTab);
    expect(focused_name() == before_list, "Tab no longer walks the game list");
    d.key(kKeyF7);
    expect(focused_name() != before_list, "F7 walks the game list when it is Next button");
    d.host.focus_overrides.clear();

    // A letter bound to Next button walks from the list to the nickname,
    // and the character its press sends is typed nowhere.
    expect(tab_until_name(d, "GAMENAME"), "Tab returns to the game list for a letter");
    const std::string nickname(mp::panel_text(mp::multiplayer_panel(), "NICKNAME"));
    bind_focus(d.host, static_cast<uint32_t>('j'), 0, "ui.menu-focus-next");
    d.key(static_cast<uint32_t>('j'));
    d.text("j");
    expect(
        focused_name() == "NICKNAME" &&
            mp::panel_text(mp::multiplayer_panel(), "NICKNAME") == nickname,
        "a letter bound to Next button walks to the nickname and types nothing there"
    );
    expect(d.host.ring_shown, "a letter that walks shows the ring");
    d.host.focus_overrides.clear();

    if (!d.click("STARTNEW") ||
        !d.follow(mp::kScreenNewGame, "the new game opens for a rebound key"))
        return;
    expect(tab_until_name(d, "GAMENAME"), "Tab reaches the new game's name for a rebound key");
    mp::panel_set_text(mp::multiplayer_panel(), "GAMENAME", "");
    bind_focus(d.host, static_cast<uint32_t>('a'), 0, "ui.menu-focus-next");
    d.key(static_cast<uint32_t>('a'));
    expect(focused_name() == "GAMENAME", "a letter bound to Next button stays in the game name");
    d.text("a");
    expect(
        mp::panel_text(mp::multiplayer_panel(), "GAMENAME") == "a",
        "that letter is typed into the game name"
    );
    d.host.focus_overrides.clear();

    mp::multiplayer_reset();
    if (!host_battleroom(d, "Rebound", "Host"))
        return;
    expect(focused_name() == "MESSAGE", "the chat line is focused for a rebound key");
    bind_focus(d.host, static_cast<uint32_t>('a'), 0, "ui.menu-focus-next");
    d.key(static_cast<uint32_t>('a'));
    expect(focused_name() == "MESSAGE", "a letter bound to Next button stays in the chat line");
    expect(!d.host.ring_shown, "a letter typed into the chat line shows no ring");
    d.text("a");
    expect(
        mp::panel_text(mp::multiplayer_panel(), "MESSAGE") == "a",
        "that letter is typed into the chat line"
    );
    d.key(kKeyDown);
    expect(
        focused_name() == "OUTPUT", "after a typed letter, Down keeps the walk it has before Tab"
    );
    d.key(kKeyUp);
    d.host.focus_overrides.clear();

    bind_focus(d.host, kKeyTab, 0, "");
    bind_focus(d.host, kKeyTab, kKeyShift, "");
    bind_focus(d.host, kKeyF7, 0, "ui.menu-focus-next");
    const auto before_room = focused_name();
    d.key(kKeyTab);
    expect(focused_name() == before_room, "Tab no longer walks the battle room");
    d.key(kKeyF7);
    expect(focused_name() != before_room, "F7 walks the battle room when it is Next button");
    d.host.focus_overrides.clear();
}

/// One button a mod's SELPROV.GUI adds, with no art of its own.
struct ModButton {
    const char* name{};
    uint32_t attributes{};
    int32_t stages{};
    int32_t y{};
};

// A five-stage button, one that flips its status on release and a hold
// button, each 120x20 at the left of SELPROV, under the providers' list.
constexpr ModButton kModButtons[] = {
    {"MODSTAGES", 0x1, 5, 260},
    {"MODFLIPS", 0x8, 0, 300},
    {"MODHOLDS", 0x12, 0, 340},
};
constexpr int32_t kModButtonX = 81;

/// Returns a GUI file's record of a button with no caption, as a mod writes it.
///
/// @param index the record's GADGET number
/// @param button the button
/// @return the record's text, its lines ended as the game's GUI files end them
std::string mod_button_record(int index, const ModButton& button) {
    const std::string end = "\r\n";
    return "[GADGET" + std::to_string(index) + "]" + end + "\t{" + end + "\t[COMMON]" + end +
           "\t\t{" + end + "\t\tid=1;" + end + "\t\tassoc=0;" + end + "\t\tname=" + button.name +
           ";" + end + "\t\txpos=" + std::to_string(kModButtonX) + ";" + end +
           "\t\typos=" + std::to_string(button.y) + ";" + end + "\t\twidth=120;" + end +
           "\t\theight=20;" + end + "\t\tattribs=" + std::to_string(button.attributes) + ";" + end +
           "\t\tcolorf=0;" + end + "\t\tcolorb=0;" + end + "\t\ttexturenumber=0;" + end +
           "\t\tfontnumber=0;" + end + "\t\tactive=1;" + end + "\t\tcommonattribs=0;" + end +
           "\t\thelp=;" + end + "\t\t}" + end + "\tstatus=0;" + end + "\ttext=;" + end +
           "\tquickkey=0;" + end + "\tgrayedout=0;" + end +
           "\tstages=" + std::to_string(button.stages) + ";" + end + "\t}" + end;
}

/// A mod's multiplayer panel draws a button without art of its own as the
/// panel's first draw binds it, as every other screen does: a button of more
/// stages than commongui.gaf draws takes the four-stage art and shows the
/// frame of its stage, and a button that flips its status on release or
/// holds takes BUTTONS0's frames of its size, the next frame while held.
///
/// @param data the installed game
void check_mod_panel_button_art(const std::filesystem::path& data) {
    const auto mod = oa::test::make_scratch_directory("oa-mod-selprov");

    struct Cleanup {
        std::filesystem::path folder;

        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove_all(folder, error);
        }
    } cleanup{mod};

    {
        const auto stock = oa::test::open_game_assets(data);
        const auto bytes = oa::test::read_game_file(stock, "guis/selprov.gui");
        std::string text(bytes.begin(), bytes.end());
        constexpr std::string_view total = "totalgadgets=6;";
        const auto at = text.find(total);
        expect(at != std::string::npos, "SELPROV.GUI declares its six gadgets");
        if (at == std::string::npos)
            return;
        text.replace(at, total.size(), "totalgadgets=9;");
        int index = 7;
        for (const auto& button : kModButtons)
            text += mod_button_record(index++, button);
        std::filesystem::create_directories(mod / "guis");
        std::ofstream(mod / "guis" / "selprov.gui", std::ios::binary) << text;
    }
    oa::AssetStore layered(std::vector<std::filesystem::path>{mod, data});
    const std::filesystem::path disc_roots[]{data};
    (void)layered.discover(oa::test::kGameRevision, disc_roots);
    mp::multiplayer_reset();
    Driver d(std::move(layered));
    d.go(mp::kScreenProviders);
    d.frame();
    const Art art =
        load_art(d.assets, "guis/selprov.gui", "bitmaps/selconnect2.pcx", "anims/selprov.gaf");
    const auto* four_stages = sequence(art.screen.shared_sprites, "stagebuttn4");
    const auto* buttons = sequence(art.screen.shared_sprites, "BUTTONS0");
    const auto* staged = control("MODSTAGES");
    const auto* flips = control("MODFLIPS");
    const auto* holds = control("MODHOLDS");
    expect(
        four_stages != nullptr && buttons != nullptr && staged != nullptr && flips != nullptr &&
            holds != nullptr,
        "the mod's buttons and commongui's art"
    );
    if (four_stages == nullptr || buttons == nullptr || staged == nullptr || flips == nullptr ||
        holds == nullptr)
        return;
    // BUTTONS0's group of four frames for a 120x20 button.
    std::size_t plain = buttons->frames.size();
    for (std::size_t index = 0; index < buttons->frames.size() && plain == buttons->frames.size();
         index += 4)
        if (buttons->frames[index].width == 120 && buttons->frames[index].height == 20)
            plain = index;
    expect(plain + 1 < buttons->frames.size(), "BUTTONS0 has frames for a 120x20 button");
    expect(
        shows_frame(d, art, four_stages, 0, staged), "a five-stage button shows its first stage"
    );
    expect(shows_frame(d, art, buttons, plain, flips), "a button that flips shows BUTTONS0");
    expect(shows_frame(d, art, buttons, plain, holds), "a hold button shows BUTTONS0");
    d.snapshot("selprov-mod-buttons");
    for (std::size_t stage = 1; stage < 4; ++stage) {
        expect(d.click("MODSTAGES"), "the five-stage button clicked");
        d.frame();
        expect(
            static_cast<std::size_t>(staged->stage) == stage,
            "a click takes the five-stage button to its next stage"
        );
        expect(
            shows_frame(d, art, four_stages, stage, staged),
            "the five-stage button shows the four-stage art's frame of its stage"
        );
    }
    d.snapshot("selprov-mod-buttons-stage-3");
    const int32_t held_x = holds->x + holds->width / 2;
    const int32_t held_y = holds->y + holds->height / 2;
    d.pointer(oa::app::ScreenInputKind::pointer_move, held_x, held_y);
    d.pointer(oa::app::ScreenInputKind::pointer_down, held_x, held_y);
    d.frame();
    expect(
        shows_frame(d, art, buttons, plain + 1, holds), "a held hold button shows the next frame"
    );
    d.pointer(oa::app::ScreenInputKind::pointer_up, held_x, held_y);
    d.frame();
}

/// The folder the restriction lists' checks save in.
std::filesystem::path g_lists_folder;

/// Reads a whole file; empty when there is none.
std::vector<uint8_t> file_bytes(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

/// Reads the 32-bit word at a byte of a list file, least significant byte first.
uint32_t word_at(const std::vector<uint8_t>& bytes, std::size_t at) {
    uint32_t word = 0;
    for (std::size_t index = 0; index < 4 && at + index < bytes.size(); ++index)
        word |= static_cast<uint32_t>(bytes[at + index]) << (8 * index);
    return word;
}

/// Finds the limit a list file holds for a unit; -2 when it names none.
int32_t list_limit(const std::vector<uint8_t>& bytes, uint32_t hash) {
    for (std::size_t at = 4; at + 8 <= bytes.size(); at += 8)
        if (word_at(bytes, at) == hash)
            return static_cast<int32_t>(word_at(bytes, at + 4));
    return -2;
}

/// Tells whether the dialog in front shows its own picture at a place, in
/// a part no control covers: the strip along its upper edge.
bool shows_dialog_picture(Driver& d, const char* picture, int32_t left, int32_t top) {
    const auto art = load_art(d.assets, "guis/savelist.gui", picture, "anims/commongui.gaf");
    const auto& image = art.screen.background;
    for (int32_t y = 0; y < 12; ++y)
        for (int32_t x = 0; x < 480; ++x) {
            const auto drawn =
                (static_cast<std::size_t>(top + y) * 640U + static_cast<std::size_t>(left + x)) *
                3U;
            const auto wanted =
                (static_cast<std::size_t>(y) * image.width + static_cast<std::size_t>(x)) * 3U;
            if (!std::equal(
                    image.rgb.begin() + static_cast<std::ptrdiff_t>(wanted),
                    image.rgb.begin() + static_cast<std::ptrdiff_t>(wanted + 3U),
                    d.surface.rgb.begin() + static_cast<std::ptrdiff_t>(drawn)
                ))
                return false;
        }
    return true;
}

/// Save List and Load List over the open Unit Restrictions, whose first unit
/// has no limit when this starts and when it ends.
void check_restriction_lists(Driver& d) {
    g_lists_folder = oa::test::make_scratch_directory("oa-restriction-lists");
    mp::multiplayer_bind_save_roots({nullptr, [](void*) {
                                         return oa::ui::frontend::SaveRoots{
                                             g_lists_folder, g_lists_folder / "SAVEGAME", {}
                                         };
                                     }});
    auto& lobby = mp::multiplayer_lobby();
    auto& restrict = mp::multiplayer_restrict();
    const auto kind = [] { return mp::multiplayer_modal_kind(); };
    const auto saved = [](const char* name) { return g_lists_folder / "SAVEGAME" / name; };
    d.frame();
    const auto behind = d.surface.rgb;

    // With no list saved Load List says so in the original's message box.
    expect(d.click("Load"), "Load List pressed");
    expect(kind() == mp::ModalKind::restrict, "Load List does not open without a list");
    expect(
        oa::ui::frontend_dialogs::dialog_kind() ==
                oa::ui::frontend_dialogs::DialogKind::message_box &&
            mp::multiplayer_message().empty(),
        "a message box says there are none"
    );
    while (oa::ui::frontend_dialogs::dialog_count() != 0)
        oa::ui::frontend_dialogs::close_dialog();

    const int32_t last = restrict.count - 1;
    const auto first_hash = lobby.units[restrict.entries[0].unit].fbi_hash;
    const auto last_hash = lobby.units[restrict.entries[last].unit].fbi_hash;
    restrict.entries[0].limit = 3;
    restrict.entries[last].limit = 12;

    expect(d.click("Save"), "Save List pressed");
    expect(kind() == mp::ModalKind::save_list, "Save List opens");
    if (kind() != mp::ModalKind::save_list)
        return;
    const auto* name = control("GAMENAME");
    expect(
        name != nullptr &&
            mp::multiplayer_panel().focus == mp::panel_find(mp::multiplayer_panel(), "GAMENAME") &&
            mp::control_text(*name).empty(),
        "with no list the name is empty and takes the keys"
    );
    expect(control("DELETE")->active == 0, "with no list there is nothing to delete");
    d.frame();
    d.snapshot("save-list");
    expect(shows_dialog_picture(d, "bitmaps/dsavelist.pcx", 81, 27), "Save List's own picture");
    // Round the window Unit Restrictions shows, darkened: no pixel lighter
    // than it was, and most of what was lit still lit.
    std::size_t lit = 0;
    std::size_t still_lit = 0;
    std::size_t lighter = 0;
    for (std::size_t y = 0; y < 480; ++y)
        for (std::size_t x = 0; x < 640; ++x) {
            if (y >= 27 && y < 447 && x >= 81 && x < 575)
                continue;
            const std::size_t at = (y * 640 + x) * 3;
            const auto sum = [at](const std::vector<uint8_t>& rgb) {
                return rgb[at] + rgb[at + 1] + rgb[at + 2];
            };
            const int before = sum(behind);
            const int now = sum(d.surface.rgb);
            lighter += now > before + 24 ? 1 : 0;
            if (before > 200) {
                ++lit;
                still_lit += now > 30 && now < before ? 1 : 0;
            }
        }
    expect(
        lit > 1000 && still_lit > lit * 9 / 10 && lighter < 100,
        "Unit Restrictions shows round Save List, darkened"
    );

    // The name takes a file name's characters alone, and Return saves.
    d.host.sounds.clear();
    d.text("na*vy/ 1?");
    expect(mp::control_text(*name) == "navy 1", "the name takes letters, digits and spaces");
    d.key(kKeyReturn);
    expect(kind() == mp::ModalKind::restrict, "Return saves and closes Save List");
    expect(d.played("Options"), "saving plays the original's sound");
    const auto bytes = file_bytes(saved("navy 1.LST"));
    expect(
        bytes.size() == 4U + 8U * static_cast<std::size_t>(restrict.count) &&
            word_at(bytes, 0) == static_cast<uint32_t>(lobby.unit_count - 1) &&
            list_limit(bytes, first_hash) == 3 && list_limit(bytes, last_hash) == 12,
        "the file holds every row's unit and limit"
    );

    // A second list, all without limit, is the one Load List then offers first.
    restrict.entries[0].limit = -1;
    restrict.entries[last].limit = -1;
    expect(d.click("Save"), "Save List pressed again");
    expect(mp::control_text(*control("GAMENAME")) == "navy 1", "the newest list is named");
    expect(control("DELETE")->active != 0, "a list can be deleted");
    mp::panel_set_text(mp::multiplayer_panel(), "GAMENAME", "all");
    expect(d.click("LOAD"), "Save pressed");
    expect(!file_bytes(saved("all.LST")).empty(), "the second list is written");
    std::filesystem::last_write_time(
        saved("navy 1.LST"),
        std::filesystem::last_write_time(saved("all.LST")) - std::chrono::hours(1)
    );

    // Load List brings the limits back, for a row out of sight as well.
    expect(d.click("Load"), "Load List pressed");
    expect(kind() == mp::ModalKind::load_list, "Load List opens");
    if (kind() != mp::ModalKind::load_list)
        return;
    expect(
        control("DELETE")->active == 0 && control("GAMENAME")->active == 0,
        "Load List has no Delete and no name"
    );
    d.frame();
    d.snapshot("load-list");
    expect(shows_dialog_picture(d, "bitmaps/dloadlist.pcx", 73, 30), "Load List's own picture");
    auto* lists = mp::panel_control(mp::multiplayer_panel(), "GAMES");
    expect(
        lists->items == std::vector<std::string>{"all", "navy 1"} && lists->list_selection == 0,
        "the lists are named, the newest first"
    );
    d.key(kKeyDown);
    expect(lists->list_selection == 1, "Down picks the next list");
    d.key(kKeyUp);
    expect(lists->list_selection == 0, "and Up the one before");
    d.pointer_click(
        73 + lists->x + 10, 30 + lists->y + lists->list_item_height + lists->list_item_height / 2
    );
    expect(lists->list_selection == 1, "a press picks a list");
    expect(kind() == mp::ModalKind::load_list, "one press does not load it");
    d.key(kKeyReturn);
    expect(kind() == mp::ModalKind::restrict, "Return loads the list and closes Load List");
    expect(
        restrict.entries[0].limit == 3 && restrict.entries[last].limit == 12,
        "the saved limits are back"
    );
    expect(mp::panel_text(mp::multiplayer_panel(), "COUNT0") == "3", "the first slider shows it");
    mp::UnitSyncRecord record{};
    (void)mp::unit_sync_lookup(lobby, last_hash, &record);
    expect(record.limit == 12, "the guests' record holds the limit of the row out of sight");

    // Space on the lists loads the picked one too, with OK's sound.
    expect(d.click("Load"), "Load List pressed for Space");
    d.host.sounds.clear();
    d.key(kKeySpace);
    expect(
        kind() == mp::ModalKind::restrict && d.played("Options"),
        "Space loads the list and closes Load List"
    );

    // Delete takes the picked list away and leaves the window open; Cancel
    // and an empty name close it and write nothing.
    expect(d.click("Save"), "Save List pressed to delete");
    d.host.sounds.clear();
    expect(d.click("DELETE"), "Delete pressed");
    expect(
        kind() == mp::ModalKind::save_list && !std::filesystem::exists(saved("all.LST")) &&
            std::filesystem::exists(saved("navy 1.LST")) && d.played("SMLBUTTON"),
        "Delete removes the picked list at once"
    );
    expect(mp::control_text(*control("GAMENAME")) == "navy 1", "the next list is picked");
    expect(
        mp::multiplayer_panel().focus == mp::panel_find(mp::multiplayer_panel(), "DELETE"),
        "the button pressed takes the lit edge from the name"
    );
    d.host.sounds.clear();
    expect(d.click("CANCEL"), "Cancel pressed");
    expect(
        kind() == mp::ModalKind::restrict && d.played("Previous"), "Cancel goes back to the limits"
    );
    expect(d.click("Save"), "Save List pressed for its letters");
    d.key('c');
    expect(
        kind() == mp::ModalKind::save_list, "a letter is the name's while the name has the keys"
    );
    d.pointer_click(2, 2);
    d.key('c');
    expect(kind() == mp::ModalKind::restrict, "after a press on nothing C is Cancel");
    expect(d.click("Save"), "Save List pressed to give no name");
    mp::panel_set_text(mp::multiplayer_panel(), "GAMENAME", "");
    d.key(kKeyReturn);
    expect(
        kind() == mp::ModalKind::restrict &&
            std::distance(
                std::filesystem::directory_iterator(g_lists_folder / "SAVEGAME"),
                std::filesystem::directory_iterator()
            ) == 1,
        "an empty name saves nothing and closes"
    );
    expect(d.click("Save"), "Save List pressed to delete the last list");
    expect(d.click("DELETE"), "Delete pressed on the last list");
    expect(
        !std::filesystem::exists(saved("navy 1.LST")) &&
            mp::control_text(*control("GAMENAME")) == "navy 1",
        "the last list's name stays in the box once the list is gone"
    );
    expect(d.click("LOAD"), "OK pressed on the name that stayed");
    expect(
        kind() == mp::ModalKind::restrict && std::filesystem::exists(saved("navy 1.LST")),
        "OK saves that list again"
    );

    // The question of leaving comes over a list window and goes back to it.
    expect(d.click("Load"), "Load List pressed once more");
    expect(mp::multiplayer_request_exit_confirm(), "the window's close is asked for");
    d.frame();
    expect(kind() == mp::ModalKind::exit_confirm, "the question opens over Load List");
    expect(d.click("CHOICE2"), "No pressed");
    expect(kind() == mp::ModalKind::load_list, "Load List is back in front");
    expect(d.click("CANCEL"), "Load List's Cancel pressed");
    expect(kind() == mp::ModalKind::restrict, "Unit Restrictions is back in front");

    mp::restrict_set_limits(
        lobby,
        restrict,
        mp::multiplayer_panel(),
        std::vector<int32_t>(static_cast<std::size_t>(restrict.count), -1)
    );
    mp::multiplayer_bind_save_roots({});
}

} // namespace

int main() {
    check_map_list_words();
    check_map_list_order();
    const std::filesystem::path data = oa::test::require_game_directory("the multiplayer screens");
    check_mod_panel_button_art(data);
    mp::multiplayer_reset();
    Driver d(data);
    for (ScreenId id = mp::kScreenProviders; id <= mp::kScreenBattleroom; ++id)
        expect(d.desc(id) != nullptr, "multiplayer screen registered");
    expect(d.registry.rejected == nullptr, "no registration rejected");

    // 3.1c's pointer is an hourglass while the address box is open, and the
    // arrow on the screens before and after it.
    std::vector<mp::ScreenPointer> pointers;
    mp::multiplayer_bind_pointer(&pointers, [](void* shown, mp::ScreenPointer pointer) {
        static_cast<std::vector<mp::ScreenPointer>*>(shown)->push_back(pointer);
    });

    // SELPROV
    d.go(mp::kScreenProviders);
    expect(
        !pointers.empty() && pointers.back() == mp::ScreenPointer::normal,
        "the list of connections shows the arrow"
    );
    auto* dplay = mp::panel_control(mp::multiplayer_panel(), "DPLAY");
    expect(dplay != nullptr && dplay->items.size() == 4, "four providers listed");
    d.frame();
    expect(d.drawn(), "SELPROV drawn");
    d.snapshot("selprov");
    // Four providers fit DPLAY's six rows, so its scroll bar and arrows stay hidden.
    {
        const Art provider_art =
            load_art(d.assets, "guis/selprov.gui", "bitmaps/selconnect2.pcx", "anims/selprov.gaf");
        const auto* bar = control("SLIDER");
        expect(
            dplay != nullptr && dplay->height == 96 && dplay->list_last_first == 0 &&
                bar != nullptr && bar->x == 578 && bar->y == 99 && bar->height == 101 &&
                bar->active == 0,
            "DPLAY is trimmed to 96 pixels and its bar is bound and hidden"
        );
        expect(
            shows_background(d, provider_art, 578, 89, 16, 121),
            "the hidden bar and its arrows leave the background as it is"
        );
        expect(
            mp::panel_hit(mp::multiplayer_panel(), 585, 94) == mp::kNoControl,
            "the hidden arrows take no clicks"
        );
    }
    // A double click is two presses in a row: a press anywhere else between
    // two presses on DPLAY's selected row ends the pair.
    {
        d.go(mp::kScreenProviders);
        auto* providers = mp::panel_control(mp::multiplayer_panel(), "DPLAY");
        expect(providers != nullptr, "SELPROV lists the providers again");
        if (providers != nullptr) {
            // Row 1 is TCP/IP.
            providers->list_selection = 1;
            const int32_t row_x = providers->x + providers->width / 2;
            const int32_t row_y = providers->y + providers->list_item_height + 3;
            d.pointer_click(row_x, row_y);
            d.pointer_click(585, 94);
            d.pointer_click(row_x, row_y);
            d.frame();
            expect(
                !d.host.requested.has_value(),
                "a press between two presses on the selected row is no double click"
            );
            d.pointer_click(row_x, row_y);
            d.frame();
            if (d.follow(mp::kScreenTcp, "two presses in a row on the selected row choose it") &&
                d.click("PREV"))
                d.follow(mp::kScreenProviders, "PREV returns to the provider list");
        }
    }
    dplay->list_selection = 1;
    expect(d.click("SELECT"), "SELECT clicked");
    if (!d.follow(mp::kScreenTcp, "TCP/IP provider opens the address dialog"))
        return 1;

    // TCP
    expect(mp::multiplayer_modal_kind() == mp::ModalKind::tcp, "TCP dialog stacked");
    expect(
        !pointers.empty() && pointers.back() == mp::ScreenPointer::hourglass,
        "the address box shows the hourglass"
    );
    mp::multiplayer_type(&d.ctx, "127.0.0.1");
    expect(mp::panel_text(mp::multiplayer_panel(), "ADDRESS") == "127.0.0.1", "address typed");
    d.frame();
    expect(d.drawn(), "TCP dialog drawn");
    // 3.1c's box covers columns 70 to 570 and rows 97 to 250 of a black screen.
    std::size_t lit_outside = 0;
    std::size_t lit_edge = 0;
    for (std::size_t y = 0; y < 480; ++y)
        for (std::size_t x = 0; x < 640; ++x) {
            const auto* rgb = &d.surface.rgb[(y * 640 + x) * 3];
            const bool black = rgb[0] == 0 && rgb[1] == 0 && rgb[2] == 0;
            if (x < 70 || x > 570 || y < 97 || y > 250)
                lit_outside += black ? 0U : 1U;
            else if (x == 70 || x == 570 || y == 97 || y == 250)
                lit_edge += black ? 0U : 1U;
        }
    expect(lit_outside == 0, "the address box is alone on a black screen");
    expect(lit_edge > 0, "the address box reaches the edges 3.1c gives it");
    d.snapshot("tcp");
    expect(d.click("OK"), "OK clicked");
    if (!d.follow(mp::kScreenGameList, "address accepted opens the game list"))
        return 1;
    expect(
        !pointers.empty() && pointers.back() == mp::ScreenPointer::normal,
        "the list of games shows the arrow again"
    );
    mp::multiplayer_bind_pointer(nullptr, nullptr);
    expect(d.host.strings["multiplayer|tcpaddr"] == "127.0.0.1", "address remembered");

    // SELGAME
    expect(mp::panel_control(mp::multiplayer_panel(), "GAMENAME")->items.empty(), "no games yet");
    d.frame();
    expect(d.drawn(), "SELGAME drawn");
    expect(
        shows_underlines(
            d,
            load_art(d.assets, "guis/selgame.gui", "bitmaps/selectgame2x.pcx", "anims/selgame.gaf"),
            kGameListUnderlines
        ),
        "SELGAME's buttons underline their quick keys where 3.1c does"
    );
    d.snapshot("selgame");
    expect(d.click("STARTNEW"), "STARTNEW clicked");
    if (!d.follow(mp::kScreenNewGame, "STARTNEW opens NEWMULTI"))
        return 1;

    // NEWMULTI
    mp::panel_set_text(mp::multiplayer_panel(), "GAMENAME", "");
    expect(d.click("OK"), "OK without a name");
    expect(
        box_text() == "You must enter a game name" && mp::multiplayer_message().empty(),
        "the game's own box asks for a game name"
    );
    d.frame();
    expect(d.drawn(), "NEWMULTI drawn with message");
    d.snapshot("newmulti");
    oa::ui::frontend_dialogs::reset_dialogs();
    mp::panel_set_text(mp::multiplayer_panel(), "GAMENAME", "Friday");
    mp::panel_set_text(mp::multiplayer_panel(), "NICKNAME", "");
    expect(d.click("OK"), "OK without a player name");
    expect(
        box_text() == "You must enter your name", "the game's own box asks for the player's name"
    );
    oa::ui::frontend_dialogs::reset_dialogs();
    mp::panel_set_text(mp::multiplayer_panel(), "GAMENAME", "");
    mp::multiplayer_panel().focus = mp::panel_find(mp::multiplayer_panel(), "GAMENAME");
    mp::multiplayer_type(&d.ctx, "Friday");
    mp::panel_set_text(mp::multiplayer_panel(), "NICKNAME", "Host");
    expect(d.click("OK"), "OK clicked");
    if (!d.follow(mp::kScreenBattleroom, "hosting opens the battleroom"))
        return 1;

    // BATTLEROOM (host)
    // The battle room setup ends with the label walk: LOUNGE2.GUI's MEMx (attribs 18)
    // and RESCTEXT (17) gain bit 8; the START button keeps its 65538.
    const auto& gadgets = mp::multiplayer_screen_layout().gadgets;
    const auto attribs = [&](const char* name) {
        for (const auto& gadget : gadgets)
            if (gadget.common.name == name)
                return gadget.common.attributes;
        return -1;
    };
    expect(attribs("MEMx") == 26 && attribs("RESCTEXT") == 25, "battleroom labels shadowed");
    expect(attribs("START") == 65538, "battleroom buttons unchanged");
    auto& lobby = mp::multiplayer_lobby();
    expect(mp::panel_text(mp::multiplayer_panel(), "PLAYER0") == "Host", "host row");
    expect((mp::local_info(lobby).role & mp::kRoleHost) != 0, "local player hosts");
    expect(mp::local_info(lobby).map_name[0] != '\0', "a multiplayer map is selected");
    d.frame();
    expect(d.drawn(), "BATTLEROOM drawn");
    d.snapshot("battleroom");

    // The host's row: a dark Go? light, the colour square with the version on
    // it, the CD icon; START behind its closed doors.
    const Art art = load_art(d.assets);
    expect(
        shows_underlines(d, art, kBattleRoomUnderlines),
        "the battle room underlines its buttons' and labels' quick keys where 3.1c does"
    );
    const auto key_of = [](const char* name) {
        const auto* found = control(name);
        return found != nullptr ? static_cast<int>(found->quick_key) : -1;
    };
    expect(
        key_of("PLAYER1") == 'U' && key_of("PLAYER2") == 0 && key_of("PLAYER9") == 0,
        "the first UNUSED row takes the one letter left of the word, as in 3.1c"
    );
    const auto* checkbox = sequence(art.screen.shared_sprites, "CHECKBOX");
    const auto* disc = sequence(art.screen.sprites, "CDx");
    const auto* doors = sequence(art.screen.sprites, "battlestart");
    const auto* sides = sequence(art.screen.sprites, "SIDEx");
    expect(
        checkbox != nullptr && disc != nullptr && doors != nullptr && sides != nullptr,
        "the battle room's art loads"
    );
    expect(shows_frame(d, art, checkbox, 0, control("READY0")), "the host's Go? light is dark");
    expect(
        shows_color(d, art, "LOGO0", mp::local_info(lobby).color, "3.1"),
        "the host's colour square shows its colour"
    );
    expect(shows_version(d, art, "LOGO0", "3.1"), "the host's version is centred on its square");
    expect(
        control("CD0") != nullptr && control("CD0")->active == 0 &&
            !shows_frame(d, art, disc, 0, control("CD0")),
        "the host's row shows no CD icon"
    );
    // In its place the host's row shows the OA badge, with no dot: the host's
    // rules are its own.
    if (const auto* host_disc = control("CD0")) {
        const auto box = badge_box(*host_disc);
        expect(
            pixel_is(d, box.x, box.y, kBadgeBorder),
            "the host's badge has its border at the top left"
        );
        expect(shows_badge_text(d, box), "the host's badge says OA in amber");
        expect(
            pixel_is(d, box.x + box.width - 1, box.y, kBadgeBorder),
            "the host's badge has its border at the top right: no dot"
        );
        mp::PresenceBadgeSpot spots[mp::kSlotCount]{};
        const auto count = mp::multiplayer_presence_badges(spots, mp::kSlotCount);
        expect(
            count == 1 && spots[0].slot == 0 && same_box(spots[0], box) && !spots[0].rules_differ,
            "multiplayer_presence_badges lists the host's badge at CD0's rectangle"
        );
    }
    expect(
        control("SIDE0") != nullptr &&
            shows_frame(d, art, sides, control("SIDE0")->stage, control("SIDE0")),
        "SIDE0 keeps its art"
    );
    // A side past the art shows its name on the bevel, and a side the art
    // has a frame for still shows that frame.
    if (sides != nullptr && control("SIDE0") != nullptr && sides->frames.size() > 1 &&
        sides->frames.size() < 7) {
        const auto saved_stage = control("SIDE0")->stage;
        const auto saved_side = mp::local_info(lobby).side;
        std::vector<std::string> names;
        for (int index = 0; index < 7; ++index)
            names.push_back("Ridge" + std::to_string(index));
        mp::multiplayer_bind_side_names(names);
        mp::multiplayer_bind_side_count(7);
        const auto past = static_cast<int32_t>(sides->frames.size());
        // The room's tick copies the local seat's side onto SIDE0 before the
        // draw, so the seat names the stage this frame should show. The bevel
        // colours are GUI palette entries 17 and 0 as the room's palette matches them.
        mp::local_info(lobby).side = static_cast<uint8_t>(past);
        mp::panel_set_stage(mp::multiplayer_panel(), "SIDE0", past);
        d.frame();
        const auto* named = control("SIDE0");
        const Box face = named != nullptr ? badge_box(*named) : Box{};
        const auto mapped = oa::remap_palette(art.screen.gui_palette, art.palette);
        const auto palette_rgb = [&](uint8_t index) {
            const auto entry = mapped[index];
            return Rgb{
                art.palette[entry * 4], art.palette[entry * 4 + 1], art.palette[entry * 4 + 2]
            };
        };
        const Rgb bevel_top = palette_rgb(17);
        const Rgb bevel_bottom = palette_rgb(0);
        bool caption_is_name = false;
        for (const auto& gadget : mp::multiplayer_drawn_layout().gadgets) {
            if (gadget.common.name != "SIDE0")
                continue;
            if (const auto* fields = std::get_if<oa::ui::gui_layout::ButtonFields>(&gadget.fields))
                caption_is_name = fields->text == names[static_cast<std::size_t>(past)];
        }
        expect(
            named != nullptr && caption_is_name && !shows_frame(d, art, sides, 0, named) &&
                pixel_is(d, face.x, face.y, bevel_top) &&
                pixel_is(d, face.x + face.width - 1, face.y + face.height - 1, bevel_bottom),
            "a side past the art shows its name on the bevel"
        );
        mp::local_info(lobby).side = static_cast<uint8_t>(1);
        mp::panel_set_stage(mp::multiplayer_panel(), "SIDE0", 1);
        d.frame();
        expect(
            shows_frame(d, art, sides, 1, control("SIDE0")),
            "SIDE0 at stage 1 still shows its art frame"
        );
        mp::local_info(lobby).side = saved_side;
        mp::multiplayer_bind_side_names({});
        mp::panel_set_stage(mp::multiplayer_panel(), "SIDE0", saved_stage);
        d.frame();
    }
    expect(shows_frame(d, art, doors, 0, control("battlestart")), "closed doors hide START");

    // The sliders lie between their arrows and are drawn from the shared
    // SLIDERS art, METAL and ENERGY at 1000 and MAXUNITS at 250.
    const auto* sliders = sequence(art.screen.shared_sprites, "SLIDERS");
    expect(sliders != nullptr && sliders->frames.size() == 20, "the shared SLIDERS art");
    const auto metal_index = mp::panel_find(mp::multiplayer_panel(), "METAL");
    const auto* metal = control("METAL");
    const bool metal_arrows = metal != nullptr && metal->scroll.back_arrow.width != 0 &&
                              metal->scroll.forward_arrow.width != 0;
    expect(
        metal_index != mp::kNoControl && metal != nullptr && metal->x == 519 &&
            metal->width == 102 && metal->scroll.range == 88 && metal->scroll.knob == 9 &&
            metal_arrows,
        "METAL is bound between its arrows"
    );
    if (metal == nullptr || !metal_arrows)
        return 1;
    expect(shows_at(d, art, sliders, kBackArrowFrame, 510, 24), "METAL's back arrow");
    expect(shows_at(d, art, sliders, kForwardArrowFrame, 621, 24), "METAL's forward arrow");
    expect(shows_at(d, art, sliders, kTrackFrame, 551, 24), "METAL's track");
    expect(shows_at(d, art, sliders, kTrackEndFrame, 605, 24), "METAL's track end");
    expect(shows_at(d, art, sliders, kKnobFrame, 531, 27), "METAL's knob at step 9");
    expect(shows_at(d, art, sliders, kKnobFrame, 531, 61), "ENERGY's knob at step 9");
    expect(shows_at(d, art, sliders, kKnobFrame, 608, 377), "MAXUNITS's knob at its last step");
    expect(shows_at(d, art, sliders, kTrackStartFrame, 519, 374), "MAXUNITS's track start");

    // The pointer on METAL, on a clock the test steps.
    const auto real_clock = lobby.services.tick;
    lobby.services.tick = stepped_clock;
    stepped_tick = 5000;
    const auto sent_before = mp::multiplayer_loopback().sent_count;
    d.pointer_click(625, 32);
    d.frame();
    expect(
        metal->scroll.knob == 10 && mp::panel_text(mp::multiplayer_panel(), "METALTEXT") == "1100",
        "a click on the forward arrow steps METAL once"
    );
    expect(mp::multiplayer_loopback().sent_count > sent_before, "the step is sent");
    d.pointer(oa::app::ScreenInputKind::pointer_down, 625, 32);
    d.frame();
    expect(metal->scroll.knob == 11, "a held arrow steps at once");
    expect(
        shows_at(d, art, sliders, kForwardArrowFrame + 1, 621, 24),
        "a held arrow shows its held face"
    );
    for (int wait = 0; wait < 14; ++wait) {
        ++stepped_tick;
        d.frame();
    }
    expect(metal->scroll.knob == 11, "a held arrow waits 15 ticks");
    for (int repeat = 0; repeat < 3; ++repeat) {
        ++stepped_tick;
        d.frame();
    }
    expect(metal->scroll.knob == 14, "then it steps once a tick");
    d.pointer(oa::app::ScreenInputKind::pointer_up, 625, 32);
    ++stepped_tick;
    d.frame();
    expect(metal->scroll.knob == 14, "a released arrow stops");
    expect(
        shows_at(d, art, sliders, kForwardArrowFrame, 621, 24), "a released arrow shows its face"
    );

    // A press on the knob drags it pixel for pixel, once a frame however
    // often the pointer moves in between, so the value is sent once.
    const int32_t grab_x = metal->x + metal->scroll.knob + 6;
    d.pointer(oa::app::ScreenInputKind::pointer_move, grab_x, 32);
    d.pointer(oa::app::ScreenInputKind::pointer_down, grab_x, 32);
    const auto sent_before_drag = mp::multiplayer_loopback().sent_count;
    for (const int32_t moved : {4, 11, 20})
        d.pointer(oa::app::ScreenInputKind::pointer_move, grab_x + moved, 30);
    expect(
        metal->scroll.knob == 14 && mp::multiplayer_loopback().sent_count == sent_before_drag,
        "the pointer's moves alone neither move the knob nor send"
    );
    d.frame();
    d.pointer(oa::app::ScreenInputKind::pointer_up, grab_x + 20, 30);
    d.frame();
    expect(metal->scroll.knob == 34, "dragged 20 pixels, the knob moves 20 steps");
    expect(
        shows_at(d, art, sliders, kKnobFrame, knob_column(*metal), 27),
        "the knob is drawn where it was dragged"
    );

    // A press on the track creeps the knob toward the pointer, one step in
    // every frame, however many a tick holds, and one more as it is released.
    d.pointer(oa::app::ScreenInputKind::pointer_move, 610, 32);
    d.pointer(oa::app::ScreenInputKind::pointer_down, 610, 32);
    expect(metal->scroll.knob == 34, "a press on the track does not move the knob");
    for (int creep = 0; creep < 5; ++creep) {
        if (creep % 2 == 0)
            ++stepped_tick;
        d.frame();
    }
    expect(metal->scroll.knob == 39, "a held track creeps one step a frame");
    d.pointer(oa::app::ScreenInputKind::pointer_up, 610, 32);
    d.frame();
    expect(metal->scroll.knob == 40, "the release steps once more");
    expect(
        mp::panel_text(mp::multiplayer_panel(), "METALTEXT") == "4500" &&
            mp::local_info(lobby).metal_hundreds == 45,
        "METAL's value follows its knob"
    );
    expect(
        shows_at(d, art, sliders, kKnobFrame, knob_column(*metal), 27), "the crept knob is drawn"
    );
    lobby.services.tick = real_clock;
    d.snapshot("battleroom-sliders");

    // The option lamps follow the stages through clicks; GAMEOPEN is clicked
    // twice so that the client below can still join.
    for (const auto& option : kOptionArt)
        expect(lamp_follows_stage(d, art, option), option.button);
    for (const auto& option : kOptionArt) {
        const int clicks = std::string_view(option.button) == "GAMEOPEN" ? 2 : 1;
        for (int click = 0; click < clicks; ++click) {
            expect(d.click(option.button), "option clicked");
            d.frame();
            expect(lamp_follows_stage(d, art, option), "option lamp follows a click");
        }
    }
    d.snapshot("battleroom-options");

    // A held option button shows its held face only while the pointer is over it.
    const OptionArt& commander = kOptionArt[0];
    const auto* held = control(commander.button);
    const auto* held_art = sequence(art.screen.shared_sprites, commander.art);
    expect(held != nullptr && held_art != nullptr, "COMMANDER and its stage art");
    if (held == nullptr || held_art == nullptr)
        return 1;
    const auto held_face = held_art->frames.size() - 2;
    const int32_t held_x = held->x + held->width / 2;
    const int32_t held_y = held->y + held->height / 2;
    constexpr int32_t kAwayX = 250, kAwayY = 10;
    expect(
        mp::panel_hit(mp::multiplayer_panel(), kAwayX, kAwayY) == mp::kNoControl,
        "the pointer can leave for a place with no control"
    );
    const auto stage_before = held->stage;
    d.pointer(oa::app::ScreenInputKind::pointer_move, held_x, held_y);
    d.pointer(oa::app::ScreenInputKind::pointer_down, held_x, held_y);
    d.frame();
    expect(lamp_shows(d, art, commander, held_face), "a held option button shows its held face");
    d.pointer(oa::app::ScreenInputKind::pointer_move, kAwayX, kAwayY);
    d.frame();
    expect(lamp_shows(d, art, commander, stage_before), "dragged off, it shows its stage again");
    d.pointer(oa::app::ScreenInputKind::pointer_move, held_x, held_y);
    d.frame();
    expect(lamp_shows(d, art, commander, held_face), "back over it, it shows its held face again");
    d.pointer(oa::app::ScreenInputKind::pointer_up, held_x, held_y);
    d.frame();
    expect(
        held->stage == (stage_before + 1) % held->stages, "released over it, it steps its stage"
    );
    expect(lamp_follows_stage(d, art, commander), "the lamp follows the new stage");
    const auto stage_after = held->stage;
    d.pointer(oa::app::ScreenInputKind::pointer_down, held_x, held_y);
    d.pointer(oa::app::ScreenInputKind::pointer_move, kAwayX, kAwayY);
    d.pointer(oa::app::ScreenInputKind::pointer_up, kAwayX, kAwayY);
    d.frame();
    expect(held->stage == stage_after, "released off it, it keeps its stage");
    expect(lamp_follows_stage(d, art, commander), "the lamp keeps its stage");

    expect(d.click("SIDE0"), "side clicked");
    expect(mp::local_info(lobby).side == 1, "side changed through the screen");
    d.frame();

    // A press on the chat log focuses it, as any list press does in 3.1c:
    // typing then goes nowhere until MESSAGE is clicked again.
    {
        auto& room_panel = mp::multiplayer_panel();
        const auto message_index = mp::panel_find(room_panel, "MESSAGE");
        const auto output_index = mp::panel_find(room_panel, "OUTPUT");
        expect(
            room_panel.focus == mp::panel_find(room_panel, "SIDE0"),
            "the button pressed last has the focus"
        );
        mp::multiplayer_type(&d.ctx, "hello");
        expect(room_panel.focus == message_index, "typing gives MESSAGE the focus");
        d.key(0x0d);
        lobby.game->gui_flags |= 1U;
        d.frame();
        const auto* output = control("OUTPUT");
        expect(output != nullptr && !output->items.empty(), "the chat line reaches the chat log");
        if (output != nullptr && !output->items.empty()) {
            // The talk is read, not chosen from: whichever line the list
            // stands on, none is lit.
            mp::multiplayer_type(&d.ctx, "again");
            d.key(0x0d);
            lobby.game->gui_flags |= 1U;
            d.frame();
            auto* talk = mp::panel_control(room_panel, "OUTPUT");
            expect(talk->items.size() >= 2, "both lines show");
            const auto first = d.surface.rgb;
            talk->list_selection = 1;
            room_panel.dirty = true;
            d.frame();
            expect(d.surface.rgb == first, "no line of the talk is lit");
            talk->list_selection = 0;
            d.pointer_click(output->x + 20, output->y + 5);
            expect(room_panel.focus == output_index, "a press on the chat log focuses it");
            mp::multiplayer_type(&d.ctx, "lost");
            expect(
                mp::panel_text(room_panel, "MESSAGE").empty(), "typing no longer reaches MESSAGE"
            );
            const auto* message = control("MESSAGE");
            if (message != nullptr)
                d.pointer_click(message->x + 10, message->y + message->height / 2);
            expect(room_panel.focus == message_index, "a click on MESSAGE takes the focus back");
            mp::multiplayer_type(&d.ctx, "back");
            expect(mp::panel_text(room_panel, "MESSAGE") == "back", "and typing reaches it again");
            mp::panel_set_text(room_panel, "MESSAGE", "");
        }
    }

    // Ready grays the host's own controls, so the Go? light is turned on and
    // off again before the other host steps.
    expect(d.click("READY0"), "READY0 clicked");
    d.frame();
    expect(shows_frame(d, art, checkbox, 1, control("READY0")), "the host's Go? light is lit");
    const auto host_color = mp::local_info(lobby).color;
    expect(!d.click("LOGO0"), "a ready host's colour square ignores clicks");
    expect(mp::local_info(lobby).color == host_color, "a ready host keeps its colour");
    expect(d.click("READY0"), "READY0 clicked again");
    d.frame();
    expect(shows_frame(d, art, checkbox, 0, control("READY0")), "the Go? light is dark again");
    expect(
        control("LOGO0") != nullptr && control("LOGO0")->hot, "the colour square takes clicks again"
    );

    expect(d.click("RESTRICTIONS"), "RESTRICTIONS clicked");
    expect(mp::multiplayer_modal_kind() == mp::ModalKind::restrict, "restriction panel open");
    // SLIDER0 is bound with 58 steps; a click on its back arrow takes its
    // row's limit down from No Limit.
    {
        const Art restrict_art = load_art(
            d.assets, "guis/restrict2.gui", "bitmaps/unitrestrict5x.pcx", "anims/commongui.gaf"
        );
        auto* modal = mp::multiplayer_modal();
        const auto first = modal != nullptr ? mp::panel_find(*modal, "SLIDER0") : mp::kNoControl;
        const auto* count = modal != nullptr ? mp::panel_control(*modal, "SLIDER0") : nullptr;
        const auto first_back =
            count != nullptr && first != mp::kNoControl && count->scroll.back_arrow.width != 0
                ? first
                : mp::kNoControl;
        expect(
            count != nullptr && count->x == 302 && count->width == 72 &&
                count->scroll.range == 58 && count->scroll.knob == 57 && !count->grayed &&
                first_back != mp::kNoControl,
            "SLIDER0 is bound with 58 steps at No Limit"
        );
        d.frame();
        expect(mp::panel_text(*modal, "COUNT0") == "No Limit", "COUNT0 reads No Limit");
        expect(
            shows_at(d, restrict_art, sliders, kBackArrowFrame, 293, 66), "SLIDER0's back arrow"
        );
        if (count != nullptr && first_back != mp::kNoControl) {
            expect(
                shows_at(d, restrict_art, sliders, kKnobFrame, knob_column(*count), 69),
                "SLIDER0's knob at its last step"
            );
            d.pointer_click(297, 74);
            d.frame();
            const auto& row =
                mp::multiplayer_restrict().entries[mp::multiplayer_restrict().first_visible];
            expect(
                count->scroll.knob == 56 && mp::panel_text(*modal, "COUNT0") == "99" &&
                    row.limit == 99,
                "a click on SLIDER0's back arrow limits its row to 99"
            );
            expect(
                shows_at(d, restrict_art, sliders, kKnobFrame, knob_column(*count), 69),
                "SLIDER0's knob steps back"
            );
        }
        // SCROLLSLIDER is bound between its arrows and sized from PICLIST's
        // 32-pixel rows; its steps scroll DESCLIST and rebind the count sliders.
        const auto* scroll = modal != nullptr ? mp::panel_control(*modal, "SCROLLSLIDER") : nullptr;
        auto& restrict = mp::multiplayer_restrict();
        const auto units = restrict.count;
        const int32_t knob_size = units > 0 ? 12 * 379 / units : 0;
        expect(
            scroll != nullptr && units > 12 && scroll->x == 447 && scroll->y == 60 &&
                scroll->width == 16 && scroll->height == 379 && scroll->active != 0 &&
                scroll->scroll.knob_size == knob_size && scroll->scroll.range == 379 - knob_size &&
                scroll->scroll.knob == 0,
            "SCROLLSLIDER is bound at 447,60 16x379 with a knob of 12 * 379 / units"
        );
        expect(
            scroll != nullptr && scroll->scroll.back_arrow.x == 447 &&
                scroll->scroll.back_arrow.y == 50 && scroll->scroll.forward_arrow.x == 447 &&
                scroll->scroll.forward_arrow.y == 439,
            "SCROLLSLIDER's arrows sit at 447,50 and 447,439"
        );
        const auto* descriptions =
            modal != nullptr ? mp::panel_control(*modal, "DESCLIST") : nullptr;
        const auto* pictures = modal != nullptr ? mp::panel_control(*modal, "PICLIST") : nullptr;
        expect(
            descriptions != nullptr && pictures != nullptr && descriptions->height == 384 &&
                pictures->height == 384,
            "PICLIST and DESCLIST are trimmed to 384 pixels"
        );
        d.frame();
        expect(
            shows_at(d, restrict_art, sliders, kUpArrowFrame, 447, 50), "SCROLLSLIDER's up arrow"
        );
        expect(
            shows_at(d, restrict_art, sliders, kDownArrowFrame, 447, 439),
            "SCROLLSLIDER's down arrow"
        );
        expect(
            shows_at(d, restrict_art, sliders, kVerticalKnobFrame, 450, 63),
            "SCROLLSLIDER's knob at its top"
        );
        const auto row_text = [&](int32_t row) {
            const auto limit = restrict.entries[row].limit;
            return limit < 0 ? std::string("No Limit") : std::to_string(limit);
        };
        const auto shown_row = [&](int32_t knob) {
            if (scroll == nullptr || scroll->scroll.range < 2)
                return 0;
            return static_cast<int32_t>(
                static_cast<double>(units - 12) * knob / (scroll->scroll.range - 1)
            );
        };
        d.pointer_click(455, 444);
        d.pointer_click(455, 444);
        expect(
            scroll != nullptr &&
                scroll->scroll.knob == 2 && restrict.first_visible ==
                    shown_row(2) && restrict.first_visible >= 1 &&
                descriptions != nullptr && descriptions->list_first == restrict.first_visible &&
                mp::panel_text(*modal, "COUNT0") == row_text(restrict.first_visible),
            "two down-arrow steps show the units from (units - 12) * 2 / (range - 1) on"
        );
        // The wheel over DESCLIST steps SCROLLSLIDER as its arrow does.
        d.wheel(150, 200, -1.0F);
        expect(
            scroll != nullptr &&
                scroll->scroll.knob == 3 && restrict.first_visible == shown_row(3) &&
                descriptions->list_first == restrict.first_visible &&
                mp::panel_text(*modal, "COUNT0") == row_text(restrict.first_visible),
            "a wheel notch over DESCLIST steps SCROLLSLIDER and the count sliders follow"
        );
        d.frame();
        if (scroll != nullptr)
            expect(
                shows_at(
                    d, restrict_art, sliders, kVerticalKnobFrame, 450, 63 + scroll->scroll.knob
                ),
                "SCROLLSLIDER's knob is drawn at its step"
            );
        // The panel loads a picture every two ticks: here all of them at once.
        // At the first units, some in the middle and the last ones each row's
        // name, cost, picture and slider belong to one unit.
        for (int32_t row = 0; row < units; ++row)
            mp::restrict_load_next_picture(lobby, restrict, *modal);
        const auto drag_scroll = [&](int32_t from, int32_t to) {
            d.pointer(oa::app::ScreenInputKind::pointer_move, 455, from);
            d.pointer(oa::app::ScreenInputKind::pointer_down, 455, from);
            d.pointer(oa::app::ScreenInputKind::pointer_move, 455, to);
            d.frame();
            d.pointer(oa::app::ScreenInputKind::pointer_up, 455, to);
        };
        drag_scroll(70, 40);
        expect(restrict.first_visible == 0, "dragged up, SCROLLSLIDER shows the first unit");
        // The first unit back at No Limit, as the panel opened.
        d.pointer_click(378, 74);
        d.pointer(oa::app::ScreenInputKind::pointer_move, 560, 470);
        check_restriction_rows(d, restrict_art, "the first units");
        expect(
            shows_underlines(d, restrict_art, kRestrictUnderlines),
            "RESTRICT2's buttons underline their quick keys where 3.1c does"
        );
        const auto chat_line = static_cast<std::size_t>(458) * 640U * 3U;
        expect(
            std::equal(
                d.surface.rgb.begin() + static_cast<std::ptrdiff_t>(chat_line),
                d.surface.rgb.begin() + static_cast<std::ptrdiff_t>(chat_line + 400U * 3U),
                restrict_art.screen.background.rgb.begin() + static_cast<std::ptrdiff_t>(chat_line)
            ),
            "the battle room's chat line does not show through RESTRICT2"
        );
        d.snapshot("restrict-first");
        drag_scroll(72, 250);
        expect(
            restrict.first_visible > 12 && restrict.first_visible < units - 24,
            "dragged half way, it shows units in the middle"
        );
        d.pointer(oa::app::ScreenInputKind::pointer_move, 560, 470);
        check_restriction_rows(d, restrict_art, "the middle units");
        d.snapshot("restrict-middle");
        drag_scroll(250, 460);
        expect(
            restrict.first_visible == units - mp::kRestrictSliders,
            "dragged down, it shows the last unit beside the last slider"
        );
        d.pointer(oa::app::ScreenInputKind::pointer_move, 560, 470);
        check_restriction_rows(d, restrict_art, "the last units");
        d.snapshot("restrict-last");
        // A page asked of the lists themselves takes the sliders along too.
        expect(
            mp::multiplayer_scroll_list_page(455, 55) && restrict.first_visible ==
                units - 2 * mp::kRestrictSliders,
            "a page back shows the twelve units before"
        );
        check_restriction_rows(d, restrict_art, "a page back");
        // A unit limited to none has its picture crossed out, in the GUI
        // palette's entry 12, from corner to corner of its row.
        drag_scroll(static_cast<int32_t>(scroll->y + scroll->scroll.knob + 8), 40);
        for (int32_t step = 0; step < 101; ++step)
            d.pointer_click(297, 74);
        d.pointer(oa::app::ScreenInputKind::pointer_move, 560, 470);
        d.frame();
        expect(
            restrict.first_visible == 0 && restrict.entries[0].limit ==
                0 && restrict.entries[1].limit != 0,
            "SLIDER0's back arrow takes the first unit down to none"
        );
        const auto crossed = [&](int32_t x, int32_t y) {
            const auto entry =
                static_cast<std::size_t>(
                    oa::remap_palette(restrict_art.screen.gui_palette, restrict_art.palette)[12]
                ) *
                4U;
            return std::memcmp(
                       &d.surface.rgb
                            [(static_cast<std::size_t>(y) * d.surface.width +
                              static_cast<std::size_t>(x)) *
                             3U],
                       &restrict_art.palette[entry],
                       3
                   ) == 0;
        };
        expect(
            crossed(42, 61) && crossed(73, 60) && crossed(58, 74) && crossed(42, 89) &&
                crossed(73, 88) && !crossed(42, 93) && !crossed(58, 106),
            "the first unit's picture is crossed out, and not the second's"
        );
        d.snapshot("restrict-crossed");
        for (int32_t step = 0; step < 101; ++step)
            d.pointer_click(378, 74);
    }
    const auto expected_units = restrictable_units(d.assets);
    expect(expected_units > 100, "installed data has restrictable units");
    expect(
        mp::multiplayer_restrict().count == expected_units,
        "restriction rows match the installed unit count"
    );
    auto* list = mp::multiplayer_modal() != nullptr
                     ? mp::panel_control(*mp::multiplayer_modal(), "DESCLIST")
                     : nullptr;
    expect(
        list != nullptr && static_cast<int32_t>(list->items.size()) == expected_units,
        "DESCLIST filled, one row a unit"
    );
    d.frame();
    expect(d.drawn(), "RESTRICT2 drawn");
    d.snapshot("restrict");
    check_restriction_lists(d);
    expect(d.click("OK"), "restriction OK");
    expect(mp::multiplayer_modal_kind() == mp::ModalKind::none, "restriction panel closed");

    // The room starts on the first map found, which may stand anywhere in the
    // sorted list; the checks of the list below start from its first row.
    {
        const auto& maps = mp::multiplayer_lobby().maps;
        expect(
            maps.select(maps.context, maps.at(maps.context, 0)), "the list's first map is chosen"
        );
    }
    expect(d.click("MAP"), "MAP clicked");
    expect(mp::multiplayer_modal_kind() == mp::ModalKind::selmap, "host opens map selection");
    auto* names = mp::multiplayer_modal() != nullptr
                      ? mp::panel_control(*mp::multiplayer_modal(), "MAPNAMES")
                      : nullptr;
    expect(names != nullptr && names->items.size() > 10, "multiplayer maps listed");
    d.frame();
    expect(d.drawn(), "SELMAP drawn");
    d.snapshot("selmap");
    // MAPPIC shows the selected map's minimap fitted to its box, and follows
    // the selection as the host browses the maps, which tells the other
    // players nothing until a map is chosen.
    {
        const Art map_art =
            load_art(d.assets, "guis/selmap.gui", "bitmaps/dselectmap2.pcx", "anims/skirmish.gaf");
        auto* modal = mp::multiplayer_modal();
        auto* picture = modal != nullptr ? mp::panel_control(*modal, "MAPPIC") : nullptr;
        expect(
            picture != nullptr && names != nullptr && names->items.size() > 12 &&
                names->list_selection >= 0,
            "SELMAP has its picture box and its maps"
        );
        if (picture == nullptr || names == nullptr || names->items.size() <= 12 ||
            names->list_selection < 0)
            return 1;
        const auto [ox, oy] = dialog_offset(map_art, modal->controls[0]);
        const auto map_at = [&](int32_t row) {
            return names->items[static_cast<std::size_t>(row)];
        };
        const auto opened = map_at(names->list_selection);
        expect(
            picture->picture_width == picture->width &&
                picture->picture_height == picture->height &&
                picture->picture.size() ==
                    static_cast<std::size_t>(picture->width) * picture->height,
            "MAPPIC holds the selected map's minimap fitted to its box"
        );
        expect(
            shows_preview(
                d,
                map_art,
                read_minimap(d.assets, opened),
                *picture,
                ox + picture->x,
                oy + picture->y
            ),
            "MAPPIC shows the selected map's minimap from one texel in, over the art"
        );
        expect(
            mp::panel_text(*modal, "SIZE") == summary_size(d.assets, opened),
            "SIZE shows the map's memory and player counts"
        );
        // In German the summary names the players as gamedata/translate.tdf
        // gives "Players" for German, through the bound translation.
        {
            oa::data::defs::LocaleTable german{};
            oa::data::defs::locale_table_init(&german);
            const oa::data::defs::Files files = oa::data::defs::asset_store_files(&d.assets);
            (void)oa::data::defs::load_locale_table(
                &files, &german, "gamedata\\translate.tdf", "German"
            );
            mp::multiplayer_bind_translation(
                {&german, [](void* context, std::string_view text) {
                     const std::string source(text);
                     return std::string(
                         oa::data::defs::locale_translate(
                             static_cast<oa::data::defs::LocaleTable*>(context), source.c_str()
                         )
                     );
                 }}
            );
            mp::map_summary_update(mp::multiplayer_lobby(), *modal);
            std::string german_size = summary_size(d.assets, opened);
            const std::size_t players = german_size.find("  Players: ");
            if (players != std::string::npos)
                german_size.replace(players, 11, "  Spieler: ");
            const std::string shown_size(mp::panel_text(*modal, "SIZE"));
            if (shown_size != german_size)
                std::fprintf(stderr, "German SIZE: %s\n", shown_size.c_str());
            expect(
                shown_size == german_size && german_size.find("  Spieler: ") != std::string::npos,
                "SIZE names the players in German as translate.tdf gives it"
            );
            mp::multiplayer_bind_translation({});
            mp::map_summary_update(mp::multiplayer_lobby(), *modal);
            oa::data::defs::locale_table_free(&german);
            expect(
                mp::panel_text(*modal, "SIZE") == summary_size(d.assets, opened),
                "without the translation SIZE names the players as the game holds the word"
            );
        }

        const auto kept_clock = lobby.services.tick;
        const auto stats_tick = lobby.next_stats_tick;
        lobby.services.tick = stepped_clock;
        stepped_tick = 20000;
        lobby.next_stats_tick = stepped_tick + 1000;
        const auto sent = mp::multiplayer_loopback().sent_count;
        const std::string announced(mp::local_info(lobby).map_name);
        const auto announced_hash = mp::local_info(lobby).map_hash;
        const auto options = mp::local_info(lobby).options;
        mp::local_info(lobby).options |= mp::option::ready;
        const auto chat_head = mp::lobby_chat_head(*lobby.game);
        int32_t row = -1;
        Minimap clicked;
        for (int32_t candidate = 1; candidate < 11 && row < 0; ++candidate)
            if (candidate != names->list_selection)
                if (auto map = read_minimap(d.assets, map_at(candidate));
                    !map.pixels.empty() && letterboxed(map)) {
                    row = candidate;
                    clicked = std::move(map);
                }
        expect(row > 0, "the first page lists a map that is not square");
        if (row > 0) {
            d.pointer_click(
                ox + names->x + 20,
                oy + names->y + 2 + (row - names->list_first) * names->list_item_height +
                    names->list_item_height / 2
            );
            d.frame();
            d.frame();
            expect(
                names->list_selection == row &&
                    mp::multiplayer_modal_kind() == mp::ModalKind::selmap,
                "a single click selects another map and SELMAP stays open"
            );
            expect(
                shows_preview(d, map_art, clicked, *picture, ox + picture->x, oy + picture->y),
                "MAPPIC shows the clicked map, its minimap keeping its shape"
            );
            expect(
                mp::panel_text(*modal, "SIZE") == summary_size(d.assets, map_at(row)),
                "SIZE follows the selection"
            );
            d.snapshot("selmap-wide");
            d.key(kKeyDown);
            d.frame();
            expect(
                names->list_selection == row + 1 && shows_preview(
                                                        d,
                                                        map_art,
                                                        read_minimap(d.assets, map_at(row + 1)),
                                                        *picture,
                                                        ox + picture->x,
                                                        oy + picture->y
                                                    ),
                "Down previews the next map"
            );
        }
        expect(
            mp::multiplayer_loopback().sent_count == sent &&
                announced == mp::local_info(lobby).map_name &&
                announced_hash == mp::local_info(lobby).map_hash,
            "browsing the maps sends nothing and keeps the announced map"
        );
        expect(
            mp::lobby_chat_head(*lobby.game) == chat_head &&
                (mp::local_info(lobby).options & mp::option::ready) != 0,
            "nor does the battle room report a missing map or clear the host's ready mark"
        );
        mp::local_info(lobby).options = options;
        // A box without a picture is blank.
        picture->picture.clear();
        d.frame();
        expect(
            shows_blank_box(d, map_art, *picture, ox + picture->x, oy + picture->y),
            "MAPPIC without a picture is filled with the GUI's colour 7"
        );
        mp::map_summary_update(lobby, *modal);
        lobby.services.tick = kept_clock;
        lobby.next_stats_tick = stats_tick;
    }
    // More maps than fit: the bar lies between its arrows beside MAPNAMES,
    // its knob sized from the rows, and it scrolls the list both ways.
    {
        const Art map_art =
            load_art(d.assets, "guis/selmap.gui", "bitmaps/dselectmap2.pcx", "anims/skirmish.gaf");
        const auto* map_sliders = sequence(map_art.screen.shared_sprites, "SLIDERS");
        auto* modal = mp::multiplayer_modal();
        auto* bar = modal != nullptr ? mp::panel_control(*modal, "SLIDER") : nullptr;
        expect(
            names != nullptr && bar != nullptr && map_sliders != nullptr &&
                names->items.size() > 60,
            "SELMAP lists more maps than fit"
        );
        if (names == nullptr || bar == nullptr || map_sliders == nullptr ||
            names->items.size() <= 60)
            return 1;
        const auto& root = modal->controls[0];
        const int32_t ox =
            (640 -
             std::min<int32_t>(static_cast<int32_t>(map_art.screen.background.width), root.width)) /
            2;
        const int32_t oy =
            (480 - std::min<int32_t>(
                       static_cast<int32_t>(map_art.screen.background.height), root.height
                   )) /
            2;
        const auto count = static_cast<int32_t>(names->items.size());
        const auto& up_arrow = bar->scroll.back_arrow;
        const auto& down_arrow = bar->scroll.forward_arrow;
        expect(
            bar->x == 305 && bar->y == 85 && bar->width == 16 && bar->height == 183 &&
                bar->active != 0 && up_arrow.width != 0 && down_arrow.width != 0,
            "SELMAP's bar is bound at 305,85 16x183 and shown"
        );
        if (up_arrow.width == 0 || down_arrow.width == 0)
            return 1;
        expect(
            up_arrow.x == 305 && up_arrow.y == 75 && up_arrow.width == 16 &&
                up_arrow.height == 10 && down_arrow.x == 305 && down_arrow.y == 268 &&
                down_arrow.height == 10,
            "its arrows sit at 305,75 and 305,268"
        );
        const int32_t knob_size = std::max(10, static_cast<int32_t>(12.0 / count * 180));
        expect(
            names->height == 192 && names->list_item_height == 15 &&
                names->list_last_first == count - 12 && bar->scroll.knob_size == knob_size &&
                bar->scroll.range == 183 - knob_size - 3,
            "MAPNAMES shows 12 rows and the knob is 12/count of the bar"
        );
        expect(
            names->list_first == 0 && bar->scroll.knob == 0 &&
                modal->focus == mp::panel_find(*modal, "MAPNAMES"),
            "the list opens on its first page with MAPNAMES focused"
        );
        expect(
            shows_at(d, map_art, map_sliders, kUpArrowFrame, ox + 305, oy + 75), "SELMAP's up arrow"
        );
        expect(
            shows_at(d, map_art, map_sliders, kDownArrowFrame, ox + 305, oy + 268),
            "SELMAP's down arrow"
        );
        expect(
            shows_at(d, map_art, map_sliders, kVerticalKnobFrame, ox + 308, oy + 88),
            "SELMAP's knob at the bar's top"
        );

        const auto kept_clock = lobby.services.tick;
        lobby.services.tick = stepped_clock;
        stepped_tick = 9000;
        const auto selected = names->list_selection;
        const int32_t visible = 192 / 15;
        d.pointer_click(ox + 313, oy + 273);
        expect(
            bar->scroll.knob == 1 && names->list_first == knob_first_row(count, visible, *bar),
            "a click on the down arrow steps the knob once"
        );
        d.pointer_click(ox + 313, oy + 273);
        d.pointer_click(ox + 313, oy + 273);
        expect(
            bar->scroll.knob == 3 && names->list_first == knob_first_row(count, visible, *bar) &&
                names->list_first >= 1,
            "each step scrolls the list to (count - 12) * knob / (range - 1)"
        );
        d.pointer_click(ox + 313, oy + 80);
        expect(
            bar->scroll.knob == 2 && names->list_first == knob_first_row(count, visible, *bar),
            "a click on the up arrow steps it back"
        );
        // A held arrow steps at once, then once a tick after 15 ticks.
        d.pointer(oa::app::ScreenInputKind::pointer_down, ox + 313, oy + 273);
        d.frame();
        expect(bar->scroll.knob == 3, "a held down arrow steps at once");
        for (int wait = 0; wait < 14; ++wait) {
            ++stepped_tick;
            d.frame();
        }
        expect(bar->scroll.knob == 3, "and waits 15 ticks");
        for (int repeat = 0; repeat < 4; ++repeat) {
            ++stepped_tick;
            d.frame();
        }
        d.pointer(oa::app::ScreenInputKind::pointer_up, ox + 313, oy + 273);
        expect(
            bar->scroll.knob == 7 && names->list_first == knob_first_row(count, visible, *bar),
            "then steps once a tick, the list following"
        );
        // A press on the knob drags it pixel for pixel.
        const int32_t grab_y = oy + bar->y + bar->scroll.knob + 5;
        d.pointer(oa::app::ScreenInputKind::pointer_move, ox + 313, grab_y);
        d.pointer(oa::app::ScreenInputKind::pointer_down, ox + 313, grab_y);
        d.pointer(oa::app::ScreenInputKind::pointer_move, ox + 313, grab_y + 40);
        d.frame();
        d.pointer(oa::app::ScreenInputKind::pointer_up, ox + 313, grab_y + 40);
        expect(
            bar->scroll.knob == 47 && names->list_first == knob_first_row(count, visible, *bar),
            "dragged 40 pixels, the knob moves 40 steps and the list follows"
        );
        // A press on the track below the knob creeps it one step a frame, and once more on release.
        const int32_t track_y = oy + bar->y + bar->height - 6;
        d.pointer(oa::app::ScreenInputKind::pointer_move, ox + 313, track_y);
        d.pointer(oa::app::ScreenInputKind::pointer_down, ox + 313, track_y);
        for (int creep = 0; creep < 5; ++creep) {
            ++stepped_tick;
            d.frame();
        }
        d.pointer(oa::app::ScreenInputKind::pointer_up, ox + 313, track_y);
        expect(
            bar->scroll.knob == 53 && names->list_first == knob_first_row(count, visible, *bar),
            "a held track creeps the knob and the list follows"
        );
        expect(names->list_selection == selected, "the bar never changes the selection");
        d.frame();
        const auto first = names->list_first;
        expect(
            shows_at(d, map_art, map_sliders, kVerticalKnobFrame, ox + 308, oy + bar->y + 53 + 3),
            "the knob is drawn at its step"
        );
        expect(
            shows_text(
                d, map_art, names->items[static_cast<std::size_t>(first + 1)], ox + 62, oy + 88 + 15
            ),
            "the list draws the rows the knob shows"
        );
        // The wheel scrolls a row within the pages and the knob follows.
        const auto sent_before_step = mp::multiplayer_loopback().sent_count;
        d.wheel(ox + 150, oy + 150, -1.0F);
        expect(
            names->list_first == first + 1 && bar->scroll.knob == first_row_knob(*names, *bar),
            "a wheel notch scrolls MAPNAMES a row and the knob follows"
        );
        for (int notch = 0; notch < count; ++notch)
            d.wheel(ox + 150, oy + 150, -1.0F);
        expect(
            names->list_first == count - 12 && bar->scroll.knob == bar->scroll.range,
            "the wheel stops at the last page"
        );
        for (int notch = 0; notch < count; ++notch)
            d.wheel(ox + 313, oy + 150, 1.0F);
        expect(names->list_first == 0 && bar->scroll.knob == 0, "and over the bar at the first");
        expect(
            mp::multiplayer_loopback().sent_count == sent_before_step &&
                names->list_selection == selected,
            "the wheel sends nothing and keeps the selection"
        );
        lobby.services.tick = kept_clock;

        // Opened on a map past the first page, the list scrolls to it.
        names->list_selection = 40;
        expect(d.click("LOAD"), "LOAD clicked on row 40");
        expect(mp::multiplayer_modal_kind() == mp::ModalKind::none, "the map is chosen");
        expect(d.click("MAP"), "MAP clicked again");
        modal = mp::multiplayer_modal();
        names = modal != nullptr ? mp::panel_control(*modal, "MAPNAMES") : nullptr;
        bar = modal != nullptr ? mp::panel_control(*modal, "SLIDER") : nullptr;
        if (names == nullptr || bar == nullptr)
            return 1;
        expect(
            names->list_selection == 40 && names->list_first == 40 &&
                bar->scroll.knob == first_row_knob(*names, *bar),
            "reopened on row 40, MAPNAMES shows it first and the knob stands for it"
        );
        d.frame();
        d.snapshot("selmap-row40");
        expect(
            shows_text(d, map_art, names->items[41], ox + 62, oy + 88 + 15),
            "row 41 is drawn second"
        );
        expect(
            shows_at(
                d,
                map_art,
                map_sliders,
                kVerticalKnobFrame,
                ox + 308,
                oy + bar->y + bar->scroll.knob + 3
            ),
            "the knob is drawn at row 40's step"
        );
        // Down moves the focused list's selection and scrolls at the page's
        // edge; it previews the map and sends nothing.
        const auto sent_before_keys = mp::multiplayer_loopback().sent_count;
        for (int press = 0; press < 11; ++press)
            d.key(kKeyDown);
        expect(names->list_selection == 51 && names->list_first == 40, "Down walks the page");
        d.key(kKeyDown);
        expect(
            names->list_selection == 52 && names->list_first == 41 &&
                bar->scroll.knob == first_row_knob(*names, *bar),
            "Down past the page's last row scrolls a row and the knob follows"
        );
        expect(
            mp::multiplayer_loopback().sent_count == sent_before_keys &&
                mp::multiplayer_modal_kind() == mp::ModalKind::selmap &&
                std::string(mp::local_info(lobby).map_name) == names->items[40],
            "Down only previews: nothing is sent and the chosen map stays"
        );
        d.key(kKeyUp);
        expect(names->list_selection == 51 && names->list_first == 41, "Up moves back on the page");
    }
    if (names != nullptr && names->items.size() > 2) {
        names->list_selection = 2;
        const auto chosen = names->items[2];
        expect(d.click("LOAD"), "LOAD clicked");
        expect(
            std::string(mp::local_info(lobby).map_name) == chosen,
            "map choice stored in the host info"
        );
        expect(
            mp::local_info(lobby).map_hash != 0, "host info carries the chosen map's content hash"
        );
        // The two maps just loaded are valid. Preview the other one with
        // Down, then check both the map in the room and the one it announced.
        const auto pick = [&](int32_t row, uint32_t key, std::string_view stop, bool confirm) {
            const std::string old = mp::local_info(lobby).map_name;
            expect(d.click("MAP"), "the host opens Select Map for the keys");
            auto* picker = mp::multiplayer_modal();
            auto* list = picker != nullptr ? mp::panel_control(*picker, "MAPNAMES") : nullptr;
            if (list == nullptr || list->items.size() <= static_cast<std::size_t>(row)) {
                expect(false, "Select Map lists both maps again");
                return;
            }
            const auto wanted = map_row_key(*list, static_cast<std::size_t>(row));
            mp::panel_select_list_row(*picker, "MAPNAMES", row - 1);
            d.key(kKeyDown);
            expect(
                list->list_selection == row && old != wanted &&
                    old == mp::local_info(lobby).map_name,
                "Down highlights another map without announcing it"
            );
            if (!stop.empty()) {
                d.key(kKeyTab);
                expect(focused_name() == "LOAD", "Tab leaves the map list for Select Map");
                expect(tab_until_name(d, stop), "Tab reaches the requested map control");
            }
            d.key(key);
            expect(
                mp::multiplayer_modal_kind() == mp::ModalKind::none,
                "one key closes Select Map and returns to the battle room"
            );
            const auto& kept = confirm ? wanted : old;
            const auto& maps = lobby.maps;
            expect(
                kept == mp::local_info(lobby).map_name && kept == maps.name(maps.context),
                confirm ? "Return chooses the highlighted map" : "Cancel keeps the earlier map"
            );
        };
        pick(40, kKeyEscape, {}, false);
        pick(40, kKeyReturn, {}, true);
        pick(2, kKeyReturn, "PREVMENU", false);
        pick(2, kKeyReturn, "MAPNAMES", true);
    }
    expect(mp::multiplayer_modal_kind() == mp::ModalKind::none, "map selection closed");

    // Loopback session reflects the host's info.
    auto& loopback = mp::multiplayer_loopback();
    expect(
        loopback.session_count == 1 && std::strncmp(loopback.sessions[0].name, "Friday", 6) == 0,
        "session published with the game name"
    );

    expect(d.click("PREVMENU"), "PREVMENU clicked");
    if (!d.follow(mp::kScreenGameList, "leaving returns to the game list"))
        return 1;

    // Join the hosted game as a client.
    auto* games = mp::panel_control(mp::multiplayer_panel(), "GAMENAME");
    expect(games != nullptr && games->items.size() == 1, "hosted game listed");
    mp::panel_set_text(mp::multiplayer_panel(), "NICKNAME", "Guest");
    const auto joins = std::exchange(lobby.net.join, [](void*, const mp::JoinRequest*, uint32_t*) {
        return mp::LobbyResult::wrong_password;
    });
    expect(d.click("JOINGAME"), "JOINGAME clicked with a wrong password");
    expect(
        box_text() == "You did not have the correct password" && mp::multiplayer_message().empty(),
        "the game's own box tells of the wrong password"
    );
    oa::ui::frontend_dialogs::reset_dialogs();
    lobby.net.join = joins;
    expect(d.click("JOINGAME"), "JOINGAME clicked");
    if (!d.follow(mp::kScreenBattleroom, "join opens the battleroom"))
        return 1;
    expect((mp::local_info(lobby).role & mp::kRoleHost) == 0, "client role");
    expect(
        mp::panel_text(mp::multiplayer_panel(), "MAP") == "View Map" &&
            control("MAP")->quick_key == 'V',
        "client map button, with its new caption's quick key"
    );
    expect(
        mp::panel_control(mp::multiplayer_panel(), "COMMANDER")->grayed, "client options grayed"
    );
    d.frame();
    expect(d.drawn(), "client BATTLEROOM drawn");
    d.snapshot("battleroom-client");

    // The client's own row and its grayed option lamps. Its host has left,
    // so it has no colour; its version still shows.
    const auto own = std::to_string(lobby.game->local_player_index);
    expect(shows_frame(d, art, checkbox, 0, control("READY" + own)), "the client's Go? light");
    expect(
        control("CD" + own) != nullptr && control("CD" + own)->active == 0,
        "the client's row shows no CD icon"
    );
    expect(
        control("LOGO" + own) != nullptr && control("LOGO" + own)->active == 0,
        "the client has no colour yet"
    );
    expect(shows_version(d, art, "LOGO" + own, "3.1"), "the client's version shows");
    expect(shows_frame(d, art, doors, 0, control("battlestart")), "a client's doors stay closed");
    // The client's sliders and their arrows are grayed and shaded, and ignore the pointer.
    const auto* client_metal = control("METAL");
    expect(client_metal != nullptr && client_metal->grayed, "the client's METAL is locked");
    expect(
        shows_grayed_at(d, art, sliders, kBackArrowFrame, 510, 24) &&
            shows_grayed_at(d, art, sliders, kForwardArrowFrame, 621, 24),
        "the client's METAL arrows are grayed and shaded"
    );
    if (client_metal != nullptr) {
        expect(
            shows_grayed_at(d, art, sliders, kKnobFrame, knob_column(*client_metal), 27) &&
                shows_grayed_at(d, art, sliders, kTrackEndFrame, 605, 24),
            "the client's METAL is grayed and shaded"
        );
        const auto knob = client_metal->scroll.knob;
        d.pointer_click(625, 32);
        d.pointer_click(600, 32);
        d.frame();
        expect(client_metal->scroll.knob == knob, "the client's METAL ignores the pointer");
    }
    d.snapshot("battleroom-client-sliders");
    for (const auto& option : kOptionArt) {
        const auto* button = control(option.button);
        expect(button != nullptr && button->grayed, "client option grayed");
        if (button == nullptr || button->stages < 2)
            continue;
        const auto other = static_cast<std::size_t>((button->stage + 1) % button->stages);
        expect(
            lamp_shows_grayed(d, art, option, button->stage) &&
                !lamp_shows_grayed(d, art, option, other),
            "a grayed option button lights the lamp of its stage, grayed and shaded"
        );
    }
    check_client_keys(d);

    // VIEW MAP shows the selected map's minimap, and follows the host's
    // choice of map while it is open.
    {
        expect(d.click("MAP"), "the client's View Map clicked");
        auto* modal = mp::multiplayer_modal();
        expect(
            modal != nullptr && mp::multiplayer_modal_kind() == mp::ModalKind::viewmap,
            "View Map opens VIEWMAP"
        );
        auto* picture = modal != nullptr ? mp::panel_control(*modal, "MAPPIC") : nullptr;
        if (picture == nullptr)
            return 1;
        const Art view_art =
            load_art(d.assets, "guis/viewmap.gui", "bitmaps/dviewmap.pcx", "anims/commongui.gaf");
        const auto [vx, vy] = dialog_offset(view_art, modal->controls[0]);
        const std::string shown = lobby.maps.name(lobby.maps.context);
        d.frame();
        d.snapshot("viewmap");
        // 3.1c gives the picture the focus, so the frame round it is lit.
        {
            expect(
                modal->focus == mp::panel_find(*modal, "MAPPIC"), "View Map's picture has the focus"
            );
            const auto lit = d.surface.rgb;
            const auto focus = std::exchange(modal->focus, mp::kNoControl);
            d.frame();
            const auto sum = [&](const std::vector<uint8_t>& pixels) {
                int64_t total = 0;
                for (int32_t x = 0; x < picture->width; ++x)
                    for (int32_t channel = 0; channel < 3; ++channel)
                        total += pixels
                            [static_cast<std::size_t>(
                                 (vy + picture->y - 2) * 640 + vx + picture->x + x
                             ) * 3 +
                             static_cast<std::size_t>(channel)];
                return total;
            };
            expect(sum(lit) > sum(d.surface.rgb), "the frame over the map is brighter for it");
            modal->focus = focus;
            d.frame();
        }
        expect(
            shows_preview(
                d,
                view_art,
                read_minimap(d.assets, shown),
                *picture,
                vx + picture->x,
                vy + picture->y
            ),
            "VIEWMAP shows the map's minimap"
        );
        expect(
            mp::panel_text(*modal, "SIZE") == summary_size(d.assets, shown),
            "VIEWMAP's SIZE shows the map's memory and player counts"
        );
        // A host joins and has chosen another map.
        std::string chosen;
        for (int32_t index = 0; index < lobby.maps.count(lobby.maps.context) && chosen.empty();
             ++index) {
            const std::string candidate = lobby.maps.at(lobby.maps.context, index);
            if (candidate != shown && letterboxed(read_minimap(d.assets, candidate)))
                chosen = candidate;
        }
        mp::LobbyEvent joined{};
        joined.kind = mp::LobbyEventKind::player_joined;
        joined.player_id = 0x7700;
        std::snprintf(joined.name, sizeof(joined.name), "%s", "Host");
        mp::PlayerSetupInfo host{};
        host.role = mp::kRoleHost;
        host.version_major = 3;
        host.version_minor = 1;
        host.state = mp::kInfoStatePlaying;
        std::snprintf(host.map_name, sizeof(host.map_name), "%s", chosen.c_str());
        oa::netgame::PlayerInfoRecord record{};
        std::memcpy(record.info_head, &host, sizeof(record.info_head));
        record.player_id = joined.player_id;
        std::memcpy(
            record.info_tail,
            reinterpret_cast<const uint8_t*>(&host) + oa::netgame::player_info_tail_offset,
            sizeof(record.info_tail)
        );
        mp::LobbyEvent info{};
        info.kind = mp::LobbyEventKind::record;
        info.player_id = joined.player_id;
        std::size_t written = 0;
        (void)oa::netgame::encode_record(record, info.data, sizeof(info.data), &written);
        info.size = static_cast<uint16_t>(written);
        expect(
            !chosen.empty() && mp::loopback_inject(loopback, joined) &&
                mp::loopback_inject(loopback, info),
            "the host's arrival and map are queued"
        );
        d.frame();
        d.frame();
        expect(
            mp::multiplayer_modal_kind() == mp::ModalKind::viewmap &&
                std::string(lobby.maps.name(lobby.maps.context)) == chosen,
            "the open view selects the host's map"
        );
        expect(
            shows_preview(
                d,
                view_art,
                read_minimap(d.assets, chosen),
                *picture,
                vx + picture->x,
                vy + picture->y
            ) && mp::panel_text(*modal, "SIZE") == summary_size(d.assets, chosen),
            "VIEWMAP follows the host's map"
        );
        d.snapshot("viewmap-followed");
        expect(d.click("OK"), "VIEWMAP's OK clicked");
        expect(mp::multiplayer_modal_kind() == mp::ModalKind::none, "VIEWMAP closed");
        expect(d.click("MAP"), "View Map reopens for the keyboard");
        d.key(kKeyEscape);
        for (char letter = 'a'; letter <= 'z'; ++letter)
            if (letter != 'o')
                d.key(static_cast<uint32_t>(letter));
        expect(
            mp::multiplayer_modal_kind() == mp::ModalKind::viewmap,
            "Escape and letters other than OK's leave View Map open"
        );
        if (mp::multiplayer_modal_kind() == mp::ModalKind::none)
            expect(d.click("MAP"), "View Map opens for Return");
        d.key(kKeyReturn);
        expect(mp::multiplayer_modal_kind() == mp::ModalKind::none, "Return closes View Map");
        expect(d.click("MAP"), "View Map reopens for OK");
        d.key('o');
        expect(mp::multiplayer_modal_kind() == mp::ModalKind::none, "O closes View Map");
    }

    // START: a real pointer click starts the game once everyone is ready and
    // the units are synced, and not before.
    mp::multiplayer_reset();
    mp::multiplayer_bind_start(count_start, nullptr);
    if (!host_battleroom(d, "Doors", "Host"))
        return 1;
    auto& room = mp::multiplayer_lobby();
    d.frame();
    const auto* start = control("START");
    const auto* door = control("battlestart");
    const auto* synching = control("SYNCHING");
    expect(start != nullptr && door != nullptr && synching != nullptr, "START and its doors");
    if (start == nullptr || door == nullptr || synching == nullptr)
        return 1;
    const int32_t start_x = start->x + start->width / 2;
    const int32_t start_y = start->y + start->height / 2;
    expect(shows_frame(d, art, doors, 0, door), "the doors are closed over START");
    d.host.sounds.clear();
    d.pointer_click(start_x, start_y);
    expect(starts == 0 && !d.played("BigButton"), "the closed doors take the click on START");

    expect(mp::lobby_add_player(room, 0x1234, "Remote"), "a remote player joins");
    const auto slot = mp::slot_for_player_id(room, 0x1234);
    auto* remote = mp::slot_info(room, slot);
    expect(remote != nullptr, "the remote player has a slot");
    if (remote == nullptr)
        return 1;
    remote->state = mp::kInfoStatePlaying;
    remote->options = static_cast<uint16_t>(remote->options | mp::option::ready);
    remote->status = static_cast<uint16_t>(remote->status | mp::status::has_disc);
    remote->color = 1;
    remote->version_major = 3;
    remote->version_minor = 1;
    expect(d.click("READY0"), "the host gets ready");
    // The light round READY0 reaches over the row under it.
    mp::multiplayer_panel().focus = mp::panel_find(mp::multiplayer_panel(), "MESSAGE");
    room.game->gui_flags |= 1U;
    d.frame();
    d.frame();
    const auto row = std::to_string(slot);
    expect(
        shows_frame(d, art, checkbox, 3, control("READY" + row)),
        "a ready remote player's grayed Go? light is lit"
    );
    expect(shows_color(d, art, "LOGO" + row, 1, "3.1"), "the remote player's colour square");
    expect(shows_version(d, art, "LOGO" + row, "3.1"), "the remote player's version");
    // A host a launch started sends its major biased by 100 and marks its
    // block launch-only; the room shows the version its game declares.
    remote->version_major = 103;
    remote->status = static_cast<uint16_t>(remote->status | mp::status::launch_only);
    d.frame();
    expect(shows_version(d, art, "LOGO" + row, "3.1"), "a launched player's version reads 3.1");
    remote->version_major = 3;
    remote->status = static_cast<uint16_t>(remote->status & ~mp::status::launch_only);
    d.frame();
    expect(shows_frame(d, art, disc, 0, control("CD" + row)), "a remote 3.1c player's CD icon");
    expect(!door->hot, "the doors stop taking clicks once everyone is ready");
    expect(
        start->active == 0 && synching->active != 0,
        "SYNCHING stands in for START until the units are synced"
    );
    d.host.sounds.clear();
    d.pointer_click(start_x, start_y);
    expect(starts == 0 && !d.played("BigButton"), "a click on SYNCHING does nothing");

    // Everyone is ready, so the doors open while the units sync. They open a
    // frame at a time on the lobby's clock, which the test steps here from
    // the tick the real clock reached, so they open however slowly the test
    // runs.
    const auto door_clock = room.services.tick;
    stepped_tick = door_clock(room.services.context);
    room.services.tick = stepped_clock;
    for (int frame = 0; frame < 40 && door->stage < 8; ++frame) {
        stepped_tick += 5;
        d.frame();
    }
    room.services.tick = door_clock;
    expect(door->stage == 8, "the doors open");
    expect(shows_frame(d, art, doors, 8, door), "the open doors are drawn");
    expect(synching->active != 0, "SYNCHING stays while the units sync");
    // SYNCHING, a hold button, is drawn as a grayed START is: BUTTONS0's
    // grayed frame of its size, grayed and shaded, under the doors' pillars.
    // Its top and bottom rows lie clear of its caption.
    const auto* buttons = sequence(art.screen.shared_sprites, "BUTTONS0");
    const gaf::Frame* start_art = nullptr;
    const gaf::Frame* start_grayed_art = nullptr;
    for (std::size_t index = 0; buttons != nullptr && index + 2 < buttons->frames.size();
         index += 4)
        if (buttons->frames[index].width == start->width &&
            buttons->frames[index].height == start->height) {
            start_art = &buttons->frames[index];
            start_grayed_art = &buttons->frames[index + 2];
            break;
        }
    expect(start_art != nullptr, "START's art is BUTTONS0's frame of its size");
    expect(
        synching->width == start->width && synching->height == start->height &&
            synching->x == start->x && synching->y == start->y,
        "SYNCHING stands in START's rectangle"
    );
    if (start_grayed_art != nullptr) {
        const auto pillars = frame_mask(doors->frames[8], door->x, door->y);
        Compare edge;
        edge.skip = &pillars;
        for (const auto& rows :
             {std::pair{0, 5}, std::pair{synching->height - 5, synching->height + 0}}) {
            edge.first_row = rows.first;
            edge.end_row = rows.second;
            expect(
                shows_grayed(d, art, *start_grayed_art, synching->x, synching->y, edge),
                "SYNCHING shows BUTTONS0's grayed frame, grayed and shaded"
            );
        }
    }
    d.snapshot("battleroom-synching");

    room.sync.finished = true; // the unit handshake with the remote player is over
    room.game->gui_flags |= 1U;
    d.frame();
    expect(start->active != 0 && !start->grayed, "START shows once the units are synced");
    d.snapshot("battleroom-start");
    // START's art is lit at its light level; its top and bottom rows lie
    // clear of the caption, and the open doors' pillars are left out.
    if (start_art != nullptr) {
        const auto pillars = frame_mask(doors->frames[8], door->x, door->y);
        Compare edge;
        edge.skip = &pillars;
        if (start->light_level != 0)
            edge.light = std::span(art.screen.light_table).subspan(start->light_level * 256U, 256);
        for (const auto& rows :
             {std::pair{0, 5}, std::pair{start->height - 5, start->height + 0}}) {
            edge.first_row = rows.first;
            edge.end_row = rows.second;
            expect(
                shows(compare_frame(
                    d.surface,
                    art.palette,
                    *start_art,
                    start->x,
                    start->y,
                    start->width,
                    start->height,
                    edge
                )),
                "START's art is drawn lit at its light level"
            );
        }
    }

    // Once the host is no longer ready, START grays under the open doors:
    // its grayed face, lit at its last light level, is grayed and shaded,
    // and the doors' pillars drawn over it keep their colours.
    expect(d.click("READY0"), "the host is no longer ready");
    room.game->gui_flags |= 1U;
    d.frame();
    d.frame();
    expect(start->active != 0 && start->grayed, "START grays");
    expect(shows_frame(d, art, doors, 8, door), "the doors' pillars stay over the grayed START");
    if (start_grayed_art != nullptr) {
        const auto pillars = frame_mask(doors->frames[8], door->x, door->y);
        Compare edge;
        edge.skip = &pillars;
        if (start->light_level != 0)
            edge.light = std::span(art.screen.light_table).subspan(start->light_level * 256U, 256);
        for (const auto& rows :
             {std::pair{0, 5}, std::pair{start->height - 5, start->height + 0}}) {
            edge.first_row = rows.first;
            edge.end_row = rows.second;
            expect(
                shows_grayed(d, art, *start_grayed_art, start->x, start->y, edge),
                "the grayed START's art is grayed and shaded"
            );
        }
    }
    d.snapshot("battleroom-start-grayed");
    expect(d.click("READY0"), "the host is ready again");
    room.game->gui_flags |= 1U;
    d.frame();
    d.frame();
    expect(start->active != 0 && !start->grayed, "START is enabled again");

    d.host.sounds.clear();
    d.pointer_click(start_x, start_y);
    expect(starts == 1 && d.played("BigButton"), "a click on START starts the game");
    // The match loader takes over without the battle room being left: no
    // multiplayer screen counts as showing, so a close request is not theirs.
    expect(
        !mp::multiplayer_showing() && !mp::multiplayer_request_exit_confirm(),
        "the battle room still counted as showing once the match started"
    );

    if (!check_room_round_boxes(d) || !check_game_list_boxes(d))
        return 1;
    if (!check_player_timeout(d))
        return 1;

    // SELGAME with more games than its ten rows: the bar shows beside the
    // ten columns and scrolls them together; Down selects the next game
    // without joining it.
    mp::multiplayer_reset();
    d.go(mp::kScreenProviders);
    if (auto* providers = mp::panel_control(mp::multiplayer_panel(), "DPLAY"))
        providers->list_selection = 1;
    if (!d.click("SELECT") ||
        !d.follow(mp::kScreenTcp, "the TCP/IP provider is chosen for SELGAME"))
        return 1;
    mp::panel_set_text(mp::multiplayer_panel(), "ADDRESS", "127.0.0.1");
    if (!d.click("OK") || !d.follow(mp::kScreenGameList, "the game list opens for the scroll bar"))
        return 1;
    auto& listed_sessions = mp::multiplayer_loopback();
    for (uint8_t game = 0; game < 12; ++game) {
        mp::SessionEntry entry{};
        entry.instance_guid[0] = static_cast<uint8_t>(40 + game);
        const auto title = "Game " + std::to_string(game);
        std::snprintf(
            entry.name, sizeof(entry.name), "%-16.16s%-15.15s", title.c_str(), "Seven Islands"
        );
        entry.max_players = 10;
        mp::PlayerSetupInfo info{};
        info.options = 2 | mp::option::watching_allowed;
        info.version_major = 3;
        std::memcpy(
            entry.user, reinterpret_cast<const uint8_t*>(&info) + mp::kSessionUserInfoOffset, 16
        );
        expect(mp::loopback_add_session(listed_sessions, entry), "a game is listed");
    }
    expect(d.click("UPDATE"), "UPDATE clicked");
    d.await_search();
    {
        auto& game_panel = mp::multiplayer_panel();
        const auto* game_names = control("GAMENAME");
        const auto* statuses = control("STATUS");
        const auto* pings = control("PING");
        const auto* bar = control("SLIDER");
        expect(
            game_names != nullptr && statuses != nullptr && pings != nullptr && bar != nullptr &&
                game_names->items.size() == 12,
            "twelve games listed"
        );
        if (game_names == nullptr || statuses == nullptr || pings == nullptr || bar == nullptr)
            return 1;
        expect(
            game_names->height == 160 && statuses->height == 160 &&
                game_names->list_last_first == 2 && bar->x == 618 && bar->y == 123 &&
                bar->height == 170 && bar->active != 0 && bar->scroll.knob_size == 139 &&
                bar->scroll.range == 28,
            "SELGAME's bar shows at 618,123 16x170 with a knob of 10/12 of 167 pixels"
        );
        const Art game_art =
            load_art(d.assets, "guis/selgame.gui", "bitmaps/selectgame2x.pcx", "anims/selgame.gaf");
        const auto* game_sliders = sequence(game_art.screen.shared_sprites, "SLIDERS");
        d.frame();
        d.snapshot("selgame-games");
        expect(shows_at(d, game_art, game_sliders, kUpArrowFrame, 618, 113), "SELGAME's up arrow");
        expect(
            shows_at(d, game_art, game_sliders, kDownArrowFrame, 618, 293), "SELGAME's down arrow"
        );
        expect(shows_at(d, game_art, game_sliders, kVerticalKnobFrame, 621, 126), "SELGAME's knob");
        d.host.requested.reset();
        const auto sent_before_refresh = listed_sessions.sent_count;
        d.key(kKeyDown);
        expect(
            game_names->list_selection == 1 && statuses->list_selection == 1 &&
                !d.host.requested.has_value() && listed_sessions.sent_count == sent_before_refresh,
            "Down selects the next game in every column without joining it"
        );
        for (int step = 0; step < 14; ++step)
            d.pointer_click(626, 298);
        expect(
            bar->scroll.knob == 14 && game_names->list_first == 1 && pings->list_first == 1 &&
                game_names->list_selection == 1,
            "the down arrow scrolls every column"
        );
        d.wheel(330, 200, -1.0F);
        expect(
            game_names->list_first == 2 && statuses->list_first == 2 && bar->scroll.knob == 28,
            "a wheel notch over a column scrolls them all to the last page"
        );
        d.wheel(330, 200, -1.0F);
        expect(game_names->list_first == 2, "and no further");
        d.frame();
        d.snapshot("selgame-games-scrolled");
        // A click on any column selects its game in every column without
        // joining it; a second click on that row joins it, and SELGAME then
        // asks for the name a join needs.
        const auto message_before = mp::multiplayer_message();
        d.pointer_click(200, 122 + 2 + 15 * 3 + 5);
        expect(
            game_names->list_selection == 5 && pings->list_selection == 5 &&
                statuses->list_selection == 5,
            "a click on MAPNAME's fourth row selects game 5 in every column"
        );
        expect(
            mp::multiplayer_message() == message_before &&
                game_panel.focus == mp::panel_find(game_panel, "MAPNAME") &&
                !d.host.requested.has_value() && listed_sessions.sent_count == sent_before_refresh,
            "one click does not join game 5"
        );
        d.pointer_click(200, 122 + 2 + 15 * 3 + 5);
        expect(
            box_text() == "You must enter your name" && mp::multiplayer_message().empty() &&
                game_panel.focus == mp::panel_find(game_panel, "NICKNAME"),
            "a second click on the row joins game 5, which needs a name"
        );
        oa::ui::frontend_dialogs::reset_dialogs();
    }
    for (const char letter : {'j', 'w'}) {
        d.go(mp::kScreenGameList);
        mp::panel_set_text(mp::multiplayer_panel(), "NICKNAME", "Guest");
        d.key(static_cast<uint32_t>(letter));
        expect(
            d.host.requested == mp::kScreenBattleroom &&
                ((mp::local_info(lobby).options & mp::option::watcher) != 0) == (letter == 'w'),
            letter == 'w' ? "W watches the selected game" : "J joins the selected game"
        );
    }
    check_launch_exit(d);
    check_engine_banner(d);
    check_screen_size_shown(d);
    check_room_drawn_as_original(d, art);
    check_arrows_back_to_pressed_row(d);
    check_pack_maps(d);
    check_pack_map_page(d);
    check_bound_base_maps(d);
    check_room_starts_on_first_map_found(d);
    check_room_behind_select_map(d);
    check_pack_map_titles(d);
    check_presence_badges(d);
    check_wide_names_shown_whole(d);
    check_player_row_focus(d);
    check_connection_keys(d);
    check_rebound_keys(d);
    check_bound_clock();

    if (oa::test::failed_checks() == 0)
        std::puts("multiplayer screen navigation passed");
    return oa::test::check_exit_status();
}
