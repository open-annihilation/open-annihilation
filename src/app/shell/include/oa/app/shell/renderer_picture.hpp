// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Which picture a built-in renderer enters, and how the game registers it
// on the renderer seam. The seam holds one classic slot and one live slot.
// Software and Hardware 2D enter the classic slot. Full 3D enters the live
// slot. While Full 3D draws the battlefield on the card, the executor is
// registered on the classic slot beside the live picture. Capabilities are that renderer's row of
// renderer_table; this file holds none of its own.

#pragma once

#include "oa/present/renderer.hpp"
#include "oa/ui/engine_settings.hpp"

namespace oa::app {

/// The picture a built-in renderer enters.
///
/// Software and Hardware 2D enter the classic picture. Full 3D enters the
/// live picture.
///
/// @param renderer the built-in renderer
/// @return the path its picture is registered on
oa::present::renderer::Path picture_path(oa::ui::engine_settings::Renderer renderer) noexcept;

/// Registers `renderer` on its picture's path. The capabilities hook reports
/// that renderer's row of renderer_table. The caller's other hooks are kept.
///
/// @param session the session
/// @param renderer the built-in renderer
/// @param hooks context, resources, draw and teardown; capabilities is replaced
void bind_picture(
    oa::present::renderer::Session& session,
    oa::ui::engine_settings::Renderer renderer,
    oa::present::renderer::Hooks hooks
);

/// Registers `renderer`'s capabilities on `path` of the engine session.
/// The same context, draw and resource hooks are left in place, so a frame
/// does not tear the picture down to register it again.
///
/// @param path the slot
/// @param renderer whose row the capabilities hook reports
/// @param hooks context, resources, draw and teardown; capabilities is replaced
void bind_engine_path(
    oa::present::renderer::Path path,
    oa::ui::engine_settings::Renderer renderer,
    oa::present::renderer::Hooks hooks
);

/// What the turned view's other module draws, which only checks still build
/// frames with: Full 3D's row without the materials a pack programs and
/// without the turned view placed on the card or a pack's models.
///
/// @return the claims
[[nodiscard]] oa::present::renderer::Capabilities other_turned_module_claims() noexcept;

/// Registers the turned view on the live picture of the engine session, as
/// bind_engine_path does for Full 3D.
///
/// @param hooks context, resources, draw and teardown; capabilities is replaced
/// @param other_module the turned view's other module builds the frame, and
///     the capabilities hook reports other_turned_module_claims
void bind_engine_live_path(oa::present::renderer::Hooks hooks, bool other_module);

/// Registers `renderer` on the engine session's picture for it, when the
/// renderer has changed. Software and Hardware 2D also drop the live slot.
///
/// @param renderer the renderer now chosen
void note_engine_picture(oa::ui::engine_settings::Renderer renderer);

/// Drops the live picture from the engine session.
void clear_engine_live_picture();

/// The name of the picture the engine session is drawing, from that session's
/// own record. A live picture is named by the built-in renderer registered
/// on it. Software and Hardware 2D are named by their own captions. A live
/// renderer registered on the classic path, which is how the card draws a
/// classic frame, is named classic.
///
/// @return a word that stays valid for the life of the program
[[nodiscard]] std::string_view engine_picture_name() noexcept;

/// Whether `renderer` claims `setting`.
///
/// When that renderer is the one registered on its picture's path, the
/// answer is the seam's claim. Otherwise it is that renderer's row of
/// renderer_table, which is what the registration reports.
///
/// @param renderer the built-in renderer
/// @param setting the setting
/// @return true when the renderer can honour the setting
bool engine_picture_supports(
    oa::ui::engine_settings::Renderer renderer, oa::present::renderer::Setting setting
) noexcept;

/// Records that a picture's resources came up. Makes nothing: the picture's
/// own code makes its device, at the moment it already did.
///
/// @param context the picture's state; unused
/// @param view the view size, in pixels; unused
/// @return true
bool picture_resources(void* context, oa::present::renderer::View view);

/// Records that a picture's resources changed size. Makes nothing.
///
/// @param context the picture's state; unused
/// @param view the view size, in pixels; unused
/// @return true
bool picture_resize(void* context, oa::present::renderer::View view);

/// Records that a picture's resources went down. Releases nothing: the
/// picture's own code releases its device, at the moment it already did.
///
/// @param context the picture's state; unused
void picture_teardown(void* context);

} // namespace oa::app
