// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Resources for the three modal message screens.
#pragma once

#include "oa/formats/gui.hpp"
#include "oa/kingdoms/data/languages.hpp"
#include "oa/kingdoms/ui/frontend/screens.hpp"
#include "oa/kingdoms/ui/gui/desktop_routing.hpp"

#include <memory>
#include <string>
#include <string_view>

namespace oa::kingdoms::ui::screens_dialogs {

/// A question from the active screen. The destination lives through dismissal.
/// A reply is delivered synchronously, before the desktop is released.
struct Request {
    std::string name;
    std::string message;
    std::string language{};
    int32_t phase{};
    oa_ref32 destination{1};
    void* context{};
    void (*answer)(void*, oa_ref32 destination, int32_t choice){};
};

/// The requesting screen's state while a modal window has the keyboard.
struct Display {
    frontend::screens::ScreenMenuState menu{};
    KingdomsDrawHolder drawing{};
    int32_t cursor{};
    bool visible{true};
    bool draw{};
    oa_ref32 focus{};
};

/// Holds the installed art, captions and answer for one modal screen.
/// The desktop binds the live window to its children.
class Screen {
  public:

    /// Starts with no open question.
    /// @param[in,out] state the requesting desktop, which outlives the screen
    explicit Screen(Display& state);
    /// Releases the language catalogue.
    ~Screen();
    Screen(const Screen&) = delete;
    Screen& operator=(const Screen&) = delete;

    /// Loads a centred box and resolves its text before showing it.
    ///
    /// @param store mounted game files
    /// @param request form, wording, language, phase and reply destination
    /// @param width width of the view in pixels
    /// @param height height of the view in pixels
    /// @return an error description on failure, empty on success or for a suppressed prompt
    [[nodiscard]] std::string
    open(const AssetStore& store, const Request& request, int32_t width, int32_t height);

    /// Drops the cursor hold, restores drawing and returns focus to the requester.
    void close();

    /// Delivers an activation to the box and saves the caller's answer.
    ///
    /// @param[in,out] box live box on the desktop
    /// @param desk desktop holding the sending control
    /// @param notice activation from a child
    void notify(
        frontend::KingdomsMesgBox& box,
        const gui::DesktopRecords& desk,
        const gui::WindowNotify& notice
    );

    /// Handles the named default buttons and language-specific shortcuts.
    ///
    /// @param[in,out] box live box on the desktop
    /// @param desk desktop holding the buttons
    /// @param code character code of the key
    /// @param delivery desktop delivery for the named button
    /// @return whether the box handled the key
    bool
    key(frontend::KingdomsMesgBox& box,
        const gui::DesktopRecords& desk,
        int32_t code,
        const frontend::screens::ScreenHooks& delivery);

    Display& display;
    frontend::KingdomsMesgBox box{};
    formats::gui::Widget root{}; ///< no children when the prompt was suppressed
    int32_t choice{};            ///< OK 1, Cancel 2, Yes 4, No 8

  private:

    struct Session;
    std::unique_ptr<Session> session_;
    data::languages::TranslationTable words_{};
    friend struct Dispatch;
};

} // namespace oa::kingdoms::ui::screens_dialogs
