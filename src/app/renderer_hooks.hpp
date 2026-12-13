// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The built-in renderers as the app drives them: one entry each, in the
// order of renderer_table, with the hooks the app calls on it. The app owns
// selection (renderer_registry.hpp), input and fallback
// (Runtime::update_render_tier); a renderer owns its graphics resources.
//
// Each renderer builds on the one it falls back to: its attach makes what it
// adds over that one, which is up already, and its detach releases only
// that. Switching from one renderer to another detaches, from the top down,
// every renderer up that the new one does not build on, then attaches, from
// the bottom up, every one it builds on that is not up. Hardware 2D adds the
// accelerated presentation over Software, Legacy 3D the battlefield drawn on
// the card over Hardware 2D, Full 3D the turned view placed on the card over
// Legacy 3D's processor placement.
#pragma once

#include "oa/app/shell/renderer_registry.hpp"

#include <span>

namespace oa::app {

class Runtime;

/// A built-in renderer's entry: what renderer_table says of it and its hooks.
struct RendererHooks {
    /// Its word, caption, capabilities and fallback.
    const oa::ui::engine_settings::RendererInfo* info{};
    /// The availability probe: whether it can draw with what the machine and
    /// the run offer now.
    bool (*available)(const renderer_registry::Offer& offer) noexcept {};
    /// Tells whether what it adds over its fallback is up.
    bool (*up)(const Runtime& runtime) noexcept {};
    /// Creates or attaches what it adds over its fallback.
    void (*attach)(Runtime& runtime){};
    /// Its part of each frame it, or a renderer that builds on it, draws,
    /// before the frame is composed; null for none.
    void (*frame)(Runtime& runtime){};
    /// Releases what attach made, leaving its fallback's.
    void (*detach)(Runtime& runtime){};
};

/// Returns the built-in renderers, in the order of renderer_table.
///
/// @return one entry for each renderer
[[nodiscard]] std::span<const RendererHooks> built_in_renderers() noexcept;

/// Returns a renderer's entry.
///
/// @param renderer the renderer
/// @return its entry among built_in_renderers
[[nodiscard]] const RendererHooks&
renderer_hooks(oa::ui::engine_settings::Renderer renderer) noexcept;

} // namespace oa::app
