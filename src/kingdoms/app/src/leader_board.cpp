// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "leader_board.hpp"

#include "campaign.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/text/fonts.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::kingdoms::app {
namespace {
namespace gui = ui::gui;
using formats::gui::Kind;
using formats::gui::Widget;

/// The screen holds one root, ten rows of seven controls and four headers;
/// every record, name and state row fits in this many bytes.
constexpr uint32_t arena_bytes = 0x10000;
constexpr oa_ref32 arena_base = 0x1000;

/// The screen's windows as toolkit records, beside the widgets they came from.
struct Board {
    std::unique_ptr<std::array<uint8_t, arena_bytes>> arena =
        std::make_unique<std::array<uint8_t, arena_bytes>>();
    uint32_t used{};
    oa_ref32 desktop{};
    std::vector<std::pair<oa_ref32, Widget*>> windows{};
    std::vector<std::pair<std::string, int32_t>> texts{};
    gui::ToolkitStore store{};
    gui::ToolkitHooks hooks{};

    oa_ref32 allocate(uint32_t size) {
        const uint32_t rounded = (size + 3U) & ~3U;
        if (used + rounded > arena_bytes)
            throw std::runtime_error("The leader board has more controls than its records hold.");
        const oa_ref32 reference = arena_base + used;
        std::memset(arena->data() + used, 0, rounded);
        used += rounded;
        return reference;
    }

    uint8_t* at(oa_ref32 reference) {
        if (reference < arena_base || reference - arena_base >= used)
            throw std::runtime_error("A leader board reference is outside its records.");
        return arena->data() + (reference - arena_base);
    }

    KingdomsWindow& window(oa_ref32 reference) {
        return *reinterpret_cast<KingdomsWindow*>(at(reference));
    }

    Widget* widget(oa_ref32 reference) {
        for (auto& [ref, item] : windows)
            if (ref == reference)
                return item;
        return nullptr;
    }

    /// Builds the record of one widget and, inside it, of its children.
    oa_ref32 build(Widget& item, oa_ref32 parent) {
        const oa_ref32 ref = allocate(sizeof(KingdomsWindow));
        windows.emplace_back(ref, &item);
        // Slots for each state's picture and caption, empty to start.
        const auto states = static_cast<uint32_t>(std::max(2, item.state_count));
        const oa_ref32 frames = allocate(states * 4U);
        const oa_ref32 captions = allocate(states * 4U);
        std::memset(at(frames), 0xff, states * 4U);
        std::memset(at(captions), 0xff, states * 4U);
        const auto count = static_cast<uint32_t>(item.children.size());
        const oa_ref32 children = count ? allocate(count * 4U) : 0;
        auto& w = window(ref);
        w.left = item.x;
        w.top = item.y;
        w.width = item.width;
        w.height = item.height;
        w.enabled = static_cast<uint8_t>(item.enabled);
        w.brush_id = w.cursor_id = w.font_id = -1;
        w.help_text = -1;
        w.parent = parent;
        w.state_index = item.state;
        w.state_count = item.state_count;
        w.frame_begin = frames;
        w.frame_end = w.frame_cap = frames + states * 4U;
        w.text_begin = captions;
        w.text_end = w.text_cap = captions + states * 4U;
        w.calls = static_cast<oa_ref32>(item.kind);
        if (!item.name.text.empty()) {
            const auto size = static_cast<uint32_t>(item.name.text.size() + 1);
            w.name = allocate(size);
            std::memcpy(at(w.name), item.name.text.c_str(), size);
        }
        w.children_begin = children;
        w.children_end = w.children_cap = children + count * 4U;
        for (uint32_t i = 0; i < count; ++i) {
            const oa_ref32 child = build(item.children[i], ref);
            std::memcpy(at(children + i * 4U), &child, sizeof child);
        }
        return ref;
    }

    void bind() {
        store.context = this;
        store.bytes = [](void* p, oa_ref32 ref) { return static_cast<Board*>(p)->at(ref); };
        store.reference_of = [](void* p, const void* byte) -> oa_ref32 {
            auto& self = *static_cast<Board*>(p);
            const auto* base = self.arena->data();
            const auto* address = static_cast<const uint8_t*>(byte);
            if (address < base || address >= base + self.used)
                return 0;
            return arena_base + static_cast<oa_ref32>(address - base);
        };
        store.allocate = [](void* p, uint32_t size) {
            return static_cast<Board*>(p)->allocate(size);
        };
        store.release = [](void*, oa_ref32) {};
        store.name_text = [](void* p, oa_ref32 ref) {
            return reinterpret_cast<char*>(static_cast<Board*>(p)->at(ref));
        };
        store.copy_name = [](void* p, const char* text) -> oa_ref32 {
            auto& self = *static_cast<Board*>(p);
            const auto size = static_cast<uint32_t>(std::strlen(text) + 1);
            const auto ref = self.allocate(size);
            std::memcpy(self.at(ref), text, size);
            return ref;
        };
        hooks.context = this;
        hooks.is_class = [](void* p, oa_ref32 ref, const char* name) {
            const auto kind = static_cast<Kind>(static_cast<Board*>(p)->window(ref).calls);
            return (kind == Kind::group_box && same_name(name, "GroupBox")) ||
                   (kind == Kind::static_widget && same_name(name, "Static")) ||
                   same_name(name, "Window");
        };
        hooks.create_text = [](void* p, const char* text, int32_t style) {
            auto& texts = static_cast<Board*>(p)->texts;
            texts.emplace_back(text, style);
            return static_cast<int32_t>(texts.size() - 1);
        };
        hooks.release_text = [](void*, int32_t) {};
        hooks.add_image = [](void*, int32_t) {};
        hooks.release_image = [](void*, int32_t) {};
        hooks.add_font = [](void*, int32_t) {};
        hooks.release_font = [](void*, int32_t) {};
    }

    /// Copies what the fill changed back to the widgets that are drawn.
    void apply() {
        const gui::ToolkitAccess access(store, hooks, desktop);
        for (auto& [ref, item] : windows) {
            const auto& w = window(ref);
            item->x = w.left;
            item->y = w.top;
            item->enabled = w.enabled;
            item->state = w.state_index;
            for (int32_t state = 0; state < w.state_count; ++state) {
                const int32_t text = access.text_at(w, state);
                if (text < 0)
                    continue;
                if (item->texts.size() <= static_cast<size_t>(state))
                    item->texts.resize(static_cast<size_t>(state) + 1);
                auto& caption = item->texts[static_cast<size_t>(state)];
                const auto& [words, style] = texts.at(static_cast<size_t>(text));
                caption.text.text = cross_platform_caption(words);
                caption.text.length = static_cast<int32_t>(caption.text.text.size());
                caption.alignment = style;
            }
        }
    }
};

/// Lists the shown controls in drawing order, a caption's group drawn as its text.
void flatten(Widget& into, const Widget& item) {
    for (const auto& child : item.children) {
        if (!child.enabled)
            continue;
        Widget shown = child;
        shown.children.clear();
        if (shown.kind == Kind::group_box && shown.state >= 0 &&
            static_cast<size_t>(shown.state) < shown.texts.size() &&
            !shown.texts[static_cast<size_t>(shown.state)].text.text.empty())
            shown.kind = Kind::static_widget;
        // A control without a font of its own draws in the text handler's default font.
        if (shown.font.name.text.empty()) {
            shown.font.name.text = std::string(ui::text::fonts::default_font_file);
            shown.font.name.length = static_cast<int32_t>(shown.font.name.text.size());
        }
        into.children.push_back(std::move(shown));
        flatten(into, child);
    }
}

/// One line naming the position and every shown row.
std::string describe(const Widget& root, const Board& board) {
    std::ostringstream line;
    line << "Leader board at " << root.x << ',' << root.y << ':';
    for (const auto& [ref, item] : board.windows) {
        if (!item->enabled || item->name.text.size() != 1 || item->kind != Kind::group_box)
            continue;
        line << " [";
        const char* separator = "";
        for (const auto& child : item->children) {
            const std::string_view field(child.name.text);
            if (field != "Player" && field != "Kills" && field != "Losses" && field != "Score")
                continue;
            const auto state = static_cast<size_t>(child.state);
            line << separator << (state < child.texts.size() ? child.texts[state].text.text : "");
            separator = " ";
        }
        line << ']';
    }
    return line.str();
}
} // namespace

std::string draw_leader_board(
    LeaderBoardScreen& screen,
    const KingdomsGame& game,
    bool clock_shown,
    const ui::ingame_menus::LeaderBoardHooks& hooks,
    AssetStore& store,
    present::surface::Frame& frame,
    PictureCache& cache
) {
    // With the scorecard off the fill only hides the board, so nothing is read.
    constexpr uint16_t scorecard_shown = 0x8;
    if ((game.link_flags & scorecard_shown) == 0) {
        screen.described.clear();
        return {};
    }
    if (!screen.file) {
        Widget file{};
        if (auto problem = read_panel(store, "leaderboard", file); !problem.empty())
            return problem;
        screen.file = std::move(file);
    }
    Widget root = *screen.file;
    Board board{};
    board.bind();
    board.desktop = board.allocate(sizeof(KingdomsUiBlock));
    auto& desk = *reinterpret_cast<KingdomsUiBlock*>(board.at(board.desktop));
    desk.leading[gui::toolkit_rules::desktop_width_word] = frame.width();
    desk.leading[gui::toolkit_rules::desktop_height_word] = frame.height();
    screen.board.root = board.build(root, 0);

    // The fill loads each logo into its window; the widget draws that frame.
    struct Fill {
        Board& board;
        const ui::ingame_menus::LeaderBoardHooks& match;
    } fill{board, hooks};

    auto own = hooks;
    own.context = &fill;
    own.player_reference = [](void* p, uint8_t seat) {
        const auto& m = static_cast<Fill*>(p)->match;
        return m.player_reference(m.context, seat);
    };
    own.player = [](void* p, oa_ref32 row) -> const KingdomsPlayer& {
        const auto& m = static_cast<Fill*>(p)->match;
        return m.player(m.context, row);
    };
    own.info = [](void* p, oa_ref32 info) -> const KingdomsPlayerInfo& {
        const auto& m = static_cast<Fill*>(p)->match;
        return m.info(m.context, info);
    };
    own.mission_kind = [](void* p, oa_ref32 mission) {
        const auto& m = static_cast<Fill*>(p)->match;
        return m.mission_kind(m.context, mission);
    };
    own.lookup = [](void* p, const char* key) {
        const auto& m = static_cast<Fill*>(p)->match;
        return m.lookup(m.context, key);
    };
    own.announce = [](void* p, const char* line) {
        const auto& m = static_cast<Fill*>(p)->match;
        m.announce(m.context, line);
    };
    own.load_frame = [](void* p,
                        KingdomsWindow& window,
                        const char* file,
                        const char* sequence,
                        int32_t frame_index,
                        int32_t flags) {
        auto& board = static_cast<Fill*>(p)->board;
        const gui::ToolkitAccess access(board.store, board.hooks, board.desktop);
        auto* item = board.widget(access.reference(&window));
        if (!item)
            return;
        formats::gui::Frame picture{};
        picture.kind = 1;
        picture.gaf = {static_cast<int32_t>(std::strlen(file)), file};
        picture.sequence = {static_cast<int32_t>(std::strlen(sequence)), sequence};
        picture.frame = frame_index;
        picture.flag = flags;
        // The picture serves every state of the window.
        item->frames.assign(static_cast<size_t>(std::max(2, item->state_count)), picture);
    };
    const gui::DesktopRecords records{board.store, board.hooks, board.desktop};
    ui::ingame_menus::ui_fill_leaderboard(
        screen.board, game, frame.width(), clock_shown, records, own
    );
    board.apply();
    if (!root.enabled) {
        screen.described.clear();
        return {};
    }
    auto line = describe(root, board);
    if (line != screen.described) {
        screen.news = line;
        screen.described = std::move(line);
    }
    Widget shown = root;
    shown.children.clear();
    flatten(shown, root);
    auto drawn = draw_controls(store, shown, frame, cache);
    return drawn.problem;
}

} // namespace oa::kingdoms::app
