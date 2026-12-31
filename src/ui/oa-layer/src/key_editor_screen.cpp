// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The key editor on the OA layer. open_key_editor pushes it, modal over a
// backdrop: centred at its size class's dialog on the menus, and beside the
// side column in a match, the game's menu shown first as Settings shows it.
// SAVE writes the player's own layout into the Keys folder and has the game
// reload its bindings. A question on the menus is a QuestionScreen.
// QuestionScreen::placement and NoticeScreen::placement are empty in a match,
// so a question, a notice or the name field there is a screen of this file,
// centred in the match dialog. What only the game knows comes through its
// KeyEditorHost (key_editor_screen.hpp).

#include "oa/ui/oa_layer/key_editor_screen.hpp"

#include "oa/data/input_actions/actions.hpp"
#include "oa/data/key_library/library.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/formats/oakeys/manifest.hpp"
#include "oa/formats/oamut/manifest.hpp"
#include "oa/platform/files.hpp"
#include "oa/ui/engine_settings/notice.hpp"
#include "oa/ui/engine_settings/prompt.hpp"
#include "oa/ui/key_bindings/chord.hpp"
#include "oa/ui/key_bindings/input.hpp"
#include "oa/ui/key_bindings/legacy.hpp"
#include "oa/ui/key_bindings/legacy_import.hpp"
#include "oa/ui/key_bindings/loader.hpp"
#include "oa/ui/key_editor/screen.hpp"
#include "oa/ui/kit/chrome.hpp"
#include "oa/ui/kit/components.hpp"
#include "oa/ui/kit/components_more.hpp"
#include "oa/ui/kit/controls.hpp"
#include "oa/ui/kit/looks.hpp"
#include "oa/ui/oa_layer/key_services.hpp"
#include "oa/ui/oa_layer/library_screen.hpp"

#include <SDL3/SDL.h>

#include <array>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <utility>
#include <vector>

namespace oa::ui::oa_layer {

namespace {

/// The preference that remembers the keyboard picture's shape.
constexpr std::string_view kKeyboardShapePreference = "open-annihilation.keys.keyboard";

namespace fs = std::filesystem;
namespace kit = oa::ui::kit;
namespace editor = oa::ui::key_editor;
namespace keys = oa::ui::key_bindings;
namespace settings = oa::ui::engine_settings;
namespace display = oa::ui::display_layout;
namespace pad = oa::ui::pad_controls;
namespace key_library = oa::data::key_library;
namespace oakeys = oa::formats::oakeys;
namespace actions = oa::data::input_actions;
using oa::app::ScreenInputKind;
using oa::platform::path_from_utf8;
using oa::platform::path_to_utf8;

/// The most bytes PASTE… reads from the clipboard.
constexpr std::size_t kClipboardCap = 256 * 1024;
/// One byte past the legacy reader's limit, so a longer file is reported.
constexpr std::size_t kLegacyReadCap = 64 * 1024 + 1;

/// True for Primary+Z, the editor's Undo: the command key on macOS, Ctrl elsewhere.
///
/// @param sdl_key the key code
/// @param modifiers the SDL modifier bits
/// @return true for that chord
bool undo_key(uint32_t sdl_key, uint16_t modifiers) noexcept {
    if (sdl_key != SDLK_Z || (modifiers & SDL_KMOD_SHIFT) != 0)
        return false;
#ifdef SDL_PLATFORM_MACOS
    return (modifiers & SDL_KMOD_GUI) != 0;
#else
    return (modifiers & SDL_KMOD_CTRL) != 0;
#endif
}

/// Packs one manifest as a key-layout package.
///
/// @param manifest the layout
/// @param[out] problem why it was not packed
/// @return the package, or nothing
std::optional<std::vector<uint8_t>>
pack_share(const oakeys::Manifest& manifest, std::string& problem) {
    const std::string yaml = oakeys::write_manifest(manifest);
    key_library::PackageFile held;
    held.name = std::string(oakeys::manifest_file);
    held.bytes.assign(yaml.begin(), yaml.end());
    const std::array<key_library::PackageFile, 1> files{std::move(held)};
    return key_library::package_bytes(files, &problem);
}

/// Reads at most `cap` bytes of a file.
///
/// @param path the file
/// @param cap the most bytes
/// @return the bytes; empty when the file cannot be opened
std::vector<uint8_t> read_capped(const fs::path& path, std::size_t cap) {
    std::ifstream in(path, std::ios::binary);
    std::vector<uint8_t> bytes;
    if (!in)
        return bytes;
    bytes.resize(cap);
    in.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(cap));
    const std::streamsize got = in.gcount();
    if (got <= 0)
        bytes.clear();
    else
        bytes.resize(static_cast<std::size_t>(got));
    return bytes;
}

/// A question centred in the match dialog. "prompt" is QuestionScreen's name.
constexpr std::string_view kMatchPrompt = "key-editor-prompt";
/// A notice centred in the match dialog. "notice" is NoticeScreen's name.
constexpr std::string_view kMatchNotice = "key-editor-notice";
/// Settings' name on the layer.
constexpr std::string_view kSettingsScreen = "settings";

/// The left pointer button, as the layer numbers it.
constexpr uint8_t kLeftButton = 1;

/// Returns where a box of a point size sits in the match dialog.
///
/// A phone's scale of 0 keeps the dialog's fitted rectangle and the box's
/// own point size, so the layer maps that rectangle onto the points. Any
/// other scale centres the box, drawn at the dialog's scale, in the dialog.
///
/// @param dialog where the match dialog shows
/// @param width the box's width, in points
/// @param height the box's height, in points
/// @return the box's place
LayerPlacement place_in_dialog(const MatchDialogPlace& dialog, int32_t width, int32_t height) {
    display::Rect shown = dialog.shown;
    if (dialog.scale_percent != 0) {
        const kit::Rect drawn =
            kit::to_canvas(kit::Rect{0, 0, width, height}, dialog.scale_percent);
        shown.x = dialog.shown.x + (dialog.shown.width - static_cast<int>(drawn.width)) / 2;
        shown.y = dialog.shown.y + (dialog.shown.height - static_cast<int>(drawn.height)) / 2;
        shown.width = static_cast<int>(drawn.width);
        shown.height = static_cast<int>(drawn.height);
    }
    return {shown, width, height, dialog.scale_percent};
}

/// Returns the match dialog's place at the Window size, or an empty one off
/// a match. Settings is placed the same way, so a notice or a question over
/// the match takes Settings' class.
///
/// @param placed_on what the screen is placed on
/// @return the dialog's place
MatchDialogPlace match_place(const LayerView& placed_on) {
    if (!placed_on.match || placed_on.match_layout == nullptr)
        return {};
    return OaLayer::match_dialog(
        *placed_on.match_layout,
        placed_on.interface_percent,
        placed_on.fit_safe_area,
        placed_on.window_size
    );
}

/// Tells whether a question or a notice is already up.
///
/// @param layer the layer
/// @return true while one shows
bool question_up(const OaLayer& layer) {
    return layer.find(kit::question_word) != nullptr || layer.find(kMatchPrompt) != nullptr ||
           layer.find(kit::notice_word) != nullptr || layer.find(kMatchNotice) != nullptr;
}

/// Returns the name a keep question uses for a layout.
///
/// @param model the editor
/// @param id the layout the player is choosing
/// @return its name, looked up for OA default
std::string target_layout_name(const editor::Editor& model, std::string_view id) {
    if (id.empty() || id == "oa-default")
        return editor::show(model.text(), editor::words::oa_default);
    for (const editor::LayoutSummary& layout : model.installed()) {
        if (layout.id == id && !layout.name.empty())
            return layout.name;
    }
    return std::string(id);
}

/// One button of a question, its caption looked up.
///
/// @param hooks the lookup
/// @param word the English caption
/// @param accent the accent face
/// @param id the automation id
/// @return the button
kit::QuestionButton question_button(
    const editor::TextHooks& hooks, std::string_view word, bool accent, std::string id
) {
    kit::QuestionButton button;
    button.caption = editor::show(hooks, word);
    button.accent = accent;
    button.id = std::move(id);
    return button;
}

/// The question that asks before another layout is chosen.
///
/// @param model the editor
/// @param id the layout the player is choosing
/// @return the question, named prompt
kit::Question keep_question(const editor::Editor& model, std::string_view id) {
    const editor::TextHooks& hooks = model.text();
    const std::string count = std::to_string(model.unsaved());
    const std::string layout = target_layout_name(model, id);
    const std::string_view pattern =
        model.unsaved() == 1 ? editor::words::keep_question_one : editor::words::keep_question;
    kit::Question question;
    question.title = editor::show(hooks, editor::words::keys);
    kit::Paragraph body;
    body.text = editor::fill(editor::show(hooks, pattern), {{"n", count}, {"layout", layout}});
    question.paragraphs.push_back(std::move(body));
    question.buttons.push_back(question_button(hooks, editor::words::keep_them, true, "keep-them"));
    question.buttons.push_back(
        question_button(hooks, editor::words::set_aside, false, "set-aside")
    );
    question.buttons.push_back(question_button(hooks, editor::words::cancel, false, "cancel"));
    question.primary_button = 0;
    question.cancel_button = 2;
    question.marked = 0;
    return question;
}

/// The notice that tells of a file that could not be read or written.
///
/// @param hooks the lookup
/// @param text what it says, already looked up
/// @return the notice, named notice
kit::Notice file_notice(const editor::TextHooks& hooks, std::string text) {
    kit::Notice notice;
    notice.title = editor::show(hooks, editor::words::keys);
    kit::Paragraph body;
    body.text = std::move(text);
    notice.paragraphs.push_back(std::move(body));
    notice.ok_caption = editor::show(hooks, editor::words::ok);
    return notice;
}

/// The parts of a question a pointer moves.
///
/// @param question the question
/// @return the hover, the press, the mark and a finger's shift
auto question_look(const kit::Question& question) noexcept {
    return std::make_tuple(
        question.hovered,
        question.pressed,
        question.marked,
        question.focus_shown,
        question.finger_shift_x,
        question.finger_shift_y
    );
}

/// The parts of a notice a pointer moves.
///
/// @param notice the notice
/// @return the hover, the press, the mark and a finger's shift
auto notice_look(const kit::Notice& notice) noexcept {
    return std::make_tuple(
        notice.hovered,
        notice.pressed,
        notice.marked,
        notice.focus_shown,
        notice.finger_shift_x,
        notice.finger_shift_y
    );
}

/// Counts a look an input moved, so a hover is drawn.
///
/// @param answer what the screen answered
/// @param moved the input moved the look
/// @param[in,out] revision the screen's revision
/// @return the answer; redraw in place of none when the look moved
LayerAnswer note_look(LayerAnswer answer, bool moved, uint64_t& revision) noexcept {
    if (!moved)
        return answer;
    ++revision;
    return answer == LayerAnswer::none ? LayerAnswer::redraw : answer;
}

/// A question centred in the match dialog. QuestionScreen draws nothing there.
class MatchPrompt final : public LayerScreen {
  public:

    /// What an answer does. True closes the question.
    using Answer = std::function<bool(int32_t button)>;

    /// Makes the question.
    ///
    /// @param layer the layer
    /// @param asked the question
    /// @param answer what a button does
    /// @param close_when tells, once a frame, whether the question must close
    MatchPrompt(
        OaLayer& layer, kit::Question asked, Answer answer, std::function<bool()> close_when
    )
        : layer_(layer), question_(std::move(asked)), answer_(std::move(answer)),
          close_when_(std::move(close_when)) {
        question_.focus_shown = true;
    }

    /// Returns "key-editor-prompt".
    ///
    /// @return the name
    [[nodiscard]] std::string_view name() const override { return kMatchPrompt; }

    /// @return true to use the layer's button sounds
    [[nodiscard]] bool button_sounds() const override { return true; }

    /// Returns where the question shows: centred in the match dialog, as tall
    /// as its text at the dialog's class. Empty off a match.
    ///
    /// @param placed_on what the screen is placed on
    /// @return its place
    [[nodiscard]] LayerPlacement placement(const LayerView& placed_on) const override {
        const MatchDialogPlace dialog = match_place(placed_on);
        if (!placed_on.match || placed_on.match_layout == nullptr)
            return {};
        // The match dialog's class, not the question's, so the first place is
        // right before lay_out has stored the class.
        const kit::Fonts* fonts = layer_.screen_fonts(dialog.size_class);
        if (fonts == nullptr)
            return {};
        kit::Question sized = question_;
        sized.size_class = dialog.size_class;
        const kit::PlacedQuestion placed = kit::place_question(sized, fonts);
        return place_in_dialog(dialog, placed.width, placed.height);
    }

    /// Tells that the question takes every input.
    ///
    /// @return true
    [[nodiscard]] bool modal() const override { return true; }

    /// Tells that what lies under the question darkens.
    ///
    /// @return true
    [[nodiscard]] bool backdrop() const override { return true; }

    /// Lays the question out at the match dialog's class.
    ///
    /// @param placed_on what the screen is placed on
    void lay_out(const LayerView& placed_on) override {
        const MatchDialogPlace dialog = match_place(placed_on);
        if (!placed_on.match || question_.size_class == dialog.size_class)
            return;
        question_.size_class = dialog.size_class;
        ++revision_;
    }

    /// Returns the fonts of the question's class, the ones it is drawn in.
    ///
    /// @return the fonts
    [[nodiscard]] const kit::Fonts* drawing_fonts() const override {
        return layer_.screen_fonts(question_.size_class);
    }

    /// Draws the question.
    ///
    /// @param canvas where it draws
    void draw(const kit::Canvas& canvas) const override {
        if (!kit::can_draw(canvas) || canvas.fonts == nullptr)
            return;
        settings::draw_prompt(canvas, question_);
    }

    /// Takes a pointer.
    ///
    /// @param kind pointer_move, pointer_down or pointer_up
    /// @param button the pointer's button
    /// @param at the pointer, in the question's points
    /// @param finger_reach a finger's reach; 0 for a mouse
    /// @return what the question did
    LayerAnswer
    pointer(ScreenInputKind kind, uint8_t button, kit::Point at, int32_t finger_reach) override {
        const auto before = question_look(question_);
        const kit::Fonts* fonts = layer_.screen_fonts(question_.size_class);
        const int32_t tall = settings::prompt_height(question_, fonts);
        kit::QuestionAnswer outcome{};
        switch (kind) {
        case ScreenInputKind::pointer_move:
            outcome = kit::question_pointer_move(question_, at, tall, fonts);
            break;
        case ScreenInputKind::pointer_down:
            if (button == kLeftButton)
                outcome = finger_reach > 0
                              ? kit::question_finger_down(question_, at, tall, finger_reach, fonts)
                              : kit::question_pointer_down(question_, at, tall, fonts);
            break;
        case ScreenInputKind::pointer_up:
            if (button == kLeftButton)
                outcome = kit::question_pointer_up(question_, at, tall, fonts);
            break;
        default:
            break;
        }
        return note_look(take_answer(outcome), question_look(question_) != before, revision_);
    }

    /// Takes a key.
    ///
    /// @param pressed the key
    /// @return what the question did
    LayerAnswer key(kit::Key pressed, uint32_t /*sdl_key*/) override {
        const auto before = question_look(question_);
        const LayerAnswer answer = take_answer(kit::question_model_key(question_, pressed));
        return note_look(answer, question_look(question_) != before, revision_);
    }

    /// Back cancels. Menu and the shoulders still send Enter and Tab.
    ///
    /// @param action the gamepad action
    /// @return what the answer did, or pass for other actions
    LayerAnswer pad_action(pad::Action action) override {
        if (action != pad::Action::back)
            return LayerAnswer::pass;
        return take_answer(kit::question_key(question_, kit::Key::escape));
    }

    /// A question does not scroll.
    ///
    /// @return none
    LayerAnswer wheel(kit::Point /*at*/, float /*notches*/) override { return LayerAnswer::none; }

    /// Returns the question's controls.
    ///
    /// @return the display list
    [[nodiscard]] kit::DisplayList display_list() const override {
        return kit::question_list(question_, layer_.screen_fonts(question_.size_class));
    }

    /// Returns the question's hover, press and mark.
    ///
    /// @return the interaction
    [[nodiscard]] kit::Interaction interaction() const override {
        kit::Interaction shown{};
        shown.hovered = question_.hovered;
        shown.pressed = question_.pressed;
        shown.focused = question_.marked;
        shown.focus_shown = question_.focus_shown;
        shown.pointer_hid_ring = question_.pointer_hid_ring;
        shown.finger_shift = {question_.finger_shift_x, question_.finger_shift_y};
        return shown;
    }

    /// Closes when the editor is gone.
    ///
    /// @return close when it must; otherwise none
    LayerAnswer tick() override {
        return close_when_ && close_when_() ? LayerAnswer::close : LayerAnswer::none;
    }

    /// Returns the question's revision.
    ///
    /// @return the revision
    [[nodiscard]] uint64_t revision() const override { return revision_; }

    /// Has nothing of its own to close.
    void close(bool /*by_key*/) override {}

  private:

    /// Hands an answer to the host.
    ///
    /// @param outcome what the question did
    /// @return what the screen does
    LayerAnswer take_answer(kit::QuestionAnswer outcome) {
        switch (outcome.action) {
        case kit::QuestionAction::answered: {
            ++revision_;
            const bool last = !answer_ || answer_(outcome.button);
            return last ? LayerAnswer::close : LayerAnswer::redraw;
        }
        case kit::QuestionAction::redraw:
            ++revision_;
            return LayerAnswer::redraw;
        case kit::QuestionAction::none:
            break;
        }
        return LayerAnswer::none;
    }

    OaLayer& layer_;                   ///< the layer
    kit::Question question_;           ///< the question
    Answer answer_;                    ///< what a button does
    std::function<bool()> close_when_; ///< whether the question must close
    uint64_t revision_{};              ///< counts the changes to its look
};

/// A notice centred in the match dialog. NoticeScreen draws nothing there.
class MatchNotice final : public LayerScreen {
  public:

    /// Makes the notice.
    ///
    /// @param layer the layer
    /// @param told the notice
    /// @param close_when tells, once a frame, whether the notice must close
    MatchNotice(OaLayer& layer, kit::Notice told, std::function<bool()> close_when)
        : layer_(layer), notice_(std::move(told)), close_when_(std::move(close_when)) {
        if (!notice_.open_caption.empty())
            notice_.marked = kit::notice_open;
        notice_.focus_shown = layer_.always_show_focus();
    }

    /// Returns "key-editor-notice".
    ///
    /// @return the name
    [[nodiscard]] std::string_view name() const override { return kMatchNotice; }

    /// @return true to use the layer's button sounds
    [[nodiscard]] bool button_sounds() const override { return true; }

    /// Returns where the notice shows: centred in the match dialog. Empty off a match.
    ///
    /// @param placed_on what the screen is placed on
    /// @return its place
    [[nodiscard]] LayerPlacement placement(const LayerView& placed_on) const override {
        const MatchDialogPlace dialog = match_place(placed_on);
        if (!placed_on.match || placed_on.match_layout == nullptr)
            return {};
        const kit::Fonts* fonts = layer_.screen_fonts(dialog.size_class);
        if (fonts == nullptr)
            return {};
        kit::Notice sized = notice_;
        sized.size_class = dialog.size_class;
        const int32_t height = settings::notice_height(sized, fonts);
        const int32_t width = kit::metrics_of(dialog.size_class).notice_width;
        return place_in_dialog(dialog, width, height);
    }

    /// Tells that the notice takes every input.
    ///
    /// @return true
    [[nodiscard]] bool modal() const override { return true; }

    /// Tells that what lies under the notice darkens.
    ///
    /// @return true
    [[nodiscard]] bool backdrop() const override { return true; }

    /// Lays the notice out at the match dialog's class.
    ///
    /// @param placed_on what the screen is placed on
    void lay_out(const LayerView& placed_on) override {
        const MatchDialogPlace dialog = match_place(placed_on);
        if (!placed_on.match || notice_.size_class == dialog.size_class)
            return;
        notice_.size_class = dialog.size_class;
        ++revision_;
    }

    /// Returns the fonts of the notice's class, the ones it is drawn in.
    ///
    /// @return the fonts
    [[nodiscard]] const kit::Fonts* drawing_fonts() const override {
        return layer_.screen_fonts(notice_.size_class);
    }

    /// Draws the notice.
    ///
    /// @param canvas where it draws
    void draw(const kit::Canvas& canvas) const override {
        if (!kit::can_draw(canvas) || canvas.fonts == nullptr)
            return;
        settings::draw_notice(canvas, notice_);
    }

    /// Takes a pointer.
    ///
    /// @param kind pointer_move, pointer_down or pointer_up
    /// @param button the pointer's button
    /// @param at the pointer, in the notice's points
    /// @param finger_reach a finger's reach; 0 for a mouse
    /// @return what the notice did
    LayerAnswer
    pointer(ScreenInputKind kind, uint8_t button, kit::Point at, int32_t finger_reach) override {
        const auto before = notice_look(notice_);
        const int32_t tall =
            settings::notice_height(notice_, layer_.screen_fonts(notice_.size_class));
        kit::NoticeAction action = kit::NoticeAction::none;
        switch (kind) {
        case ScreenInputKind::pointer_move:
            action = kit::notice_pointer_move(notice_, at, tall);
            break;
        case ScreenInputKind::pointer_down:
            if (button == kLeftButton)
                action = finger_reach > 0 ? kit::notice_finger_down(notice_, at, tall, finger_reach)
                                          : kit::notice_pointer_down(notice_, at, tall);
            break;
        case ScreenInputKind::pointer_up:
            if (button == kLeftButton)
                action = kit::notice_pointer_up(notice_, at, tall);
            break;
        default:
            break;
        }
        return note_look(take_action(action), notice_look(notice_) != before, revision_);
    }

    /// Takes a key.
    ///
    /// @param pressed the key
    /// @return what the notice did
    LayerAnswer key(kit::Key pressed, uint32_t /*sdl_key*/) override {
        const auto before = notice_look(notice_);
        const LayerAnswer answer = take_action(kit::notice_model_key(notice_, pressed));
        return note_look(answer, notice_look(notice_) != before, revision_);
    }

    /// Lets the controller's keys through, as a question does.
    ///
    /// @return pass
    LayerAnswer pad_action(pad::Action /*action*/) override { return LayerAnswer::pass; }

    /// A notice does not scroll.
    ///
    /// @return none
    LayerAnswer wheel(kit::Point /*at*/, float /*notches*/) override { return LayerAnswer::none; }

    /// Returns the notice's controls.
    ///
    /// @return the display list
    [[nodiscard]] kit::DisplayList display_list() const override {
        return kit::notice_list(
            notice_, layer_.screen_fonts(notice_.size_class), oa::data::languages::interface_text
        );
    }

    /// Returns the notice's hover, press and mark.
    ///
    /// @return the interaction
    [[nodiscard]] kit::Interaction interaction() const override {
        kit::Interaction shown{};
        shown.hovered = notice_.hovered;
        shown.pressed = notice_.pressed;
        shown.focused = notice_.marked;
        shown.focus_shown = notice_.focus_shown;
        shown.pointer_hid_ring = notice_.pointer_hid_ring;
        shown.finger_shift = {notice_.finger_shift_x, notice_.finger_shift_y};
        return shown;
    }

    /// Closes when the editor is gone.
    ///
    /// @return close when it must; otherwise none
    LayerAnswer tick() override {
        return close_when_ && close_when_() ? LayerAnswer::close : LayerAnswer::none;
    }

    /// Returns the notice's revision.
    ///
    /// @return the revision
    [[nodiscard]] uint64_t revision() const override { return revision_; }

    /// Has nothing of its own to close.
    void close(bool /*by_key*/) override {}

  private:

    /// Closes on OK. The notice has no folder to open.
    ///
    /// @param action what the notice did
    /// @return what the screen does
    LayerAnswer take_action(kit::NoticeAction action) {
        switch (action) {
        case kit::NoticeAction::closed:
            ++revision_;
            return LayerAnswer::close;
        case kit::NoticeAction::redraw:
        case kit::NoticeAction::open_folder:
            ++revision_;
            return LayerAnswer::redraw;
        case kit::NoticeAction::none:
            break;
        }
        return LayerAnswer::none;
    }

    OaLayer& layer_;                   ///< the layer
    kit::Notice notice_;               ///< the notice
    std::function<bool()> close_when_; ///< whether the notice must close
    uint64_t revision_{};              ///< counts the changes to its look
};

/// Tells whether the editor's screen is still on the layer.
///
/// @param layer the layer
/// @return true when it has gone
bool editor_gone(const OaLayer& layer) {
    return layer.find(editor::screen_name) == nullptr;
}

/// One key as the capture reads it. The time is this process's clock, and
/// never 0, so a held Escape can tell that its timer has started.
///
/// @param sdl_key the key code
/// @param modifiers the SDL modifier bits
/// @param down the key went down
/// @param repeat the platform repeated a key that is still held
/// @param scancode the key's position
/// @return the input event
keys::InputEvent
capture_key_event(uint32_t sdl_key, uint16_t modifiers, bool down, bool repeat, uint16_t scancode) {
    keys::InputEvent input;
    input.kind = keys::InputKind::key;
    input.down = down;
    input.repeat = repeat;
    input.key_code = sdl_key;
    input.scancode = scancode;
    input.modifiers = key_modifiers(modifiers);
    const uint64_t now = SDL_GetTicks();
    input.time_ms = now == 0 ? uint64_t{1} : now;
    return input;
}

/// The position number of a key code, or 0 when it is past the map.
///
/// @param sdl_key the key code
/// @return the position
uint16_t capture_scancode(uint32_t sdl_key) {
    const SDL_Scancode scan = SDL_GetScancodeFromKey(static_cast<SDL_Keycode>(sdl_key), nullptr);
    const auto value = static_cast<uint32_t>(scan);
    if (value == 0 || value >= keys::scancode_limit)
        return 0;
    return static_cast<uint16_t>(value);
}

/// True while the game shows its match's screen.
///
/// @param game the game
/// @return true on the match's screen, played or paused
bool on_match(const oa::app::GameSurface& game) {
    return game.place != nullptr && game.place(game.context) == oa::app::GamePlace::match;
}

/// True while a match is on screen that has not ended.
///
/// @param game the game
/// @return true while the editor opened over a match may stay
bool match_playable(const oa::app::GameSurface& game) {
    if (!on_match(game))
        return false;
    if (game.match_loaded == nullptr || !game.match_loaded(game.context))
        return false;
    return game.match_finished == nullptr || !game.match_finished(game.context);
}

/// The screen of the game a question or a notice shows over.
///
/// @param game the game
/// @return the screen shown now
GameScreen shown_screen(const oa::app::GameSurface& game) {
    return game.screen != nullptr ? GameScreen(game.screen(game.context)) : GameScreen{};
}

/// The player's Keys folder.
///
/// @param host the host
/// @return the folder; empty when the host names none
fs::path keys_folder_of(const KeyEditorHost& host) {
    return host.keys_folder != nullptr ? host.keys_folder(host.context) : fs::path{};
}

/// Writes lines on the game's keys log.
///
/// @param host the host
/// @param lines the lines
void log_lines(const KeyEditorHost& host, const std::vector<std::string>& lines) {
    if (host.log == nullptr)
        return;
    for (const std::string& line : lines)
        host.log(host.context, line);
}

/// Turns a manifest into a layout, logging each problem.
///
/// @param host the host
/// @param manifest the manifest
/// @param[out] layout the layout, when it can be used
/// @return true when the layout can be used
bool use_layout(const KeyEditorHost& host, const oakeys::Manifest& manifest, keys::Layout& layout) {
    std::vector<std::string> lines;
    const bool usable = keys::usable_layout(manifest, layout, lines);
    log_lines(host, lines);
    return usable;
}

/// Writes one installed layout's manifest into Keys/<id>/oakeys.yaml.
///
/// @param keys_folder the Keys folder
/// @param manifest the layout
/// @param[out] problem why it was not written
/// @return true when the file was written
bool write_installed_layout(
    const fs::path& keys_folder, const oakeys::Manifest& manifest, std::string& problem
) {
    if (!keys::safe_layout_id(manifest.id)) {
        problem = "the layout's id is refused";
        return false;
    }
    const fs::path folder = keys_folder / manifest.id;
    std::error_code mkdir_error;
    fs::create_directories(folder, mkdir_error);
    if (mkdir_error) {
        problem = "the layout's folder was not made";
        return false;
    }
    const std::string text = oakeys::write_manifest(manifest);
    const fs::path file = folder / std::string(oakeys::manifest_file);
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    if (!out) {
        problem = "the layout was not written";
        return false;
    }
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
    if (!out) {
        problem = "the layout was not written";
        return false;
    }
    return true;
}

/// One installed layout the editor can show, from its manifest.
///
/// @param host the host
/// @param manifest the manifest
/// @param[out] summary the summary, when the layout can be used
/// @return false when the layout's chords do not parse
bool summary_from_manifest(
    const KeyEditorHost& host, const oakeys::Manifest& manifest, editor::LayoutSummary& summary
) {
    keys::Layout layout;
    if (!use_layout(host, manifest, layout))
        return false;
    summary.id = manifest.id;
    summary.name = manifest.name;
    summary.author = manifest.author.name;
    summary.version = oa::formats::oamut::version_text(manifest.version);
    summary.description = manifest.description;
    summary.helpers = manifest.helpers;
    summary.layout = std::move(layout);
    return true;
}

/// Fills the editor from the layout in use, the game's own keys, the
/// player's own changes and the installed layouts. The own helpers are the
/// own layout's, not the merged ones.
///
/// @param host the host
/// @param resolver the game's resolver, its bindings current
/// @param[out] inputs the editor's inputs
/// @return why the player's changes of the game's own table could not be read
std::optional<std::string> fill_inputs(
    const KeyEditorHost& host, const keys::KeyResolver& resolver, editor::EditorInputs& inputs
) {
    inputs.base = resolver.base();
    inputs.keyboard = resolver.dispatcher().keyboard();
    inputs.platform = screen_platform(resolver.platform(), host.layer->screen_fonts());
    inputs.hacks_on = resolver.hacks_on();
    inputs.scheme = resolver.scheme();
    if (host.engine.settings_taken_live != nullptr) {
        if (const settings::EngineSettings* live =
                host.engine.settings_taken_live(host.engine.context)) {
            inputs.number_keys_select_groups = live->switch_alt;
            inputs.hold_to_confirm_setting = live->hold_to_confirm;
        }
    }
    inputs.developer_mode = host.developer_mode != nullptr && host.developer_mode(host.context);
    if (host.game.own_keys != nullptr) {
        oa::app::GameKeys own_keys;
        host.game.own_keys(host.game.context, own_keys);
        inputs.game = std::move(own_keys.table);
        inputs.mod = std::move(own_keys.menus);
    }
    std::optional<std::string> problem;
    if (host.own_table != nullptr)
        problem = host.own_table(host.context, inputs.table);
    inputs.action_use = host.game.action_use;
    inputs.action_context = host.game.context;
    if (host.mod_name != nullptr) {
        std::string name = host.mod_name(host.context);
        if (!name.empty())
            inputs.mod_name = std::move(name);
    }
    inputs.text.shown = [](void*, std::string_view english) {
        return std::string(oa::data::languages::interface_text(english));
    };
    inputs.text.actions = host.action_words;

    const bool one_run = host.one_run != nullptr && host.one_run(host.context);
    const fs::path keys_folder = keys_folder_of(host);
    const key_library::Listing listing = key_library::list_installed(keys_folder);
    if (!one_run) {
        // The player's own changes sit in a folder named for the layout they change.
        const key_library::Installed* own = key_library::find_own(listing, resolver.layout_id());
        keys::Layout own_layout;
        if (own != nullptr && use_layout(host, own->manifest, own_layout)) {
            inputs.own = std::move(own_layout);
            inputs.helpers = own->manifest.helpers;
        }
    }

    // A new layout's id keeps off every folder already in Keys, one whose
    // manifest does not read among them.
    std::error_code walk_error;
    for (fs::directory_iterator entry(keys_folder, walk_error), end; !walk_error && entry != end;
         entry.increment(walk_error))
        inputs.taken_ids.push_back(path_to_utf8(entry->path().filename()));
    const keys::Layout* chosen = resolver.chosen();
    bool chosen_listed = false;
    for (const key_library::Installed& installed : listing.layouts) {
        if (installed.origin == key_library::Origin::own ||
            installed.manifest.id.starts_with("own-"))
            continue;
        editor::LayoutSummary summary;
        if (!summary_from_manifest(host, installed.manifest, summary))
            continue;
        if (chosen != nullptr && summary.id == chosen->id) {
            inputs.chosen = summary;
            inputs.has_chosen = true;
            chosen_listed = true;
        }
        inputs.installed.push_back(std::move(summary));
    }
    if (chosen != nullptr && !chosen_listed) {
        editor::LayoutSummary summary;
        summary.id = chosen->id;
        summary.name = chosen->id.empty() ? std::string(keys::builtin_layout_id) : chosen->id;
        summary.layout = *chosen;
        inputs.chosen = summary;
        inputs.has_chosen = true;
        inputs.installed.push_back(std::move(summary));
    }
    return problem;
}

/// Writes the layouts a save made and the player's own changes.
///
/// @param host the host
/// @param base_id the layout the changes are of
/// @param saved what the editor's result names
/// @param[out] error why they were not written
/// @return true when every file was written
bool write_layouts(
    const KeyEditorHost& host,
    const std::string& base_id,
    const editor::SaveResult& saved,
    std::string& error
) {
    const fs::path keys_folder = keys_folder_of(host);
    std::error_code mkdir_error;
    fs::create_directories(keys_folder, mkdir_error);
    if (mkdir_error) {
        error = "the Keys folder was not made";
        return false;
    }
    for (const oakeys::Manifest& made : saved.layouts) {
        if (!write_installed_layout(keys_folder, made, error))
            return false;
    }
    return key_library::write_own(keys_folder, base_id, saved.manifest, error);
}

/// Puts the game's own key file back as it was before a save.
///
/// @param file the file
/// @param before its bytes; nothing when there was no file
/// @return true when it is as it was
bool put_back(const fs::path& file, const std::optional<std::string>& before) {
    if (!before) {
        std::error_code error;
        return fs::remove(file, error);
    }
    const std::span bytes(reinterpret_cast<const uint8_t*>(before->data()), before->size());
    return oa::platform::replace_file(file, bytes, nullptr);
}

/// Writes the editor's save: the changed keys of the game's own table, each
/// layout it made, then the player's own changes, the layout preference, and
/// the number keys' job when it changed.
/// The game reads its layouts again last, so a key just taken off stops
/// firing. A write that fails leaves the bindings as they were, and the game's
/// own table too.
///
/// @param host the host
/// @param saved what the editor's result names
/// @param[out] error why it was not written; empty on success
/// @return true when the files were written and the bindings reloaded
bool write_save(const KeyEditorHost& host, const editor::SaveResult& saved, std::string& error) {
    const std::string base_id =
        saved.layout_id.empty() ? std::string(keys::builtin_layout_id) : saved.layout_id;
    if (!keys::safe_layout_id(base_id)) {
        error = "the layout's id is refused";
        return false;
    }
    for (const oakeys::Manifest& made : saved.layouts) {
        if (!keys::safe_layout_id(made.id)) {
            error = "the layout's id is refused";
            return false;
        }
    }

    const bool table = !saved.table.empty() && host.write_table != nullptr;
    const fs::path table_file =
        table && host.table_file != nullptr ? host.table_file(host.context) : fs::path{};
    std::optional<std::string> table_before;
    if (table) {
        if (std::ifstream input(table_file, std::ios::binary); input)
            table_before.emplace(
                std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()
            );
        if (std::optional<std::string> problem = host.write_table(host.context, saved.table)) {
            error = std::move(*problem);
            return false;
        }
    }

    if (!write_layouts(host, base_id, saved, error)) {
        if (!table_file.empty() && put_back(table_file, table_before) && host.log != nullptr)
            host.log(host.context, "the game's own keys are as they were");
        return false;
    }

    bool preference_changed = false;
    if (host.engine.preferences != nullptr) {
        if (std::map<std::string, std::string>* values =
                host.engine.preferences(host.engine.context)) {
            std::string& stored = (*values)[std::string(keys::layout_preference)];
            if (stored != base_id) {
                stored = base_id;
                preference_changed = true;
            }
        }
    }
    if (host.save_preferences != nullptr)
        host.save_preferences(host.context, preference_changed);

    bool number_keys = saved.number_keys;
    if (host.engine.settings_taken_live != nullptr) {
        if (const settings::EngineSettings* live =
                host.engine.settings_taken_live(host.engine.context))
            number_keys = live->switch_alt;
    }
    if (saved.number_keys != number_keys && host.set_number_keys != nullptr) {
        const std::optional<std::string> problem =
            host.set_number_keys(host.context, saved.number_keys);
        if (problem) {
            if (host.reload_keys != nullptr)
                host.reload_keys(host.context);
            error = *problem;
            return false;
        }
    }
    if (host.reload_keys != nullptr)
        host.reload_keys(host.context);
    if (host.keys_saved != nullptr)
        host.keys_saved(host.context);
    error.clear();
    return true;
}

/// The key editor as a screen of the OA layer.
class KeyEditorScreen final : public LayerScreen {
  public:

    /// Makes the editor from the inputs fill_inputs filled, on the list the
    /// caller names.
    ///
    /// @param host what the game does for the editor; its layer is not null
    /// @param inputs the layouts, the mod and the settings
    /// @param over_settings Settings is under the editor
    /// @param filter the filter the list opens on, when the caller names one
    /// @param select the action the list opens on, or empty
    /// @param in_match the editor was opened over a match
    KeyEditorScreen(
        const KeyEditorHost& host,
        editor::EditorInputs inputs,
        bool over_settings,
        std::optional<editor::Filter> filter,
        std::string select,
        bool in_match
    )
        : host_(host), editor_(std::move(inputs)), over_settings_(over_settings) {
        state_.in_match = in_match;
        if (!host_.category.empty())
            state_.category = host_.category;
        if (filter)
            state_.filter = *filter;
        else if (
            host_.category.empty() &&
            (editor_.draft_clashes() != 0 || !editor_.draft_takes().empty())
        )
            state_.filter = editor::Filter::clashes;
        if (state_.filter != editor::Filter::all)
            state_.category = "all";
        if (!select.empty())
            state_.selected = std::move(select);
        else if (state_.filter == editor::Filter::clashes && state_.selected.empty()) {
            const std::vector<editor::Row> clashing = editor_.rows({}, editor::Filter::clashes, "");
            if (!clashing.empty())
                state_.selected = clashing.front().id;
        }
        apply_keyboard_shape();
    }

    /// Shows a notice over the editor, which stays open.
    ///
    /// @param text what it says, already looked up
    void tell(std::string text) {
        if (question_up(layer()))
            return;
        OaLayer* on = &layer();
        auto close_when = [on]() { return editor_gone(*on); };
        kit::Notice notice = file_notice(editor_.text(), std::move(text));
        if (state_.in_match) {
            layer().push(
                std::make_unique<MatchNotice>(layer(), std::move(notice), std::move(close_when))
            );
            return;
        }
        NoticeScreen::Host host;
        host.tick = std::move(close_when);
        auto screen = std::make_unique<NoticeScreen>(
            layer(), shown_screen(host_.game), std::move(notice), std::move(host)
        );
        screen->show_on_any_menu();
        layer().push(std::move(screen));
    }

    /// Returns "key-editor".
    ///
    /// @return the name
    [[nodiscard]] std::string_view name() const override { return editor::screen_name; }

    /// @return true to use the layer's button sounds
    [[nodiscard]] bool button_sounds() const override { return true; }

    /// Returns where the editor shows. On the menus it is centred at the
    /// view's class. In a match it takes the match dialog's rectangle, class
    /// and scale, beside the side column.
    ///
    /// @param placed_on what the screen is placed on
    /// @return its place; empty off the screen it was opened on
    [[nodiscard]] LayerPlacement placement(const LayerView& placed_on) const override {
        if (state_.in_match) {
            if (!placed_on.match || placed_on.match_layout == nullptr)
                return {};
            const MatchDialogPlace place = OaLayer::match_dialog(
                *placed_on.match_layout, placed_on.interface_percent, placed_on.fit_safe_area
            );
            const kit::Metrics& sized = kit::metrics_of(place.size_class);
            return {place.shown, sized.dialog_width, sized.dialog_height, place.scale_percent};
        }
        if (placed_on.match)
            return {};
        const kit::Point size = editor::window_size(placed_on.frame);
        return centred_placement(placed_on, size.x, size.y);
    }

    /// Tells that the editor takes every input.
    ///
    /// @return true
    [[nodiscard]] bool modal() const override { return true; }

    /// Tells that what lies under the editor darkens.
    ///
    /// @return true
    [[nodiscard]] bool backdrop() const override { return true; }

    /// Lays the editor out for the view. In a match the frame is the match
    /// dialog's class and point size, not the window's class.
    ///
    /// @param placed_on what the screen is placed on
    void lay_out(const LayerView& placed_on) override {
        const kit::Frame next = frame_for(placed_on);
        const bool extra =
            host_.extra_mouse_buttons != nullptr && host_.extra_mouse_buttons(host_.context);
        if (laid_ && next.area.width == frame_.area.width &&
            next.area.height == frame_.area.height && next.size_class == frame_.size_class &&
            next.scale_percent == frame_.scale_percent &&
            next.reduced_motion == frame_.reduced_motion && extra == state_.extra_buttons)
            return;
        frame_ = next;
        state_.extra_buttons = extra;
        laid_ = true;
        relayout();
    }

    /// Draws the editor.
    ///
    /// @param canvas where it draws
    void draw(const kit::Canvas& canvas) const override {
        editor::draw_editor(canvas, list_, editor::window_size(frame_));
    }

    /// Takes a pointer.
    ///
    /// @param kind pointer_move, pointer_down or pointer_up
    /// @param button the pointer's button
    /// @param at the pointer, in the editor's points
    /// @param finger_reach a finger's reach; 0 for a mouse
    /// @return what the editor did
    LayerAnswer
    pointer(ScreenInputKind kind, uint8_t button, kit::Point at, int32_t finger_reach) override {
        return pointer_with_clicks(kind, button, at, finger_reach, 1);
    }

    using LayerScreen::pointer_with_clicks;

    /// Takes a pointer, and tells a double click from two presses.
    ///
    /// @param kind pointer_move, pointer_down or pointer_up
    /// @param button the pointer's button
    /// @param at the pointer, in the editor's points
    /// @param finger_reach a finger's reach; 0 for a mouse
    /// @param clicks how many presses landed as one; 1 for a single click
    /// @return what the editor did
    LayerAnswer pointer_with_clicks(
        ScreenInputKind kind, uint8_t button, kit::Point at, int32_t finger_reach, uint8_t clicks
    ) override {
        editor::PointerKind moved = editor::PointerKind::move;
        if (kind == ScreenInputKind::pointer_down)
            moved = editor::PointerKind::down;
        else if (kind == ScreenInputKind::pointer_up)
            moved = editor::PointerKind::up;
        else if (kind != ScreenInputKind::pointer_move)
            return LayerAnswer::none;
        return take(
            editor::editor_pointer(editor_, state_, list_, moved, button, at, finger_reach, clicks)
        );
    }

    /// Takes a key, as the kit names it. Escape's fixed job is the editor's.
    ///
    /// @param pressed the key
    /// @return what the editor did
    LayerAnswer key(kit::Key pressed, uint32_t /*sdl_key*/) override {
        return take(editor::editor_key(editor_, state_, list_, pressed));
    }

    /// While a capture or Find by key is listening, every key is the
    /// chord's, including Escape. Once the chord is finished the prompt is an
    /// ordinary dialog.
    ///
    /// @param sdl_key the key code
    /// @param modifiers the SDL modifier bits
    /// @return what the editor did; pass when the key is ordinary text
    LayerAnswer shortcut(uint32_t sdl_key, uint16_t modifiers) override {
        const bool listening = (state_.prompt == editor::Prompt::capture &&
                                state_.capture.state == editor::CaptureState::waiting) ||
                               (state_.prompt == editor::Prompt::find && !state_.finding.chord);
        if (listening) {
            const keys::InputEvent event =
                capture_key_event(sdl_key, modifiers, true, false, capture_scancode(sdl_key));
            return take(editor::editor_capture_input(editor_, state_, event));
        }
        if (state_.prompt != editor::Prompt::none)
            return LayerAnswer::pass;
        const auto action = layer().section_action();
        if (action != pad::Action::none)
            return pad_action(action);
        // Primary+V on the list reads the clipboard, and Primary+Z takes the
        // last change back. A focused search keeps the layer's own keys.
        if (layer_paste(sdl_key, modifiers)) {
            if (editor::focused_field(state_, list_))
                return LayerAnswer::pass;
            return take({editor::EditorAction::read_clipboard, {}, true});
        }
        if (undo_key(sdl_key, modifiers) && !editor::focused_field(state_, list_))
            return take(
                editor::editor_command(editor_, state_, list_, editor::EditorCommand::undo)
            );
        return LayerAnswer::pass;
    }

    /// Y finds, B goes back, Menu saves, X adds a key, and the shoulders change views.
    ///
    /// @param action the gamepad action
    /// @return what the editor did; pass for every other action
    LayerAnswer pad_action(pad::Action action) override {
        switch (action) {
        case pad::Action::library_search:
            return take(
                editor::editor_command(editor_, state_, list_, editor::EditorCommand::find)
            );
        case pad::Action::back:
            return take(
                editor::editor_command(editor_, state_, list_, editor::EditorCommand::back)
            );
        case pad::Action::default_button:
            return take(
                editor::editor_command(editor_, state_, list_, editor::EditorCommand::save)
            );
        case pad::Action::focus_previous:
        case pad::Action::focus_next: {
            const bool next = action == pad::Action::focus_next;
            if (state_.prompt != editor::Prompt::none || state_.menu != editor::Menu::none)
                return key(next ? kit::Key::tab : kit::Key::back_tab, 0);
            return take(
                editor::editor_command(
                    editor_,
                    state_,
                    list_,
                    next ? editor::EditorCommand::next_view : editor::EditorCommand::previous_view
                )
            );
        }
        case pad::Action::library_action:
            return take(
                editor::editor_command(editor_, state_, list_, editor::EditorCommand::add_key)
            );
        default:
            return LayerAnswer::pass;
        }
    }

    /// Takes the controller's right stick: it scrolls the focused pane.
    ///
    /// @param notches the stick's turn
    /// @return what the editor did
    LayerAnswer pad_stick(float notches) override {
        return take(editor::editor_stick(editor_, state_, list_, notches));
    }

    /// Takes a turn of the wheel. A turn in the capture's well binds it with
    /// the modifier keys held, as the match reads them with a turn.
    ///
    /// @param at the pointer
    /// @param notches how far the wheel turned
    /// @return what the editor did
    LayerAnswer wheel(kit::Point at, float notches) override {
        const uint16_t mods = host_.modifiers_held != nullptr
                                  ? host_.modifiers_held(host_.context)
                                  : static_cast<uint16_t>(SDL_GetModState());
        const uint8_t held = key_modifiers(mods);
        return take(editor::editor_wheel(editor_, state_, list_, at, notches, held));
    }

    /// Takes text typed into the search.
    ///
    /// @param utf8 the text
    /// @return what the editor did
    LayerAnswer text(std::string_view utf8) override {
        return take(editor::editor_text(editor_, state_, list_, utf8));
    }

    /// Returns the search while it has the focus.
    ///
    /// @return its rectangle; none otherwise
    [[nodiscard]] std::optional<kit::Rect> text_field() const override {
        return editor::focused_field(state_, list_);
    }

    /// Returns what the editor draws.
    ///
    /// @return the display list
    [[nodiscard]] kit::DisplayList display_list() const override { return list_; }

    /// Returns the hover, the press and the focus.
    ///
    /// @return the interaction
    [[nodiscard]] kit::Interaction interaction() const override { return state_.interaction; }

    /// Closes when the match it was opened over ends, when the match screen
    /// comes up under an editor opened on the menus, and when Settings was
    /// under it and has gone. A match still loaded after the menus return is
    /// not a match on screen, so the editor stays.
    ///
    /// @return close when the editor closes; otherwise none
    LayerAnswer tick() override {
        if (state_.in_match) {
            if (!match_playable(host_.game))
                return LayerAnswer::close;
        } else if (on_match(host_.game)) {
            return LayerAnswer::close;
        } else if (over_settings_ && layer().find(kSettingsScreen) == nullptr) {
            return LayerAnswer::close;
        }
        if (state_.prompt == editor::Prompt::capture || state_.prompt == editor::Prompt::find)
            return take(editor::editor_capture_tick(editor_, state_, SDL_GetTicks()));
        return LayerAnswer::none;
    }

    /// True while a prompt covers the list: the capture, the clash question,
    /// Find by key, or Share, Paste or Import.
    ///
    /// @return true while a prompt is open
    [[nodiscard]] bool capturing() const { return state_.prompt != editor::Prompt::none; }

    /// Gives a key-up to the capture. The layer does not call the screen for
    /// a key-up, and a held Escape cancels when it is let go before a second.
    ///
    /// @param event the key
    void capture_event(const keys::InputEvent& event) {
        take(editor::editor_capture_input(editor_, state_, event));
    }

    /// Returns the editor's revision.
    ///
    /// @return the revision
    [[nodiscard]] uint64_t revision() const override { return revision_; }

    /// Tells that the editor draws its last layout alone, and each layout
    /// moves its revision, so a frame in which nothing changed keeps its
    /// drawing.
    ///
    /// @return true
    [[nodiscard]] bool revision_covers_drawing() const override { return true; }

    /// Has nothing of its own to close. The draft is kept only by SAVE.
    void close(bool /*by_key*/) override {}

    /// The editor, so a question's answer can change the draft.
    ///
    /// @return the editor
    [[nodiscard]] editor::Editor& editor() noexcept { return editor_; }

    /// Lays the editor out again after a question changed the draft.
    void changed() { relayout(); }

    /// Chooses a layout from the keep question and lays the list out again.
    ///
    /// @param id the layout
    /// @param keep whether the draft stays on top
    void apply_choice(std::string_view id, editor::KeepChanges keep) {
        editor_.choose_layout(id, keep);
        state_.list_scroll = 0;
        state_.details_scroll = 0;
        relayout();
    }

  private:

    /// Returns the frame the editor is laid out on.
    ///
    /// @param placed_on what the screen is placed on
    /// @return the frame; an empty one off the screen it was opened on
    [[nodiscard]] kit::Frame frame_for(const LayerView& placed_on) const {
        kit::Frame given{};
        if (state_.in_match) {
            if (!placed_on.match || placed_on.match_layout == nullptr)
                return given;
            const MatchDialogPlace place = OaLayer::match_dialog(
                *placed_on.match_layout, placed_on.interface_percent, placed_on.fit_safe_area
            );
            const kit::Metrics& metrics = kit::metrics_of(place.size_class);
            given.size_class = place.size_class;
            given.scale_percent = place.scale_percent == 0 ? 100 : place.scale_percent;
            given.area = {0, 0, metrics.dialog_width, metrics.dialog_height};
            given.reduced_motion = placed_on.frame.reduced_motion;
            return given;
        }
        if (placed_on.match)
            return given;
        return placed_on.frame;
    }

    /// The layer the editor is on.
    ///
    /// @return the layer
    [[nodiscard]] OaLayer& layer() const noexcept { return *host_.layer; }

    /// The engine's preferences.
    ///
    /// @return the map, or null when the host gives none
    [[nodiscard]] std::map<std::string, std::string>* preferences() const {
        return host_.engine.preferences != nullptr ? host_.engine.preferences(host_.engine.context)
                                                   : nullptr;
    }

    /// Reads the keyboard picture's shape from the preference, or the system.
    void apply_keyboard_shape() {
        const kit::KeyboardShape detected =
            host_.keyboard_shape != nullptr
                ? host_.keyboard_shape(host_.context, editor_.keyboard())
                : kit::KeyboardShape::ansi;
        state_.system_shape = detected;
        std::string stored;
        if (const std::map<std::string, std::string>* values = preferences()) {
            const auto found = values->find(std::string(kKeyboardShapePreference));
            if (found != values->end())
                stored = found->second;
        }
        if (stored == "iso")
            state_.shape = kit::KeyboardShape::iso;
        else if (stored == "jis")
            state_.shape = kit::KeyboardShape::jis;
        else if (stored == "ansi")
            state_.shape = kit::KeyboardShape::ansi;
        else
            state_.shape = detected;
        state_.shape_from_system = stored != "ansi" && stored != "iso" && stored != "jis";
    }

    /// Writes the shape the player chose. Absent stays absent while it follows the system.
    void remember_keyboard_shape() {
        std::string want = "system";
        if (!state_.shape_from_system) {
            if (state_.shape == kit::KeyboardShape::iso)
                want = "iso";
            else if (state_.shape == kit::KeyboardShape::jis)
                want = "jis";
            else
                want = "ansi";
        }
        std::map<std::string, std::string>* values = preferences();
        if (values == nullptr)
            return;
        const std::string key{kKeyboardShapePreference};
        const auto found = values->find(key);
        if (want == "system" && found == values->end())
            return;
        if (found != values->end() && found->second == want)
            return;
        (*values)[key] = std::move(want);
        if (host_.save_preferences != nullptr)
            host_.save_preferences(host_.context, true);
    }

    /// Lays the editor out again.
    void relayout() {
        ++revision_;
        const kit::Fonts* fonts = layer().screen_fonts();
        if (fonts == nullptr || frame_.area.width <= 0 || frame_.area.height <= 0) {
            list_ = {};
            return;
        }
        list_ = editor::editor_layout(editor_, state_, frame_, *fonts);
        // The ring is drawn from the state this layout reads. Place the
        // opening focus first, then lay out again when that moved it.
        const kit::ControlId was_focused = state_.interaction.focused;
        const bool was_shown = state_.interaction.focus_shown;
        kit::focus_opened(
            state_.interaction, list_, state_.confirmation() || layer().always_show_focus()
        );
        if (state_.interaction.focused != was_focused ||
            state_.interaction.focus_shown != was_shown)
            list_ = editor::editor_layout(editor_, state_, frame_, *fonts);
    }

    /// Does what one input asked, and lays the editor out when it changed.
    ///
    /// @param result what the input asked
    /// @return what the layer does
    LayerAnswer take(editor::EditorResult result) {
        switch (result.action) {
        case editor::EditorAction::cancel:
            return LayerAnswer::close;
        case editor::EditorAction::save:
            return save_draft();
        case editor::EditorAction::ask_keep_changes:
            ask_keep(result.id);
            break;
        case editor::EditorAction::copy_text:
            copy_share_text();
            break;
        case editor::EditorAction::save_share:
            save_share_file(result.id);
            break;
        case editor::EditorAction::open_share_folder:
            open_saved_folder();
            break;
        case editor::EditorAction::read_clipboard:
            read_pasted_text();
            break;
        case editor::EditorAction::prepare_import:
            fill_import_offers();
            break;
        case editor::EditorAction::read_import:
            read_import_source(result.id);
            break;
        case editor::EditorAction::none:
            break;
        }
        if (result.action != editor::EditorAction::none || result.redraw) {
            remember_keyboard_shape();
            relayout();
            return LayerAnswer::redraw;
        }
        return LayerAnswer::none;
    }

    /// Writes the draft. A clash stays. A failed write shows a notice and
    /// leaves the editor open.
    ///
    /// @return close when the draft was written; redraw when it was not
    LayerAnswer save_draft() {
        if (!editor_.can_save()) {
            relayout();
            return LayerAnswer::redraw;
        }
        if (host_.set_pointer_scheme != nullptr)
            host_.set_pointer_scheme(host_.context, editor_.scheme());
        std::string problem;
        if (!write_save(host_, editor_.result(), problem)) {
            tell_write_failed(problem);
            relayout();
            return LayerAnswer::redraw;
        }
        return LayerAnswer::close;
    }

    /// Asks whether the draft stays on top of another layout.
    ///
    /// @param layout_id the layout the player is choosing
    void ask_keep(const std::string& layout_id) {
        if (question_up(layer()))
            return;
        const std::string id = layout_id;
        OaLayer* on = &layer();
        auto answer = [on, id](int32_t button) {
            LayerScreen* found = on->find(editor::screen_name);
            if (found == nullptr)
                return true;
            auto* screen = static_cast<KeyEditorScreen*>(found);
            if (button == 0)
                screen->apply_choice(id, editor::KeepChanges::keep);
            else if (button == 1)
                screen->apply_choice(id, editor::KeepChanges::aside);
            else
                screen->changed();
            return true;
        };
        auto close_when = [on]() { return editor_gone(*on); };
        push_question(keep_question(editor_, id), std::move(answer), std::move(close_when));
    }

    /// Pushes a question: a QuestionScreen on the menus, a match prompt in a match.
    ///
    /// @param question the question
    /// @param answer what a button does
    /// @param close_when whether it must close
    void push_question(
        kit::Question question,
        std::function<bool(int32_t)> answer,
        std::function<bool()> close_when
    ) {
        if (state_.in_match) {
            layer().push(
                std::make_unique<MatchPrompt>(
                    layer(), std::move(question), std::move(answer), std::move(close_when)
                )
            );
            return;
        }
        QuestionScreen::Host host;
        host.answer = std::move(answer);
        host.tick = std::move(close_when);
        auto screen = std::make_unique<QuestionScreen>(
            layer(), shown_screen(host_.game), std::move(question), std::move(host)
        );
        screen->show_on_any_menu();
        layer().push(std::move(screen));
    }

    /// Shows why a write failed, and leaves the editor open.
    ///
    /// @param reason the sentence the writer gave
    void tell_write_failed(std::string_view reason) {
        tell(
            editor::fill(
                editor::show(editor_.text(), editor::words::write_failed), {{"reason", reason}}
            )
        );
    }

    /// The date imported-from records: the host's, or today's.
    ///
    /// @return the date
    std::string import_stamp() {
        if (host_.import_date != nullptr) {
            std::string fixed = host_.import_date(host_.context);
            if (!fixed.empty())
                return fixed;
        }
        const std::chrono::year_month_day ymd{
            std::chrono::floor<std::chrono::days>(std::chrono::system_clock::now())
        };
        const int year = static_cast<int>(ymd.year());
        const unsigned month = static_cast<unsigned>(ymd.month());
        const unsigned day = static_cast<unsigned>(ymd.day());
        std::ostringstream out;
        out << year << '-';
        if (month < 10)
            out << '0';
        out << month << '-';
        if (day < 10)
            out << '0';
        out << day;
        return out.str();
    }

    /// The keys the game stores outside the layouts.
    ///
    /// @param[out] stored the keys
    /// @return true when the game stores any
    bool stored_keys(std::vector<StoredKey>& stored) const {
        return host_.stored_keys != nullptr && host_.stored_keys(host_.context, stored);
    }

    /// The folder a check has Import read, or empty.
    ///
    /// @return the folder
    [[nodiscard]] fs::path import_folder() const {
        return host_.import_folder != nullptr ? host_.import_folder(host_.context) : fs::path{};
    }

    /// The folder of the game being played, or empty.
    ///
    /// @return the folder
    [[nodiscard]] fs::path game_folder() const {
        return host_.game_folder != nullptr ? host_.game_folder(host_.context) : fs::path{};
    }

    /// True when the player may be asked for a file with the system's dialog.
    ///
    /// @return false for a build without the dialog, and for a run nobody watches
    [[nodiscard]] bool may_pick_file() const {
        if (host_.pick_file == nullptr)
            return false;
        return host_.unattended == nullptr || !host_.unattended(host_.context);
    }

    /// Adds one file the import prompt can read, once.
    ///
    /// @param path the file
    /// @param tool tdraw or cnc-ddraw
    void add_offer(const fs::path& path, std::string tool) {
        std::error_code error;
        if (!fs::is_regular_file(path, error) || error)
            return;
        const std::string place = path_to_utf8(path);
        for (const editor::ImportOffer& offer : state_.import_offers)
            if (offer.path == place)
                return;
        editor::ImportOffer offer;
        offer.id = path_to_utf8(path.filename());
        offer.path = place;
        offer.tool = std::move(tool);
        offer.file = path_to_utf8(path.filename());
        offer.caption = offer.file;
        state_.import_offers.push_back(std::move(offer));
    }

    /// Fills the import offers from the check's folder, or the game's.
    void fill_import_offers() {
        state_.import_offers.clear();
        state_.import_date = import_stamp();
        std::vector<StoredKey> stored;
        state_.import_eye = stored_keys(stored);
        state_.import_chosen = -1;
        const fs::path checked = import_folder();
        const fs::path folder = checked.empty() ? game_folder() : checked;
        if (checked.empty() && host_.settings_file != nullptr) {
            const std::string settings_name = host_.settings_file(host_.context);
            if (!settings_name.empty())
                add_offer(folder / settings_name, "tdraw");
        }
        add_offer(folder / "Settings.ini", "tdraw");
        add_offer(folder / "ddraw.ini", "cnc-ddraw");
    }

    /// The file a source button reads.
    ///
    /// @param which "tdraw" or "ddraw"
    /// @return the file
    [[nodiscard]] fs::path import_file(std::string_view which) const {
        const bool ddraw = which == "ddraw";
        const char* leaf = ddraw ? "ddraw.ini" : "Settings.ini";
        const fs::path checked = import_folder();
        if (!checked.empty())
            return checked / leaf;
        for (const editor::ImportOffer& offer : state_.import_offers) {
            const bool match = ddraw ? offer.tool == "cnc-ddraw" : offer.tool == "tdraw";
            if (match && !offer.path.empty())
                return path_from_utf8(offer.path);
        }
        return game_folder() / leaf;
    }

    /// The keys the game stores outside the layouts, as a legacy read.
    ///
    /// @return the stored actions that map to a chord
    keys::LegacyRead eye_read() {
        keys::LegacyRead read;
        std::vector<StoredKey> stored;
        std::ignore = stored_keys(stored);
        uint32_t line = 1;
        for (const StoredKey& imported : stored) {
            const actions::Action* action = actions::find(imported.action);
            if (action == nullptr)
                continue;
            const std::optional<keys::Chord> chord =
                keys::legacy_key_chord(imported.code, capture_scancode(imported.code), action->by);
            if (!chord)
                continue;
            keys::LegacyKey key;
            key.action = imported.action;
            key.chords = keys::imported_list(*action, *chord);
            key.source_line = imported.setting;
            key.line = line;
            ++line;
            read.keys.push_back(std::move(key));
        }
        return read;
    }

    /// Shows an import preview.
    ///
    /// @param read the keys
    /// @param tool the tool name
    /// @param file the file name
    void show_import(keys::LegacyRead read, std::string tool, std::string file) {
        state_.importing = editor::import_preview(editor_, read, tool, file);
        state_.import_chosen = 0;
        state_.exchange_scroll = 0;
        state_.prompt = editor::Prompt::import;
        state_.interaction = {};
    }

    /// Reads the source the import prompt named.
    ///
    /// @param which "eye", "tdraw", "ddraw" or "choose"
    void read_import_source(const std::string& which) {
        if (which == "eye") {
            show_import(eye_read(), "eye", "Ctrl+F2");
            return;
        }
        if (which == "choose" && may_pick_file()) {
            const std::string title =
                std::string(oa::data::languages::interface_text("Choose another file…"));
            const KeyFilePick picked = host_.pick_file(host_.context, false, game_folder(), title);
            if (picked.cancelled)
                return;
            if (picked.failed) {
                tell_write_failed(picked.error);
                return;
            }
            const std::string leaf = path_to_utf8(picked.path.filename());
            std::string lowered = leaf;
            for (char& character : lowered) {
                if (character >= 'A' && character <= 'Z')
                    character = static_cast<char>(character - 'A' + 'a');
            }
            const bool ddraw_file = lowered == "ddraw.ini";
            const std::vector<uint8_t> bytes = read_capped(picked.path, kLegacyReadCap);
            if (host_.read_key_file != nullptr) {
                if (auto own = host_.read_key_file(host_.context, bytes)) {
                    show_import(std::move(*own), "game", leaf);
                    return;
                }
            }
            show_import(
                ddraw_file ? keys::read_cnc_ddraw(bytes) : keys::read_tdraw_settings(bytes),
                ddraw_file ? "cnc-ddraw" : "tdraw",
                leaf
            );
            return;
        }
        const bool ddraw = which == "ddraw";
        const fs::path path = import_file(ddraw ? "ddraw" : "tdraw");
        const std::vector<uint8_t> bytes = read_capped(path, kLegacyReadCap);
        show_import(
            ddraw ? keys::read_cnc_ddraw(bytes) : keys::read_tdraw_settings(bytes),
            ddraw ? "cnc-ddraw" : "tdraw",
            path_to_utf8(path.filename())
        );
    }

    /// Puts the share text on the clipboard, and has Share say Copied.
    void copy_share_text() {
        const editor::ShareSummary summary = editor::share_summary(editor_);
        if (!SDL_SetClipboardText(summary.text.c_str())) {
            const char* reason = SDL_GetError();
            tell_write_failed(reason == nullptr ? "The clipboard was not set." : reason);
            return;
        }
        state_.share_copied = true;
    }

    /// Writes the shared package. A check names the path; otherwise the
    /// player does, or the file lands in Keys/Shared.
    ///
    /// @param layout_id the folded id
    void save_share_file(const std::string& layout_id) {
        const oakeys::Manifest manifest = editor::share_manifest(editor_);
        if (manifest.id.empty() || manifest.id != layout_id)
            return;
        std::string problem;
        const std::optional<std::vector<uint8_t>> packed = pack_share(manifest, problem);
        if (!packed) {
            tell_write_failed(problem);
            return;
        }
        fs::path out = host_.share_path != nullptr ? host_.share_path(host_.context) : fs::path{};
        const fs::path shared = keys_folder_of(host_) / "Shared" / (layout_id + ".oakeys");
        if (out.empty()) {
            if (!may_pick_file()) {
                out = shared;
            } else {
                const std::string title =
                    std::string(oa::data::languages::interface_text(editor::words::save_file));
                const KeyFilePick picked =
                    host_.pick_file(host_.context, true, shared.parent_path(), title);
                if (picked.cancelled)
                    return;
                if (picked.failed) {
                    tell_write_failed(picked.error);
                    return;
                }
                out = picked.path.empty() ? shared : picked.path;
            }
        }
        std::error_code made;
        if (!out.parent_path().empty())
            fs::create_directories(out.parent_path(), made);
        if (made || !key_library::write_package(out, *packed, &problem)) {
            if (problem.empty())
                problem = "The file was not written.";
            tell_write_failed(problem);
            return;
        }
        state_.share_place = path_to_utf8(out);
    }

    /// Opens the folder the shared package was written to.
    void open_saved_folder() {
        if (state_.share_place.empty())
            return;
        const fs::path file = path_from_utf8(state_.share_place);
        const fs::path folder = file.has_parent_path() ? file.parent_path() : file;
        if (host_.engine.open_folder != nullptr)
            std::ignore = host_.engine.open_folder(host_.engine.context, folder);
    }

    /// Reads the clipboard, at most 256 KiB, and opens the paste prompt.
    void read_pasted_text() {
        char* clipboard = SDL_GetClipboardText();
        std::vector<uint8_t> bytes;
        if (clipboard != nullptr) {
            const std::size_t length = std::strlen(clipboard);
            const std::size_t used = length < kClipboardCap ? length : kClipboardCap;
            bytes.assign(
                reinterpret_cast<const uint8_t*>(clipboard),
                reinterpret_cast<const uint8_t*>(clipboard) + used
            );
            SDL_free(clipboard);
        }
        state_.paste = editor::paste_preview(editor_, bytes);
        state_.exchange_scroll = 0;
        state_.prompt_opener = state_.interaction.focused;
        state_.prompt = editor::Prompt::paste;
        state_.interaction = {};
    }

    KeyEditorHost host_;          ///< what the game does for the editor
    editor::Editor editor_;       ///< the draft
    editor::ScreenState state_{}; ///< the list, the focus and the search
    bool over_settings_{false};   ///< Settings was under the editor when it opened
    kit::Frame frame_{};          ///< the frame it is laid out on
    bool laid_{false};            ///< lay_out has built the list
    kit::DisplayList list_{};     ///< what it draws
    uint64_t revision_{};         ///< counts the changes to what it draws
};

} // namespace

keys::Platform screen_platform(keys::Platform platform, const kit::Fonts* fonts) {
    platform.modifier_symbols = fonts != nullptr && kit::modern_look(*fonts);
    return platform;
}

bool open_key_editor(
    const KeyEditorHost& host,
    bool over_settings,
    std::optional<editor::Filter> filter,
    std::string select
) {
    if (host.layer == nullptr || host.resolver == nullptr || host.keys_folder == nullptr)
        return false;
    OaLayer& layer = *host.layer;
    if (layer.screen_fonts() == nullptr)
        return false;
    if (layer.find(editor::screen_name) != nullptr)
        return false;

    const oa::app::GameSurface& game = host.game;
    const bool message_box =
        game.game_modal_shown != nullptr && game.game_modal_shown(game.context);
    const bool in_match = on_match(game);
    if (in_match) {
        if (!match_playable(game))
            return false;
        const bool menu_shown =
            game.game_menu_shown != nullptr && game.game_menu_shown(game.context);
        if (!menu_shown && (game.pause == nullptr || !game.pause(game.context)))
            return false;
    } else if (message_box) {
        return false;
    }

    const LayerScreen* top = layer.top();
    const bool library_top = top != nullptr && top->name() == library_screen_name;
    // The Library is modal. EDIT KEYS… covers it the way the editor covers Settings.
    if (!library_top) {
        const bool settings_up = layer.find(kSettingsScreen) != nullptr;
        if (settings_up && !over_settings)
            return false;
        if (over_settings) {
            if (top == nullptr || top->name() != kSettingsScreen)
                return false;
        } else if (layer.modal_shown(in_match)) {
            return false;
        }
    }

    const keys::KeyResolver* resolver = host.resolver(host.context);
    if (resolver == nullptr)
        return false;
    editor::EditorInputs inputs;
    std::optional<std::string> problem = fill_inputs(host, *resolver, inputs);
    auto screen = std::make_unique<KeyEditorScreen>(
        host, std::move(inputs), over_settings, filter, std::move(select), in_match
    );
    KeyEditorScreen& opened = *screen;
    layer.push(std::move(screen));
    if (problem)
        opened.tell(std::move(*problem));
    return true;
}

bool key_editor_capturing(const OaLayer& layer) {
    LayerScreen* found = layer.find(editor::screen_name);
    if (found == nullptr)
        return false;
    return static_cast<KeyEditorScreen*>(found)->capturing();
}

void key_editor_key_up(
    OaLayer& layer, uint32_t sdl_key, uint16_t modifiers, bool repeat, uint16_t scancode
) {
    LayerScreen* found = layer.find(editor::screen_name);
    if (found == nullptr)
        return;
    static_cast<KeyEditorScreen*>(found)->capture_event(
        capture_key_event(sdl_key, modifiers, false, repeat, scancode)
    );
}

bool take_held_editor_escape(
    const OaLayer& layer, uint32_t sdl_key, bool down, bool repeat, bool& held
) {
    if (sdl_key != SDLK_ESCAPE)
        return false;
    if (!down) {
        held = false;
        return false;
    }
    if (!repeat) {
        held = key_editor_capturing(layer);
        return false;
    }
    return held;
}

} // namespace oa::ui::oa_layer
