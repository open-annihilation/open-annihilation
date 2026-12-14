// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The main menu's pointer and keys (menu_input.hpp): the controls as the
// core's window records in a small store of their own, routed through the
// toolkit's shared desktop route and button release through the gui
// module's plain calls over its toolkit access, with the frontend's own key
// handling for the panel.

#include "menu_input.hpp"

#include "menu_controls.hpp"

#include "oa/kingdoms/core/ui.hpp"
#include "oa/kingdoms/ui/frontend/screens.hpp"
#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/kingdoms/ui/gui/window.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <stdexcept>
#include <utility>

namespace oa::kingdoms::app {

namespace gui = oa::kingdoms::ui::gui;
namespace frontend = oa::kingdoms::ui::frontend::screens;
using gui::WindowMessage;

namespace {

/// The bytes the menu's records take: the desktop, its list, the panel, its
/// children's list, one window per control with its sound row, and the
/// names. The main menu needs under a fifth of it.
constexpr uint32_t kStoreBytes = 8192;

/// The reference of the store's first byte. References are byte positions
/// from there, so 0 is never a record.
constexpr oa_ref32 kStoreBase = 0x1000;

/// The bit a pointer message carries while the left button is held.
constexpr uint32_t kLeftHeld = 0x1;

/// The buttons a captured plain button tracks the pointer for: left, right
/// and middle.
constexpr uint32_t kTrackedButtons = 0x13;

/// A plain button's states: disabled, pressed and resting.
constexpr int32_t kButtonDisabled = 0;
constexpr int32_t kButtonPressed = 1; ///< see kButtonDisabled
constexpr int32_t kButtonResting = 2; ///< see kButtonDisabled

/// A movie button's states while it is pressed and once it is let go; below
/// kMovieReady it takes no press.
constexpr int32_t kMoviePressed = 3;
constexpr int32_t kMovieReleased = 4; ///< see kMoviePressed
constexpr int32_t kMovieReady = 2;    ///< see kMoviePressed

/// The sound slots a button plays: its disabled click and its press.
constexpr int32_t kDisabledSound = 0;
constexpr int32_t kPressSound = 1; ///< see kDisabledSound

// The names, the hit boxes and the click outcomes below restate what the
// main menu's own construction and click handler set up. They stay here
// only until that construction has a body, which then owns them.

/// The control the main menu ends the game with.
constexpr std::string_view kExitControl = "Exit";

/// The control the help line is drawn in.
constexpr std::string_view kHelpControl = "HelpText";

/// The plain buttons of the main menu.
constexpr std::string_view kPlainButtons[] = {"Options", "Exit", "Resume"};

struct MovieBox {
    std::string_view name;
    HitBox box;
};

/// The four movie buttons and the boxes inside them that take the pointer.
constexpr MovieBox kMovieBoxes[] = {
    {"PlayStory", {289, 217, 62, 168}},
    {"PlayPlayer", {487, 216, 63, 157}},
    {"PlayComputer", {71, 219, 101, 158}},
    {"Credits", {124, 42, 71, 130}},
};

/// What a control does with the pointer.
enum class Role : uint8_t {
    panel,        ///< the menu's own panel
    plain_button, ///< Options and Exit
    movie_button, ///< the four movie buttons
    other,        ///< a static, the help line included
};

} // namespace

int32_t menu_key(uint32_t keycode) noexcept {
    switch (keycode) {
    case menu_keys::tab:
    case menu_keys::f2:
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

bool movie_hit_box(std::string_view name, HitBox& box) noexcept {
    for (const MovieBox& each : kMovieBoxes)
        if (same_name(name, each.name)) {
            box = each.box;
            return true;
        }
    return false;
}

std::string cross_platform_caption(std::string_view caption) {
    constexpr std::string_view game_words = "to Windows";
    constexpr std::string_view engine_words = "to the system";
    std::string out(caption);
    for (std::size_t at = out.find(game_words); at != std::string::npos;
         at = out.find(game_words, at + engine_words.size()))
        out.replace(at, game_words.size(), engine_words);
    return out;
}

struct MenuInput::Records {
    std::array<uint8_t, kStoreBytes> bytes{};
    uint32_t used{0};

    oa_ref32 desktop{};
    oa_ref32 panel{};

    /// Each child's window, role, hit box and sound and help texts, in the
    /// screen file's order.
    struct Control {
        oa_ref32 window{};
        Role role{Role::other};
        HitBox box{};
    };

    std::vector<Control> controls{};
    std::vector<std::string> helps{};
    /// The sound files the controls' sound rows name, by handle.
    std::vector<std::string> sound_table{};
    std::string enter{};
    std::string escape{};
    std::size_t help_line{0};

    int32_t pointer_x{0};
    int32_t pointer_y{0};
    uint32_t held{0};
    bool quit{false};
    bool resumed{false};
    std::string help_text{};
    std::vector<std::string> reports{};
    std::vector<std::string> played{};
    bool changed{false};

    gui::ToolkitStore store{};
    gui::ToolkitHooks hooks{};
    frontend::ScreenHooks screen_hooks{};
    frontend::ScreenMenuState screen_state{};

    // --- The store -----------------------------------------------------------

    oa_ref32 allocate(uint32_t size) {
        const uint32_t rounded = (size + 3U) & ~3U;
        if (used + rounded > bytes.size())
            throw std::runtime_error("The main menu has more controls than its records hold.");
        const oa_ref32 reference = kStoreBase + used;
        used += rounded;
        return reference;
    }

    uint8_t* at(oa_ref32 reference) {
        if (reference < kStoreBase || reference - kStoreBase >= bytes.size())
            throw std::runtime_error("A menu record names a byte outside its store.");
        return bytes.data() + (reference - kStoreBase);
    }

    oa_ref32 reference_of(const void* byte) const noexcept {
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

    /// A plain button's press: a pressed button takes nothing more, a
    /// disabled one clicks, any other takes the capture, shows itself
    /// pressed and plays its press.
    bool plain_left_down(KingdomsWindow& button) {
        if (button.state_index == kButtonPressed)
            return true;
        if (button.state_index == kButtonDisabled) {
            play(reference_of(&button), kDisabledSound);
            return true;
        }
        gui::desktop_capture(desk(), &button);
        button.state_index = kButtonPressed;
        changed = true;
        play(reference_of(&button), kPressSound);
        return true;
    }

    /// A captured plain button follows the pointer while a button is held:
    /// pressed over it, resting off it; a disabled one lets the capture go.
    /// Like any window it then takes the pointer when it holds the capture or
    /// the pointer is over it.
    bool plain_mouse_move(KingdomsWindow& button, const WindowMessage* message) {
        if (message != nullptr && (message->buttons & kTrackedButtons) != 0 &&
            gui::desktop_captured(desk()) == &button) {
            if (button.state_index == kButtonDisabled) {
                gui::desktop_capture(desk(), nullptr);
            } else {
                const int32_t next = contains(reference_of(&button), message->x, message->y)
                                         ? kButtonPressed
                                         : kButtonResting;
                if (next != button.state_index) {
                    button.state_index = next;
                    changed = true;
                }
            }
        }
        return takes_pointer(button, message);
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
        window_hooks.set_cursor = [](void*, int32_t) {
            // Every control of the main menu names no cursor of its own, so
            // the resting cursor stays.
        };
        return gui::gui_is_hit_or_manager(window, message, window_hooks);
    }

    /// The panel's key: the frontend's own handling clicks the control the
    /// menu's help text names for Enter or Escape, then passes the key on.
    bool panel_key_down(const WindowMessage* message) {
        if (message == nullptr)
            return false;
        auto& prefix = record<frontend::HelpPrefix>(panel);
        frontend::KeyPress press{};
        press.key = message->key;
        return frontend::activate_help_key(prefix, &press, screen_state, screen_hooks) != 0;
    }

    /// The menu hears a control it holds was activated.
    void clicked(oa_ref32 source) {
        const std::string name = name_of(source);
        if (same_name(name, "Resume")) {
            resumed = true;
            return;
        }
        if (same_name(name, kExitControl)) {
            quit = true;
            reports.push_back(name + " was clicked: the game ends.");
            return;
        }
        reports.push_back(name + " was clicked, which is not available yet.");
    }

    bool handle(oa_ref32 window, int32_t code, const WindowMessage* message) {
        const auto codes = gui::window_codes();
        auto& record = this->record<KingdomsWindow>(window);
        const Role kind = role(window);
        if (code == codes.mouse_move)
            return kind == Role::plain_button ? plain_mouse_move(record, message)
                                              : takes_pointer(record, message);
        if (code == codes.left_down) {
            if (kind == Role::plain_button)
                return plain_left_down(record);
            if (kind == Role::movie_button)
                return movie_left_down(record);
            return false;
        }
        if (code == codes.left_up) {
            if (kind != Role::plain_button)
                return false;
            if (message == nullptr)
                return false;
            const int32_t before = record.state_index;
            const bool taken = gui::release_button(desk(), record, *message);
            if (record.state_index != before)
                changed = true;
            return taken;
        }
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
        window.name = widget.name.text.empty() ? 0 : text(widget.name.text);
        window.parent = parent_window;
        window.state_index = widget.state;
        window.state_count = widget.state_count;
        window.help_text = -1;
    }

    void build(const oa::formats::gui::Widget& root) {
        desktop = allocate(sizeof(KingdomsUiBlock));
        const oa_ref32 list = allocate(4);
        panel = allocate(sizeof(frontend::HelpPrefix));
        const auto count = static_cast<uint32_t>(root.children.size());
        const oa_ref32 children = allocate(count * 4U);

        {
            auto& desk = record<KingdomsUiBlock>(desktop);
            desk.begin = list;
            desk.end = list + 4;
            desk.cap = list + 4;
        }
        write_word(list, panel);

        fill_window(record<KingdomsWindow>(panel), root, 0);
        {
            auto& window = record<KingdomsWindow>(panel);
            window.children_begin = children;
            window.children_end = children + count * 4U;
            window.children_cap = window.children_end;
        }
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
        const KingdomsStringObject enter_text = string_object(enter);
        const KingdomsStringObject escape_text = string_object(escape);
        record<frontend::HelpPrefix>(panel).enter = enter_text;
        record<frontend::HelpPrefix>(panel).escape = escape_text;

        help_line = root.children.size();
        for (uint32_t index = 0; index < count; ++index) {
            const auto& widget = root.children[index];
            const oa_ref32 window = allocate(sizeof(KingdomsWindow));
            write_word(children + index * 4U, window);
            fill_window(record<KingdomsWindow>(window), widget, panel);
            Control made;
            made.window = window;
            if (std::any_of(std::begin(kPlainButtons), std::end(kPlainButtons), [&](auto name) {
                    return same_name(widget.name.text, name);
                }))
                made.role = Role::plain_button;
            else if (movie_hit_box(widget.name.text, made.box))
                made.role = Role::movie_button;
            if (same_name(widget.name.text, kHelpControl))
                help_line = index;
            if (!widget.sounds.empty()) {
                const auto slots = static_cast<uint32_t>(widget.sounds.size());
                const oa_ref32 row = allocate(slots * 4U);
                for (uint32_t slot = 0; slot < slots; ++slot) {
                    const std::string& file = widget.sounds[slot].name.text;
                    int32_t handle = -1;
                    if (!file.empty()) {
                        handle = static_cast<int32_t>(sound_table.size());
                        sound_table.push_back(file);
                    }
                    write_word(row + slot * 4U, static_cast<uint32_t>(handle));
                }
                auto& made_window = record<KingdomsWindow>(window);
                made_window.sound_begin = row;
                made_window.sound_end = row + slots * 4U;
                made_window.sound_cap = made_window.sound_end;
            }
            if (!widget.help.text.text.empty()) {
                record<KingdomsWindow>(window).help_text = static_cast<int32_t>(helps.size());
                helps.push_back(widget.help.text.text);
            }
            controls.push_back(std::move(made));
        }
    }

    void bind() {
        store.context = this;
        store.bytes = [](void* context, oa_ref32 reference) -> uint8_t* {
            return static_cast<Records*>(context)->at(reference);
        };
        store.reference_of = [](void* context, const void* byte) -> oa_ref32 {
            return static_cast<Records*>(context)->reference_of(byte);
        };
        store.name_text = [](void* context, oa_ref32 name) -> char* {
            return reinterpret_cast<char*>(static_cast<Records*>(context)->at(name));
        };

        hooks.context = this;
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
            if (window == self.panel && note != nullptr && note->code == gui::activated_code())
                self.clicked(note->source);
        };
        hooks.mouse_enter = [](void*, oa_ref32) {};
        hooks.mouse_leave = [](void*, oa_ref32) {};
        hooks.play_sound = [](void* context, int32_t sound) {
            // No audio device is opened: the sound is noted, not played.
            auto& self = *static_cast<Records*>(context);
            // A negative handle, no sound, is beyond the table too.
            if (static_cast<std::size_t>(static_cast<uint32_t>(sound)) < self.sound_table.size())
                self.played.push_back(self.sound_table[static_cast<std::size_t>(sound)]);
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
                (void)self.handle(self.reference_of(&control), message.code, &message);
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

    /// The help caption of the window under the pointer, when it is the
    /// menu's panel or inside it; empty otherwise.
    std::string hover_help() {
        const KingdomsWindow* hover = gui::desktop_hover(desk());
        if (hover == nullptr)
            return {};
        oa_ref32 inside = reference_of(hover);
        while (inside != 0 && inside != panel)
            inside = record<KingdomsWindow>(inside).parent;
        // A window without a help caption holds -1, beyond the list too.
        const auto help = static_cast<std::size_t>(static_cast<uint32_t>(hover->help_text));
        if (inside == 0 || help >= helps.size())
            return {};
        return cross_platform_caption(helps[help]);
    }
};

MenuInput::MenuInput(const oa::formats::gui::Widget& root) : records_(std::make_unique<Records>()) {
    records_->bind();
    records_->build(root);
}

MenuInput::~MenuInput() = default;

bool MenuInput::handle(const MenuEvent& event) {
    Records& r = *records_;
    const auto codes = gui::window_codes();
    WindowMessage message;
    switch (event.kind) {
    case MenuEvent::Kind::pad:
        return false;
    case MenuEvent::Kind::move:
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
    (void)gui::route_desktop_message(r.desk(), message);
    std::string help = r.hover_help();
    if (help != r.help_text) {
        r.help_text = std::move(help);
        r.changed = true;
    }
    return r.changed;
}

int32_t MenuInput::state(std::size_t index) const {
    Records& r = *records_;
    return r.record<KingdomsWindow>(r.controls.at(index).window).state_index;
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

int32_t MenuInput::pointer_x() const noexcept {
    return records_->pointer_x;
}

int32_t MenuInput::pointer_y() const noexcept {
    return records_->pointer_y;
}

bool MenuInput::quit() const noexcept {
    return records_->quit;
}

bool MenuInput::resumed() const noexcept {
    return records_->resumed;
}

std::vector<std::string> MenuInput::take_reports() {
    return std::exchange(records_->reports, {});
}

const std::vector<std::string>& MenuInput::sounds() const noexcept {
    return records_->played;
}

} // namespace oa::kingdoms::app
