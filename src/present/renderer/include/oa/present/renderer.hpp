// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The path from a prepared frame to the renderer that draws it: what the
// renderer can do, the resources it keeps, the draw and the teardown.
// Presentation reads the frame. It does not write the simulation.

#pragma once

#include <cstdint>
#include <string_view>
#include <type_traits>

namespace oa::present::renderer {

/// Which picture draws. Classic is the view the game opens on. Live is the
/// turned view drawn on the card.
enum class Path : uint8_t {
    classic,
    live,
};

/// What a renderer can do. Each field is its own claim. A picture that
/// draws on the card does not, by that alone, have programmable materials.
struct Capabilities {
    /// The picture is drawn on the graphics card.
    bool uses_card{};
    /// The battlefield itself is drawn on the card.
    bool draws_battlefield{};
    /// The turned view is available.
    bool turned_view{};
    /// The picture keeps a depth buffer.
    bool depth_buffers{};
    /// Materials are chosen per draw by a program on the card.
    bool programmable_materials{};
    /// Hot ground and weapons shimmer.
    bool heat_distortion{};
    /// The optional weapon, nanolathe and wreck lights are drawn.
    bool effects{};
};

/// A setting a picture is asked to honour. `none` asks only to draw the
/// picture, which every registered renderer can do.
enum class Setting : uint8_t {
    none,
    uses_card,
    battlefield_on_card,
    turned_view,
    depth_buffers,
    programmable_materials,
    heat_distortion,
    effects,
};

/// The size of the view a renderer keeps resources for, in pixels.
struct View {
    uint32_t width{};
    uint32_t height{};
};

/// One prepared frame. The seam does not read `prepared`. The registered
/// draw may call `run` to draw it.
struct Scene {
    /// The picture the frame was prepared for.
    Path path{Path::classic};
    /// The view the frame was prepared at, in pixels.
    View view{};
    /// The frame the path prepared. Null when there is nothing beside `run`.
    const void* prepared{};
    /// Draws `prepared`. Null when the renderer draws `prepared` itself.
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
    /// Draws `scene`. Null draws nothing.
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
/// thread that draws.
class Session {
  public:

    /// Replaces the registration of `path`. Resources already up are released
    /// first.
    ///
    /// @param path the picture
    /// @param hooks the operations; a null operation is skipped
    void add(Path path, Hooks hooks);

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
    /// not called here; the registered draw calls it when that is how it draws.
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

/// How many times `path`'s registered draw has run in this process.
///
/// @param path the picture
/// @return the count; zero for a picture that is not classic or live
uint64_t engine_draw_count(Path path);

/// Asks the engine session to admit `path` for `setting`, opening the
/// classic picture first when nothing is open.
///
/// @param path the picture
/// @param setting what the picture is asked to honour
/// @return false when the picture is refused; the classic picture then draws
bool engine_admit(Path path, Setting setting);

/// The picture the engine session is drawing.
///
/// @return the picture whose resources are up
Path engine_drawing();

/// The latest setting the engine session refused.
///
/// @return the refusal
Refusal engine_refusal();

/// Releases the engine session's resources. The registrations stay.
void release_engine_for_tests();

/// Binds the engine's classic and live pictures, opens or resizes to `view`,
/// and admits `path` to draw that picture.
///
/// @param path the picture
/// @param view the view size, in pixels
/// @return false when `path` is refused or its resources do not come up
bool prepare_engine(Path path, View view);

/// Draws `scene` with the picture the engine session has admitted.
///
/// @param scene the prepared frame
void draw_engine(const Scene& scene);

/// Draws one prepared frame through the renderer registered for `path`.
///
/// The frame runs inside that renderer's draw. A path that is not admitted
/// draws nothing, and `draw` is not run.
///
/// @tparam Draw the prepared frame's type
/// @param path the picture
/// @param view the view size, in pixels
/// @param draw the prepared frame; it runs on the calling thread
template <class Draw>
void through(Path path, View view, Draw&& draw) {
    if (!prepare_engine(path, view))
        return;
    using Body = std::remove_reference_t<Draw>;
    Scene scene;
    scene.path = path;
    scene.view = view;
    // The frame is mutable for the renderer that draws it. The seam does not write it.
    scene.prepared = &draw;
    scene.run = [](const void* prepared) { (*static_cast<Body*>(const_cast<void*>(prepared)))(); };
    draw_engine(scene);
}

} // namespace oa::present::renderer
