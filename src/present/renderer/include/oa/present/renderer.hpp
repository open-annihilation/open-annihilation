// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The path from a prepared frame to the renderer that draws it: what the
// renderer can do, the resources it keeps, the draw and the teardown.
// Presentation reads the frame. It does not write the simulation.
//
// The module knows two pictures, classic and live, and nothing about a
// particular game's renderers. The game registers those, one draw each,
// and passes a frame this module does not read.

#pragma once

#include <cstdint>
#include <string_view>

namespace oa::present::renderer {

/// What every line the game logs about its graphics begins with.
inline constexpr std::string_view graphics_log_prefix = "open-annihilation: graphics: ";

/// Which picture draws. Classic is the view the game opens on. Live is a
/// picture drawn in its place, such as a turned view.
enum class Path : uint8_t {
    classic,
    live,
};

/// What a renderer can do. Each field is its own claim. A picture that
/// draws on the card does not, by that alone, have programmable materials.
struct Capabilities {
    /// The graphics card presents the frames.
    bool uses_card{};
    /// The graphics card draws the battlefield.
    bool draws_on_card{};
    /// The turned view is available.
    bool turned_view{};
    /// The turned view is placed on the graphics card.
    bool turned_on_card{};
    /// The optional weapon and wreck lights, and the water's effects, are drawn.
    bool effects{};
    /// The picture keeps a depth buffer.
    bool depth_buffers{};
    /// Materials are chosen per draw by a program on the card.
    bool programmable_materials{};
    /// Hot ground and weapons shimmer.
    bool heat_distortion{};
    /// A unit is drawn from the model an installed graphics pack gives in
    /// place of the game's own, with the pack's pictures and its owner's
    /// colour. A claim apart from programmable materials: a renderer that
    /// leaves the battlefield to the processor makes it too, and reads
    /// nothing else of a pack.
    bool replacement_models{};
};

/// Reports whether two capability claims are the same.
///
/// @param left one claim
/// @param right the other claim
/// @return true when every field matches
constexpr bool operator==(const Capabilities& left, const Capabilities& right) noexcept {
    return left.uses_card == right.uses_card && left.draws_on_card == right.draws_on_card &&
           left.turned_view == right.turned_view && left.turned_on_card == right.turned_on_card &&
           left.effects == right.effects && left.depth_buffers == right.depth_buffers &&
           left.programmable_materials == right.programmable_materials &&
           left.heat_distortion == right.heat_distortion &&
           left.replacement_models == right.replacement_models;
}

/// Whether sun shadows start on for this machine and picture.
///
/// A light machine starts off. A picture that does not draw the battlefield
/// on the card, or that keeps no depth buffer, starts off. Legacy 3D and
/// Full 3D on any other machine start on.
///
/// @param light_machine the machine has one processor, no SSE2, or under 512 MiB
/// @param picture what the picture claims
/// @return true when the shadows start on
constexpr bool sun_shadows_default(bool light_machine, const Capabilities& picture) noexcept {
    return !light_machine && picture.draws_on_card && picture.depth_buffers;
}

/// Whether this frame draws sun shadows.
///
/// A stored 0 is off. A light machine is off. A picture that does not draw
/// the battlefield on the card, or that keeps no depth buffer, is off.
/// Legacy 3D and Full 3D claim both, so they draw when the stored value is
/// on, including when no device opened.
///
/// @param stored the preferences value, true when the key is on
/// @param light_machine the machine has one processor, no SSE2, or under 512 MiB
/// @param picture what the picture claims
/// @return true when the frame lays a mask
constexpr bool
sun_shadows_for_frame(bool stored, bool light_machine, const Capabilities& picture) noexcept {
    return stored && sun_shadows_default(light_machine, picture);
}

/// A setting a picture is asked to honour. `none` asks only to draw the
/// picture, which every registered renderer can do.
enum class Setting : uint8_t {
    none,
    uses_card,
    draws_on_card,
    turned_view,
    turned_on_card,
    depth_buffers,
    programmable_materials,
    heat_distortion,
    effects,
    replacement_models,
};

/// The size of the view a renderer keeps resources for, in pixels.
struct View {
    uint32_t width{};
    uint32_t height{};
};

/// One prepared frame. The seam does not read `prepared`. The session does
/// not call `run`; the registered draw reads `prepared` itself.
struct Scene {
    /// The picture the frame was prepared for.
    Path path{Path::classic};
    /// The view the frame was prepared at, in pixels.
    View view{};
    /// The frame the path prepared. The seam does not read it.
    const void* prepared{};
    /// Left null by `present`. The session does not call it.
    void (*run)(const void* prepared){};
};

/// The operations a renderer registers. A null function is skipped.
struct Hooks {
    /// Passed back to every operation. The renderer chooses what it points at.
    void* context{};
    /// What the renderer can do. Null claims nothing.
    Capabilities (*capabilities)(void* context){};
    /// Creates resources for `view`. Null keeps none and counts as success.
    /// Returns false when the resources cannot be made.
    bool (*create_resources)(void* context, View view){};
    /// Resizes resources to `view`. Null tears the resources down and creates
    /// them again when `create_resources` is set, and otherwise only remembers
    /// the size. Returns false when the resize cannot be done.
    bool (*resize)(void* context, View view){};
    /// Draws `scene`. Null draws nothing. This is the picture's own draw.
    void (*draw)(void* context, const Scene& scene){};
    /// Releases resources. Null has nothing to release.
    void (*teardown)(void* context){};
};

/// A setting a renderer declined, and the picture that was asked.
struct Refusal {
    /// True when the latest admit declined the setting.
    bool refused{};
    /// The picture that was asked.
    Path path{Path::classic};
    /// The setting that was declined. `none` when `refused` is false.
    Setting setting{Setting::none};
};

/// Reports whether `capabilities` include what `setting` needs.
///
/// `Setting::none` needs nothing.
///
/// @param capabilities what the renderer claims
/// @param setting the setting being asked
/// @return true when the renderer can honour the setting
bool supports(const Capabilities& capabilities, Setting setting) noexcept;

/// The player's word for a picture.
///
/// @param path the picture
/// @return a word that stays valid for the life of the program
std::string_view describe(Path path) noexcept;

/// The player's word for a setting.
///
/// @param setting the setting
/// @return a phrase that stays valid for the life of the program
std::string_view describe(Setting setting) noexcept;

/// One registration of the classic picture and one of the live picture.
/// Only the picture that is drawing holds resources. The session is for the
/// thread that draws. A game that has two pictures for one path replaces
/// the registration; the session does not keep a third slot.
class Session {
  public:

    /// Replaces the registration of `path`. Resources already up are released
    /// first.
    ///
    /// @param path the picture
    /// @param hooks the operations; a null operation is skipped
    void add(Path path, Hooks hooks);

    /// Drops the registration of `path`. Resources that are up are released
    /// first. When that picture was drawing, the classic picture is brought back.
    ///
    /// @param path the picture
    void remove(Path path);

    /// Whether `path` has a registration.
    ///
    /// @param path the picture
    /// @return true when `add` has registered it and `remove` has not
    bool registered(Path path) const;

    /// What `path`'s registration claims. Does not change which picture draws.
    ///
    /// @param path the picture
    /// @return the claims; none when it is not registered or has no capabilities hook
    Capabilities claims(Path path) const;

    /// Brings the classic picture up at `view`. The classic picture draws
    /// until a live picture is admitted.
    ///
    /// @param view the view size, in pixels
    /// @return false when the classic resources cannot be made
    bool open(View view);

    /// Resizes the picture that is drawing to `view`. The same size does nothing.
    ///
    /// @param view the view size, in pixels
    /// @return false when no picture is open or the resize cannot be done
    bool resize(View view);

    /// Releases whichever picture is drawing.
    void close() noexcept;

    /// Makes `path` the picture that draws, when it is registered and can
    /// honour `setting`. Otherwise the setting is refused, that picture is
    /// released, and the classic picture is brought back.
    ///
    /// @param path the picture
    /// @param setting what the picture is asked to honour
    /// @return false when the picture is missing, lacks the capability, or
    ///     its resources do not come up
    bool admit(Path path, Setting setting);

    /// Draws `scene` with the picture that is drawing. The scene's `run` is
    /// not called here.
    ///
    /// @param scene the prepared frame
    void draw(const Scene& scene);

    /// The picture that draws.
    ///
    /// @return the picture whose resources are up
    Path drawing() const;

    /// What the picture that draws claims it can do.
    ///
    /// @return the claims; none when that picture has no capabilities hook
    Capabilities capabilities() const;

    /// The view the open picture was last sized to, in pixels.
    ///
    /// @return the view; zeroes before the session is open
    View view() const;

    /// Whether `open` has brought a picture up and `close` has not released it.
    ///
    /// @return true while a picture is open
    bool is_open() const;

    /// The latest setting a picture declined.
    ///
    /// @return the refusal; `refused` is false after a successful admit
    Refusal refusal() const;

  private:

    /// One picture's registration and whether its resources are up.
    struct Slot {
        Hooks hooks{};
        bool registered{};
        bool up{};
    };

    /// Returns the registration of `path`.
    ///
    /// @param path the picture
    /// @return the registration; null when `path` is not classic or live
    Slot* slot(Path path);

    /// Returns the registration of `path`.
    ///
    /// @param path the picture
    /// @return the registration; null when `path` is not classic or live
    const Slot* slot(Path path) const;

    /// Brings `held` up at the current view. A null create counts as up.
    ///
    /// @param held the registration
    /// @return false when the resources cannot be made
    bool bring_up(Slot& held);

    /// Releases `path` when its resources are up.
    ///
    /// @param path the picture
    void release(Path path) noexcept;

    /// Releases whatever else is drawing and brings the classic picture up.
    void restore_classic();

    /// Records that `path` declined `setting`.
    ///
    /// @param path the picture that was asked
    /// @param setting the setting it declined
    void note_refusal(Path path, Setting setting);

    Slot classic_{};
    Slot live_{};
    Path drawing_{Path::classic};
    View view_{};
    bool opened_{};
    Refusal refusal_{};
};

/// The process-wide session the game's pictures register on.
///
/// @return the session the drawing thread uses
Session& engine_session();

/// Asks the engine session to admit `path` for `setting`. When nothing is
/// open, the classic picture is opened at one pixel only if it is already
/// registered. An unregistered classic picture is not invented here.
///
/// @param path the picture
/// @param setting what the picture is asked to honour
/// @return false when the picture is refused or the classic picture is not
///     registered; the classic picture then draws
bool engine_admit(Path path, Setting setting);

/// The picture the engine session is drawing.
///
/// @return the picture whose resources are up
Path engine_drawing();

/// The latest setting the engine session refused.
///
/// @return the refusal
Refusal engine_refusal();

/// Draws `prepared` with the picture registered on the engine session for
/// `path`.
///
/// A view whose width and height are both non-zero sizes the picture. A view
/// of no size does not resize it, so a frame cannot resize the session to
/// nothing and back. When nothing is open and the view has no size, the
/// classic picture is opened at one pixel so a picture can come up; that
/// size is not the frame's. The seam does not read `prepared`. `run` is left
/// null. The registered draw reads `prepared`.
///
/// @param path the picture
/// @param view the view size, in pixels; zeroes leave an open session's size
/// @param prepared the frame the picture's draw reads; null when it needs none
/// @return false when the picture is not admitted
bool present(Path path, View view, const void* prepared);

} // namespace oa::present::renderer
