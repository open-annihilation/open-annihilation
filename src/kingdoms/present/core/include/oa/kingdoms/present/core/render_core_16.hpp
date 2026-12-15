// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Blending and colour keys for software picture draws.
#pragma once

#include "oa/kingdoms/core/ui.h"

#include <filesystem>
#include <span>
#include <string_view>

namespace oa::kingdoms::present::core {

/// Lists the software picture state routines still awaiting implementation.
/// @return an empty list
[[nodiscard]] std::span<const std::string_view> pending_render_core_16() noexcept;

struct DisplayMode;
struct ModeHooks;
struct SoftwareHooks;
struct SurfaceDescription;

/// Changes the drawing state shared by indexed and truecolour pictures.
struct SoftwareBackend {
    KingdomsSoftwareBackend& record;

    /// Selects blending or toggles colour keying independently of blending.
    /// Other codes leave the drawing state unchanged.
    /// @param state 4 for copy, 5 for average, 6 for weighted blend, 7 to ignore keys or 8 to use them
    void set_state(int32_t state) noexcept;

    /// Sets the transparent sample without changing whether keying is enabled.
    /// @param rgb packed RGB colour with red in bits 16 to 23, green in 8 to 15 and blue in 0 to 7
    void set_color16(uint32_t rgb) noexcept;

    /// Sets the transparent palette index without changing whether keying is enabled.
    /// @param index palette index in the low byte
    void set_color8(uint32_t index) noexcept;

    /// Sets up software drawing and starts cursor updates before installing the span table.
    /// @param[in,out] backend display to initialize
    /// @param[in,out] hooks draw operations and worker start
    /// @return the initialized backend
    static KingdomsSoftwareBackend&
    construct(KingdomsSoftwareBackend& backend, SoftwareHooks& hooks);
    /// Clears device and cursor references while retaining clipping and the cursor position.
    /// @param[in,out] backend current display
    static void reset_fields(KingdomsSoftwareBackend& backend) noexcept;
    /// Requests a worker stop and releases the display after at most twenty waits.
    /// @param[in,out] backend display to close
    /// @param[in,out] hooks worker and device operations
    static void destroy(KingdomsSoftwareBackend& backend, SoftwareHooks& hooks);
    /// Toggles window and full-screen drawing when the requested mode differs.
    /// @param[in,out] backend current display
    /// @param[in,out] hooks display operations and lock
    /// @param flag zero to toggle, one for full screen, two for windowed
    /// @return one if unchanged, zero for an invalid request, otherwise the full reopen result
    [[nodiscard]] static uint32_t
    set_mode_flag(KingdomsSoftwareBackend& backend, SoftwareHooks& hooks, uint32_t flag);
    /// Changes the pixel dimensions while keeping the depth.
    /// @param[in,out] backend current display
    /// @param[in,out] hooks display operations and lock
    /// @param width new width in pixels
    /// @param height new height in pixels
    /// @return the size change result
    [[nodiscard]] static uint32_t
    resize(KingdomsSoftwareBackend& backend, SoftwareHooks& hooks, int32_t width, int32_t height);
    /// Reopens a display only when dimensions or depth change.
    /// @param[in,out] backend current display
    /// @param[in,out] hooks display operations and lock
    /// @param width new width in pixels
    /// @param height new height in pixels
    /// @param depth new bits per pixel
    /// @return one if unchanged, otherwise the full reopen result
    [[nodiscard]] static uint32_t set_size(
        KingdomsSoftwareBackend& backend,
        SoftwareHooks& hooks,
        int32_t width,
        int32_t height,
        int32_t depth
    );
    /// Composes the cursor and presents the frame to the window or a locked surface.
    /// @param[in,out] backend current display
    /// @param[in,out] hooks display operations and lock
    static void present(KingdomsSoftwareBackend& backend, SoftwareHooks& hooks);
    /// Reports the software renderer's texture capabilities.
    /// @param selector texture constraint or feature to query
    /// @return zero for absent features, one for enabled features and minimum sizes, or the maximum dimension or aspect ratio
    [[nodiscard]] static int32_t query_value(int32_t selector) noexcept;

    /// Lists 16-bit display modes in desktop size order or device enumeration order.
    /// @param backend current renderer and active frame dimensions
    /// @param[out] modes storage for the eight window sizes or the device's mode list
    /// @param hooks desktop and device operations
    /// @return number of accepted modes, or zero when enumeration fails
    [[nodiscard]] static uint32_t enum_modes(
        const KingdomsSoftwareBackend& backend, std::span<DisplayMode> modes, const ModeHooks& hooks
    );
    /// Saves the frame as a bottom-up bitmap.
    ///
    /// @param backend the draw settings for this frame
    /// @param frame the resolved frame of packed 16-bit samples
    /// @param path the file to create or replace
    /// @return one if the file opened, zero otherwise
    /// @quirk Scan lines contain exactly three bytes per pixel with no padding.
    [[nodiscard]] static uint32_t write_bmp(
        const KingdomsSoftwareBackend& backend,
        std::span<const uint8_t> frame,
        const std::filesystem::path& path
    );

    /// Reads a rectangle into consecutive packed rows without clipping.
    ///
    /// @param backend the draw settings supplying the source pitch
    /// @param frame the resolved frame of packed 16-bit samples
    /// @param x the starting column in pixels
    /// @param y the starting row in pixels
    /// @param width the number of pixels per row
    /// @param rows the number of rows to read
    /// @param[out] destination the space for the requested rectangle
    static void read_rect(
        const KingdomsSoftwareBackend& backend,
        std::span<const uint8_t> frame,
        int32_t x,
        int32_t y,
        uint32_t width,
        int32_t rows,
        std::span<uint8_t> destination
    ) noexcept;

    /// Copies packed frame rows to the locked display, leaving pitch padding untouched.
    ///
    /// @param backend the draw settings supplying the row width
    /// @param frame the resolved frame of packed 16-bit samples
    /// @param surface the locked display's row count, byte pitch and pixel reference
    /// @param[out] destination the resolved first row with room for all rows at the given pitch
    static void copy_rows(
        const KingdomsSoftwareBackend& backend,
        std::span<const uint8_t> frame,
        const SurfaceDescription& surface,
        std::span<uint8_t> destination
    ) noexcept;

    /// Expands 1-5-5-5 samples into a locked 5-6-5 display in groups of two or four.
    ///
    /// @param backend the draw settings supplying the row width
    /// @param frame the resolved frame of packed 16-bit samples
    /// @param surface the locked display's row count and byte pitch
    /// @param[out] destination the resolved first row with room for all rows at the given pitch
    /// @param paired whether to read two pixel pairs before each store
    /// @quirk The low green bit stays clear and only complete groups are written.
    static void convert_rows(
        const KingdomsSoftwareBackend& backend,
        std::span<const uint8_t> frame,
        const SurfaceDescription& surface,
        std::span<uint8_t> destination,
        bool paired = true
    ) noexcept;
};

} // namespace oa::kingdoms::present::core
