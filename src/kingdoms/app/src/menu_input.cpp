// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The main menu stores its controls as the core's window records. The GUI
// routes pointer and key events and handles plain buttons through the
// toolkit. The frontend handles the menu panel's keys.

#include "oa/kingdoms/app/menu_input.hpp"
#include "gauge_images.hpp"
#include "oa/kingdoms/ui/gui/dialog.hpp"
#include "oa/kingdoms/ui/gui/anim_buttons.hpp"
#include "oa/kingdoms/present/palette.hpp"
#include <map>
#include "game_sound.hpp"

#include "campaign.hpp"
#include "demo.hpp"
#include "loading.hpp"
#include "oa/kingdoms/data/defs_effects/animations.hpp"
#include "oa/kingdoms/ui/hud/battle_widgets.hpp"
#include "menu_controls.hpp"

#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/ui.hpp"
#include "oa/kingdoms/netgame/lobby/battle_room.hpp"
#include "oa/platform/files.hpp"
#include "oa/kingdoms/ui/console/commands.hpp"
#include "oa/kingdoms/ui/console/unit_commands.hpp"
#include "oa/kingdoms/ui/frontend/messages.hpp"
#include "oa/kingdoms/ui/frontend/lobby.hpp"
#include "oa/kingdoms/ui/frontend/screens.hpp"
#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/gui/progress_group.hpp"
#include "oa/kingdoms/ui/gui/window.hpp"
#include "oa/kingdoms/data/languages.hpp"
#include "oa/kingdoms/ui/language.hpp"
#include "oa/kingdoms/ui/gui/list_edit.hpp"
#include "oa/kingdoms/ui/screens_dialogs.hpp"
#include "oa/kingdoms/ui/screens_skirmish/room_controls.hpp"
#include "oa/kingdoms/ui/hud/unit_card.hpp"
#include "oa/kingdoms/ui/hud/desktop.hpp"
#include "oa/kingdoms/ui/ingame_menus.hpp"
#include "oa/kingdoms/ui/hud/selection.hpp"
#include "oa/kingdoms/data/defs_units.hpp"

#include <algorithm>
#include <array>
#include <filesystem>
#include <functional>
#include <cstring>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace oa::kingdoms::app {

namespace gui = oa::kingdoms::ui::gui;
namespace frontend = oa::kingdoms::ui::frontend::screens;
using gui::WindowMessage;

namespace {

/// The bytes the menu's records take: the desktop, its list, the panel, its
/// children's list, one window per control with its sound row, and the
/// names. The main menu needs under a fifth of it.
/// Message screens and the room's nested controls share this store.
constexpr uint32_t kStoreBytes = 256 * 1024;

/// The reference of the store's first byte. References are byte positions
/// from there, so 0 is never a record.
constexpr oa_ref32 kStoreBase = 0x1000;

/// Pointer buttons held during a gesture.
constexpr uint32_t kLeftHeld = 0x1;
constexpr uint32_t kRightHeld = 0x2;

/// Plain buttons have fixed slots for disabled, press and activation sounds.
constexpr uint32_t kPlainSoundSlots = 3;

/// A movie button's states while it is pressed and once it is let go; below
/// kMovieReady it takes no press.
constexpr int32_t kMoviePressed = 3;
constexpr int32_t kMovieReleased = 4; ///< see kMoviePressed
constexpr int32_t kMovieReady = 2;    ///< see kMoviePressed

/// A movie button's press sound.
constexpr int32_t kPressSound = 1;

/// The control the help line is drawn in.
constexpr std::string_view kHelpControl = "HelpText";

using menu::Role;

/// Identifies the check boxes that edit the local battle settings.
bool solo_rule(Role role) {
    return role == Role::start_rule || role == Role::sight_rule || role == Role::map_rule ||
           role == Role::monarch_rule || role == Role::balance_rule;
}

/// Maps device navigation keys to the desktop's key codes.
int32_t desktop_key(int32_t code) {
    constexpr auto keys = gui::toolkit_rules::keys();
    switch (code) {
    case menu_keys::del:
        return keys.del;
    case menu_keys::home:
        return keys.home;
    case menu_keys::end:
        return keys.end;
    case menu_keys::page_up:
        return keys.page_up;
    case menu_keys::page_down:
        return keys.page_down;
    case menu_keys::up:
        return keys.up;
    case menu_keys::down:
        return keys.down;
    case menu_keys::left:
        return keys.left;
    case menu_keys::right:
        return keys.right;
    default:
        return code;
    }
}

} // namespace

bool chooser_message(const MenuEvent& event, bool& dragging, WindowMessage& message) {
    const auto codes = ui::gui::window_codes();
    message = {};
    message.x = event.x;
    message.y = event.y;
    switch (event.kind) {
    case MenuEvent::Kind::move:
        message.code = codes.mouse_move;
        break;
    case MenuEvent::Kind::press: {
        dragging = true;
        constexpr int32_t left_double = 0x203;
        message.code = event.double_click ? left_double : codes.left_down;
        break;
    }
    case MenuEvent::Kind::release:
        dragging = false;
        message.code = codes.left_up;
        break;
    case MenuEvent::Kind::key:
        message.code = codes.key_down;
        message.key = desktop_key(event.key);
        break;
    default:
        return false;
    }
    message.buttons = static_cast<uint32_t>(dragging);
    return true;
}

std::vector<std::string> sounds_named(const formats::gui::Widget& root) {
    std::vector<std::string> files;
    const auto visit = [&](const auto& self, const formats::gui::Widget& widget) -> void {
        for (const auto& sound : widget.sounds)
            if (!sound.name.text.empty())
                files.push_back(sound.name.text);
        for (const auto& child : widget.children)
            self(self, child);
    };
    visit(visit, root);
    return files;
}

bool outlasts_box(std::span<const std::string> beneath, std::string_view file) {
    return std::ranges::any_of(beneath, [&](const auto& name) { return same_name(name, file); });
}

int32_t shifted_key(int32_t key) noexcept {
    constexpr std::string_view plain = "`1234567890-=[]\\;',./";
    constexpr std::string_view shifted = "~!@#$%^&*()_+{}|:\"<>?";
    static_assert(plain.size() == shifted.size());
    if (key >= 'a' && key <= 'z')
        return key - ('a' - 'A');
    const auto at = key >= ' ' && key <= '~' ? plain.find(static_cast<char>(key)) : plain.npos;
    return at == plain.npos ? key : shifted[at];
}

int32_t menu_key(uint32_t keycode) noexcept {
    switch (keycode) {
    case ',':
    case menu_keys::left_command:
    case menu_keys::right_command:
    case '\b':
    case menu_keys::del:
    case menu_keys::left_shift:
    case menu_keys::right_shift:
    case menu_keys::left_ctrl:
    case menu_keys::right_ctrl:
    case menu_keys::tab:
    case menu_keys::f2:
    case menu_keys::home:
    case menu_keys::end:
    case menu_keys::page_up:
    case menu_keys::page_down:
    case menu_keys::left:
    case menu_keys::right:
    case menu_keys::up:
    case menu_keys::down:
        return static_cast<int32_t>(keycode);
    default:
        break;
    }
    const bool letter = keycode >= 'a' && keycode <= 'z';
    const bool digit = keycode >= '0' && keycode <= '9';
    if (keycode == static_cast<uint32_t>(menu_keys::enter) ||
        keycode == static_cast<uint32_t>(menu_keys::escape) || keycode == ' ' || letter || digit)
        return static_cast<int32_t>(keycode);
    return 0;
}

int32_t setup_key(int32_t key) noexcept {
    constexpr auto keys = ui::gui::toolkit_rules::keys();
    switch (key) {
    case menu_keys::del:
        return keys.del;
    case menu_keys::home:
        return keys.home;
    case menu_keys::end:
        return keys.end;
    case menu_keys::page_up:
        return keys.page_up;
    case menu_keys::page_down:
        return keys.page_down;
    case menu_keys::left:
        return keys.left;
    case menu_keys::right:
        return keys.right;
    case menu_keys::up:
        return keys.up;
    case menu_keys::down:
        return keys.down;
    default:
        return key;
    }
}

struct MenuInput::Records {
    std::vector<uint8_t> bytes = std::vector<uint8_t>(kStoreBytes);
    uint32_t used{0};

    oa_ref32 desktop{};
    oa_ref32 panel{};
    oa_ref32 build_panel{};
    oa_ref32 unit_panel{};
    ui::hud::PressedLamps* lamps{}; ///< the match's, while a unit is selected
    std::function<void(oa_ref32, const gui::WindowNotify&)> unit_click{};
    formats::gui::Kind panel_kind{};
    KingdomsGame* battle_game{};
    KingdomsMatchSettings* battle_settings{};
    int32_t battle_kind{};
    BattleAction battle_action{};
    std::string exit_file{};
    ui::ingame_menus::Click pending_exit{};
    std::span<const oa_ref32> cursors{};
    oa_ref32* battle_cursor{};
    oa_ref32 held_cursor{};
    bool entering_address{};
    bool chatting{};
    bool room_rules{}; ///< the setting boxes of a network room take presses
    oa_ref32 line_edit{};
    oa_ref32 accept{};
    static constexpr uint32_t player_limit = OA_KINGDOMS_PLAYER_NAME_BYTES - 1;
    bool shift_left{};
    bool shift_right{};

    /// Each child's window, role, hit box and sound and help texts, in the
    /// screen file's order.
    struct Control {
        oa_ref32 window{};
        Role role{Role::other};
        formats::gui::Kind kind{};
        HitBox box{};
        HitBox bar{}; ///< a list's scroll bar, which has no help
    };

    data::languages::TranslationTable wording{};

    ~Records() { data::languages::translation_table_free(&wording); }

    bool external{};
    std::optional<gui::WindowNotify> activation{};
    std::vector<Control> controls{};
    std::vector<oa::formats::gui::Caption> helps{};
    /// The sound files the controls' sound rows name, by handle.
    std::vector<std::string> sound_table{};
    /// The files the screens under this box name. Empty for a screen that is no box.
    std::optional<std::vector<std::string>> beneath{};
    /// Set while a key presses a control, not the pointer.
    bool keyed{};
    std::string enter{};
    std::string escape{};
    std::size_t help_line{0};

    int32_t pointer_x{0};
    int32_t pointer_y{0};
    /// Where the pointer stood when a box covered the panel; nothing while no box does.
    std::optional<std::array<int32_t, 2>> covered{};
    /// Whether the pointer has moved onto the panel since it came to the screen.
    bool reached{};
    uint32_t held{0};
    menu::Selection selection{};
    menu::MenuSession local{};
    menu::MenuSession* session{&local};
    bool quit{false};
    const oa::AssetStore* demo{};
    ui::screens_dialogs::Screen* modal{};
    MenuInput* requester{};
    std::string notice{};
    bool setup{};
    /// Child index a setup screen hands to its owner. Message boxes use `activation`.
    std::optional<std::size_t> setup_child{};
    bool main_menu{};
    MenuAction action{};
    uint8_t action_row{};
    bool adventure{};
    bool options_available{};
    bool options_requested{};
    bool information_requested{};
    std::string help_text{};
    std::string choice{};
    std::vector<std::string> reports{};
    GameSound* playback{};
    std::vector<std::string> played{};
    bool changed{false};

    gui::ToolkitStore store{};
    gui::ToolkitHooks hooks{};
    frontend::ScreenHooks screen_hooks{};
    frontend::ScreenMenuState screen_state{};

    // --- The store -----------------------------------------------------------

    /// Rounds a record or string to the next word boundary.
    static uint32_t word_bytes(uint32_t size) { return (size + 3U) & ~3U; }

    /// The unit cards resize image rows and child lists during construction.
    /// Each freed span remains in the arena for a subsequent allocation of the same size.
    struct Blocks {
        std::map<oa_ref32, uint32_t> live;
        std::multimap<uint32_t, oa_ref32> free;
    };

    std::unique_ptr<Blocks> blocks;

    oa_ref32 allocate(uint32_t size) {
        const uint32_t rounded = word_bytes(size);
        if (blocks && rounded) {
            auto slot = blocks->free.find(rounded);
            if (slot != blocks->free.end()) {
                const auto ref = slot->second;
                blocks->free.erase(slot);
                blocks->live.emplace(ref, rounded);
                std::memset(at(ref), 0, rounded);
                return ref;
            }
        }
        if (used + rounded > bytes.size())
            throw std::runtime_error("The main menu has more controls than its records hold.");
        const oa_ref32 reference = kStoreBase + used;
        if (blocks && rounded)
            blocks->live.emplace(reference, rounded);
        used += rounded;
        return reference;
    }

    uint8_t* at(oa_ref32 reference) {
        if (modal && reference == panel)
            return reinterpret_cast<uint8_t*>(&modal->box);
        if (reference < kStoreBase || reference - kStoreBase >= bytes.size())
            throw std::runtime_error("A menu record names a byte outside its store.");
        return bytes.data() + (reference - kStoreBase);
    }

    oa_ref32 reference_of(const void* byte) const noexcept {
        if (modal && byte == &modal->box)
            return panel;
        const auto* p = static_cast<const uint8_t*>(byte);
        if (p < bytes.data() || p >= bytes.data() + bytes.size())
            return 0;
        return kStoreBase + static_cast<oa_ref32>(p - bytes.data());
    }

    template <class R>
    R& record(oa_ref32 reference) {
        return *reinterpret_cast<R*>(at(reference));
    }

    oa_ref32 text(std::string_view value) {
        const oa_ref32 reference = allocate(static_cast<uint32_t>(value.size() + 1));
        std::memcpy(at(reference), value.data(), value.size());
        at(reference)[value.size()] = 0;
        return reference;
    }

    void write_word(oa_ref32 reference, uint32_t value) {
        std::memcpy(at(reference), &value, sizeof value);
    }

    [[nodiscard]] gui::DesktopRecords desk() const noexcept {
        return gui::DesktopRecords{store, hooks, desktop};
    }

    struct Image {
        formats::gui::Frame frame{};
        int32_t references{1};
    };

    std::vector<Image> images{};

    /// State images on both the command panel and the builder grid.
    void allocate_frames(KingdomsWindow& window) {
        const auto size = static_cast<uint32_t>(window.state_count) * 4u;
        window.frame_begin = allocate(size);
        window.frame_cap = window.frame_end = window.frame_begin + size;
        std::memset(at(window.frame_begin), 0xff, size);
    }

    int32_t image(const char* path, int32_t mode) {
        auto free = std::find_if(images.begin(), images.end(), [](const Image& item) {
            return !item.references;
        });
        const auto index = static_cast<size_t>(free - images.begin());
        if (free == images.end())
            images.emplace_back();
        auto& item = images[index];
        item.references = 1;
        auto& frame = item.frame;
        frame.gaf.text = path;
        frame.flag = mode;
        return static_cast<int32_t>(index);
    }

    /// Keeps window help handles in the same text store as the unit cards.
    template <class Owner>
    static void bind_text(gui::ToolkitHooks& hooks) {
        hooks.create_text = [](void* p, const char* caption, int32_t) {
            auto& labels = static_cast<Owner*>(p)->windows.helps;
            labels.emplace_back().text.text = caption;
            return static_cast<int32_t>(labels.size() - 1);
        };
        hooks.release_text = [](void* p, int32_t id) {
            if (id >= 0)
                static_cast<Owner*>(p)->windows.helps.at(static_cast<size_t>(id)) = {};
        };
    }

    template <class Owner>
    static void bind_images(gui::ToolkitHooks& hooks) {
        bind_text<Owner>(hooks);
        hooks.add_image = [](void* p, int32_t image) {
            // A card clears its old portrait by assigning the empty handle.
            if (image == -1)
                return;
            ++static_cast<Owner*>(p)->windows.images.at(static_cast<size_t>(image)).references;
        };
        hooks.release_image = [](void* p, int32_t image) {
            if (image == -1)
                return;
            auto& entry = static_cast<Owner*>(p)->windows.images.at(static_cast<size_t>(image));
            if (!--entry.references)
                entry.frame = {};
        };
    }

    template <class Owner>
    static void bind_portrait(ui::hud::CardHooks& card) {
        card.picture_size = [](void* p, const char* path) -> int32_t {
            const auto file = static_cast<Owner*>(p)->files.read_if_present(path);
            return file ? static_cast<int32_t>(file->bytes.size()) : 0;
        };
        card.load_picture = [](void* p, const char* path, int32_t mode) {
            return static_cast<Owner*>(p)->windows.image(path, mode);
        };
    }

    void apply_images(
        formats::gui::Widget& widget, const KingdomsWindow& child, const gui::ToolkitAccess& access
    ) {
        for (int32_t face = 0; face < child.state_count; ++face) {
            const auto handle = access.image_at(child, face);
            if (handle < 0)
                continue;
            if (widget.frames.size() < static_cast<size_t>(child.state_count))
                widget.frames.resize(static_cast<size_t>(child.state_count));
            widget.frames[face] = images.at(static_cast<size_t>(handle)).frame;
        }
    }

    void update_orders(
        const Orders& orders,
        const ui::hud::CardHooks& card,
        oa::formats::gui::Widget& menu,
        std::span<const oa_ref32> children,
        Records* previous,
        uint32_t tick
    );

    struct Controls {
        Records& records;
        ui::hud::DesktopHooks& hooks;
        oa_ref32 lock{};

        static Controls& from(void* context) { return *static_cast<Controls*>(context); }

        /// Binds the installed desktop and its interface lock to this gesture.
        ui::hud::CommandUi bind() {
            ui::hud::CommandUi command_ui{};
            command_ui.store = records.store;
            command_ui.hooks = records.hooks;
            command_ui.context = this;
            command_ui.lock = [](void* p) {
                auto& current = Controls::from(p);
                auto& h = current.hooks;
                current.lock = h.gui_lock(h.context);
                h.enter(h.context, current.lock);
                return current.lock;
            };
            command_ui.unlock = [](void* p) {
                auto& current = Controls::from(p);
                current.hooks.leave(current.hooks.context, current.lock);
            };
            command_ui.desktop = [](void* p) -> KingdomsWindow* {
                auto& current = Controls::from(p);
                auto& h = current.hooks;
                const auto found = h.find_panel(h.context, "InGameDesktop", "Panel");
                if (!found.window || !found.in_game)
                    return nullptr;
                return &current.records.record<ui::hud::SelectionDesktop>(current.records.panel)
                            .panel;
            };
            return command_ui;
        }
    };

    // --- Lookups -------------------------------------------------------------

    const Control* control(oa_ref32 window) const noexcept {
        for (const Control& each : controls)
            if (each.window == window)
                return &each;
        return nullptr;
    }

    Role role(oa_ref32 window) const noexcept {
        if (window == panel)
            return Role::panel;
        const Control* found = control(window);
        return found != nullptr ? found->role : Role::other;
    }

    std::string name_of(oa_ref32 window) {
        const KingdomsWindow& record = this->record<KingdomsWindow>(window);
        return record.name == 0 ? std::string()
                                : std::string(reinterpret_cast<char*>(at(record.name)));
    }

    /// Finds the battle-room row a button belongs to. Every row's buttons have the
    /// same names, and an empty row shows only its name, so the name buttons mark
    /// the rows. A panel without them has one row for each button of this name.
    ///
    /// @param source the clicked button
    /// @return the row, counted from the top at 0
    uint8_t room_row(oa_ref32 source) {
        const auto middle = [&](oa_ref32 window) {
            const auto& box = record<KingdomsWindow>(window);
            return box.top + box.height / 2;
        };
        const auto rows = [&](const std::string& name) {
            std::vector<int32_t> middles;
            for (const auto& child : controls)
                if (same_name(name_of(child.window), name))
                    middles.push_back(middle(child.window));
            std::ranges::sort(middles);
            return middles;
        };
        auto names = rows("PlayerName");
        if (names.empty())
            names = rows(name_of(source));
        // A row's buttons differ in height, so the nearest name is the row's own.
        const auto nearest = std::ranges::min_element(names, {}, [&](int32_t name) {
            return std::abs(name - middle(source));
        });
        return static_cast<uint8_t>(nearest - names.begin());
    }

    /// Finds an installed top-level window by its name and toolkit class.
    KingdomsWindow* find_window(const char* name, const char* kind) {
        const gui::ToolkitAccess access(store, hooks, desktop);
        const auto& list = record<KingdomsUiBlock>(desktop);
        for (int32_t i = 0; i < access.window_count(&list); ++i) {
            auto* window = access.window_at(&list, i);
            if (window && gui::toolkit_ops::window_is_named(window, name, access) &&
                access.is_class(window, kind))
                return window;
        }
        return nullptr;
    }

    // --- The menu's own handlers -----------------------------------------------

    /// Whether a point lies in a window, as its own hit test says: a movie
    /// button's box, any other window's rectangle.
    bool contains(oa_ref32 window, int32_t x, int32_t y) {
        return hooks.contains(this, window, x, y);
    }

    /// Plays one of a control's sounds, as its sound row names it.
    void play(oa_ref32 window, int32_t slot) {
        gui::play_window_sound(desk(), record<KingdomsWindow>(window), slot);
    }

    /// A movie button's press: from its ready state it takes the capture,
    /// shows itself pressed and plays its press, lets the capture go, and is
    /// activated, which plays its activation and tells the menu.
    bool movie_left_down(KingdomsWindow& button) {
        if (button.state_index < kMovieReady)
            return true;
        gui::desktop_capture(desk(), &button);
        button.state_index = kMoviePressed;
        play(reference_of(&button), kPressSound);
        gui::desktop_capture(desk(), nullptr);
        button.state_index = kMovieReleased;
        gui::activate_button(desk(), button);
        return true;
    }

    /// The pointer is taken by a window that holds the capture or is under
    /// the pointer; either way the window's cursor is shown.
    bool takes_pointer(KingdomsWindow& window, const WindowMessage* message) {
        gui::WindowHooks window_hooks;
        window_hooks.context = this;
        window_hooks.captured = [](void* context) -> const KingdomsWindow* {
            auto& self = *static_cast<Records*>(context);
            return gui::desktop_captured(self.desk());
        };
        window_hooks.hit = [](void* context, KingdomsWindow& hit, int32_t x, int32_t y) -> uint8_t {
            auto& self = *static_cast<Records*>(context);
            return static_cast<uint8_t>(self.contains(self.reference_of(&hit), x, y));
        };
        window_hooks.set_cursor = hooks.apply_cursor;
        return gui::gui_is_hit_or_manager(window, message, window_hooks);
    }

    /// The panel's key: the frontend's own handling clicks the control the
    /// menu's help text names for Enter or Escape, then passes the key on.
    bool panel_key_down(const WindowMessage* message) {
        if (message == nullptr)
            return false;
        if (modal)
            return modal->key(modal->box, desk(), message->key, screen_hooks);
        auto& prefix = record<frontend::HelpPrefix>(panel);
        frontend::KeyPress press{};
        press.key = message->key;
        return frontend::activate_help_key(prefix, &press, screen_state, screen_hooks) != 0;
    }

    /// The menu hears a control it holds was activated.
    void clicked(const gui::WindowNotify& event) {
        if (modal) {
            modal->notify(modal->box, desk(), event);
            return;
        }
        const oa_ref32 source = event.source;
        const std::string name = name_of(source);
        if (setup) {
            if (const auto* sender = control(source))
                setup_child = static_cast<std::size_t>(sender - controls.data());
            return;
        }
        if (adventure) {
            choice = name;
            return;
        }
        if (options_available && same_name(name, "Options")) {
            options_requested = true;
            return;
        }
        if (options_available && same_name(name, "GameInfo")) {
            information_requested = true;
            return;
        }
        if (same_name(name, "OK")) {
            action = line_edit && !chatting ? MenuAction::accept : MenuAction::previous;
            return;
        }
        if (same_name(name, "ChangeUser")) {
            action = MenuAction::choose;
            return;
        }
        if (same_name(name, "NextPage")) {
            action = MenuAction::next_page;
            return;
        }
        if (same_name(name, "PreviousPage")) {
            action = MenuAction::prior_page;
            return;
        }
        if (same_name(name, "Resume") || same_name(name, "Cancel") || same_name(name, "Previous") ||
            same_name(name, "MainMenu")) {
            action = MenuAction::previous;
            return;
        }
        if (same_name(name, "PlayerName") || same_name(name, "PlayerSide") ||
            same_name(name, "PlayerTeam") || same_name(name, "PlayerColor")) {
            action_row = room_row(source);
            action = same_name(name, "PlayerName")    ? MenuAction::player_name
                     : same_name(name, "PlayerTeam")  ? MenuAction::player_team
                     : same_name(name, "PlayerColor") ? MenuAction::player_colour
                     : action_row == 0                ? MenuAction::player_side
                                                      : MenuAction::computer_side;
            return;
        }
        if (same_name(name, "PlayerReady")) {
            action = MenuAction::toggle_ready;
            return;
        }
        if (room_rules && same_name(name, "PrivateChat")) {
            choice = name;
            return;
        }
        if (room_rules && ui::screens_skirmish::rule_ticked({}, name)) {
            action = MenuAction::room_rule;
            choice = name;
            return;
        }
        if (same_name(name, "Play")) {
            action = MenuAction::play;
            return;
        }
        if (same_name(name, "HostGame")) {
            action = MenuAction::host;
            return;
        }
        if (same_name(name, "Update")) {
            action = MenuAction::refresh;
            return;
        }
        if (same_name(name, "Join")) {
            action = MenuAction::join;
            return;
        }
        if (demo && !same_name(name, "Credits")) {
            notice = demo_choice(*demo, name, reports);
            if (!notice.empty()) {
                reports.push_back(notice);
                return;
            }
        }
        // Exit on a battle menu opens that menu's question. Only the main menu ends the game.
        if (same_name(name, "Exit") && !main_menu) {
            choice = name;
            return;
        }
        if (!same_name(name, "Exit"))
            choice = name;
        if (same_name(name, "Proceed"))
            return;
        menu::video_play_menu_movie(
            record<KingdomsWindow>(panel), record<KingdomsWindow>(source), desk(), *session
        );
        selection = session->take();
        if (selection.destination == menu::Destination::book)
            action = MenuAction::story;
        if (selection.destination == menu::Destination::opponent)
            action = MenuAction::multiplayer;
        if (selection.destination == menu::Destination::machine)
            action = MenuAction::setup;
        if (selection.quit) {
            quit = true;
            reports.push_back(name + " was clicked: the game ends.");
        }
    }

    bool handle(oa_ref32 window, int32_t code, const WindowMessage* message) {
        const auto codes = gui::window_codes();
        auto& record = this->record<KingdomsWindow>(window);
        const Role kind = role(window);
        if (kind == Role::setup_control && code == codes.left_down) {
            gui::activate_button(desk(), record);
            return true;
        }
        const bool checkbox = solo_rule(kind) || kind == Role::ready_box;
        if ((kind == Role::plain_button || kind == Role::radio_button || checkbox) &&
            (code == codes.mouse_move || code == codes.left_down || code == codes.left_up ||
             (solo_rule(kind) && code == codes.key_down))) {
            const int32_t before = record.state_index;
            bool taken;
            if (checkbox) {
                const gui::ToolkitAccess access(store, hooks, desktop);
                constexpr auto rules = gui::toolkit_rules::controls;
                if (code == codes.mouse_move)
                    taken = gui::toolkit_ops::check_box_mouse_move(&record, message, rules, access);
                else if (code == codes.left_down)
                    taken = gui::toolkit_ops::check_box_left_down(&record, rules, access);
                else if (code == codes.key_down)
                    taken = gui::toolkit_ops::check_box_key_down(&record, message, rules, access);
                else
                    taken = gui::toolkit_ops::check_box_left_up(&record, message, rules, access);
            } else if (code == codes.mouse_move)
                taken = gui::track_button(desk(), record, message);
            else if (code == codes.left_down)
                taken = gui::press_button(desk(), record);
            else if (kind == Role::radio_button)
                taken = gui::toolkit_ops::radio_left_up(
                    &record,
                    message,
                    gui::toolkit_rules::controls,
                    gui::ToolkitAccess(store, hooks, desktop)
                );
            else
                taken = message != nullptr && gui::release_button(desk(), record, *message);
            if (record.state_index != before)
                changed = true;
            return taken;
        }
        if (adventure && kind == Role::other && code == codes.left_down) {
            gui::WindowNotify click{};
            click.source = window;
            clicked(click);
            return true;
        }
        if (code == codes.mouse_move)
            return takes_pointer(record, message);
        if (code == codes.left_down && kind == Role::movie_button)
            return movie_left_down(record);
        if (code == codes.key_down) {
            if (kind == Role::panel)
                return panel_key_down(message);
            return message != nullptr && gui::window_key_down(desk(), record, *message);
        }
        if (code == codes.key_up)
            return message != nullptr && gui::window_key_up(desk(), record, *message);
        return false;
    }

    // --- Building --------------------------------------------------------------

    void fill_window(
        KingdomsWindow& window, const oa::formats::gui::Widget& widget, oa_ref32 parent_window
    ) {
        window.left = widget.x;
        window.top = widget.y;
        window.width = widget.width;
        window.height = widget.height;
        window.enabled = static_cast<uint8_t>(widget.enabled);
        window.hittable = static_cast<uint8_t>(widget.hittable);
        window.active = static_cast<uint8_t>(widget.active);
        window.close = 0;
        window.brush_id = -1;
        window.cursor_id = -1;
        window.font_id = -1;
        oa::ui::toolkit::assign_name(
            window,
            widget.name.text.empty() ? nullptr : widget.name.text.c_str(),
            gui::ToolkitAccess(store, hooks)
        );
        window.parent = parent_window;
        window.state_index = widget.state;
        window.state_count = widget.state_count;
        window.help_text = -1;
        if (widget.kind == oa::formats::gui::Kind::static_widget) {
            const uint32_t size = static_cast<uint32_t>(std::max(2, widget.state_count)) * 4u;
            window.frame_begin = allocate(size);
            window.frame_cap = window.frame_end = window.frame_begin + size;
            window.text_begin = allocate(size);
            window.text_cap = window.text_end = window.text_begin + size;
            std::memset(at(window.frame_begin), 0xff, size);
            std::memset(at(window.text_begin), 0xff, size);
        }
        // The root stores Enter and Escape bindings in the same field.
        if (parent_window && !widget.help.text.text.empty()) {
            window.help_text = static_cast<int32_t>(helps.size());
            helps.push_back(widget.help);
        }
    }

    /// Returns the storage needed for a control in the menu tree.
    static uint32_t window_bytes(const formats::gui::Widget& child) {
        if (child.kind == formats::gui::Kind::check_box)
            return sizeof(KingdomsCheckBox);
        if (same_name(child.name.text, "BottomBar"))
            return sizeof(ui::hud::BottomBar);
        return child.kind == formats::gui::Kind::single_edit ? sizeof(KingdomsSingleEdit)
                                                             : sizeof(KingdomsWindow);
    }

    std::vector<oa_ref32> add_children(oa_ref32 parent, const oa::formats::gui::Widget& root) {
        auto& window = record<KingdomsWindow>(parent);
        const auto count = static_cast<uint32_t>(root.children.size());
        const oa_ref32 children = allocate(count * 4U);
        window.children_begin = children;
        window.children_end = children + count * 4U;
        window.children_cap = window.children_end;
        std::vector<oa_ref32> result(count);
        for (uint32_t index = 0; index < count; ++index) {
            const auto& widget = root.children[index];
            const oa_ref32 child = allocate(window_bytes(widget));
            write_word(children + index * 4U, child);
            fill_window(record<KingdomsWindow>(child), widget, parent);
            result[index] = child;
        }
        return result;
    }

    void leave(const ui::ingame_menus::Click& click) {
        auto& dialog = record<frontend::LeaveDialog>(panel);
        frontend::ui_handle_leave_match_clicks(
            dialog, click, *battle_game, screen_state, screen_hooks
        );
        if (dialog.dialog.help.window.close && battle_action == BattleAction::none)
            battle_action = battle_game->restart ? BattleAction::restart : BattleAction::cancel;
    }

    void place_dialog(
        formats::gui::Widget& root,
        KingdomsGame& game,
        KingdomsMatchSettings& settings,
        const present::surface::Frame& frame,
        const BattleMenuButtons& buttons = {}
    ) {
        auto& window = record<frontend::LeaveDialog>(this->panel).dialog.help.window;
        battle_game = &game;
        battle_settings = &settings;
        ui::frontend::profiles::WindowHooks placement{};
        placement.move = [](void*, KingdomsWindow& w, int32_t x, int32_t y) {
            w.left = x;
            w.top = y;
        };
        const ui::frontend::profiles::ViewSize view{frame.width(), frame.height()};
        if (game.match_phase == 3)
            ui::frontend::profiles::ui_center_in_play_area(window, view, placement);
        else
            ui::frontend::profiles::ui_center_in_view(window, view, placement);
        // Child coordinates in the screen file and the desktop are absolute.
        const auto dx = window.left - root.x;
        const auto dy = window.top - root.y;
        root.x = window.left;
        root.y = window.top;
        window.enabled = 1;
        const gui::ToolkitAccess access(store, hooks, desktop);
        for (size_t i = 0; i < root.children.size(); ++i) {
            auto& child = root.children[i];
            auto& button = record<KingdomsWindow>(controls.at(i).window);
            child.x += dx;
            child.y += dy;
            button.left = child.x;
            button.top = child.y;
            if (!battle_cursor && child.kind == formats::gui::Kind::button &&
                !same_name(child.name.text, "Resume") && !same_name(child.name.text, "Exit") &&
                !same_name(child.name.text, "Options") && !same_name(child.name.text, "GameInfo") &&
                !(buttons.save && same_name(child.name.text, "SaveGame")) &&
                !(buttons.load && same_name(child.name.text, "LoadGame")) &&
                !(buttons.diplomacy && same_name(child.name.text, "Diplomacy")) &&
                !(buttons.control && same_name(child.name.text, "Control"))) {
                gui::toolkit_ops::window_set_state(&button, 0, access);
                button.hittable = 0;
            }
        }
    }

    void build(const oa::formats::gui::Widget& root, oa_ref32 supplied = 0) {
        controls.clear();
        help_text.clear();
        held = 0;
        external = supplied != 0;
        main_menu = same_name(root.name.text, "MainMenu");
        if (!desktop)
            desktop = allocate(sizeof(KingdomsUiBlock));
        const oa_ref32 list = allocate(4);
        panel_kind = root.kind;
        entering_address = std::ranges::any_of(root.children, [](const auto& child) {
            return same_name(child.name.text, "TCPIPAddress");
        });
        if (supplied) {
            panel = supplied;
        } else if (entering_address) {
            using netgame::lobby::AddressDialog;
            panel = allocate(sizeof(AddressDialog));
            std::construct_at(reinterpret_cast<AddressDialog*>(at(panel)));
        } else if (modal) {
            panel = allocate(sizeof(ui::frontend::KingdomsMesgBox));
        } else if (same_name(root.name.text, "InGameDesktop")) {
            bytes.resize(bytes.size() + sizeof(ui::hud::SelectionDesktop));
            panel = allocate(sizeof(ui::hud::SelectionDesktop));
            std::construct_at(reinterpret_cast<ui::hud::SelectionDesktop*>(at(panel)));
        } else if (
            same_name(root.name.text, "F2Menu") || same_name(root.name.text, "ChooseExitMenu")
        ) {
            panel = allocate(sizeof(ui::ingame_menus::BattleMenu));
            std::construct_at(reinterpret_cast<ui::ingame_menus::BattleMenu*>(at(panel)));
        } else {
            panel = allocate(sizeof(frontend::HelpPrefix));
        }

        {
            auto& desk = record<KingdomsUiBlock>(desktop);
            desk = {};
            desk.begin = list;
            desk.end = list + 4;
            desk.cap = list + 4;
        }
        write_word(list, panel);

        fill_window(record<KingdomsWindow>(panel), root, 0);

        // The panel's help text names the controls Enter and Escape click.
        enter = root.enter_key;
        escape = root.escape_key;
        auto string_object = [&](const std::string& value) {
            KingdomsStringObject made{};
            made.characters = value.empty() ? 0 : text(value);
            made.length = static_cast<uint32_t>(value.size());
            made.capacity = made.length;
            return made;
        };
        const auto bind_keys = [&](auto& owner) {
            owner.enter = string_object(enter);
            owner.escape = string_object(escape);
        };
        if (modal)
            bind_keys(modal->box);
        else
            bind_keys(record<frontend::HelpPrefix>(panel));

        help_line = root.children.size();
        build_children(root, panel);
    }

    /// Gives a control the sounds its layout names, one handle for each slot.
    /// A plain button always has its fixed slots, also those without a sound.
    void give_sounds(oa_ref32 window, const oa::formats::gui::Widget& widget, bool plain_button) {
        const auto supplied = static_cast<uint32_t>(widget.sounds.size());
        const auto slots = plain_button ? std::max(supplied, kPlainSoundSlots) : supplied;
        if (slots == 0)
            return;
        const oa_ref32 row = allocate(slots * 4U);
        for (uint32_t slot = 0; slot < slots; ++slot) {
            int32_t handle = -1;
            if (slot < supplied && !widget.sounds[slot].name.text.empty()) {
                handle = static_cast<int32_t>(sound_table.size());
                sound_table.push_back(widget.sounds[slot].name.text);
            }
            write_word(row + slot * 4U, static_cast<uint32_t>(handle));
        }
        auto& control = record<KingdomsWindow>(window);
        control.sound_begin = row;
        control.sound_end = row + slots * 4U;
        control.sound_cap = control.sound_end;
    }

    void build_children(const oa::formats::gui::Widget& root, oa_ref32 owner) {
        if (root.children.empty())
            return;
        const auto children = add_children(owner, root);
        const auto first = controls.size();
        for (size_t index = 0; index < children.size(); ++index) {
            const auto& widget = root.children[index];
            const oa_ref32 window = children[index];
            const bool chat = !setup && !external && !adventure &&
                              widget.kind == formats::gui::Kind::single_edit &&
                              same_name(widget.name.text, "Chat");
            chatting = chatting || chat;
            const bool console_line = same_name(widget.name.text, "ConsoleString");
            if (widget.kind == formats::gui::Kind::single_edit &&
                (same_name(widget.name.text, "PlayerEditName") ||
                 same_name(widget.name.text, "TCPIPAddress") ||
                 same_name(widget.name.text, "Chat") || console_line)) {
                line_edit = window;
                if (entering_address)
                    record<netgame::lobby::AddressDialog>(panel).edit = window;
                constexpr uint32_t address_limit = 253;
                constexpr uint32_t chat_limit = 256;
                uint32_t limit = player_limit;
                if (entering_address)
                    limit = address_limit;
                else if (console_line || same_name(widget.name.text, "Chat"))
                    limit = chat_limit;
                else if (adventure)
                    limit = ui::screens_campaign::campaign_name_limit;
                auto& edit = record<KingdomsSingleEdit>(window);
                edit.text.characters = allocate(limit + 1);
                edit.text.capacity = limit;
                style_edit_line(edit, widget);
                edit.length_limit = limit;
                gui::set_edit_line(edit, widget.edit_text.text, store);
                if (console_line)
                    edit.scrolls = 1;
                if (adventure) {
                    edit.caret = widget.caret;
                    edit.selection_start = widget.selection_start;
                    edit.selection_end = widget.selection_end;
                }
            }
            if (same_name(widget.name.text, "OK"))
                accept = window;
            Control made;
            made.window = window;
            made.kind = widget.kind;
            if (widget.kind == formats::gui::Kind::list_box)
                for (const auto& bar : widget.children)
                    if (bar.kind == formats::gui::Kind::slider)
                        made.bar = {bar.x, bar.y, bar.width, bar.height};
            using Kind = oa::formats::gui::Kind;
            if (setup) {
                if (widget.name.text == "incbutton" || widget.name.text == "decbutton" ||
                    widget.name.text == "sbutton")
                    made.role = Role::setup_control;
                else if (widget.kind == Kind::button)
                    made.role = Role::plain_button;
                else if (widget.kind != Kind::static_widget)
                    made.role = Role::setup_control;
            } else if (modal && widget.kind == Kind::button)
                made.role = Role::plain_button;
            else if (
                adventure && (widget.kind == Kind::button || widget.kind == Kind::scroll_button)
            )
                made.role = Role::plain_button;
            else if (
                widget.hittable && (same_name(widget.name.text, "PlayerReady") ||
                                    same_name(widget.name.text, "PrivateChat"))
            )
                made.role = Role::ready_box;
            else if (
                widget.hittable && (same_name(widget.name.text, "PlayerTeam") ||
                                    (widget.kind == Kind::stage_button &&
                                     (same_name(widget.name.text, "PlayerName") ||
                                      same_name(widget.name.text, "PlayerColor"))))
            )
                made.role = Role::setup_control;
            else if (!external && main_menu) {
                made.role = menu::control_role(widget.name.text, made.box);
                if (made.role == Role::other && widget.kind == oa::formats::gui::Kind::button)
                    made.role = Role::plain_button;
            } else if (widget.kind == oa::formats::gui::Kind::button) {
                made.role = Role::plain_button;
            } else if (!external) {
                // Setup and the score room keep these names after the picture
                // stops being a button. A movie box belongs to the main menu.
                menu::HitBox unused{};
                if (menu::control_role(widget.name.text, unused) == Role::plain_button)
                    made.role = Role::plain_button;
            }
            if (owner == panel && same_name(widget.name.text, kHelpControl))
                help_line = index;
            give_sounds(window, widget, made.role == Role::plain_button);
            controls.push_back(std::move(made));
        }
        for (size_t i = 0; external && i < children.size(); ++i)
            build_children(root.children[i], controls[first + i].window);
        // The campaign's chooser lights OK for a player in the list too, and set it already.
        if (line_edit && accept && !entering_address && !adventure)
            record<KingdomsWindow>(accept).state_index =
                record<KingdomsSingleEdit>(line_edit).text.length ? 2 : 0;
    }

    void bind() {
        store.context = this;
        store.allocate = [](void* context, uint32_t count) {
            return static_cast<Records*>(context)->allocate(count);
        };
        store.bytes = [](void* context, oa_ref32 reference) -> uint8_t* {
            return static_cast<Records*>(context)->at(reference);
        };
        store.reference_of = [](void* context, const void* byte) -> oa_ref32 {
            return static_cast<Records*>(context)->reference_of(byte);
        };
        store.copy_name = [](void* context, const char* name) {
            return static_cast<Records*>(context)->text(name);
        };
        store.name_text = [](void* context, oa_ref32 name) -> char* {
            return reinterpret_cast<char*>(static_cast<Records*>(context)->at(name));
        };

        store.allocate = [](void* c, uint32_t size) {
            return static_cast<Records*>(c)->allocate(size);
        };
        // Each panel and its resources are owned by the desktop's arena.
        store.release = [](void*, oa_ref32) {};
        hooks.desktop_remove = [](void*, oa_ref32) {};
        hooks.create_text = [](void* c, const char* value, int32_t style) {
            auto& self = *static_cast<Records*>(c);
            auto& caption = self.helps.emplace_back();
            caption.alignment = style;
            const char* shown = style != 0 ? value : ui::language::wording(&self.wording, value);
            caption.text.text = cross_platform_caption(shown == nullptr ? "" : shown);
            caption.text.length = static_cast<int32_t>(caption.text.text.size());
            return static_cast<int32_t>(self.helps.size() - 1);
        };
        hooks.release_text = [](void*, int32_t) {};
        hooks.add_image = [](void*, int32_t) {};
        hooks.context = this;
        hooks.is_class = [](void* context, oa_ref32 id, const char* kind) {
            auto& self = *static_cast<Records*>(context);
            if (gui::single_edit_class_name_is(kind)) {
                const auto* child = self.control(id);
                return child && child->kind == formats::gui::Kind::single_edit;
            }
            if (same_name(kind, "Panel")) {
                if (id == self.panel)
                    return self.panel_kind == formats::gui::Kind::panel;
                const auto* child = self.control(id);
                return child && child->kind == formats::gui::Kind::panel;
            }
            if (self.modal && same_name(kind, "Button"))
                return self.role(id) == Role::plain_button;
            using formats::gui::Kind;
            if (const auto* entry = self.control(id); entry && self.external)
                return (entry->kind == Kind::static_widget && same_name(kind, "Static")) ||
                       (entry->kind == Kind::group_box && same_name(kind, "GroupBox")) ||
                       (entry->kind == Kind::button && same_name(kind, "Button"));
            if (id != self.panel || self.panel_kind != formats::gui::Kind::dialog)
                return false;
            const auto name = self.name_of(id);
            return same_name(kind, "Dialog") || same_name(name, kind) ||
                   (same_name(kind, "SaveLoadGame") &&
                    (same_name(name, "SaveGame") || same_name(name, "LoadGame")));
        };
        hooks.dispatch = [](void* context, oa_ref32 window, const WindowMessage* message) {
            return message != nullptr &&
                   static_cast<Records*>(context)->handle(window, message->code, message);
        };
        hooks.handle = [](void* context, oa_ref32 window, int32_t code, const WindowMessage* m) {
            return static_cast<Records*>(context)->handle(window, code, m);
        };
        hooks.contains = [](void* context, oa_ref32 window, int32_t x, int32_t y) {
            auto& self = *static_cast<Records*>(context);
            const Control* found = self.control(window);
            if (found != nullptr && found->role == Role::movie_button) {
                const HitBox& box = found->box;
                return x >= box.x && x <= box.x + box.width && y >= box.y &&
                       y <= box.y + box.height;
            }
            return gui::window_contains(self.desk(), self.record<KingdomsWindow>(window), x, y);
        };
        hooks.hit_test = [](void* context, oa_ref32 window, int32_t x, int32_t y) -> oa_ref32 {
            auto& self = *static_cast<Records*>(context);
            return self.reference_of(
                gui::window_hit(self.desk(), self.record<KingdomsWindow>(window), x, y)
            );
        };
        hooks.child_hit = [](void* context, oa_ref32 window, int32_t x, int32_t y) -> oa_ref32 {
            auto& self = *static_cast<Records*>(context);
            return self.reference_of(
                gui::window_child_at(self.desk(), self.record<KingdomsWindow>(window), x, y)
            );
        };
        hooks.focus_target =
            [](void* context, oa_ref32 window, oa_ref32 from, bool backwards) -> oa_ref32 {
            auto& self = *static_cast<Records*>(context);
            KingdomsWindow* origin = from == 0 ? nullptr : &self.record<KingdomsWindow>(from);
            return self.reference_of(
                gui::window_focus_target(
                    self.desk(), self.record<KingdomsWindow>(window), origin, backwards
                )
            );
        };
        hooks.notify = [](void* context, oa_ref32 window, const gui::WindowNotify* note) {
            auto& self = *static_cast<Records*>(context);
            if (self.unit_click && note) {
                self.unit_click(window, *note);
                return;
            }
            if (window != self.panel || !note || note->code != gui::activated_code())
                return;
            if (self.external) {
                self.activation = *note;
                if (note->source)
                    self.choice = self.name_of(note->source);
                return;
            }
            const Role role = self.role(note->source);
            if (solo_rule(role)) {
                const auto& box = self.record<KingdomsCheckBox>(note->source);
                const bool checked = gui::gui_is_checked_up(box);
                (void)ui::screens_skirmish::change_rule(
                    *self.battle_settings, self.name_of(note->source), checked
                );
                return;
            }
            if (!self.battle_game) {
                self.clicked(*note);
                return;
            }
            if (self.battle_cursor) {
                const ui::ingame_menus::Click click{
                    static_cast<uint32_t>(note->code), note->source
                };
                if (same_name(self.name_of(click.source), "ExitToWindows")) {
                    self.pending_exit = click;
                    self.battle_action = BattleAction::confirm_exit;
                } else {
                    self.leave(click);
                }
                return;
            }
            namespace menus = ui::ingame_menus;
            const auto windows = self.desk();
            ui::frontend::DialogHooks dialogs{};
            dialogs.context = &self;
            dialogs.mission_kind = [](void* owner, oa_ref32) {
                return static_cast<Records*>(owner)->battle_kind;
            };
            menus::MenuHooks actions{};
            actions.context = &self;
            actions.resume = [](void* owner) {
                static_cast<Records*>(owner)->battle_action = BattleAction::resume;
            };
            actions.choose_save = [](void* owner, int32_t loading) {
                static_cast<Records*>(owner)->battle_action =
                    loading ? BattleAction::load : BattleAction::save;
            };
            actions.open_options = [](void* owner) {
                static_cast<Records*>(owner)->battle_action = BattleAction::options;
            };
            actions.open_information = [](void* owner) {
                static_cast<Records*>(owner)->battle_action = BattleAction::information;
            };
            actions.open_diplomacy = [](void* owner) {
                static_cast<Records*>(owner)->battle_action = BattleAction::diplomacy;
            };
            actions.open_control = [](void* owner) {
                static_cast<Records*>(owner)->battle_action = BattleAction::control;
            };
            actions.open_exit = [](void* owner, const char* file) {
                auto& records = *static_cast<Records*>(owner);
                records.exit_file = file;
                records.battle_action = BattleAction::exit_dialog;
            };
            menus::Menus active{
                *self.battle_game,
                *self.battle_settings,
                self.screen_state,
                self.screen_hooks,
                dialogs,
                windows,
                actions
            };
            menus::ui_bind_pause_menu(
                self.record<menus::BattleMenu>(self.panel),
                {static_cast<uint32_t>(note->code), note->source},
                active
            );
        };
        hooks.apply_cursor = [](void*, int32_t) {
            // Every menu control uses the resting cursor.
        };
        hooks.mouse_enter = [](void*, oa_ref32) {};
        hooks.mouse_leave = [](void*, oa_ref32) {};
        hooks.play_sound = [](void* context, int32_t sound) {
            auto& self = *static_cast<Records*>(context);
            // A negative handle, no sound, is beyond the table too.
            const auto index = static_cast<std::size_t>(static_cast<uint32_t>(sound));
            if (index >= self.sound_table.size())
                return;
            const auto& name = self.sound_table[index];
            if (self.keyed && self.beneath && !outlasts_box(*self.beneath, name))
                return;
            if (self.playback)
                self.playback->button(name.c_str());
            else
                self.played.push_back(name);
        };
        hooks.key_is_down = [](void*, int32_t) { return false; };

        screen_hooks.context = this;
        screen_hooks.text_of = [](void* context, const KingdomsStringObject& text) -> char* {
            auto& self = *static_cast<Records*>(context);
            return text.characters == 0 ? nullptr
                                        : reinterpret_cast<char*>(self.at(text.characters));
        };
        screen_hooks.find_child =
            [](void* context, KingdomsWindow* root, const char* name, const char* kind) {
                auto& self = *static_cast<Records*>(context);
                return root == nullptr ? nullptr
                                       : gui::window_named(self.desk(), *root, name, kind);
            };
        screen_hooks.deliver_click =
            [](void* context, KingdomsWindow& control, uint32_t code, int32_t x, int32_t y) {
                auto& self = *static_cast<Records*>(context);
                WindowMessage message;
                message.code = static_cast<int32_t>(code);
                message.x = x;
                message.y = y;
                self.keyed = true;
                (void)self.handle(self.reference_of(&control), message.code, &message);
                self.keyed = false;
            };
        screen_hooks.handle_command =
            [](void* context, KingdomsWindow& window, const frontend::KeyPress& press) -> int32_t {
            // The panel's own key handling passes the key to its parent; the
            // main menu's panel has none.
            auto& self = *static_cast<Records*>(context);
            if (window.parent == 0)
                return 0;
            WindowMessage message;
            message.code = gui::window_codes().key_down;
            message.key = press.key;
            return self.handle(window.parent, message.code, &message) ? 1 : 0;
        };
    }

    // --- The help line --------------------------------------------------------

    /// Whether the pointer is on the scroll bar of a list.
    bool on_scroll_bar(oa_ref32 list) {
        const Control* found = control(list);
        return found != nullptr && pointer_x >= found->bar.x && pointer_y >= found->bar.y &&
               pointer_x - found->bar.x < found->bar.width &&
               pointer_y - found->bar.y < found->bar.height;
    }

    /// The help caption of the window under the pointer, when it is the
    /// menu's panel or inside it; empty otherwise.
    std::string hover_help(const KingdomsWindow* hover) {
        if (hover == nullptr)
            return {};
        oa_ref32 inside = reference_of(hover);
        while (inside != 0 && inside != panel)
            inside = record<KingdomsWindow>(inside).parent;
        // A window without a help caption holds -1, beyond the list too.
        const auto help = static_cast<std::size_t>(static_cast<uint32_t>(hover->help_text));
        if (inside == 0 || help >= helps.size() || on_scroll_bar(reference_of(hover)))
            return {};
        // Looked up as it is shown, so an open menu follows a change of language.
        const char* shown = ui::language::wording(&wording, helps[help].text.text.c_str());
        return cross_platform_caption(shown == nullptr ? "" : shown);
    }
};

/// The bottom bar outlives each command desktop. Its animated labels retain
/// their own playback state and their child masks between selection changes.
struct MenuInput::Cards {
    struct Gauge {
        gui::AnimStatic* label{};
        KingdomsProgress* mask{};
        std::array<gui::AnimRange, 2> rows{};
        std::array<uint32_t, 2> flags{};
        std::array<std::vector<int32_t>, 2> frames{};
        std::array<gui::AnimBuffer<int32_t>, 2> pictures{};

        // Each gauge owns a separate reference space, starting beyond the null reference.
        static constexpr oa_ref32 row_base = sizeof(oa_ref32);
        static constexpr oa_ref32 flag_base = row_base + sizeof(rows);
        static constexpr oa_ref32 picture_base = flag_base + sizeof(flags);

        gui::AnimStore storage() { return {{row_base, rows}, {flag_base, flags}, pictures}; }
    };

    struct Panel {
        oa_ref32 ref{};
        std::vector<oa_ref32> fields;
    };

    /// The toolkit uses the current screen's image manager during each call.
    struct Images {
        oa::ui::toolkit::Services previous;

        explicit Images(GaugeImages& host) : previous(oa::ui::toolkit::services()) {
            auto current = previous;
            current.images = &host.images;
            oa::ui::toolkit::services_install(current);
        }

        ~Images() { oa::ui::toolkit::services_install(previous); }
    };

    Records windows;
    GaugeImages host;
    gui::AnimHooks animation{};
    Panel unit_info{};
    std::array<Panel, 2> panels{};
    std::array<Gauge, 4> gauges{};
    std::vector<oa_ref32> labels;
    std::vector<oa_ref32> sources;
    std::vector<int32_t> source_images;
    std::map<int32_t, size_t> brushes;
    size_t used{};
    oa_ref32 bottom{};
    ui::hud::BottomBar* bar{};

    static Cards& self(void* p) { return *static_cast<Cards*>(p); }

    gui::ToolkitAccess access() const { return {windows.store, windows.hooks, windows.desktop}; }

    Gauge* find(oa_ref32 ref) {
        for (auto& gauge : gauges)
            if (gauge.label && windows.reference_of(gauge.label) == ref)
                return &gauge;
        return nullptr;
    }

    bool is_class(oa_ref32 ref, const char* type) {
        if (find(ref))
            return gui::anim_progress_bar_class_name_is(type);
        for (const auto& gauge : gauges)
            if (gauge.mask && windows.reference_of(gauge.mask) == ref)
                return gui::progress_class_name_is(type);
        return std::find(labels.begin(), labels.end(), ref) != labels.end() &&
               same_name(type, "Static");
    }

    void bind_brushes() {
        auto& h = windows.hooks;
        h.create_color = [](void* p, uint8_t red, uint8_t green, uint8_t blue, uint8_t) -> int32_t {
            const int32_t packed = present::palette::pack_sample(red, green, blue);
            ++self(p).brushes[packed];
            return packed;
        };
        h.release_color = [](void* p, int32_t brush) {
            auto& entries = self(p).brushes;
            if (!--entries.at(brush))
                entries.erase(brush);
        };
        h.fill_color = [](void* p, int32_t x, int32_t y, int32_t w, int32_t height, int32_t color) {
            fill_progress(*self(p).host.target, x, y, w, height, color);
        };
    }

    void attach(KingdomsWindow& child, KingdomsWindow& parent) {
        const auto a = access();
        a.set_parent(child, &parent);
        a.add_child(&parent, &child);
    }

    void bind_labels() {
        auto& h = animation;
        h.context = this;
        host.bind(h);
        h.static_init = [](void* p, KingdomsWindow& w) {
            gui::Window::construct(w, self(p).animation.static_calls, self(p).windows.desk());
            w.hittable = 0;
        };
        h.resize_states = [](void* p, KingdomsWindow& w, int32_t n) {
            gui::toolkit_ops::window_set_state_count(&w, n, self(p).access());
        };
        h.set_state = [](void* p, KingdomsWindow& w, int32_t index) {
            gui::toolkit_ops::window_set_state(&w, index, self(p).access());
        };
        h.set_width = [](void* p, KingdomsWindow& w, int32_t width) {
            self(p).access().set_width(w, width);
        };
        h.set_height = [](void* p, KingdomsWindow& w, int32_t height) {
            self(p).access().set_height(w, height);
        };
        h.shown = [](void* p, const KingdomsWindow& w) {
            return gui::toolkit_ops::window_is_shown(&w, self(p).access());
        };
        h.set_name = [](void* p, KingdomsWindow& w, oa_ref32 name) {
            auto& deck = self(p).windows;
            oa::ui::toolkit::assign_name(w, deck.store.name_text(&deck, name), self(p).access());
        };
        h.set_parent = [](void* p, KingdomsWindow& w, oa_ref32 parent) {
            self(p).attach(w, self(p).windows.record<KingdomsWindow>(parent));
        };
        h.handles = [](void* p, oa_ref32 row) -> std::span<const int32_t> {
            return {
                reinterpret_cast<const int32_t*>(self(p).windows.at(row)), OA_KINGDOMS_WINDOW_STATES
            };
        };
        h.label = [](void* p, const KingdomsUi&, int32_t id) {
            if (id < 0)
                return std::string{};
            return self(p).windows.helps.at(static_cast<size_t>(id)).text.text;
        };
        h.state_text =
            [](void* p, KingdomsWindow& w, int32_t index, const char* text, int32_t style) {
                gui::toolkit_ops::window_set_state_text(&w, index, text, style, self(p).access());
            };
        h.notify_parent = [](void* p, KingdomsWindow& w, int32_t code) {
            gui::toolkit_ops::window_notify_parent(&w, code, 0, self(p).access());
        };
        h.children = [](void* p, KingdomsWindow& w) {
            auto& deck = self(p);
            auto* gauge = deck.find(deck.windows.reference_of(&w));
            (void)gui::toolkit_ops::progress_draw(gauge->mask, deck.access());
        };
        h.plain_draw = [](void*, KingdomsWindow& w) {
            return gui::toolkit_ops::window_plain_draw(&w);
        };
        h.release_window = [](void* p, KingdomsWindow& w) {
            auto& deck = self(p);
            gui::gui_clear_brush(w, deck.windows.desk());
            gui::toolkit_ops::release_state_handles(&w, deck.access());
            deck.access().remove_child(deck.access().parent(&w), &w);
        };
    }

    void place() {
        ui::hud::UnitBarHooks hooks{};
        hooks.context = this;
        hooks.storage = [](void* p, gui::AnimStatic& w) {
            auto& deck = self(p);
            auto& gauge = deck.gauges.at(deck.used++);
            gauge.label = &w;
            return gauge.storage();
        };
        hooks.animation = animation;
        auto& widgets = hooks.widgets;
        widgets.context = this;
        widgets.make_progress = [](void* p, uint32_t size) {
            auto& deck = self(p);
            auto& mask = deck.gauges.at(deck.used - 1).mask;
            mask = std::construct_at(
                reinterpret_cast<KingdomsProgress*>(deck.windows.at(deck.windows.allocate(size)))
            );
            return mask;
        };
        widgets.create_progress = [](void* p, KingdomsProgress& mask) {
            gui::ProgressGroupServices services{};
            services.context = p;
            services.store = self(p).windows.store;
            services.gadget_construct = [](void* context,
                                           KingdomsProgress& bar) -> KingdomsProgress& {
                gui::Window::construct(bar.window, 0, self(context).windows.desk());
                return bar;
            };
            return &gui::progress_construct(mask, services, self(p).windows.hooks);
        };
        widgets.place_child = [](void* p,
                                 KingdomsProgress* child,
                                 const char* name,
                                 int32_t x,
                                 int32_t y,
                                 int32_t width,
                                 int32_t height,
                                 KingdomsWindow* parent,
                                 int32_t shown) {
            auto& w = child->window;
            auto a = self(p).access();
            oa::ui::toolkit::assign_name(w, name, a);
            w.left = x;
            w.top = y;
            w.width = width;
            w.height = height;
            w.enabled = static_cast<uint8_t>(shown);
            self(p).attach(w, *parent);
        };
        widgets.set_colour =
            [](void* p, KingdomsProgress* child, int32_t r, int32_t g, int32_t b, int32_t alpha) {
                gui::gui_set_brush(
                    self(p).windows.desk(),
                    child->window,
                    static_cast<uint8_t>(r),
                    static_cast<uint8_t>(g),
                    static_cast<uint8_t>(b),
                    static_cast<uint8_t>(alpha)
                );
            };
        ui::hud::ui_hud_place_unit_bars(*bar, windows.desk(), hooks);
        if (unit_info.ref) {
            auto& group = windows.record<KingdomsWindow>(unit_info.ref);
            const int32_t before = group.left;
            (void)ui::hud::ui_hud_align_unit_info_group(*bar, windows.desk());
            group_shift = group.left - before;
        }
        for (auto ref : sources) {
            auto& old = windows.record<KingdomsWindow>(ref);
            if (old.close)
                access().remove_child(access().parent(&old), &old);
        }
        for (auto id : source_images)
            oa::ui::toolkit::image_release(id);
    }

    void source(oa_ref32 ref, const formats::gui::Widget& widget) {
        auto& w = windows.record<KingdomsWindow>(ref);
        if (widget.kind == formats::gui::Kind::static_widget)
            labels.push_back(ref);
        windows.allocate_frames(w);
        // A feature may be the first card shown, before any unit has
        // supplied a portrait for the empty picture control.
        if (same_name(widget.name.text, "UnitImage"))
            w.enabled = 0;
        if (!same_name(widget.name.text, "HealthBar") && !same_name(widget.name.text, "ManaBar"))
            return;
        if (w.state_count != OA_KINGDOMS_WINDOW_STATES || widget.frames.empty())
            throw std::runtime_error("Unexpected unit bar picture states.");
        const auto& named = widget.frames.front();
        auto& gauge = gauges.at(sources.size());
        uint32_t start = Gauge::picture_base;
        const auto stem =
            oa::platform::path_to_utf8(oa::platform::path_from_utf8(named.gaf.text).stem());
        for (size_t i = 0; i < gauge.frames.size(); ++i) {
            const auto name = stem + std::to_string(i);
            auto& images = host.images;
            const auto count =
                images.frame_count(images.self, named.gaf.text.c_str(), name.c_str(), 0);
            gauge.frames[i].resize(static_cast<size_t>(std::max(count, 1)));
            gauge.pictures[i] = {start, gauge.frames[i]};
            start += static_cast<uint32_t>(gauge.frames[i].size() * sizeof(int32_t));
        }
        const int32_t image = oa::ui::toolkit::image_load(
            named.gaf.text.c_str(), named.sequence.text.c_str(), named.frame, named.flag
        );
        if (image < 0)
            throw std::runtime_error("Missing unit bar image " + named.gaf.text);
        windows.write_word(w.frame_begin, static_cast<uint32_t>(image));
        source_images.push_back(image);
        sources.push_back(ref);
        constexpr uint32_t text_bytes = OA_KINGDOMS_WINDOW_STATES * sizeof(int32_t);
        w.text_begin = windows.allocate(text_bytes);
        w.text_end = w.text_cap = w.text_begin + text_bytes;
        for (size_t i = 0; i < OA_KINGDOMS_WINDOW_STATES; ++i) {
            int32_t handle = -1;
            if (i < widget.texts.size() && !widget.texts[i].text.text.empty()) {
                handle = static_cast<int32_t>(windows.helps.size());
                auto shown = widget.texts[i];
                const char* text = ui::language::wording(&windows.wording, shown.text.text.c_str());
                shown.text.text = cross_platform_caption(text == nullptr ? "" : text);
                shown.text.length = static_cast<int32_t>(shown.text.text.size());
                windows.helps.push_back(std::move(shown));
            }
            windows.write_word(
                w.text_begin + static_cast<uint32_t>(4 * i), static_cast<uint32_t>(handle)
            );
        }
    }

    Cards(AssetStore& files, PictureCache& cache, const formats::gui::Widget& root)
        : host(files, cache), files_(files), cache_(cache) {
        Images installed(host);
        windows.bind();
        windows.blocks = std::make_unique<Records::Blocks>();
        windows.store.release = [](void* p, oa_ref32 ref) {
            if (!ref)
                return;
            auto& pool = *static_cast<Records*>(p)->blocks;
            pool.free.emplace(pool.live.at(ref), ref);
            pool.live.erase(ref);
        };
        windows.build(root);
        windows.bytes.resize(windows.bytes.size() + 2 * kStoreBytes);
        host.ui.block = windows.desktop;
        auto& toolkit = windows.hooks;
        const auto base_notify = toolkit.notify;
        toolkit = {};
        toolkit.context = this;
        toolkit.is_class = [](void* p, oa_ref32 ref, const char* type) {
            return self(p).is_class(ref, type);
        };
        Records::bind_text<Cards>(toolkit);
        root_notify = base_notify;
        toolkit.notify = [](void* p, oa_ref32 target, const gui::WindowNotify* notice) {
            auto& deck = self(p);
            auto& w = deck.windows.record<KingdomsWindow>(target);
            if (target == deck.windows.panel)
                deck.root_notify(&deck.windows, target, notice);
            else if (target == deck.bottom)
                gui::toolkit_ops::forward_notify(&w, notice, deck.access());
            else
                gui::group_box_forward_message(w, notice, deck.access());
        };
        toolkit.pulse_tree = [](void* p, oa_ref32 root_ref) {
            auto& deck = self(p);
            gui::toolkit_ops::window_pulse_tree(
                &deck.windows.record<KingdomsWindow>(root_ref), deck.access()
            );
        };
        toolkit.pulse = [](void* p, oa_ref32 id) {
            auto& deck = self(p);
            if (auto* gauge = deck.find(id))
                gauge->label->pulse(gauge->storage(), deck.animation);
        };
        bind_brushes();
        bind_labels();
        for (size_t i = 0; i < root.children.size(); ++i) {
            const auto& menu = root.children[i];
            if (!same_name(menu.name.text, "BottomBar"))
                continue;
            bottom = windows.controls[i].window;
            bar = &windows.record<ui::hud::BottomBar>(bottom);
            tile(menu);
            const auto groups = windows.add_children(bottom, menu);
            for (size_t j = 0; j < groups.size(); ++j) {
                const auto& group = menu.children[j];
                if (!same_name(group.name.text, "UnitInfoGroup"))
                    continue;
                unit_info = {groups[j], windows.add_children(groups[j], group)};
                const auto& ids = unit_info.fields;
                for (size_t k = 0; k < ids.size(); ++k) {
                    const auto& panel = group.children[k];
                    if (panel.kind == formats::gui::Kind::static_widget)
                        source(ids[k], panel);
                    const auto index = same_name(panel.name.text, "UnitInfo1")   ? 0
                                       : same_name(panel.name.text, "UnitInfo2") ? 1
                                                                                 : -1;
                    if (index < 0)
                        continue;
                    auto& card = panels[static_cast<size_t>(index)];
                    card.ref = ids[k];
                    card.fields = windows.add_children(ids[k], panel);
                    for (size_t n = 0; n < card.fields.size(); ++n)
                        source(card.fields[n], panel.children[n]);
                }
            }
            place();
        }
    }

    ~Cards() {
        Images installed(host);
        for (auto& gauge : gauges) {
            if (!gauge.label)
                continue;
            gui::gui_clear_brush(gauge.mask->window, windows.desk());
            gauge.label->destroy(gauge.storage(), animation);
        }
    }

    /// Keeps the picture the bar is tiled with, the one its second state names.
    void tile(const formats::gui::Widget& menu) {
        constexpr size_t tile_state = 1;
        windows.allocate_frames(bar->panel);
        if (menu.frames.size() <= tile_state || menu.state_count <= int32_t{tile_state})
            throw std::runtime_error("The bottom bar has no picture.");
        const auto& picture = menu.frames[tile_state];
        const int32_t image = windows.image(picture.gaf.text.c_str(), picture.flag);
        windows.images.at(static_cast<size_t>(image)).frame = picture;
        windows.write_word(
            bar->panel.frame_begin + uint32_t{tile_state} * sizeof(oa_ref32),
            static_cast<uint32_t>(image)
        );
    }

    /// Tiles the bar up to the side panel. The screen draws the bar's controls itself.
    std::string draw_bar(present::surface::Frame& frame) {
        struct Paint {
            Cards& deck;
            present::surface::Frame& frame;
            std::string problem{};

            const formats::gui::Frame& picture(int32_t image) const {
                return deck.windows.images.at(static_cast<size_t>(image)).frame;
            }
        } paint{*this, frame};

        gui::ToolkitHooks drawing{};
        drawing.context = &paint;
        drawing.draw_image = [](void* p, int32_t x, int32_t y, int32_t w, int32_t h, int32_t id) {
            auto& target = *static_cast<Paint*>(p);
            if (target.problem.empty())
                target.problem = draw_picture(
                    target.deck.files_,
                    target.deck.cache_,
                    target.picture(id),
                    target.frame,
                    x,
                    y,
                    w,
                    h
                );
        };
        ui::hud::UnitBarHooks hooks{};
        hooks.context = &paint;
        hooks.measure = [](void* p, int32_t image, int32_t& width, int32_t& height) {
            auto& target = *static_cast<Paint*>(p);
            const auto size =
                picture_size(target.deck.files_, target.deck.cache_, target.picture(image));
            width = size.width;
            height = size.height;
        };
        auto shown = *bar;
        shown.panel.children_begin = shown.panel.children_end = shown.panel.children_cap = 0;
        (void)ui::hud::ui_hud_draw_bottom_bar(
            shown, {windows.store, drawing, windows.desktop}, hooks
        );
        return paint.problem;
    }

    void draw(present::surface::Frame& frame) {
        Images installed(host);
        host.target = &frame;
        for (auto& gauge : gauges)
            if (gauge.label)
                (void)gauge.label->draw(gauge.storage(), animation);
        host.target = nullptr;
    }

    decltype(gui::ToolkitHooks::notify) root_notify{};
    AssetStore& files_;
    PictureCache& cache_;
    std::map<std::string, int32_t> frames;
    int32_t countdown{};
    /// How far the aligned unit-info group sits from its file position.
    int32_t group_shift{};
    std::string cursor;

    void pulse(uint32_t now, std::string_view sequence) {
        Images installed(host);
        cursor = sequence;
        const uint32_t elapsed = now - host.ui.closing_object;
        host.ui.closing_object = now;
        gui::FrameCursor step{};
        step.context = this;
        step.step = [](void* p, oa_ref32) {
            auto& deck = self(p);
            formats::gui::Frame picture{};
            picture.gaf.text = cursor_file;
            picture.sequence.text = deck.cursor;
            const auto count = picture_count(deck.files_, deck.cache_, picture);
            gui::toolkit_ops::cursor_step_frame(
                deck.frames[deck.cursor], count, deck.countdown, [&](int32_t index) {
                    picture.frame = index;
                    return static_cast<int32_t>(picture_delay(deck.files_, deck.cache_, picture));
                }
            );
        };
        gui::gui_pulse_desktop(host.ui, elapsed, windows.desk(), step);
    }
};

void MenuInput::pulse_cards(uint32_t now, std::string_view sequence) {
    if (cards_)
        cards_->pulse(now, sequence);
}

int32_t MenuInput::cursor_frame(std::string_view name) const {
    if (!cards_)
        return 0;
    const auto found = cards_->frames.find(std::string(name));
    return found == cards_->frames.end() ? 0 : found->second;
}

void MenuInput::draw_cards(present::surface::Frame& frame) {
    if (cards_)
        cards_->draw(frame);
}

std::string MenuInput::draw_bottom_bar(present::surface::Frame& frame) {
    return cards_ && cards_->bar ? cards_->draw_bar(frame) : std::string{};
}

int32_t MenuInput::unit_group_shift() const {
    return cards_ ? cards_->group_shift : 0;
}

MenuInput::MenuInput(
    const oa::formats::gui::Widget& root,
    const oa::AssetStore* demo,
    menu::MenuSession* owner,
    GameSound* sound,
    bool adventure,
    bool setup
)
    : records_(std::make_unique<Records>()) {
    if (owner)
        records_->session = owner;
    records_->demo = demo;
    records_->playback = sound;
    records_->adventure = adventure;
    records_->setup = setup;
    records_->bind();
    records_->build(root);
}

MenuInput::MenuInput(ui::screens_dialogs::Screen& screen, MenuInput* requester, GameSound* sound)
    : records_(std::make_unique<Records>()) {
    records_->playback = sound;
    records_->modal = &screen;
    records_->bind();
    records_->build(screen.root);
    records_->requester = requester;
    if (requester) {
        records_->playback = requester->records_->playback;
        requester->set_focus(0);
    }
    set_focus(records_->panel);
    screen.display.focus = focus();
}

std::vector<std::string> MenuInput::open_sounds() const {
    auto files = records_->sound_table;
    if (const auto& beneath = records_->beneath)
        files.insert(files.end(), beneath->begin(), beneath->end());
    return files;
}

void MenuInput::stand_over(std::vector<std::string> sounds) {
    auto& beneath = records_->beneath;
    if (!beneath)
        beneath.emplace();
    beneath->insert(
        beneath->end(),
        std::make_move_iterator(sounds.begin()),
        std::make_move_iterator(sounds.end())
    );
}

void MenuInput::sound_key(int32_t key) {
    auto& r = *records_;
    if (key != menu_keys::enter && key != menu_keys::escape)
        return;
    const auto& name = key == menu_keys::enter ? r.enter : r.escape;
    const auto found = std::ranges::find_if(r.controls, [&](const auto& control) {
        return !name.empty() && same_name(r.name_of(control.window), name.c_str());
    });
    namespace face = gui::toolkit_ops::face;
    if (found == r.controls.end())
        return;
    auto& control = r.record<KingdomsWindow>(found->window);
    r.keyed = true;
    gui::play_window_sound(
        r.desk(),
        control,
        control.state_index == face::disabled ? face::disabled_sound : face::press_sound
    );
    r.keyed = false;
}

bool MenuInput::closed() const {
    return records_->record<KingdomsWindow>(records_->panel).close;
}

uint32_t MenuInput::focus() const {
    auto& r = *records_;
    gui::ToolkitAccess access(r.store, r.hooks, r.desktop);
    return r.reference_of(access.focus(&r.record<KingdomsUiBlock>(r.desktop)));
}

void MenuInput::set_focus(uint32_t control) {
    auto& r = *records_;
    gui::ToolkitAccess access(r.store, r.hooks, r.desktop);
    access.desktop_focus(control ? &r.record<KingdomsWindow>(control) : nullptr);
}

MenuInput::~MenuInput() {
    if (records_->modal)
        records_->modal->close();
    if (records_->requester)
        records_->requester->set_focus(records_->modal->display.focus);
}

void MenuInput::install(const oa::formats::gui::Widget& root, KingdomsWindow& panel) {
    records_->build(root, records_->reference_of(&panel));
}

KingdomsWindow& MenuInput::panel() {
    return records_->record<KingdomsWindow>(records_->panel);
}

void MenuInput::move_pointer(int32_t x, int32_t y) {
    records_->pointer_x = x;
    records_->pointer_y = y;
}

void MenuInput::load_language(const AssetStore& store) {
    if (!data::languages::load_translation_table(
            &records_->wording, store, ui::language::active_word()
        ))
        throw std::runtime_error("Could not read the interface language.");
}

std::optional<gui::WindowNotify> MenuInput::take_activation() {
    return std::exchange(records_->activation, std::nullopt);
}

void MenuInput::update(
    oa::formats::gui::Widget& root, const std::vector<oa::formats::gui::Frame>& images
) {
    using oa::formats::gui::Widget;
    auto& r = *records_;
    const gui::ToolkitAccess access(r.store, r.hooks, r.desktop);
    std::vector<Widget> visible;
    auto visit = [&](auto& self, const Widget& parent, KingdomsWindow& owner) -> void {
        int32_t slot = 0;
        for (const auto& child : parent.children) {
            auto* w = access.child_at(&owner, slot++);
            if (!w || !w->enabled)
                continue;
            auto shown = child;
            shown.state = w->state_index;
            if (shown.kind == oa::formats::gui::Kind::static_widget && shown.state >= 0 &&
                static_cast<uint32_t>(shown.state) < (w->text_end - w->text_begin) / 4u) {
                auto index = static_cast<size_t>(shown.state);
                const auto text = access.text_at(*w, shown.state);
                if (text >= 0) {
                    if (shown.texts.size() <= index)
                        shown.texts.resize(index + 1);
                    const auto& caption = r.helps.at(static_cast<size_t>(text));
                    shown.texts[index].text = caption.text;
                    if (caption.alignment)
                        shown.texts[index].alignment = caption.alignment;
                }
                const auto image = access.image_at(*w, shown.state);
                if (image >= 0) {
                    if (shown.frames.size() <= index)
                        shown.frames.resize(index + 1);
                    shown.frames[index] = images.at(static_cast<size_t>(image));
                }
            }
            if (same_name(shown.name.text, kHelpControl) && shown.state >= 0) {
                const auto face = static_cast<size_t>(shown.state);
                if (shown.texts.size() <= face)
                    shown.texts.resize(face + 1);
                set_hover_text(shown.texts[face], r.help_text);
            }
            visible.push_back(shown);
            // Setup lays out the list's row template and scrollbar together.
            if (shown.kind != oa::formats::gui::Kind::list_box)
                self(self, shown, *w);
        }
    };
    visit(visit, root, r.record<KingdomsWindow>(r.panel));
    root.children = std::move(visible);
}

void MenuInput::bind_skirmish(KingdomsMatchSettings& settings) {
    auto& r = *records_;
    r.battle_settings = &settings;
    for (auto& child : r.controls) {
        if (child.kind != formats::gui::Kind::check_box)
            continue;
        const auto name = r.name_of(child.window);
        if (same_name(name, "StartLocations"))
            child.role = Role::start_rule;
        else if (same_name(name, "LineOfSight"))
            child.role = Role::sight_rule;
        else if (same_name(name, "Mapping"))
            child.role = Role::map_rule;
        else if (same_name(name, "MonarchDeath"))
            child.role = Role::monarch_rule;
        else if (same_name(name, "CrusadesBalance"))
            child.role = Role::balance_rule;
        else
            continue;
        // Rebuilding the desktop after a map change keeps the last released faces.
        namespace face = oa::ui::toolkit::ops::face;
        r.record<KingdomsWindow>(child.window).state_index =
            *ui::screens_skirmish::rule_ticked(settings, name) ? face::checked_up
                                                               : face::unchecked_up;
    }
}

void MenuInput::bind_room_rules() {
    auto& r = *records_;
    r.room_rules = true;
    for (auto& child : r.controls)
        if (child.kind == formats::gui::Kind::check_box &&
            r.record<KingdomsWindow>(child.window).hittable &&
            ui::screens_skirmish::rule_ticked({}, r.name_of(child.window)))
            child.role = Role::ready_box;
}

bool MenuInput::pressing() const {
    return gui::desktop_captured(records_->desk()) != nullptr;
}

/// The panel rebuilds its visible labels, slider and map preview on a selection notice.
bool MenuInput::navigate_list(KingdomsListBox& list, const MenuEvent& event, bool dragging) const {
    switch (event.key) {
    case menu_keys::home:
    case menu_keys::end:
    case menu_keys::up:
    case menu_keys::down:
    case menu_keys::page_up:
    case menu_keys::page_down:
        break;
    default:
        return false;
    }
    ui::gui::WindowMessage message{};
    if (list.item_count < 2 || !chooser_message(event, dragging, message))
        return false;

    struct Page {
        int32_t last_offset;
        bool changed;
    } page{list.last_visible - list.first_visible, false};

    ui::gui::ListSelectHooks hooks{};
    hooks.context = &page;
    hooks.layout_slider = [](void* context, KingdomsListBox& box) {
        box.last_visible = box.first_visible + static_cast<Page*>(context)->last_offset;
    };
    hooks.notice_selection = [](void* context, KingdomsListBox&) {
        static_cast<Page*>(context)->changed = true;
    };
    hooks.choose = [](void* context, KingdomsListBox& box, int32_t row) {
        static_cast<Page*>(context)->changed = row != box.selection;
        box.selection = row;
    };
    return ui::gui::list_box_on_key(list, &message, hooks, desktop_records()) && page.changed;
}

gui::DesktopRecords MenuInput::desktop_records() const {
    return records_->desk();
}

const KingdomsWindow* MenuInput::battle_panel(const char* name, const char* kind) const {
    auto& r = *records_;
    if (const auto* window = r.find_window(name, kind))
        return window;
    return gui::window_named(r.desk(), r.record<KingdomsWindow>(r.panel), name, kind);
}

gui::DesktopRecords MenuInput::records() const {
    return records_->desk();
}

void MenuInput::align_battle(formats::gui::Widget& root) {
    namespace hud = ui::hud;
    auto& r = *records_;
    // Child positions are absolute. Give the toolkit the whole hierarchy so each
    // child moves within its own parent, including the nested unit cards.
    const auto attach = [&](auto&& self, oa_ref32 parent, const auto& widget) -> void {
        if (widget.children.empty())
            return;
        auto capacity = r.bytes.size();
        for (const auto& child : widget.children) {
            capacity += sizeof(oa_ref32) + Records::word_bytes(Records::window_bytes(child));
            capacity += Records::word_bytes(static_cast<uint32_t>(child.name.text.size() + 1));
        }
        r.bytes.resize(capacity);
        const auto children = r.add_children(parent, widget);
        for (size_t i = 0; i < children.size(); ++i)
            self(self, children[i], widget.children[i]);
    };
    for (size_t i = 0; i < root.children.size(); ++i)
        attach(attach, r.controls.at(i).window, root.children[i]);

    auto& service = r.record<KingdomsUiBlock>(r.desktop);
    service.leading[gui::toolkit_rules::desktop_width_word] = root.width;
    service.leading[gui::toolkit_rules::desktop_height_word] = root.height;
    auto& screen = r.record<hud::SelectionDesktop>(r.panel);

    struct Layout {
        Records& windows;
        formats::gui::Widget& root;
        hud::CommandUi ui{};
    } layout{r, root};

    auto& ui = layout.ui;
    ui.store = r.store;
    ui.hooks.context = &layout;
    ui.hooks.refresh = [](void* p, oa_ref32 ref) {
        auto& state = *static_cast<Layout*>(p);
        const auto& window = state.windows.record<KingdomsWindow>(ref);
        for (size_t i = 0; i < state.root.children.size(); ++i) {
            auto& child = state.root.children[i];
            // Keep the installed cell dimensions for each new builder's grid.
            if (state.windows.controls.at(i).window == ref &&
                !same_name(child.name.text, "BuildMenu")) {
                child.width = window.width;
                child.height = window.height;
            }
        }
    };
    hud::BuildMenuHooks grid{};
    grid.context = &layout;
    grid.place = [](void* p, hud::BuildMenu& menu, KingdomsWindow& owner) {
        auto& state = *static_cast<Layout*>(p);
        hud::ui_hud_align_unit_menu(menu, owner, state.ui, state.windows.desktop);
    };
    screen.menu.bottom_up = 1;
    auto& panel = r.record<KingdomsWindow>(r.panel);
    hud::ui_hud_close_build_menu(screen.menu, &panel, ui, grid);
    // The game gives the desktop its width and then its height, and the panels
    // are laid out after each. The bottom bar reaches the side panel with the
    // second, once the side panel stands at the right edge.
    hud::ui_hud_align_unit_menu(screen.menu, panel, ui, r.desktop);

    const gui::ToolkitAccess access(r.store, r.hooks, r.desktop);
    const auto apply = [&](auto&& self, auto& widget, KingdomsWindow& window) -> void {
        widget.x = window.left;
        widget.y = window.top;
        for (size_t i = 0; i < widget.children.size(); ++i)
            self(self, widget.children[i], *access.child_at(&window, static_cast<int32_t>(i)));
    };
    apply(apply, root, r.record<KingdomsWindow>(r.panel));
}

void MenuInput::center_result(formats::gui::Widget& desktop, const present::surface::Frame& frame) {
    MenuInput menu(desktop);
    auto& records = *menu.records_;
    auto& window = records.record<KingdomsWindow>(records.controls.back().window);
    ui::frontend::profiles::WindowHooks hooks{};
    hooks.move = [](void*, KingdomsWindow& child, int32_t x, int32_t y) {
        child.left = x;
        child.top = y;
    };
    ui::frontend::profiles::ui_center_in_play_area(window, {frame.width(), frame.height()}, hooks);
    auto& result = desktop.children.back();
    result.x = window.left;
    result.y = window.top;
}

std::unique_ptr<MenuInput> MenuInput::update_build_menu(
    formats::gui::Widget& root,
    AssetStore& files,
    PictureCache& cache,
    present::surface::Frame& frame,
    data::defs_effects::AnimationCache& animations,
    std::span<const KingdomsUnitDef> types,
    const InterfaceLabels& labels,
    std::span<const uint16_t> products,
    GameSound* playback
) {
    namespace hud = ui::hud;
    namespace widgets = formats::gui;
    auto where = std::ranges::find_if(root.children, [](const auto& child) {
        return same_name(child.name.text, "BuildMenu");
    });
    if (where == root.children.end() || products.empty())
        return {};
    auto desktop = std::make_unique<MenuInput>(root, nullptr, nullptr, playback);
    auto& records = *desktop->records_;
    const auto index = static_cast<size_t>(where - root.children.begin());
    const auto panel_ref = records.controls.at(index).window;
    records.build_panel = panel_ref;
    const auto capacity = static_cast<uint32_t>(products.size());
    // Keep all references stable during the two layout passes and child insertion.
    records.bytes.resize(
        records.bytes.size() + capacity * (sizeof(KingdomsUnitDef) + sizeof(hud::BuildButton) +
                                           sizeof(KingdomsUnitDef::unitname) + 64)
    );
    auto& panel = records.record<KingdomsWindow>(panel_ref);
    auto& screen = records.record<KingdomsWindow>(records.panel);
    auto& service = records.record<KingdomsUiBlock>(records.desktop);
    service.leading[gui::toolkit_rules::desktop_width_word] = root.width;
    service.leading[gui::toolkit_rules::desktop_height_word] = root.height;
    panel.children_begin = records.allocate(capacity * 4);
    panel.children_end = panel.children_begin;
    panel.children_cap = panel.children_begin + capacity * 4;
    where->children.clear();
    where->children.reserve(capacity);

    struct Controls {
        Records& windows;
        widgets::Widget& panel;
        AssetStore& files;
        data::defs_effects::AnimationCache& animations;
        PictureCache& cache;
        present::surface::Frame& target;
        const InterfaceLabels& labels;
        hud::CommandUi ui{};
        hud::BattleDisplay display{};

        static Controls& from(void* p) { return *static_cast<Controls*>(p); }

        int32_t open(KingdomsGafFile& file, const char* path) {
            if (!file.parsed) {
                const auto stem =
                    std::filesystem::path(
                        std::string(path).substr(std::string_view(path).find_last_of("/\\") + 1)
                    )
                        .stem()
                        .string();
                file.parsed = animations.open_gaf(files, stem.c_str(), 0);
            }
            return file.parsed != 0;
        }

        KingdomsWindow&
        add(KingdomsWindow& parent, const KingdomsUnitDef& type, int32_t width, int32_t height) {
            auto& widget = panel.children.emplace_back();
            widget.kind = widgets::Kind::button;
            widget.name.text.assign(type.unitname, std::ranges::find(type.unitname, '\0'));
            widget.width = width;
            widget.height = height;
            widget.hittable = true;
            widget.state_count = gui::toolkit_ops::face::button_count;
            widget.state = gui::toolkit_ops::face::unpressed;
            const auto slot = windows.allocate(sizeof(hud::BuildButton));
            auto& button = windows.record<hud::BuildButton>(slot);
            button.construct(type, display);
            auto& window = button.window;
            window.parent = windows.reference_of(&parent);
            const gui::ToolkitAccess access(ui.store, ui.hooks);
            access.add_child(&parent, &window);
            widget.help.text.text =
                windows.helps.at(static_cast<size_t>(window.help_text)).text.text;
            return window;
        }
    } controls{records, *where, files, animations, cache, frame, labels};

    auto& ui = controls.ui;
    ui.store = records.store;
    ui.hooks.context = &controls;
    ui.hooks.refresh = [](void* p, oa_ref32 ref) {
        auto& state = Controls::from(p);
        const auto& current = state.windows.record<KingdomsWindow>(ref);
        state.panel.x = current.left;
        state.panel.y = current.top;
        state.panel.width = current.width;
        state.panel.height = current.height;
    };
    Records::bind_images<Controls>(ui.hooks);
    auto& display = controls.display;
    display.records = {ui.store, ui.hooks, records.desktop};
    display.text.context = display.hooks.context = &controls;
    display.text.construct_button = [](void* p, KingdomsNoFocusButton* button) {
        auto& state = Controls::from(p);
        const auto& widget = state.panel.children.back();
        state.windows.fill_window(*button, widget, 0);
        state.windows.allocate_frames(*button);
        const auto bytes = static_cast<uint32_t>(button->state_count) * uint32_t(sizeof(int32_t));
        button->text_begin = state.windows.allocate(bytes);
        button->text_end = button->text_cap = button->text_begin + bytes;
        std::memset(state.windows.at(button->text_begin), 0xff, bytes);
    };
    display.hooks.label = [](void* p, const char* key) -> const char* {
        return data::languages::translate(&Controls::from(p).labels, key);
    };
    hud::BuildMenu menu{};
    hud::BuildMenuHooks grid{};
    grid.context = &controls;
    grid.load_gaf = [](void* p, KingdomsGafFile& file, const char* path) -> uint32_t {
        return static_cast<uint32_t>(Controls::from(p).open(file, path));
    };
    grid.place = [](void* p, hud::BuildMenu& layout, KingdomsWindow& owner) {
        auto& state = Controls::from(p);
        hud::ui_hud_place_unit_menu(layout, &owner, state.ui, state.windows.desktop);
    };
    hud::ui_hud_load_build_buttons(menu, grid);
    hud::ui_hud_close_build_menu(menu, &screen, ui, grid);
    hud::BuildButtonHooks buttons{};
    auto& info = buttons.info;
    info.context = info.card.context = buttons.cursors.context = &controls;
    info.card.store = ui.store;
    info.card.toolkit = ui.hooks;
    info.desktop = records.desktop;
    buttons.create = [](void* p,
                        KingdomsWindow& parent,
                        const KingdomsUnitDef& type,
                        int32_t width,
                        int32_t height) -> KingdomsWindow& {
        return Controls::from(p).add(parent, type, width, height);
    };
    buttons.cursors.load_cursor_pair = [](void* p, const char* file, const char* sequence) {
        auto& list = Controls::from(p).panel.children;
        auto& cursor = list.back().cursor;
        cursor.gaf.text = file;
        cursor.sequence.text = sequence;
        auto& state = Controls::from(p);
        KingdomsGafFile archive{};
        state.open(archive, file);
        const auto slot = state.animations.find(archive.parsed, sequence);
        return slot ? static_cast<int32_t>(slot) : -1;
    };
    buttons.font = [](void* p, KingdomsWindow& button, const char* name, uint32_t colour) {
        auto& state = Controls::from(p);
        state.panel.children.back().font.name.text = name;
        gui::DesktopServiceHooks service_hooks{};
        service_hooks.context = p;
        service_hooks.load_font = [](void* context, KingdomsFontHandler&, oa_ref32 file, uint32_t) {
            auto& owner = Controls::from(context);
            return owner.cache.load_face(
                owner.files, owner.target, owner.windows.store.name_text(&owner.windows, file)
            );
        };
        gui::gui_set_widget_font(
            button,
            state.windows.text(name),
            colour,
            state.display.records,
            &state.cache.font_handler(),
            service_hooks
        );
    };
    Records::bind_portrait<Controls>(info.card);
    info.load = [](void* p, KingdomsGafFile& file, const char* path) {
        return Controls::from(p).open(file, path);
    };
    info.probe = [](void* p, KingdomsGafFile& file, const char* name) {
        return Controls::from(p).animations.find(file.parsed, name) != 0;
    };
    info.image = [](void* p,
                    KingdomsWindow& window,
                    const char* file,
                    const char* sequence,
                    int32_t frame,
                    int32_t mode) {
        auto& state = Controls::from(p);
        const auto handle = state.windows.image(file, mode);
        auto& art = state.windows.images.at(static_cast<size_t>(handle)).frame;
        art.sequence.text = sequence;
        art.frame = frame;
        const gui::ToolkitAccess access(state.ui.store, state.ui.hooks);
        for (int32_t i = 0; i < window.state_count; ++i)
            gui::toolkit_ops::window_set_state_image(&window, i, handle, access);
        access.release_image(handle);
    };

    for (const auto id : products) {
        if (id >= types.size())
            throw std::runtime_error("Unknown unit in the builder's menu.");
        const auto ref = records.allocate(sizeof(KingdomsUnitDef));
        auto& type = records.record<KingdomsUnitDef>(ref);
        type = types[id];
        hud::text_load_build_buttons(menu, &screen, &type, buttons);
    }
    where->enabled = panel.enabled;
    const gui::ToolkitAccess access(ui.store, ui.hooks);
    for (int32_t i = 0; i < menu.count; ++i) {
        auto& widget = where->children.at(static_cast<size_t>(i));
        const auto& child = *access.child_at(&panel, i);
        widget.x = child.left;
        widget.y = child.top;
        widget.enabled = child.enabled;
        widget.state = child.state_index;
    }
    return desktop;
}

std::unique_ptr<MenuInput> MenuInput::open_battle_menu(
    formats::gui::Widget& root,
    KingdomsGame& game,
    KingdomsMatchSettings& settings,
    ui::hud::Desktop& desktop,
    const present::surface::Frame& frame,
    const BattleMenuButtons& buttons
) {
    namespace menus = ui::ingame_menus;
    auto& owner = *records_;

    struct Request {
        formats::gui::Widget& root;
        KingdomsGame& game;
        KingdomsMatchSettings& settings;
        ui::hud::Desktop& desktop;
        const present::surface::Frame& frame;
        const BattleMenuButtons& buttons;
        GameSound* playback;
        std::vector<std::string> beneath;
        std::unique_ptr<MenuInput> result{};
    } request{root, game, settings, desktop, frame, buttons, owner.playback, open_sounds()};

    gui::WidgetHooks widgets{};
    widgets.context = &owner;
    widgets.store = owner.store;
    widgets.toolkit = &owner.hooks;
    widgets.desktop = owner.desktop;
    frontend::ScreenHooks screen{};
    screen.context = desktop.hooks.context;
    screen.text_lock = desktop.hooks.gui_lock;
    screen.text_acquire = desktop.hooks.enter;
    screen.text_release = desktop.hooks.leave;
    ui::frontend::DialogHooks dialogs{};
    dialogs.context = &owner;
    dialogs.find_window = [](void* context, const char* name, const char* kind) -> KingdomsWindow* {
        auto& records = *static_cast<Records*>(context);
        return records.find_window(name, kind);
    };
    menus::ActionHooks lookup{&request, widgets, screen, owner.screen_state, dialogs};
    lookup.open_menu = [](void* context) {
        auto& open = *static_cast<Request*>(context);
        auto& panel = open.root;
        if (!same_name(panel.name.text, "F2Menu"))
            throw std::runtime_error("The battle menu has no F2Menu dialog.");
        open.result = std::make_unique<MenuInput>(panel, nullptr, nullptr, open.playback);
        auto& r = *open.result->records_;
        r.place_dialog(panel, open.game, open.settings, open.frame, open.buttons);
        open.result->stand_over(std::move(open.beneath));
        ui::hud::cancel_hud_drag(&open.game, 0, open.desktop.hooks);
    };
    menus::ui_lookup_ingame_dialogs(lookup);
    return std::move(request.result);
}

void MenuInput::update_battle_hold(
    MenuInput& battle, ui::hud::Desktop& desktop, int32_t mission_kind
) {
    namespace menus = ui::ingame_menus;
    namespace hud = ui::hud;
    auto& r = *records_;
    r.battle_kind = mission_kind;
    auto& dialog = r.record<menus::BattleMenu>(r.panel);
    auto& controls = *battle.records_;
    auto& hooks = desktop.hooks;
    Records::Controls owner{controls, hooks};
    auto ui = owner.bind();
    ui.hooks.context = &hooks;
    ui.hooks.apply_cursor = [](void* p, int32_t cursor) {
        auto& h = *static_cast<hud::DesktopHooks*>(p);
        h.show_cursor(h.context, static_cast<oa_ref32>(cursor));
    };

    auto screen = r.screen_hooks;
    screen.context = hooks.context;
    screen.text_lock = hooks.gui_lock;
    screen.text_acquire = hooks.enter;
    screen.text_release = hooks.leave;

    struct Dialog {
        Records& records;
        int32_t mode;
    } source{r, mission_kind};

    ui::frontend::DialogHooks dialogs{};
    dialogs.context = &source;
    dialogs.mission_kind = [](void* p, oa_ref32) { return static_cast<Dialog*>(p)->mode; };
    dialogs.find_window = [](void* p, const char* name, const char* kind) {
        return static_cast<Dialog*>(p)->records.find_window(name, kind);
    };
    const auto windows = r.desk();
    menus::MenuHooks actions{};
    menus::Menus active{
        desktop.game, *r.battle_settings, r.screen_state, screen, dialogs, windows, actions
    };
    if (dialog.held) {
        hud::ui_hud_query_desktop(ui, active, r.record<hud::BattleHold>(dialog.held), hooks);
        dialog.held = 0;
    } else {
        gui::desktop_capture(controls.desk(), nullptr);
        // The dialog receives the release of a press that began on the battlefield.
        desktop.game.mouse_keys &= ~(kLeftHeld | kRightHeld);
        dialog.held = r.allocate(sizeof(hud::BattleHold));
        auto& hold = *std::construct_at(reinterpret_cast<hud::BattleHold*>(r.at(dialog.held)));
        hud::ui_hud_query_desktop_panel(ui, active, hold, 1, 0, 1, 1, hooks);
    }
}

std::unique_ptr<MenuInput> MenuInput::open_exit_menu(
    const AssetStore& store,
    formats::gui::Widget& root,
    const present::surface::Frame& frame,
    std::span<const uint32_t> cursors,
    uint32_t& cursor
) {
    auto& owner = *records_;
    const auto stem = owner.exit_file.substr(0, owner.exit_file.rfind('.'));
    if (auto error = read_panel(store, stem.c_str(), root); !error.empty())
        throw std::runtime_error(error);
    if (!same_name(root.name.text, "ChooseExitMenu"))
        throw std::runtime_error("The exit menu has no ChooseExitMenu dialog.");
    auto result = std::make_unique<MenuInput>(root, nullptr, nullptr, owner.playback);
    result->stand_over(open_sounds());
    auto& r = *result->records_;
    r.battle_cursor = &cursor;
    r.cursors = cursors;
    r.place_dialog(root, *owner.battle_game, *owner.battle_settings, frame);
    auto& screen = r.screen_hooks;
    screen.widget_named = [](void* p, oa_ref32 ref, const char* name) -> uint8_t {
        return same_name(static_cast<Records*>(p)->name_of(ref), name);
    };
    screen.hold_frame_cursor = [](void* p, uint32_t index) {
        auto& self = *static_cast<Records*>(p);
        self.held_cursor = std::exchange(*self.battle_cursor, self.cursors[index]);
    };
    screen.apply_cursor = [](void* p, oa_ref32) {
        auto& self = *static_cast<Records*>(p);
        *self.battle_cursor = self.held_cursor;
    };
    screen.restore_display = [](void* p) {
        // The main menu uses its own pointer, independent of the battle command.
        static_cast<Records*>(p)->held_cursor = 0;
    };
    screen.restore_menu = [](void* p) {
        static_cast<Records*>(p)->battle_action = BattleAction::main_menu;
    };
    screen.leave_windows = [](void* p) {
        static_cast<Records*>(p)->battle_action = BattleAction::quit;
    };
    return result;
}

BattleAction MenuInput::battle_menu_input(const MenuEvent& event) {
    auto& r = *records_;
    if (event.kind == MenuEvent::Kind::key && event.key == menu_keys::escape) {
        WindowMessage message{};
        message.key = menu_keys::escape;
        (void)r.panel_key_down(&message);
    } else {
        (void)handle(event);
    }
    return std::exchange(r.battle_action, BattleAction::none);
}

std::string MenuInput::battle_help(int32_t x, int32_t y) const {
    auto& r = *records_;
    // The crystal still has help when no unit is selected for orders.
    const auto windows = r.desk();
    auto* panel = &r.record<KingdomsWindow>(r.build_panel ? r.build_panel : r.panel);
    if (!r.build_panel)
        panel = gui::window_named(windows, *panel, "UnitMenu", nullptr);
    return panel ? r.hover_help(gui::window_hit(windows, *panel, x, y)) : std::string{};
}

void MenuInput::build_states(formats::gui::Widget& panel) const {
    auto& r = *records_;
    auto& parent = r.record<KingdomsWindow>(r.battle_game ? r.panel : r.build_panel);
    const gui::ToolkitAccess access(r.store, r.hooks, r.desktop);
    int32_t index = 0;
    for (auto& child : panel.children)
        child.state = access.child_at(&parent, index++)->state_index;
}

std::string MenuInput::draw_build_menu(
    AssetStore& store,
    PictureCache& cache,
    present::surface::Frame& frame,
    const ui::hud::HudSelection& selection,
    const ui::hud::Desktop& desktop,
    const gui::UnitLinkReader& links,
    const PortraitFade& fade
) {
    auto& r = *records_;

    struct Paint {
        Records& windows;
        AssetStore& files;
        PictureCache& cache;
        present::surface::Frame& frame;
        const PortraitFade& fade;
        std::string problem{};
    } paint{r, store, cache, frame, fade};

    gui::ToolkitHooks hooks{};
    hooks.context = &paint;
    // The grid stays open while orders change. Reuse released face labels.
    hooks.create_text = [](void* p, const char* text, int32_t) {
        auto& labels = static_cast<Paint*>(p)->windows.helps;
        const auto empty =
            std::ranges::find_if(labels, [](const auto& s) { return s.text.text.empty(); });
        const auto index = static_cast<int32_t>(empty - labels.begin());
        auto& label = empty == labels.end() ? labels.emplace_back() : *empty;
        label = {};
        const char* shown = ui::language::wording(&static_cast<Paint*>(p)->windows.wording, text);
        label.text.text = cross_platform_caption(shown == nullptr ? "" : shown);
        return index;
    };
    hooks.release_text = [](void* p, int32_t id) {
        static_cast<Paint*>(p)->windows.helps.at(static_cast<size_t>(id)) = {};
    };
    // The button owns the hit rectangle. Its portrait keeps its own size.
    hooks.draw_image = [](void* p, int32_t x, int32_t y, int32_t w, int32_t h, int32_t id) {
        auto& target = *static_cast<Paint*>(p);
        const auto& image = target.windows.images.at(static_cast<size_t>(id)).frame;
        if (target.fade.draw) {
            present::surface::Frame portrait(w, h);
            target.problem = draw_picture(target.files, target.cache, image, portrait, 0, 0, 0, 0);
            target.fade.draw(target.fade.context, portrait, x, y);
            return;
        }
        target.problem = draw_picture(target.files, target.cache, image, target.frame, x, y, 0, 0);
    };
    hooks.draw_label =
        [](void* p, int32_t font, int32_t x, int32_t y, int32_t w, int32_t h, int32_t id) {
            auto& target = *static_cast<Paint*>(p);
            const auto& text = target.windows.helps.at(static_cast<size_t>(id)).text.text;
            if (target.problem.empty())
                target.problem = target.cache.draw_caption(
                    target.files, target.frame, font, x, y, w, h, text.c_str()
                );
        };
    const gui::DesktopRecords records{r.store, hooks, r.desktop};
    const gui::ToolkitAccess access(r.store, hooks, r.desktop);
    auto& panel = r.record<KingdomsWindow>(r.build_panel);
    for (int32_t i = 0; i < access.child_count(&panel); ++i) {
        const auto ref = r.reference_of(access.child_at(&panel, i));
        auto& button = r.record<ui::hud::BuildButton>(ref);
        button.update_quantity(selection, desktop, links, records);
        (void)gui::toolkit_ops::button_draw(&button.window, access);
        if (!paint.problem.empty())
            return paint.problem;
    }
    return {};
}

bool MenuInput::build_input(const MenuEvent& event, ui::hud::BuildControls& controls) {
    auto& r = *records_;
    auto& parent = r.record<KingdomsWindow>(r.build_panel);
    auto& desk = controls.display.records;
    desk = r.desk();
    auto* window = gui::desktop_captured(desk);
    const auto codes = gui::toolkit_rules::dispatch_codes();
    if (!window) {
        if (event.kind == MenuEvent::Kind::release)
            return false;
        window = gui::window_child_at(desk, parent, event.x, event.y);
        if (!window || window == &parent)
            return false;
        if (event.kind == MenuEvent::Kind::press)
            return ui::hud::ui_hud_build_button_press(
                r.record<ui::hud::BuildButton>(r.reference_of(window)), controls.desktop.game, desk
            );
        return true;
    }
    WindowMessage message{};
    message.x = event.x;
    message.y = event.y;
    message.buttons = controls.desktop.game.mouse_keys;
    if (event.kind == MenuEvent::Kind::move) {
        message.code = codes.mouse_move;
        return gui::track_button(desk, *window, &message);
    }
    if (event.kind == MenuEvent::Kind::release) {
        message.code = event.right ? codes.right_up : codes.left_up;
        auto& button = r.record<ui::hud::BuildButton>(r.reference_of(window));
        if (event.right)
            return ui::hud::ui_hud_build_button_subtract(button, &message, controls);
        return ui::hud::ui_hud_build_button_add(button, &message, controls);
    }
    return true;
}

bool MenuInput::unit_input(
    UnitInput input,
    ui::console::CommandContext& state,
    sim::orders::CommandIssue& issue,
    uint32_t& random_state,
    const ui::hud::DispatchHooks& hooks
) {
    namespace hud = ui::hud;
    auto& records = *records_;
    const auto panel = records.unit_panel;
    if (!panel)
        return false;
    const auto pointer = std::get_if<const MenuEvent*>(&input);
    KingdomsWindow* target{};
    if (pointer) {
        const auto& event = **pointer;
        target = gui::desktop_captured(records.desk());
        if (!target) {
            if (event.kind != MenuEvent::Kind::press)
                return false;
            auto& menu = records.record<KingdomsWindow>(panel);
            target = gui::window_hit(records.desk(), menu, event.x, event.y);
            const auto role = records.role(records.reference_of(target));
            if (role != Role::plain_button && role != Role::radio_button)
                return false;
        }
    }
    auto& screen = records.record<hud::SelectionDesktop>(records.panel);

    Records::Controls owner{records, state.desktop->hooks};
    auto controls = owner.bind();

    records.unit_click = [&](oa_ref32 window, const gui::WindowNotify& event) {
        if (records.role(window) == Role::group_box)
            gui::group_box_forward_message(
                records.record<KingdomsGroupBox>(window),
                &event,
                gui::ToolkitAccess(records.store, records.hooks, records.desktop)
            );
        if (records.role(window) == Role::radio_button)
            gui::toolkit_ops::radio_on_notify(
                &records.record<KingdomsWindow>(window),
                &event,
                gui::toolkit_rules::controls,
                gui::ToolkitAccess(records.store, records.hooks, records.desktop)
            );
        if (window == panel && event.code == gui::activated_code()) {
            hud::ui_hud_sync_command_buttons(
                controls,
                screen.commands,
                &screen.panel,
                &event,
                state.game,
                issue,
                random_state,
                hooks
            );
            if (records.lamps)
                hud::press_lamp(*records.lamps, records.name_of(event.source), state.game.sim_tick);
        }
    };
    if (pointer) {
        const auto& event = **pointer;
        const auto codes = gui::window_codes();
        WindowMessage message{};
        message.x = event.x;
        message.y = event.y;
        message.buttons = state.game.mouse_keys;
        message.code = event.kind == MenuEvent::Kind::move    ? codes.mouse_move
                       : event.kind == MenuEvent::Kind::press ? codes.left_down
                                                              : codes.left_up;
        (void)records.handle(records.reference_of(target), message.code, &message);
    } else {
        auto command = state;
        command.selection = &screen;
        command.command_ui = &controls;
        ui::console::console_apply_unit_command(
            command, *std::get<const ui::console::CommandLine*>(input)
        );
    }
    records.unit_click = {};
    return true;
}

/// Fold the selected slots into the installed UnitMenu using the HUD's command rules.
void MenuInput::Records::update_orders(
    const Orders& orders,
    const ui::hud::CardHooks& card,
    oa::formats::gui::Widget& menu,
    std::span<const oa_ref32> children,
    Records* previous,
    uint32_t tick
) {
    namespace hud = ui::hud;

    struct Panel {
        Records& windows;
        const Orders& orders;
        hud::CommandUi ui{};
        oa_ref32 lock{};

        static Panel& from(void* owner) { return *static_cast<Panel*>(owner); }
    } state{*this, orders};

    auto& ui = state.ui;
    ui.context = ui.hooks.context = &state;
    ui.store = store;
    ui.lock = [](void* owner) {
        auto& current = Panel::from(owner);
        const auto& battle = current.orders.battle;
        current.lock = battle.text_lock(battle.context);
        battle.enter(battle.context, current.lock);
        return current.windows.desktop;
    };
    ui.unlock = [](void* owner) {
        auto& current = Panel::from(owner);
        const auto& battle = current.orders.battle;
        battle.leave(battle.context, current.lock);
    };
    bind_images<Panel>(ui.hooks);

    // The match stores definition and spell indices in separate tables. Rebase each
    // selected record into the toolkit's byte store for the duration of its merge.
    constexpr size_t slots = std::extent_v<decltype(KingdomsUnit::weapons)>;
    constexpr size_t name_capacity = 256;
    bytes.resize(
        bytes.size() + sizeof(KingdomsUnitDef) +
        slots * (sizeof(KingdomsWeapon) + 4 * name_capacity + sizeof(KingdomsWeapon::name) + 64)
    );
    const auto prepare =
        [&](auto&& self, const formats::gui::Widget& widget, oa_ref32 ref) -> void {
        using Kind = formats::gui::Kind;
        if (widget.kind == Kind::group_box)
            controls.push_back({ref, Role::group_box});
        else if (widget.kind == Kind::radio_button)
            controls.push_back({ref, Role::radio_button});
        else if (widget.kind == Kind::button)
            controls.push_back({ref, Role::plain_button});
        give_sounds(ref, widget, widget.kind == Kind::button);
        auto& child = record<KingdomsWindow>(ref);
        if (child.state_count > 0)
            allocate_frames(child);
        if (!widget.children.empty()) {
            const auto nested = add_children(ref, widget);
            for (size_t i = 0; i < nested.size(); ++i)
                self(self, widget.children[i], nested[i]);
        }
    };
    for (size_t i = 0; i < children.size(); ++i)
        prepare(prepare, menu.children[i], children[i]);
    auto& screen = record<KingdomsWindow>(panel);
    hud::SummaryHooks artwork{};
    artwork.context = &state;
    artwork.image = [](void* owner,
                       oa_ref32 display,
                       int32_t width,
                       int32_t height,
                       oa_ref32 picture,
                       uint32_t mode) -> int32_t {
        auto& windows = Panel::from(owner).windows;
        if (!picture)
            return -1;
        if (display != windows.desktop || width != 32 || height != 32)
            throw std::runtime_error("Unsupported spell button size or display.");
        const auto* name = windows.store.name_text(&windows, picture);
        const auto path = std::string("weaponpic\\") + name + ".jpg";
        return windows.image(path.c_str(), static_cast<int32_t>(mode));
    };
    auto& summary = record<hud::SelectionDesktop>(panel).commands;
    hud::ui_hud_reset_selected_orders(summary, &screen);
    const auto definition = allocate(sizeof(KingdomsUnitDef));
    const auto spells = allocate(slots * sizeof(KingdomsWeapon));
    const auto names = allocate(slots * 4 * name_capacity);
    for (const auto* selected : orders.selected) {
        KingdomsUnit unit = *selected;
        record<KingdomsUnitDef>(definition) = *card.definition(card.context, unit.def);
        unit.def = definition;
        oa_ref32 next = names;
        const auto bind_name = [&](const std::string& name) -> oa_ref32 {
            if (name.empty())
                return 0;
            if (name.size() >= name_capacity)
                throw std::runtime_error("Spell button name exceeds the file field.");
            const auto ref = next;
            std::memcpy(at(ref), name.c_str(), name.size() + 1);
            next += name_capacity;
            return ref;
        };
        for (size_t i = 0; i < slots; ++i) {
            auto& slot = unit.weapons[i];
            const oa_ref32 link = slot.weapon;
            if (!link)
                continue;
            if (link > orders.weapons.size())
                throw std::runtime_error("Missing spell button definition.");
            const auto& assets = orders.weapons[link - 1].assets;
            slot.weapon = spells + static_cast<oa_ref32>(i * sizeof(KingdomsWeapon));
            auto& spell = record<KingdomsWeapon>(slot.weapon);
            spell = orders.battle.weapon(orders.battle.context, link);
            spell.button_up = bind_name(assets.button_up);
            spell.button_down = bind_name(assets.button_down);
            spell.button_disabled = bind_name(assets.button_disabled);
            spell.button_selected = bind_name(assets.button_selected);
        }
        hud::ui_hud_merge_selected_orders(summary, &screen, unit, ui, artwork);
    }
    lamps = &orders.lamps;
    hud::show_pressed_lamps(orders.lamps, summary, tick);
    hud::CommandMenuHooks commands{};
    commands.context = &state;
    commands.set_weapon_buttons = [](void* owner, hud::CommandSummary&, KingdomsWindow& root) {
        auto& current = Panel::from(owner);
        hud::CardHooks buttons{};
        buttons.context = owner;
        buttons.store = current.ui.store;
        buttons.toolkit = current.ui.hooks;
        buttons.selected_slot = [](void*, const hud::HudSelection& selection) -> uint16_t {
            return selection.count == 1 ? selection.last_slot : 0;
        };
        buttons.mana_cost = [](void* source, oa_ref32 ref, const KingdomsUnit& unit) {
            const auto& battle = Panel::from(source).orders.battle;
            return battle.mana_per_shot(battle.context, battle.weapon(battle.context, ref), unit);
        };
        hud::ui_hud_set_weapon_buttons(
            root, current.orders.selection, current.orders.units, buttons
        );
    };
    hud::ui_hud_build_command_menu(summary, &screen, ui, commands);
    // The frame refreshes mana and button artwork while a press may still be held.
    if (previous) {
        if (auto* captured_button = gui::desktop_captured(previous->desk())) {
            const auto name = previous->name_of(previous->reference_of(captured_button));
            auto* button = gui::window_named(
                desk(), record<KingdomsWindow>(unit_panel), name.c_str(), nullptr
            );
            if (button && button->enabled && button->state_index) {
                button->state_index = captured_button->state_index;
                gui::desktop_capture(desk(), button);
            }
        }
    }
    const gui::ToolkitAccess access(ui.store, ui.hooks);
    const auto apply =
        [&](auto&& self, formats::gui::Widget& widget, KingdomsWindow& child) -> void {
        widget.state = child.state_index;
        widget.enabled = child.enabled;
        apply_images(widget, child, access);
        for (size_t i = 0; i < widget.children.size(); ++i)
            self(self, widget.children[i], *access.child_at(&child, static_cast<int32_t>(i)));
    };
    for (size_t i = 0; i < children.size(); ++i)
        apply(apply, menu.children[i], record<KingdomsWindow>(children[i]));
}

void MenuInput::update_unit_menu(
    std::unique_ptr<MenuInput>& active,
    oa::formats::gui::Widget& root,
    const KingdomsGame& game,
    const KingdomsUnit* inspected,
    bool show_feature,
    ui::hud::InfoHooks info,
    const Orders& orders,
    GameSound* playback
) {
    auto desktop = std::make_unique<MenuInput>(root, nullptr, nullptr, playback);
    auto& records = *desktop->records_;
    if (active)
        desktop->cards_ = std::move(active->cards_);
    if (!desktop->cards_)
        desktop->cards_ = std::make_unique<Cards>(orders.files, orders.cache, root);
    auto& cards = *desktop->cards_;
    const auto* feature = show_feature ? ui::hud::info_hover_feature(game, info) : nullptr;
    if (feature)
        inspected = nullptr;

    struct Controls {
        Records& windows;
        AssetStore& files;
        const ui::hud::CardHooks& source;
        oa::formats::gui::Widget& menu;
        const std::vector<oa_ref32>& children;
        Cards* gauges;

        oa::formats::gui::Widget& widget(oa_ref32 window) {
            const auto it = std::find(children.begin(), children.end(), window);
            return menu.children.at(static_cast<size_t>(it - children.begin()));
        }
    };

    const auto set_caption =
        [](void* context, KingdomsWindow& window, const char* text, int32_t style) {
            auto& row = *static_cast<Controls*>(context);
            auto& widget = row.widget(row.windows.reference_of(&window));
            const auto state = static_cast<size_t>(window.state_index);
            if (state >= static_cast<size_t>(window.state_count))
                return;
            if (widget.texts.size() <= state)
                widget.texts.resize(state + 1);
            auto& caption = widget.texts[state];
            caption.text.text = text ? text : "";
            caption.text.length = static_cast<int32_t>(caption.text.text.size());
            caption.alignment = style;
        };
    const auto update = [&](Records& host_records,
                            formats::gui::Widget& menu,
                            oa_ref32 ref,
                            const std::vector<oa_ref32>& children,
                            bool unit_card,
                            const KingdomsUnit* shown) {
        Controls controls{
            host_records, orders.files, info.card, menu, children, unit_card ? &cards : nullptr
        };

        gui::DesktopRecords windows{host_records.store, {}, host_records.desktop};
        windows.hooks.context = &controls;
        windows.hooks.is_class = [](void* context, oa_ref32 id, const char* name) {
            auto& row = *static_cast<Controls*>(context);
            if (row.gauges)
                return row.gauges->is_class(id, name);
            const auto& widget = row.widget(id);
            return widget.kind == oa::formats::gui::Kind::static_widget &&
                   same_name(name, "Static");
        };
        Records::bind_images<Controls>(windows.hooks);
        auto card = info.card;
        card.context = &controls;
        card.caption = set_caption;
        if (unit_card) {
            windows.hooks.create_color = [](void* p, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
                auto& h = static_cast<Controls*>(p)->windows.hooks;
                return h.create_color(h.context, r, g, b, a);
            };
            windows.hooks.release_color = [](void* p, int32_t id) {
                auto& h = static_cast<Controls*>(p)->windows.hooks;
                h.release_color(h.context, id);
            };
            card.progress_limit = [](void* p, KingdomsWindow& label, uint32_t limit) {
                auto& deck = static_cast<Controls*>(p)->windows;
                ui::hud::CommandUi ui{};
                ui.store = deck.store;
                ui.hooks = deck.hooks;
                ui::hud::ui_hud_find_progress_widget(ui, label, static_cast<int32_t>(limit));
            };
            card.progress_amount = [](void* p, KingdomsWindow& label, uint32_t amount) {
                auto& deck = static_cast<Controls*>(p)->windows;
                ui::hud::CommandUi ui{};
                ui.store = deck.store;
                ui.hooks = deck.hooks;
                ui::hud::DesktopHooks hooks{};
                hooks.progress_value = [](void*, KingdomsProgress& mask, int32_t value) {
                    gui::progress_set_value(mask, value);
                };
                ui::hud::ui_hud_find_progress_bar(ui, label, static_cast<int32_t>(amount), hooks);
            };
            card.store = windows.store;
            card.toolkit = windows.hooks;
            Records::bind_portrait<Controls>(card);
            card.definition = [](void* owner, oa_ref32 link) {
                const auto& source = static_cast<Controls*>(owner)->source;
                return source.definition(source.context, link);
            };
            card.pack_name = [](void* owner, const KingdomsUnitDef& def) -> const char* {
                const auto& source = static_cast<Controls*>(owner)->source;
                return source.pack_name ? source.pack_name(source.context, def) : nullptr;
            };
            card.owner = [](void* owner, oa_ref32 link) {
                const auto& source = static_cast<Controls*>(owner)->source;
                return source.owner(source.context, link);
            };
            card.type = [](void* owner, uint16_t id) {
                const auto& source = static_cast<Controls*>(owner)->source;
                return source.type(source.context, id);
            };
            card.suffix = [](void* owner, oa_ref32 name) {
                const auto& source = static_cast<Controls*>(owner)->source;
                return source.suffix(source.context, name);
            };
            card.level = [](void* owner, const KingdomsUnit& unit) {
                const auto& source = static_cast<Controls*>(owner)->source;
                return source.level(source.context, unit);
            };
            auto& panel = host_records.record<KingdomsWindow>(ref);
            if (feature && ref == cards.panels[0].ref) {
                card.lookup = [](void* owner, const char* key) {
                    const auto& source = static_cast<Controls*>(owner)->source;
                    return source.lookup(source.context, key);
                };
                ui::hud::ui_hud_fill_unit_bars(
                    *feature, panel, info.show_names, info.show_details, card
                );
            } else {
                ui::hud::BottomBar bar{};
                ui::hud::ui_hud_fill_selected_unit_card(bar, shown, panel, card);
            }
        } else {
            if (!orders.selected.empty()) {
                host_records.unit_panel = ref;
                host_records.update_orders(
                    orders,
                    info.card,
                    menu,
                    children,
                    active ? active->records_.get() : nullptr,
                    game.sim_tick
                );
            } else {
                ui::hud::CommandUi commands{};
                commands.store = host_records.store;
                commands.hooks = host_records.hooks;
                ui::hud::ui_hud_set_unit_menu_help(
                    &host_records.record<KingdomsWindow>(host_records.panel), commands
                );
            }

            auto& screen = host_records.record<KingdomsWindow>(host_records.panel);
            ui::hud::info_desktop_help(screen, inspected, game, windows, info);
            if (screen.help_text >= 0) {
                const auto& stored =
                    host_records.helps.at(static_cast<size_t>(screen.help_text)).text.text;
                host_records.help_text = cross_platform_caption(
                    ui::language::wording(&host_records.wording, stored.c_str())
                );
            }
            auto resources = info;
            resources.card = card;
            auto& panel = host_records.record<KingdomsWindow>(ref);
            ui::hud::info_resource_controls(
                panel, game.players[game.local_seat], windows, resources
            );
        }
        const gui::ToolkitAccess access(windows.store, windows.hooks);
        menu.state = host_records.record<KingdomsWindow>(ref).state_index;
        for (size_t j = 0; j < children.size(); ++j) {
            const auto& window = host_records.record<KingdomsWindow>(children[j]);
            menu.children[j].state = window.state_index;
            menu.children[j].enabled = window.enabled;
            auto& child = menu.children[j];
            if (unit_card && !window.close)
                host_records.apply_images(child, window, access);
            // A unit without a portrait leaves the stone bare, not the picture its file names.
            if (unit_card && same_name(child.name.text, "UnitImage") &&
                access.image_at(window, window.state_index) < 0)
                child.enabled = 0;
            if (!unit_card && same_name(child.name.text, kHelpControl))
                host_records.help_line = j;
        }
    };
    records.bytes.resize(records.bytes.size() + kStoreBytes);
    for (size_t i = 0; i < root.children.size(); ++i) {
        auto& menu = root.children[i];
        const auto ref = records.controls[i].window;
        if (same_name(menu.name.text, "UnitMenu")) {
            records.help_line = menu.children.size();
            update(records, menu, ref, records.add_children(ref, menu), false, nullptr);
        } else if (same_name(menu.name.text, "BottomBar")) {
            for (auto& group : menu.children) {
                if (!same_name(group.name.text, "UnitInfoGroup"))
                    continue;
                const auto& fields = cards.unit_info.fields;
                Controls controls{cards.windows, orders.files, info.card, group, fields, &cards};
                auto status = info;
                status.card.context = &controls;
                status.card.caption = set_caption;
                auto& owner = cards.windows.record<KingdomsWindow>(cards.unit_info.ref);
                auto* action =
                    gui::window_named(cards.windows.desk(), owner, "ActionText", "Static");
                const auto* target = ui::hud::info_order_target(inspected, game, action, status);
                for (auto& panel : group.children) {
                    if (same_name(panel.name.text, "ActionTextBack"))
                        panel.enabled = inspected || target;
                    const bool primary = same_name(panel.name.text, "UnitInfo1");
                    if (!primary && !same_name(panel.name.text, "UnitInfo2"))
                        continue;
                    const auto& card = cards.panels[primary ? 0 : 1];
                    update(
                        cards.windows,
                        panel,
                        card.ref,
                        card.fields,
                        true,
                        primary ? inspected : target
                    );
                }
            }
        }
    }
    active = std::move(desktop);
}

void MenuInput::clear_unit_menu(oa::formats::gui::Widget& menu) {
    Records& r = *records_;
    if (!r.unit_panel)
        return;
    ui::hud::CommandUi commands{};
    commands.store = r.store;
    commands.hooks = r.hooks;
    ui::hud::ui_hud_set_unit_menu_help(&r.record<KingdomsWindow>(r.panel), commands);
    const gui::ToolkitAccess access(r.store, r.hooks);
    auto& window = r.record<KingdomsWindow>(r.unit_panel);
    menu.state = window.state_index;
    for (size_t i = 0; i < menu.children.size(); ++i) {
        const auto* child = access.child_at(&window, static_cast<int32_t>(i));
        menu.children[i].state = child->state_index;
        menu.children[i].enabled = child->enabled;
    }
}

bool MenuInput::handle(const MenuEvent& event) {
    Records& r = *records_;
    if (r.modal && closed())
        return false;
    const auto codes = gui::window_codes();
    WindowMessage message;
    switch (event.kind) {
    case MenuEvent::Kind::accept_exit:
    case MenuEvent::Kind::decline_exit: {
        const auto click = std::exchange(r.pending_exit, {});
        if (event.kind == MenuEvent::Kind::accept_exit && click.source)
            r.leave(click);
        return true;
    }
    case MenuEvent::Kind::wheel:
    case MenuEvent::Kind::pad:
    case MenuEvent::Kind::text:
    case MenuEvent::Kind::battle_menu:
        return false;
    case MenuEvent::Kind::move:
        r.notice.clear();
        message.code = codes.mouse_move;
        break;
    case MenuEvent::Kind::press:
        message.code = codes.left_down;
        r.held |= kLeftHeld;
        break;
    case MenuEvent::Kind::release:
        message.code = codes.left_up;
        r.held &= ~kLeftHeld;
        break;
    case MenuEvent::Kind::key:
        message.code = codes.key_down;
        message.key = event.key;
        break;
    case MenuEvent::Kind::key_up:
        message.code = codes.key_up;
        message.key = event.key;
        break;
    }
    if (event.kind != MenuEvent::Kind::key && event.kind != MenuEvent::Kind::key_up) {
        r.pointer_x = event.x;
        r.pointer_y = event.y;
    }
    message.x = r.pointer_x;
    message.y = r.pointer_y;
    message.buttons = r.held;
    r.changed = false;
    const bool empty_line = r.chatting && edit_text().empty();
    if (r.chatting && !empty_line && event.kind == MenuEvent::Kind::key &&
        event.key == menu_keys::enter) {
        r.action = MenuAction::chat;
        return true;
    }
    if (r.chatting && event.kind == MenuEvent::Kind::move)
        r.notice.clear();
    // The room's buttons keep the space bar and the arrows until a line is begun.
    const bool for_buttons = empty_line && (event.key == ' ' || event.key == menu_keys::left ||
                                            event.key == menu_keys::right);
    if (r.line_edit &&
        (event.kind == MenuEvent::Kind::key || event.kind == MenuEvent::Kind::key_up)) {
        if (event.key == menu_keys::left_shift)
            r.shift_left = event.kind == MenuEvent::Kind::key;
        if (event.key == menu_keys::right_shift)
            r.shift_right = event.kind == MenuEvent::Kind::key;
    }
    if (r.line_edit && !for_buttons && event.kind == MenuEvent::Kind::key &&
        (event.key == '\b' || (event.key >= ' ' && event.key <= menu_keys::del) ||
         event.key == menu_keys::left || event.key == menu_keys::right ||
         event.key == menu_keys::home || event.key == menu_keys::end ||
         gui::is_letter_key(event.key))) {
        message.key = desktop_key(event.key);
        const bool shift = r.shift_left || r.shift_right;
        if (shift)
            message.key = shifted_key(message.key);
        auto& edit = r.record<KingdomsSingleEdit>(r.line_edit);
        r.changed = gui::edit_line_key(edit, message, r.store, {shift, event.primary});
        if (r.changed && r.accept && !r.entering_address)
            r.record<KingdomsWindow>(r.accept).state_index = edit.text.length ? 2 : 0;
        return r.changed;
    }
    const auto* before = gui::desktop_hover(r.desk());
    // Enter can arrive before a first press has given the panel focus.
    if (!gui::route_desktop_message(r.desk(), message) && event.kind == MenuEvent::Kind::key &&
        event.key == menu_keys::enter && !r.enter.empty() && r.action == MenuAction::none)
        (void)r.panel_key_down(&message);
    // A button let go or a key under a resting pointer leaves the help line as it is.
    const auto* hover = gui::desktop_hover(r.desk());
    r.reached = r.reached || hover != nullptr;
    if (event.kind != MenuEvent::Kind::move && hover == before && r.notice.empty())
        return r.changed;
    std::string help = r.notice.empty() ? r.hover_help(hover) : r.notice;
    if (help != r.help_text) {
        r.help_text = std::move(help);
        r.changed = true;
    }
    return r.changed;
}

KingdomsSingleEdit* MenuInput::single_edit(std::size_t index) {
    auto& r = *records_;
    const auto slot = r.controls.at(index).window;
    return slot == r.line_edit ? &r.record<KingdomsSingleEdit>(slot) : nullptr;
}

void MenuInput::hold_caret() {
    auto& r = *records_;
    if (!r.line_edit)
        return;
    auto& edit = r.record<KingdomsSingleEdit>(r.line_edit);
    edit.repeat_gated = 0;
    edit.repeat_on = 1;
    edit.window.active = 1;
}

void MenuInput::wake_caret() {
    auto& r = *records_;
    if (!r.line_edit)
        return;
    auto& edit = r.record<KingdomsSingleEdit>(r.line_edit);
    edit.repeat_on = 1;
    edit.window.active = 1;
}

void MenuInput::rest() {
    auto& r = *records_;
    cover();
    if (r.line_edit)
        r.record<KingdomsSingleEdit>(r.line_edit).repeat_on = 0;
    namespace face = gui::toolkit_ops::face;
    const gui::ToolkitAccess access(r.store, r.hooks, r.desktop);
    for (const auto& control : r.controls) {
        auto& button = r.record<KingdomsWindow>(control.window);
        if (control.kind == formats::gui::Kind::button && button.state_index == face::pressed)
            gui::toolkit_ops::window_set_state(&button, face::unpressed, access);
    }
}

void MenuInput::cover() {
    auto& r = *records_;
    r.help_text.clear();
    if (!r.covered)
        r.covered = {r.pointer_x, r.pointer_y};
}

void MenuInput::uncover(int32_t x, int32_t y, bool on_box) {
    auto& r = *records_;
    const auto covered = std::exchange(r.covered, std::nullopt);
    if (covered && (!on_box || covered == std::array{x, y}))
        (void)handle({MenuEvent::Kind::move, x, y});
    else if (covered)
        arrive(x, y);
}

void MenuInput::arrive(int32_t x, int32_t y) {
    point(x, y);
    records_->help_text.clear();
    records_->reached = false;
}

bool MenuInput::reached() const noexcept {
    return records_->reached;
}

void MenuInput::exchange_address(KingdomsGame& game, platform::Options& options, bool load) {
    auto& r = *records_;
    if (!r.entering_address || !r.line_edit)
        throw std::runtime_error("The address dialog has no address field.");
    netgame::lobby::BattleRoomHooks hooks{};
    hooks.context = &r;
    hooks.set_edit = [](void* context, KingdomsSingleEdit& edit, const char* value) {
        auto& owner = *static_cast<Records*>(context);
        gui::set_edit_line(edit, value, owner.store);
    };
    const auto desktop = r.desk();
    netgame::lobby::BattleRoom room{game, r.screen_state, r.screen_hooks, desktop, options, hooks};
    netgame::lobby::net_store_game_address(
        r.record<netgame::lobby::AddressDialog>(r.panel), load, room
    );
}

void MenuInput::set_address_text(std::string_view text) {
    auto& r = *records_;
    if (!r.entering_address || !r.line_edit)
        throw std::runtime_error("The address dialog has no address field.");
    gui::set_edit_line(r.record<KingdomsSingleEdit>(r.line_edit), text, r.store);
}

std::string MenuInput::edit_text() const {
    auto& r = *records_;
    if (!r.line_edit)
        return {};
    const auto& edit = r.record<KingdomsSingleEdit>(r.line_edit);
    return {reinterpret_cast<const char*>(r.at(edit.text.characters)), edit.text.length};
}

bool MenuInput::chatting() const noexcept {
    return records_->chatting;
}

void MenuInput::set_chat(std::string_view text, std::string notice) {
    auto& r = *records_;
    if (!r.chatting)
        return;
    gui::set_edit_line(r.record<KingdomsSingleEdit>(r.line_edit), text, r.store);
    r.notice = std::move(notice);
    r.help_text = r.notice;
}

int32_t MenuInput::state(std::size_t index) const {
    Records& r = *records_;
    return r.record<KingdomsWindow>(r.controls.at(index).window).state_index;
}

void MenuInput::apply_help(formats::gui::Widget& panel, const std::string& text) const {
    if (help_line() >= panel.children.size())
        return;
    auto& line = panel.children[help_line()];
    if (line.state < 0)
        return;
    const auto state = static_cast<std::size_t>(line.state);
    if (line.texts.size() <= state)
        line.texts.resize(state + 1);
    if (!records_->setup || line.texts[state].text.text.empty())
        set_hover_text(line.texts[state], text);
}

std::size_t MenuInput::help_line() const noexcept {
    return records_->help_line;
}

const std::string& MenuInput::help_text() const noexcept {
    return records_->help_text;
}

std::string MenuInput::hover_name() const {
    Records& r = *records_;
    const KingdomsWindow* hover = gui::desktop_hover(r.desk());
    return hover == nullptr ? std::string() : r.name_of(r.reference_of(hover));
}

std::string MenuInput::pointed_name() const {
    auto& r = *records_;
    const auto hit = r.hooks.hit_test(&r, r.panel, r.pointer_x, r.pointer_y);
    return hit ? r.name_of(hit) : std::string{};
}

int32_t MenuInput::pointer_x() const noexcept {
    return records_->pointer_x;
}

int32_t MenuInput::pointer_y() const noexcept {
    return records_->pointer_y;
}

menu::Selection MenuInput::take_selection() noexcept {
    // A movie button opens its new screen on the down event. Its release
    // belongs to the new screen, so leave the menu with no held button.
    if (!records_->selection.panel.empty() || !records_->selection.movie.empty())
        records_->held = 0;
    return std::exchange(records_->selection, {});
}

void MenuInput::enable_options() {
    records_->options_available = true;
}

bool MenuInput::take_options() {
    return std::exchange(records_->options_requested, false);
}

bool MenuInput::take_information() {
    return std::exchange(records_->information_requested, false);
}

void MenuInput::point(int32_t x, int32_t y) {
    records_->pointer_x = x;
    records_->pointer_y = y;
}

bool MenuInput::quit() const noexcept {
    return records_->quit;
}

std::optional<std::size_t> MenuInput::take_setup_child() noexcept {
    return std::exchange(records_->setup_child, std::nullopt);
}

MenuAction MenuInput::take_action() noexcept {
    return std::exchange(records_->action, MenuAction::none);
}

uint8_t MenuInput::action_row() const noexcept {
    return records_->action_row;
}

std::string MenuInput::take_choice() {
    return std::exchange(records_->choice, {});
}

std::vector<std::string> MenuInput::take_reports() {
    return std::exchange(records_->reports, {});
}

const std::vector<std::string>& MenuInput::sounds() const noexcept {
    return records_->played;
}

} // namespace oa::kingdoms::app
