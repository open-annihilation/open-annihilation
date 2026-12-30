// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Kingdoms main menu and the screens it opens.
#pragma once

#include "oa/kingdoms/core/ui.hpp"
#include "oa/kingdoms/ui/frontend/version.hpp"

#include <memory>
#include <string_view>

namespace oa::kingdoms::ui::gui {
struct DesktopRecords;
}

namespace oa::kingdoms::ui::screens_mainmenu {

/// The text the main menu puts on its Version control when it opens.
inline constexpr std::string_view version_text = frontend::version_caption;

/// The control whose caption for `version_state` the main menu replaces
/// with the edition’s version.
inline constexpr std::string_view version_control = "Version";

/// The state whose caption the main menu replaces on its Version control.
inline constexpr int32_t version_state = 1;

/// Compares two names, ignoring ASCII case.
///
/// @param left one name
/// @param right the other
/// @return true when they are the same name
[[nodiscard]] bool same_name(std::string_view left, std::string_view right) noexcept;

/// The box inside a movie button that takes the pointer.
struct HitBox {
    int32_t x{};
    int32_t y{};
    int32_t width{};
    int32_t height{};
};

/// The hit box the main menu gives a movie button, if the name is one of its
/// four: PlayStory 289,217 62x168; PlayPlayer 487,216 63x157; PlayComputer
/// 71,219 101x158; Credits 124,42 71x130.
///
/// @param name the control's name
/// @param[out] box the box, when it is one
/// @return true for a movie button
[[nodiscard]] bool movie_hit_box(std::string_view name, HitBox& box) noexcept;

/// What a control does with the pointer.
enum class Role : uint8_t {
    panel,         ///< the menu's own panel
    plain_button,  ///< Options and Exit
    setup_control, ///< list, slider, checkbox or stage button
    ready_box,     ///< the guest’s own ready check box
    radio_button,  ///< mutually exclusive choices in the unit menu
    start_rule,    ///< random or fixed starts in solo setup
    sight_rule,    ///< line of sight in solo setup
    map_rule,      ///< map revealed in solo setup
    monarch_rule,  ///< whether the player can continue without a monarch
    balance_rule,  ///< the solo unit set
    group_box,     ///< forwards notifications to the enclosing menu
    movie_button,  ///< the four movie buttons
    other,         ///< a static, the help line included
};

/// Classifies a child of the main menu or the pause dialog.
///
/// @param name the child's name in the screen file
/// @param[out] box the pointer bounds for a movie button
/// @return the child's input behaviour
[[nodiscard]] Role control_role(std::string_view name, HitBox& box) noexcept;

/// The panel constructor to run on the menu's storage.
enum class Destination { none, book, opponent, machine, options };

/// The new panel lives until the next choice. The menu may be covered
/// while the movie above this panel is still playing.
struct Selection {
    std::string_view panel{};
    std::string_view movie{};
    bool quit{};
    Destination destination{};
};

/// The state shared by the book and the menu. A synchronous host returns
/// false from play. A streaming host calls finish_movie when playback ends.
class MenuSession {
  public:

    virtual ~MenuSession() = default;
    uint8_t story{};
    uint32_t played{};
    bool paused{};

    /// Reads the current campaign selection before starting Adventure.
    virtual uint8_t campaign() const { return story; }

    /// Reserves the next panel, returning null on failure.
    virtual void* reserve(uint32_t bytes);
    /// Hands the reserved record and its arguments to the panel owner.
    virtual void open(Destination target, void* storage, int32_t mode, uint32_t service);
    /// Suspends or resumes the menu stream.
    virtual void pause(int32_t value);
    /// Starts a film, returning true while the menu waits for completion.
    virtual bool play(std::string_view file);
    /// Requests shutdown after the current input dispatch.
    virtual void exit_front();
    /// Releases the stream, marking the intro seen after resuming.
    void finish_movie();
    /// Starts a film over the menu or the book.
    void start_movie(std::string_view file);

    /// The panel file requested by the constructor.
    std::string_view panel_file() const noexcept { return next_.panel; }

    /// Takes the requests from the most recent click.
    Selection take();

  private:

    std::unique_ptr<unsigned char[]> storage_{};
    Selection next_{};
    bool intro_{};
};

/// Dispatches an activation through the menu's window and name store.
void video_play_menu_movie(
    KingdomsWindow& panel,
    const KingdomsWindow& source,
    const gui::DesktopRecords& desktop,
    MenuSession& session
);

} // namespace oa::kingdoms::ui::screens_mainmenu
