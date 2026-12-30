// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The game files supply the controls, button states and named default keys.
#include "oa/kingdoms/ui/screens_dialogs.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/present/core/interface_drawing.hpp"
#include "oa/kingdoms/present/core/picture_files.hpp"
#include "oa/kingdoms/ui/frontend/dialogs.hpp"
#include "oa/kingdoms/ui/frontend/profiles.hpp"
#include "oa/kingdoms/ui/frontend/screens.hpp"
#include "oa/kingdoms/ui/gui/anim_buttons.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <mutex>
#include <numeric>
#include <optional>
#include <stdexcept>
#include <utility>

namespace oa::kingdoms::ui::screens_dialogs {
namespace {

namespace profiles = frontend::profiles;
namespace words = data::languages;
using formats::gui::Widget;

// These prompts have no place in a game started from an installed folder.
constexpr std::string_view omitted[] = {
    "INSERT_CD",
    "INSERT_IRONPLAGUE_CD",
    "AN_UPDATE_IS_AVAILABLE",
    "A_FULL_UPDATE_IS_REQUIRED",
    "SERIOUS_UPDATE_PROBLEMS",
    "Unrecognized CD Key.",
    "CDKey usage limit exceeded."
};

namespace screens = frontend::screens;
using Box = frontend::KingdomsMesgBox;
using Lock = frontend::TextLock;

} // namespace

/// Adapts the installed files and the caller's display to the frontend. The
/// confirmation owns its help strings until close. The desktop gives those
/// strings references in its own store when it attaches the children.
struct Screen::Session {
    Screen& screen;
    const AssetStore& assets;
    Request request;
    profiles::ViewSize size;
    KingdomsGame game{};
    screens::ConfirmDialog confirm{};
    screens::ScreenHooks hooks{};
    frontend::DialogHooks dialogs{};
    screens::WindowStack stack{};
    KingdomsWindow message{}, help{}, replacement{};
    Widget* label{};
    oa_ref32 previous_focus{};
    int32_t previous_cursor{};
    KingdomsUi ui{};
    KingdomsDrawPrefix draw{};
    present::core::ImageBuffers buffers{};
    KingdomsBrushHandler colors{};
    present::core::BrushHandler brushes{colors, buffers};
    // The screen hooks pass a reference, the message hooks take the object.
    const oa_ref32 text_lock = buffers.allocate(sizeof(Lock));
    std::recursive_mutex gate;
    // The file loader selects the busy cursor (20), the box the menu cursor (19).
    std::array<oa_ref32, present::core::cursor_slots> cursors{};
    std::optional<AssetData> file;
    std::string_view stream;

    Lock* lock_at(oa_ref32 ref) { return reinterpret_cast<Lock*>(buffers.bytes(ref).data()); }

    static Session& get(void* context) { return *static_cast<Session*>(context); }

    Session(
        Screen& owner, const AssetStore& store, const Request& question, profiles::ViewSize view
    )
        : screen(owner), assets(store), request(question), size(view),
          previous_focus(owner.display.focus), previous_cursor(owner.display.cursor) {
        game.match_phase = request.phase;
        hooks.context = this;
        hooks.windows.context = this;
        hooks.windows.move = [](void* p, KingdomsWindow& window, int32_t x, int32_t y) {
            auto& root = get(p).screen.root;
            for (auto& child : root.children) {
                child.x = static_cast<int32_t>(uint32_t(child.x) - uint32_t(root.x) + uint32_t(x));
                child.y = static_cast<int32_t>(uint32_t(child.y) - uint32_t(root.y) + uint32_t(y));
            }
            window.left = root.x = x;
            window.top = root.y = y;
        };
        hooks.view_size = [](void* p) { return get(p).size; };
        hooks.construct_dialog = [](void*, KingdomsWindow& window) { window = {}; };
        brushes.construct();
        hooks.create_brush = [](void* p, int32_t r, int32_t g, int32_t b, int32_t alpha) {
            const auto index = get(p).brushes.alloc_color(
                static_cast<uint8_t>(r),
                static_cast<uint8_t>(g),
                static_cast<uint8_t>(b),
                static_cast<uint8_t>(alpha)
            );
            return static_cast<oa_ref32>(index);
        };
        hooks.release_brush = [](void* p, oa_ref32 index) {
            get(p).brushes.free_color(static_cast<int32_t>(index));
            get(p).confirm.dialog.brush = UINT32_MAX;
        };
        hooks.parent_enabled = [](void*, const KingdomsWindow& window) { return window.enabled; };
        // The desktop attaches the loaded root and its children together.
        // The current-window flag belongs to the file, independently of the parent.
        hooks.set_active = [](void*, KingdomsWindow& window, oa_ref32 parent) {
            window.parent = parent;
        };
        std::construct_at(lock_at(text_lock));
        hooks.text_lock = [](void* p) { return get(p).text_lock; };
        hooks.text_acquire = [](void* p, oa_ref32 ref) {
            auto& self = get(p);
            self.dialogs.bind_text(p, self.lock_at(ref));
        };
        hooks.text_release = [](void* p, oa_ref32 ref) {
            auto& self = get(p);
            self.dialogs.pop_text(p, self.lock_at(ref));
        };
        stack.end = sizeof(oa_ref32);
        hooks.window_stack = [](void* p) { return &get(p).stack; };
        hooks.focus_owner = [](void* p, screens::WindowStack&) { return get(p).previous_focus; };
        hooks.ask_focus = [](void*, oa_ref32 owner, KingdomsWindow&, int32_t) { return owner; };
        hooks.swap_focus = [](void* p, screens::WindowStack&, oa_ref32 focus) {
            get(p).screen.display.focus = focus;
        };
        hooks.release_dialog = [](void* p, KingdomsWindow& window) {
            window.active = window.enabled = 0;
            auto& self = get(p);
            if (self.replacement.enabled)
                --self.screen.display.menu.help_statics;
            self.screen.root.enabled = self.screen.root.active = false;
        };
        bind_files();
        bind_text();
        bind_cursor();
        bind_box();
    }

    ~Session() { brushes.destroy(); }

    /// File data, captions, and the cursor hold use the same store as the brush.
    void bind_files() {
        hooks.file_size = [](void* p, const char* path) {
            auto& self = get(p);
            self.file = self.assets.read_if_present(path);
            if (!self.file)
                throw std::runtime_error("The message box is missing.");
            if (self.file->bytes.empty())
                throw std::runtime_error("The message box could not be read.");
            return static_cast<uint32_t>(self.file->bytes.size());
        };
        hooks.take_bytes = [](void* p, uint32_t count) { return get(p).buffers.allocate(count); };
        hooks.bytes_of = [](void* p, oa_ref32 ref) {
            return reinterpret_cast<char*>(get(p).buffers.bytes(ref).data());
        };
        hooks.release_bytes = [](void* p, oa_ref32 ref) { get(p).buffers.release(ref); };
        hooks.read_file = [](void* p, const char*, oa_ref32 ref, uint32_t offset, uint32_t count) {
            auto& self = get(p);
            std::memcpy(self.buffers.bytes(ref).data(), self.file->bytes.data() + offset, count);
            self.file.reset();
        };
        hooks.make_stream = [](void*, uint32_t) -> oa_ref32 { return 1; };
        hooks.open_stream = [](void* p, oa_ref32, oa_ref32 ref, uint32_t count, int32_t, int32_t) {
            auto& self = get(p);
            self.stream = {self.hooks.bytes_of(p, ref), count};
        };
        // The parser consumes the complete view in one pass, with no buffered writes.
        hooks.prepare_load = [](void*, oa_ref32, int32_t* scratch) { *scratch = 0; };
        hooks.finish_stream = [](void*, oa_ref32) {};
        hooks.destroy_stream = [](void* p, oa_ref32, int32_t) { get(p).stream = {}; };
        hooks.load_dialog = [](void* p, KingdomsWindow& window, oa_ref32) {
            auto& self = get(p);
            auto parsed = formats::gui::parse(self.stream);
            if (!parsed.ok() || parsed.value->roots.empty())
                throw std::runtime_error("The message box could not be read.");
            auto& root = self.screen.root;
            root = std::move(parsed.value->roots.front());
            window.width = root.width;
            window.height = root.height;
            window.enabled = static_cast<uint8_t>(root.enabled);
            window.active = static_cast<uint8_t>(root.active);
            for (auto& child : root.children) {
                auto& text = child.help.text;
                if (!text.text.empty()) {
                    text.text = words::translate(&self.screen.words_, text.text.c_str());
                    text.length = static_cast<int32_t>(text.text.size());
                }
            }
        };
        hooks.find_child =
            [](void* p, KingdomsWindow*, const char* name, const char* kind) -> KingdomsWindow* {
            auto& self = get(p);
            const bool message_label = std::string_view(name) == "Message";
            for (auto& child : self.screen.root.children) {
                if (child.name.text != name || child.kind != formats::gui::Kind::static_widget ||
                    std::string_view(kind) != "Static")
                    continue;
                if (!message_label) {
                    self.help.enabled = 1;
                    return &self.help;
                }
                if (child.state < 0 || child.state >= formats::gui::limit::states)
                    break;
                self.label = &child;
                return &self.message;
            }
            if (message_label)
                throw std::runtime_error("The message box has no usable message label.");
            return nullptr;
        };
    }

    void bind_text() {
        // HelpText already has its pictures and font in the parsed child.
        // The replacement takes its place in the same drawing slot.
        hooks.make_static = [](void* p, uint32_t) { return &get(p).replacement; };
        hooks.construct_static = [](void*, KingdomsWindow& control) { control = {}; };
        hooks.begin_help_stream = [](void* p) -> oa_ref32 { return get(p).help.enabled; };
        hooks.load_static = [](void*, KingdomsWindow& control, oa_ref32 source) {
            control.enabled = static_cast<uint8_t>(source);
        };
        hooks.set_control_name = [](void*, KingdomsWindow& control, const char*) {
            control.name = 0;
        };
        hooks.destroy_node = [](void*, KingdomsWindow& node) { node.parent = 0; };
        hooks.destroy_control = [](void*, KingdomsWindow& control, int32_t) { control = {}; };
        hooks.close_help_stream = [](void*, oa_ref32) {};
        hooks.help_caption = [](void* p, oa_ref32, oa_ref32, int32_t*) {
            return get(p).screen.root.help.text.text.c_str();
        };
        // The file owns the borrowed caption until the help keys are copied.
        hooks.release_caption = [](void*, const char*) {};
        hooks.clear_caption = [](void*, KingdomsWindow& window, int32_t) { window.help_text = -1; };
        hooks.reserve_text = [](void* p, KingdomsStringObject& text, uint32_t length, int32_t) {
            text.characters = get(p).buffers.allocate(length + 1);
            text.capacity = length;
            return true;
        };
        hooks.text_of = [](void* p, const KingdomsStringObject& text) {
            return get(p).hooks.bytes_of(p, text.characters);
        };
        hooks.release_text = [](void* p, KingdomsStringObject& text) {
            get(p).buffers.release(text.characters);
            text = {};
        };
        hooks.lookup = [](void* p, const char* id) {
            return words::translate(&get(p).screen.words_, id);
        };
        hooks.set_caption = [](void* p, KingdomsWindow&, const char* text, int32_t alignment) {
            auto& child = *get(p).label;
            const auto state = static_cast<size_t>(child.state);
            if (state >= child.texts.size())
                child.texts.resize(state + 1);
            auto& caption = child.texts[state];
            caption.alignment = alignment;
            caption.text.text = text;
            caption.text.length = static_cast<int32_t>(caption.text.text.size());
        };
    }

    void bind_cursor() {
        // The menu compositor has a frame in progress throughout the open.
        std::iota(cursors.begin(), cursors.end(), oa_ref32{});
        hooks.cursors = [](void* p) -> std::span<const oa_ref32> { return get(p).cursors; };
        auto& cursor = hooks.cursor;
        cursor.context = cursor.interface.context = this;
        cursor.interface.acquire = [](void* p) -> KingdomsUi& {
            get(p).gate.lock();
            return get(p).ui;
        };
        cursor.interface.release = [](void* p) { get(p).gate.unlock(); };
        cursor.acquire = [](void* p) -> KingdomsDrawPrefix& {
            get(p).draw.draw_mark = get(p).screen.display.draw;
            auto& holder = get(p).screen.display.drawing;
            ++holder.use_count;
            holder.flag = 1;
            return get(p).draw;
        };
        cursor.drawing = [](void*, KingdomsDrawPrefix& frame) { return frame.draw_mark; };
        cursor.cursor = [](void* p, KingdomsUi&) { return get(p).screen.display.cursor; };
        cursor.select = [](void* p, oa_ref32 value) {
            get(p).screen.display.cursor = static_cast<int32_t>(value);
        };
        cursor.release = [](void* p) {
            auto& holder = get(p).screen.display.drawing;
            if (--holder.use_count == 0)
                holder.flag = 0;
        };
        hooks.apply_cursor = [](void* p, oa_ref32) {
            get(p).screen.display.cursor = get(p).previous_cursor;
        };
        hooks.show_cursor = [](void* p) { get(p).screen.display.visible = true; };
        dialogs.release_owned = [](void* p, oa_ref32 ref) {
            auto& self = get(p);
            int32_t saved{};
            std::memcpy(&saved, self.hooks.bytes_of(p, ref), sizeof saved);
            self.screen.display.cursor = saved;
            self.hooks.release_bytes(p, ref);
            self.screen.box.owned = 0;
        };
        // The caller's desktop contains just its own panel when this one leaves.
        dialogs.find_window = [](void*, const char*, const char*) -> KingdomsWindow* {
            return nullptr;
        };
        dialogs.hide_cursor = [](void* p) { get(p).screen.display.visible = false; };
        dialogs.text_object = [](void* p) { return get(p).lock_at(get(p).text_lock); };
        dialogs.bind_text = [](void* p, Lock* value) {
            get(p).gate.lock();
            return value;
        };
        dialogs.pop_text = [](void* p, Lock*) { get(p).gate.unlock(); };
        dialogs.clear_draw = [](void* p, Lock*) { get(p).screen.display.draw = false; };
        dialogs.set_draw = [](void* p, Lock*) { get(p).screen.display.draw = true; };
    }

    void bind_box() {
        dialogs.context = this;
        dialogs.prepare_box = [](void* p, Box* target, int32_t a, int32_t b, int32_t c) {
            auto& self = get(p);
            screens::build_empty_dialog(self.confirm.dialog, a, b, c, self.hooks);
            target->keep_draw = self.screen.display.draw;
            self.screen.display.draw = true;
        };
        dialogs.fill_box =
            [](void* p, Box* target, const char* text, int32_t kind, void (*)(int32_t)) {
                auto& self = get(p);
                auto& screen = self.screen;
                screens::ui_open_confirm_box(
                    self.confirm,
                    self.game,
                    text,
                    static_cast<uint32_t>(kind),
                    self.request.destination,
                    screen.display.menu,
                    self.hooks
                );
                // Only the shared fields belong to the smaller message window.
                // The two trailing surrender handles stay with the confirmation.
                const auto& dialog = self.confirm.dialog;
                target->window = dialog.help.window;
                target->enter = dialog.help.enter;
                target->escape = dialog.help.escape;
                target->count_when_open = dialog.count_when_open;
                target->place_when_open = dialog.place_when_open;
                target->brush = dialog.brush;
                target->hold = dialog.kept;
                target->dismiss_on_close = dialog.dismiss_on_close;
                target->answer = self.confirm.on_choice;
                target->owned = self.confirm.cursor_mark;
                screen.root.enter_key = self.hooks.text_of(p, dialog.help.enter);
                screen.root.escape_key = self.hooks.text_of(p, dialog.help.escape);
                screen.root.enabled = target->window.enabled;
            };
        dialogs.tear_down = [](void* p, void* object) {
            auto& self = get(p);
            auto& target = *static_cast<Box*>(object);
            auto& dialog = self.confirm.dialog;
            dialog.help.window = target.window;
            screens::close_dialog(dialog, self.screen.display.menu, self.hooks);
            target.window = dialog.help.window;
            target.enter = dialog.help.enter;
            target.escape = dialog.help.escape;
            target.brush = dialog.brush;
            target.answer = 0;
        };
    }
};

struct Dispatch {
    Screen& screen;
    const gui::DesktopRecords& desk;
    const screens::ScreenHooks* delivery{};

    static void answer(void* context, oa_ref32 destination, int32_t code) {
        auto& owner = static_cast<Dispatch*>(context)->screen;
        if (owner.choice)
            return;
        owner.choice = code;
        if (owner.session_) {
            const auto& request = owner.session_->request;
            if (request.answer)
                request.answer(request.context, destination, code);
        }
    }
};

Screen::Screen(Display& state) : display(state) {
}

Screen::~Screen() {
    close();
    words::translation_table_free(&words_);
}

void Screen::close() {
    if (!session_)
        return;
    frontend::ui_close_message_box(box, session_->game, session_->dialogs);
    session_.reset();
}

std::string
Screen::open(const AssetStore& store, const Request& request, int32_t width, int32_t height) {
    close();
    root = Widget{};
    box = {};
    choice = 0;
    if (std::ranges::find(omitted, request.message) != std::end(omitted))
        return {};
    const int kind = request.name == "ok"         ? 1
                     : request.name == "okcancel" ? 2
                     : request.name == "yesno"    ? 4
                                                  : 0;
    if (!kind)
        return "Unknown message box.";
    if (!words::load_translation_table(&words_, store, request.language.c_str()))
        return "The message catalogue could not be loaded.";
    const Display saved = display;
    session_ = std::make_unique<Session>(*this, store, request, profiles::ViewSize{width, height});
    try {
        frontend::ui_construct_message_box(
            box, request.message.c_str(), kind, nullptr, session_->dialogs
        );
    } catch (const std::runtime_error& problem) {
        session_.reset();
        display = saved;
        root = Widget{};
        box = {};
        return problem.what();
    }
    return {};
}

void Screen::notify(
    frontend::KingdomsMesgBox& target,
    const gui::DesktopRecords& desk,
    const gui::WindowNotify& notice
) {
    Dispatch event{*this, desk};
    gui::WidgetHooks hooks{};
    hooks.context = &event;
    hooks.store = desk.store;
    hooks.window_at = [](void* context, oa_ref32 source) {
        const auto& store = static_cast<Dispatch*>(context)->desk.store;
        return reinterpret_cast<KingdomsWindow*>(store.bytes(store.context, source));
    };
    hooks.message_result = Dispatch::answer;
    gui::message_box_on_notify(target.window, target.answer, &notice, hooks);
}

bool Screen::key(
    frontend::KingdomsMesgBox& target,
    const gui::DesktopRecords& desk,
    int32_t code,
    const screens::ScreenHooks& delivery
) {
    Dispatch event{*this, desk, &delivery};
    frontend::DialogHooks hooks{};
    hooks.context = &event;
    hooks.strings.context = desk.store.context;
    hooks.strings.bytes = desk.store.bytes;
    hooks.find_widget = [](void* context, void* parent, const char* name, const char* kind) {
        auto& window = static_cast<frontend::KingdomsMesgBox*>(parent)->window;
        const auto& sender = *static_cast<Dispatch*>(context)->delivery;
        return sender.find_child(sender.context, &window, name, kind);
    };
    hooks.press_child = [](void* context, KingdomsWindow* button) {
        screens::click_control(button, *static_cast<Dispatch*>(context)->delivery);
    };
    // The modal desktop has no parent to take a key.
    hooks.forward_key = [](void*,
                           frontend::KingdomsMesgBox*,
                           const frontend::messages::ControlClick*) -> uint8_t { return 0; };
    hooks.lookup = [](void* context, const char* name) {
        return words::translate(&static_cast<Dispatch*>(context)->screen.words_, name);
    };
    hooks.invoke_answer = Dispatch::answer;
    frontend::messages::ControlClick key{};
    key.source = static_cast<oa_ref32>(code);
    return frontend::ui_message_box_result(target, key, hooks) != 0;
}

} // namespace oa::kingdoms::ui::screens_dialogs
