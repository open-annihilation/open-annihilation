// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/present/model/overlay.hpp"

namespace oa::kingdoms::present::model {

/// Match-owned resources for the indexed model layers. Cache links are byte offsets.
/// Pictures handed to the drawing device instead use its own pixel references.
struct IndexedLayers {
    const ModelOverlay& scene;
    ModelMesh pose;
    ObjectPictures& cache;
    core::HandlerDrawHooks draw;
    core::PictureTiles tiles;
    oa_ref32 blue{};
    oa_ref32 owner{};
    void* context{};
    /// Binds or refreshes a layer's device texture in the owning palette.
    void (*upload)(void*, KingdomsModelLayer&, oa_ref32, uint8_t){};

    /// Enters the active drawing device.
    [[nodiscard]] oa_ref32 acquire() const;
    /// Leaves the active drawing device.
    void leave() const;
    /// Looks up a texture capability.
    [[nodiscard]] int32_t query(oa_ref32 device, int32_t selector) const;
    /// Sets the blend or sampling rule.
    void state(oa_ref32 device, int32_t mode) const;
    /// Rebuilds the cast shadow.
    void shadow();
    /// Refreshes one body layer.
    void layer(bool cached, int32_t detail);
    /// Updates both stored extents together.
    void bounds(int32_t detail) const;
    /// Measures a pair of body or caster rectangles.
    void
    measure(core::PictureRect& first, core::PictureRect& second, int32_t detail, bool caster) const;
    /// Acquires a new two-plane cache block.
    void size(KingdomsModelLayer& target, const core::PictureRect& rect) const;
    /// Resolves a cached image for access through the match's pixel store.
    [[nodiscard]] core::Picture picture(const KingdomsModelLayer& target) const;
    /// Projects the caster onto a cleared layer.
    void project(const KingdomsModelLayer& target) const;
    /// Paints the current pose with the selected team and lighting.
    void mesh(const KingdomsModelLayer& target, uint8_t seat, bool lit, bool cached) const;
    /// Seeds the moving layer with the overlapping first-layer depths.
    void copy_depth() const;
    /// Copies the cached colour image for the construction effect.
    void copy_shimmer() const;
    /// Remaps the working copy of the unit for this simulation tick.
    void shimmer(const KingdomsModelLayer& target, uint32_t tick) const;
    /// Replaces non-key samples with a uniform index.
    void mask(const KingdomsModelLayer& target, uint8_t value) const;
    /// Applies the underwater remap.
    void tint(const KingdomsModelLayer& target, uint8_t threshold) const;
    /// Removes pixels below the raised body.
    void erase(const KingdomsModelLayer& target, uint8_t threshold) const;
    /// Compresses a cached image only if it shrinks.
    [[nodiscard]] bool pack(const KingdomsModelLayer& target) const;
    /// Registers a refreshed texture.
    void bind(KingdomsModelLayer& target, oa_ref32 palette, bool packed) const;
    /// Submits one layer to the current display.
    void quad(KingdomsModelLayer& target, core::PicturePoint at, uint8_t alpha) const;
};

} // namespace oa::kingdoms::present::model
