// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Photo mode over a battle: F9 leaves the battlefield alone on the screen, with
// a camera of its own and a panel that sets the time, the look and the size of
// the photos it saves. The panel, the sizes, the look and the files are the
// ones the other game has (src/app/photo). A build without the platform layer
// has no panel, and photo mode never opens there.
#pragma once

#include "oa/kingdoms/app/menu_event.hpp"
#include "oa/ui/pad_controls.hpp"

#include <cstdint>
#include <memory>
#include <optional>

namespace oa::kingdoms::app {

struct Runtime;

/// Photo mode of one run, closed until the player opens it.
class PhotoMode {
  public:

    /// @param runtime the run, which outlives this
    explicit PhotoMode(Runtime& runtime);
    PhotoMode(const PhotoMode&) = delete;
    PhotoMode& operator=(const PhotoMode&) = delete;

    /// Writes the photos already taken.
    ~PhotoMode();

    /// @return true while the battle on the screen is shown by photo mode
    [[nodiscard]] bool open() const;

    /// Opens photo mode over the battle.
    ///
    /// @return false where nothing opened: no battle plays, or a menu, a box
    ///     or a typed line stands over it
    bool enter();

    /// Closes photo mode, and puts the view and the interface back. A battle
    /// of this machine goes on from the tick it is at.
    void leave();

    /// Closes what is left of photo mode once its battle is gone.
    void settle();

    /// Takes an event no screen over the battle took. While photo mode is
    /// open nothing of it reaches the battle, but the keys that open the
    /// battle's menu or Settings, which close photo mode first.
    ///
    /// @param event the event
    /// @return whether the picture changed; nothing when the battle has it
    [[nodiscard]] std::optional<bool> take(const MenuEvent& event);

    /// Prepares the battle's next frame: its clock, its view and what stands
    /// over the units.
    void begin_frame();

    /// Finishes a drawn frame: the look, a picture held in its place, and the
    /// photo that was waiting for it.
    void end_frame();

    /// Keeps the open visit when a recording jump starts the battle again.
    void rebind();

    /// Moves the view from one sample of the controller's sticks.
    ///
    /// @param left the left stick, -1..1, y down
    /// @param right the right stick, -1..1, y down
    /// @param now_ms the sample's time, in milliseconds
    void
    move_sticks(oa::ui::pad_controls::Vec2 left, oa::ui::pad_controls::Vec2 right, uint64_t now_ms);

  private:

    struct Parts;
    std::unique_ptr<Parts> parts_;
};

} // namespace oa::kingdoms::app
