// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Software display creation, cursor composition, frame transfer and capture.
#include "oa/kingdoms/present/core.hpp"
#include "oa/kingdoms/present/core/require_hook.hpp"
#include "oa/base/bytes.hpp"

#include <array>
#include <cstring>
#include <fstream>
#include <limits>
#include <memory>
#include <type_traits>
#include <vector>

namespace oa::kingdoms::present::core {

std::span<const std::string_view> pending_render_core_15() noexcept {
    return {};
}

DrawSettings draw_settings(const KingdomsSoftwareBackend& backend) noexcept {
    DrawSettings fields{};
    static_assert(sizeof fields == sizeof backend.draw.block_before_marks);
    std::memcpy(static_cast<void*>(&fields), backend.draw.block_before_marks, sizeof fields);
    return fields;
}

uint8_t fullscreen(const KingdomsSoftwareBackend& backend) noexcept {
    DrawFlags fields{};
    static_assert(sizeof fields == sizeof backend.draw.block_between_marks);
    std::memcpy(static_cast<void*>(&fields), backend.draw.block_between_marks, sizeof fields);
    return fields.fullscreen;
}

SoftwareFields software_fields(const KingdomsSoftwareBackend& backend) noexcept {
    SoftwareFields fields{};
    static_assert(sizeof fields.display == sizeof backend.block_after_words);
    static_assert(sizeof fields.frame == sizeof backend.block_after_sample_key);
    std::memcpy(
        static_cast<void*>(&fields.display), backend.block_after_words, sizeof fields.display
    );
    std::memcpy(
        static_cast<void*>(&fields.frame), backend.block_after_sample_key, sizeof fields.frame
    );
    return fields;
}

void set_software_fields(KingdomsSoftwareBackend& backend, const SoftwareFields& fields) noexcept {
    std::memcpy(backend.block_after_words, &fields.display, sizeof fields.display);
    std::memcpy(backend.block_after_sample_key, &fields.frame, sizeof fields.frame);
}

namespace {
/// Resolves an address in the renderer's storage.
uint8_t* display_bytes(const PictureAccess& access, oa_ref32 ref) {
    return require_hook(access.resolve, "display storage", not_implemented)(access.context, ref);
}

/// Reads a word from the current slot of a display table.
uint32_t selected_word(const PictureAccess& access, oa_ref32 table, int32_t index) {
    return base::bytes::load_le32(
        display_bytes(access, table) + static_cast<uint32_t>(index) * sizeof(uint32_t)
    );
}

enum class DisplayKind : uint32_t { software = 1, wide = 2, card = 3, screen = 4 };

/// Allocates exactly the selected renderer, or reuses the caller's display.
KingdomsDrawPrefix& new_display(FactoryHooks& hooks, DisplayKind kind, oa_ref32 fallback) {
    switch (kind) {
    case DisplayKind::software: {
        auto* backend = new KingdomsSoftwareBackend{};
        return SoftwareBackend::construct(*backend, hooks.software).draw;
    }
    case DisplayKind::wide: {
        auto* backend = new KingdomsSoftwareMmxBackend{};
        require_hook(hooks.wide, "SoftwareMmxBackend::construct", not_implemented)(
            hooks.context, *backend
        );
        return backend->draw;
    }
    case DisplayKind::card: {
        auto* backend = new KingdomsCardBackend{};
        require_hook(hooks.card, "card renderer", not_implemented)(hooks.context, *backend);
        return backend->draw;
    }
    case DisplayKind::screen: {
        auto* backend = new KingdomsFullScreenBackend{};
        require_hook(hooks.screen, "full-screen renderer", not_implemented)(
            hooks.context, *backend
        );
        return backend->draw;
    }
    }
    return *reinterpret_cast<KingdomsDrawPrefix*>(display_bytes(hooks.access, fallback));
}

/// Looks up the options after construction and discards the display if opening fails.
template <class Open>
KingdomsDrawPrefix* open_display(
    const KingdomsRendererFactory& factory, FactoryHooks& hooks, oa_ref32 fallback, Open open
) {
    constexpr uint32_t full_screen_flag = 2;
    constexpr uint32_t release_memory = 1;
    const auto kind = selected_word(hooks.access, factory.mode_types, factory.mode_index);
    auto& display = new_display(hooks, static_cast<DisplayKind>(kind), fallback);
    const auto flags = selected_word(hooks.access, factory.mode_flags, factory.mode_index);
    const auto text = selected_word(hooks.access, factory.mode_texts, factory.mode_index);
    if (open(display, text, (flags & full_screen_flag) != 0))
        return &display;
    require_hook(hooks.destroy, "discard display", not_implemented)(
        hooks.context, display, release_memory
    );
    return nullptr;
}
} // namespace

void RendererFactory::reset_mode_index(KingdomsRendererFactory& factory) noexcept {
    constexpr int32_t before_first = -1;
    factory.mode_index = before_first;
}

void RendererFactory::set_mask(KingdomsRendererFactory& factory, uint32_t mask) noexcept {
    factory.mask = mask;
    reset_mode_index(factory);
}

KingdomsDrawPrefix* RendererFactory::create_backend(
    const KingdomsRendererFactory& factory,
    FactoryHooks& hooks,
    oa_ref32 instance,
    oa_ref32 window,
    int32_t width,
    int32_t height,
    int32_t depth,
    oa_ref32 extra
) {
    return open_display(
        factory, hooks, extra, [&](KingdomsDrawPrefix& display, oa_ref32 text, uint32_t full) {
            return require_hook(hooks.init, "open display", not_implemented)(
                hooks.context, display, instance, window, text, width, height, depth, extra, full
            );
        }
    );
}

KingdomsDrawPrefix* RendererFactory::create_sized(
    const KingdomsRendererFactory& factory,
    FactoryHooks& hooks,
    oa_ref32 instance,
    oa_ref32 window,
    int32_t width,
    int32_t height,
    int32_t depth
) {
    return open_display(
        factory,
        hooks,
        static_cast<oa_ref32>(depth),
        [&](KingdomsDrawPrefix& display, oa_ref32 text, uint32_t full) {
            return require_hook(hooks.init_sized, "open sized display", not_implemented)(
                hooks.context, display, instance, window, text, width, height, depth, full
            );
        }
    );
}

void SoftwareBackend::reset_fields(KingdomsSoftwareBackend& backend) noexcept {
    constexpr uint32_t initial_mode = 2;
    auto fields = software_fields(backend);
    std::memset(fields.frame.counts, 0, sizeof fields.frame.counts);
    fields.display.window_dc = fields.display.memory_dc = fields.display.driver =
        fields.display.device = 0;
    fields.display.primary = fields.display.back = fields.display.convert = fields.display.bitmap =
        0;
    fields.display.frame = fields.display.allocation = 0;
    backend.blend_enabled = backend.weighted_blend = 0;
    backend.key_enabled = backend.index_key = 0;
    backend.sample_key = 0;
    fields.frame.mode = initial_mode;
    fields.frame.stop = 0;
    std::memset(fields.frame.saved, 0, sizeof fields.frame.saved);
    fields.frame.cursor = 0;
    fields.frame.next.texture = 0;
    set_software_fields(backend, fields);
}

KingdomsSoftwareBackend&
SoftwareBackend::construct(KingdomsSoftwareBackend& backend, SoftwareHooks& hooks) {
    (void)DrawBackend::construct(backend.draw, hooks.draw_calls);
    backend.draw.calls = hooks.software_calls;
    reset_fields(backend);
    constexpr uint32_t default_stack = 0;
    require_hook(hooks.start_worker, "start cursor worker", not_implemented)(
        hooks.context, backend, default_stack
    );
    auto fields = software_fields(backend);
    constexpr auto rows = std::extent_v<decltype(fields.display.spans)>;
    fields.display.spans[0][0] = hooks.copy_indexed;
    for (size_t i = 1; i < rows; ++i)
        fields.display.spans[i][0] = hooks.blend_span;
    for (size_t i = 0; i < rows; ++i)
        fields.display.spans[i][2] = hooks.blend_span;
    for (size_t i = 0; i < rows; ++i)
        fields.display.spans[i][4] = hooks.indexed_span;
    for (size_t i = 0; i < rows; ++i)
        fields.display.spans[i][6] = hooks.scaled_span;
    for (size_t i = 0; i < rows; ++i)
        fields.display.spans[i][1] = hooks.sample_span;
    for (size_t i = 0; i < rows; ++i)
        fields.display.spans[i][3] = hooks.sample_span;
    for (size_t i = 0; i < rows; ++i)
        fields.display.spans[i][5] = hooks.skip_span;
    for (size_t i = 0; i < rows; ++i)
        fields.display.spans[i][7] = hooks.skip_span;
    set_software_fields(backend, fields);
    return backend;
}

void SoftwareBackend::destroy(KingdomsSoftwareBackend& backend, SoftwareHooks& hooks) {
    constexpr int32_t wait_limit = 20;
    constexpr uint32_t wait_ms = 1;
    backend.draw.calls = hooks.software_calls;
    auto fields = software_fields(backend);
    fields.frame.stop = 1;
    set_software_fields(backend, fields);
    for (int32_t i = 0; software_fields(backend).frame.stop && i < wait_limit; ++i)
        require_hook(hooks.sleep, "wait for cursor worker", not_implemented)(
            hooks.context, backend, wait_ms
        );
    render_log_blend_mode(backend, hooks);
    backend.draw.calls = hooks.draw_calls;
}

namespace {
constexpr auto saved_planes = std::extent_v<decltype(SoftwareFrame::saved)>;

/// Returns an owned frame or cursor plane to the renderer.
void drop_plane(const PictureAccess& access, oa_ref32 plane) {
    if (plane)
        delete[] display_bytes(access, plane);
}
} // namespace

void render_log_blend_mode(KingdomsSoftwareBackend& backend, SoftwareHooks& hooks) {
    constexpr uint32_t normal_window = 12;
    const auto window = draw_settings(backend).window;
    auto fields = software_fields(backend);
    if (fullscreen(backend) && fields.display.frame) {
        drop_plane(hooks.access, fields.display.allocation);
        fields.display.frame = fields.display.allocation = 0;
        set_software_fields(backend, fields);
    }
    if (fields.display.driver) {
        const auto release = require_hook(hooks.release, "release display object", not_implemented);
        if (fields.display.back)
            release(hooks.context, fields.display.back);
        if (fields.display.primary)
            release(hooks.context, fields.display.primary);
        if (fields.display.device) {
            require_hook(hooks.normal, "restore window", not_implemented)(
                hooks.context, fields.display.device, window, normal_window
            );
            release(hooks.context, fields.display.device);
        }
        release(hooks.context, fields.display.driver);
        fields.display.back = fields.display.primary = fields.display.device =
            fields.display.driver = 0;
        set_software_fields(backend, fields);
    }
    if (fields.display.bitmap)
        require_hook(hooks.delete_bitmap, "delete bitmap", not_implemented)(
            hooks.context, fields.display.bitmap
        );
    if (fields.display.memory_dc)
        require_hook(hooks.delete_dc, "delete drawing context", not_implemented)(
            hooks.context, fields.display.memory_dc
        );
    if (fields.display.window_dc)
        require_hook(hooks.release_dc, "release window context", not_implemented)(
            hooks.context, window, fields.display.window_dc
        );
    for (size_t i = 0; i < saved_planes; ++i)
        drop_plane(hooks.access, fields.frame.saved[i]);
    std::memset(fields.frame.saved, 0, sizeof fields.frame.saved);
    set_software_fields(backend, fields);
    drop_plane(hooks.access, fields.frame.cursor);
    fields.frame.cursor = 0;
    set_software_fields(backend, fields);
}

namespace {
/// Keeps nested display calls from waking waiters until the outer call finishes.
class DisplayGuard {
  public:

    explicit DisplayGuard(PaletteLock& lock) : lock_(lock) {
        constexpr uint32_t renderer = 0x1234;
        const auto& h = lock_.hooks;
        const auto exchange = require_hook(h.exchange, "exchange display lock", not_implemented);
        while (exchange(h.context, renderer)) {
            if (lock_.owner == renderer)
                return;
            require_hook(h.wait, "wait for display", not_implemented)(h.context);
        }
        lock_.owner = renderer;
        acquired_ = true;
    }

    ~DisplayGuard() {
        if (!acquired_)
            return;
        const auto& h = lock_.hooks;
        lock_.owner = 0;
        h.exchange(h.context, 0);
        require_hook(h.signal, "signal display", not_implemented)(h.context);
    }

  private:

    PaletteLock& lock_;
    bool acquired_{};
};

/// Tears down the previous device before passing the requested settings to the display.
uint32_t
reopen_display(KingdomsSoftwareBackend& backend, SoftwareHooks& hooks, const DrawSettings* size) {
    DisplayGuard guard(hooks.lock);
    render_log_blend_mode(backend, hooks);
    SoftwareBackend::reset_fields(backend);
    const auto settings = draw_settings(backend);
    const auto& dimensions = size ? *size : settings;
    const uint32_t full = size ? fullscreen(backend) : !fullscreen(backend);
    return require_hook(hooks.rebuild, "reopen software display", not_implemented)(
        hooks.context,
        backend,
        settings.instance,
        settings.window,
        0,
        dimensions.width,
        dimensions.height,
        dimensions.depth,
        full
    );
}
} // namespace

uint32_t SoftwareBackend::set_mode_flag(
    KingdomsSoftwareBackend& backend, SoftwareHooks& hooks, uint32_t flag
) {
    constexpr uint32_t toggle = 0, full = 1, window = 2;
    switch (flag) {
    case toggle:
        break;
    case full:
        if (fullscreen(backend))
            return 1;
        break;
    case window:
        if (!fullscreen(backend))
            return 1;
        break;
    default:
        return 0;
    }
    return reopen_display(backend, hooks, nullptr);
}

uint32_t SoftwareBackend::resize(
    KingdomsSoftwareBackend& backend, SoftwareHooks& hooks, int32_t width, int32_t height
) {
    return set_size(backend, hooks, width, height, draw_settings(backend).depth);
}

uint32_t SoftwareBackend::set_size(
    KingdomsSoftwareBackend& backend,
    SoftwareHooks& hooks,
    int32_t width,
    int32_t height,
    int32_t depth
) {
    auto settings = draw_settings(backend);
    if (settings.width == width && settings.height == height && settings.depth == depth)
        return 1;
    settings.width = width;
    settings.height = height;
    settings.depth = depth;
    return reopen_display(backend, hooks, &settings);
}

namespace {
/// Allocates tightly packed 16-bit pixels and publishes the plane in the picture store.
oa_ref32 new_plane(const PictureAccess& access, uint32_t bytes) {
    auto plane = std::make_unique<uint8_t[]>(bytes);
    auto ref =
        require_hook(access.refer, "cursor plane", not_implemented)(access.context, plane.get());
    plane.release();
    return ref;
}

/// Reads the active cursor without taking a typed address into the draw prefix.
CursorShape current_shape(const KingdomsDrawPrefix& draw) {
    CursorShape shape{};
    static_assert(sizeof shape == sizeof draw.stored_words);
    std::memcpy(static_cast<void*>(&shape), draw.stored_words, sizeof shape);
    return shape;
}

/// Takes the signed displacement in the display's wrapping coordinate space.
int32_t displacement(int32_t position, int32_t origin) {
    return static_cast<int32_t>(static_cast<uint32_t>(position) - static_cast<uint32_t>(origin));
}

/// Resizes cursor planes on an extent change and saves the underlying pixels before drawing.
void compose_cursor(KingdomsSoftwareBackend& backend, SoftwareHooks& hooks) {
    auto fields = software_fields(backend);
    auto shape = current_shape(backend.draw);
    const auto next = fields.frame.next;
    if (!shape.texture && !next.texture)
        return;
    if (next.texture && next.texture != shape.texture) {
        if (next.width != shape.width || next.height != shape.height) {
            for (size_t i = 0; i < saved_planes; ++i)
                drop_plane(hooks.access, fields.frame.saved[i]);
            const uint32_t bytes =
                static_cast<uint32_t>(next.width) * static_cast<uint32_t>(next.height) * 2u;
            for (size_t i = 0; i < saved_planes; ++i)
                fields.frame.saved[i] = new_plane(hooks.access, bytes);
            fields.frame.phase = 0;
            drop_plane(hooks.access, fields.frame.cursor);
            fields.frame.cursor = new_plane(hooks.access, bytes);
            set_software_fields(backend, fields);
        }
        require_hook(hooks.store_cursor, "store cursor shape", not_implemented)(
            hooks.context, backend.draw, next
        );
        require_hook(hooks.prepare, "prepare cursor pixels", not_implemented)(
            hooks.context, backend
        );
        shape = current_shape(backend.draw);
        fields = software_fields(backend);
    }
    const auto settings = draw_settings(backend);
    int32_t left{}, top{}, x{}, y{};
    require_hook(hooks.origin, "get window origin", not_implemented)(
        hooks.context, settings.window, left, top
    );
    require_hook(hooks.position, "get cursor position", not_implemented)(hooks.context, x, y);
    fields.frame.cursor_x = displacement(x, left);
    fields.frame.cursor_y = displacement(y, top);
    set_software_fields(backend, fields);
    require_hook(hooks.save, "render_copy_clipped_pixels", not_implemented)(
        hooks.context, backend, fields.frame.saved[0], fields.display.frame, settings.width
    );
    if (fields.display.convert) {
        constexpr uint32_t blue = 31;
        const auto count = static_cast<int32_t>(
            static_cast<uint32_t>(shape.width) * static_cast<uint32_t>(shape.height)
        );
        auto* pixels = display_bytes(hooks.access, fields.frame.saved[0]);
        for (int32_t i = 0; i < count; ++i) {
            const auto sample = base::bytes::load_le16(pixels);
            base::bytes::store_le16(pixels, static_cast<uint16_t>(sample * 2u - (sample & blue)));
            pixels += sizeof(uint16_t);
        }
    }
    require_hook(hooks.paint, "render_copy_masked_pixels", not_implemented)(
        hooks.context,
        backend,
        0,
        fields.display.frame,
        displacement(fields.frame.cursor_x, shape.hot_x),
        displacement(fields.frame.cursor_y, shape.hot_y),
        settings.width,
        settings.height,
        settings.width
    );
}

/// Copies the frame through the window's drawing context.
void show_window(const DrawSettings& settings, oa_ref32 memory, SoftwareHooks& hooks) {
    constexpr uint32_t source_copy = 0xcc0020;
    constexpr uint32_t system_message = 0x1000;
    constexpr size_t message_bytes = 256;
    const auto dc = require_hook(hooks.get_dc, "get window context", not_implemented)(
        hooks.context, settings.window
    );
    if (!require_hook(hooks.blit, "copy window bitmap", not_implemented)(
            hooks.context, dc, settings.width, settings.height, memory, source_copy
        )) {
        std::array<char, message_bytes> message{};
        require_hook(hooks.format_error, "format display error", not_implemented)(
            hooks.context, system_message, message
        );
    }
    require_hook(hooks.release_dc, "release window context", not_implemented)(
        hooks.context, settings.window, dc
    );
}
} // namespace

void SoftwareBackend::present(KingdomsSoftwareBackend& backend, SoftwareHooks& hooks) {
    DisplayGuard guard(hooks.lock);
    if (backend.draw.draw_mark)
        compose_cursor(backend, hooks);
    const auto fields = software_fields(backend);
    const auto settings = draw_settings(backend);
    if (!fullscreen(backend)) {
        show_window(settings, fields.display.memory_dc, hooks);
        return;
    }
    constexpr uint32_t surface_lost = 0x887601c2;
    constexpr uint32_t wrong_mode = 0x8876024b;
    constexpr uint32_t wait_write_only = 0x21;
    constexpr uint32_t wait_for_flip = 1;
    if (require_hook(hooks.lost, "surface status", not_implemented)(
            hooks.context, fields.display.primary
        ) == surface_lost &&
        require_hook(hooks.restore, "restore surface", not_implemented)(
            hooks.context, fields.display.primary
        ) == wrong_mode)
        return;
    const auto page = fields.display.back ? fields.display.back : fields.display.primary;
    SurfaceDescription surface{};
    surface.size = sizeof surface;
    if (require_hook(hooks.lock_surface, "lock surface", not_implemented)(
            hooks.context, page, surface, wait_write_only
        ) < 0)
        return;
    const auto row_bytes = static_cast<uint32_t>(settings.width) * 2u;
    const std::span<const uint8_t> frame(
        display_bytes(hooks.access, fields.display.frame), row_bytes * surface.height
    );
    const std::span<uint8_t> destination(
        display_bytes(hooks.access, surface.pixels),
        surface.pitch < 0 ? row_bytes : static_cast<uint32_t>(surface.pitch) * surface.height
    );
    if (fields.display.convert)
        convert_rows(backend, frame, surface, destination);
    else
        copy_rows(backend, frame, surface, destination);
    require_hook(hooks.unlock, "unlock surface", not_implemented)(hooks.context, page);
    if (fields.display.back)
        require_hook(hooks.flip, "flip surface", not_implemented)(
            hooks.context, fields.display.primary, wait_for_flip
        );
}

namespace {

enum class TextureEncoding : uint32_t { rgb565 = 1, argb1555 = 2, argb4444 = 3, rgb332 = 4 };

/// Packs a direct colour sample into the software renderer's 1-5-5-5 layout.
uint16_t texture_colour(TextureEncoding encoding, uint32_t sample) {
    constexpr uint32_t alpha = 0x8000;
    constexpr uint32_t red_green_555 = 0x7fe0;
    constexpr uint32_t blue_555 = 0x1f;
    constexpr uint32_t red_444 = 0xf00;
    constexpr uint32_t green_444 = 0xf0;
    constexpr uint32_t blue_444 = 0xf;
    constexpr uint32_t red_332 = 0xe0;
    constexpr uint32_t green_332 = 0x1c;
    constexpr uint32_t blue_332 = 3;
    if (encoding == TextureEncoding::rgb565)
        return static_cast<uint16_t>(((sample >> 1) & red_green_555) | (sample & blue_555));
    if (encoding == TextureEncoding::argb4444)
        return static_cast<uint16_t>(
            (sample & alpha) | ((sample & red_444) << 3) | ((sample & green_444) << 2) |
            ((sample & blue_444) << 1)
        );
    return static_cast<uint16_t>(
        alpha | ((sample & red_332) << 7) | ((sample & green_332) << 5) | ((sample & blue_332) << 3)
    );
}

} // namespace

SoftwareTexture& render_build_texture(
    SoftwareTexture& texture,
    const PictureAccess& access,
    oa_ref32 source,
    uint32_t format,
    uint32_t width,
    uint32_t height,
    oa_ref32 palette,
    uint8_t copy_pixels
) {
    texture.width = width;
    texture.height = height;
    texture.format = format;
    texture.owns_pixels = copy_pixels != 0;
    if (!copy_pixels) {
        texture.samples = palette ? 0 : source;
        texture.indices = palette ? source : 0;
        texture.palette = palette;
        return texture;
    }

    constexpr uint32_t sample_bytes = sizeof(uint16_t);
    const uint32_t count = width * height;
    const uint32_t bytes = palette ? count : count * sample_bytes;
    auto pixels = std::make_unique<uint8_t[]>(bytes);
    const auto refer = require_hook(access.refer, "refer_texture_pixels", not_implemented);
    const auto resolve = require_hook(access.resolve, "resolve_texture_source", not_implemented);
    if (palette) {
        texture.samples = 0;
        texture.indices = refer(access.context, pixels.get());
        std::memcpy(pixels.get(), resolve(access.context, source), count);
        texture.palette = palette;
    } else {
        texture.indices = 0;
        texture.palette = 0;
        texture.samples = refer(access.context, pixels.get());
        const auto encoding = static_cast<TextureEncoding>(format);
        switch (encoding) {
        case TextureEncoding::argb1555:
            std::memcpy(pixels.get(), resolve(access.context, source), bytes);
            break;
        case TextureEncoding::rgb565:
        case TextureEncoding::argb4444:
        case TextureEncoding::rgb332: {
            const uint8_t* input = resolve(access.context, source);
            for (int32_t i = 0; i < static_cast<int32_t>(count); ++i) {
                const auto offset = static_cast<uint32_t>(i) * sample_bytes;
                const uint32_t sample = encoding == TextureEncoding::rgb332
                                            ? input[i]
                                            : oa::base::bytes::load_le16(input + offset);
                oa::base::bytes::store_le16(
                    pixels.get() + offset, texture_colour(encoding, sample)
                );
            }
            break;
        }
        }
    }
    pixels.release();
    return texture;
}

void render_release_flagged_pair(const SoftwareTexture& texture, const PictureAccess& access) {
    if (texture.owns_pixels) {
        if (texture.indices)
            delete[] require_hook(access.resolve, "resolve_texture_indices", not_implemented)(
                access.context, texture.indices
            );
        if (texture.samples)
            delete[] require_hook(access.resolve, "resolve_texture_samples", not_implemented)(
                access.context, texture.samples
            );
    }
}

void render_set_texture_palette(SoftwareTexture& texture, oa_ref32 palette) noexcept {
    texture.palette = palette;
}

namespace {

constexpr uint32_t display_depth = 16;
constexpr uint32_t display_buffer_bytes = 2;
constexpr uint32_t display_pair_bytes = 4;

/// Adds a 16-bit mode to the caller's bounded list.
void append_display_mode(
    std::span<DisplayMode> modes, uint32_t& count, uint32_t width, uint32_t height
) {
    if (count >= modes.size()) {
        std::fputs("Display mode list is full\n", stderr);
        std::abort();
    }
    modes[count] = {width, height, display_depth};
    ++count;
}

} // namespace

int32_t SoftwareBackend::query_value(int32_t selector) noexcept {
    constexpr int32_t maximum_width = 7;
    constexpr int32_t maximum_height = 8;
    constexpr int32_t minimum_width = 9;
    constexpr int32_t minimum_height = 10;
    constexpr int32_t maximum_aspect = 11;
    switch (selector) {
    case 3:
    case 5:
    case 6:
    case minimum_width:
    case minimum_height:
        return 1;
    case maximum_width:
    case maximum_height:
    case maximum_aspect:
        return std::numeric_limits<int32_t>::max();
    default:
        return 0;
    }
}

void render_append_sized_mode(
    std::span<DisplayMode> modes, uint32_t& count, uint32_t width, uint32_t height, int32_t budget
) {
    if (static_cast<int32_t>(width * height * display_pair_bytes) <= budget)
        append_display_mode(modes, count, width, height);
}

int32_t render_enum_display_modes(
    const SurfaceDescription& surface,
    std::span<DisplayMode> modes,
    uint32_t& count,
    uint32_t budget
) {
    if (surface.width * surface.height * display_pair_bytes < budget)
        append_display_mode(modes, count, surface.width, surface.height);
    return 1;
}

uint32_t SoftwareBackend::enum_modes(
    const KingdomsSoftwareBackend& backend, std::span<DisplayMode> modes, const ModeHooks& hooks
) {
    uint32_t count = 0;
    if (!fullscreen(backend)) {
        if (!hooks.metric)
            not_implemented("desktop metric");
        constexpr int32_t desktop_height = 1;
        constexpr int32_t desktop_width = 0;
        const auto height = static_cast<uint32_t>(hooks.metric(hooks.context, desktop_height));
        const auto width = static_cast<uint32_t>(hooks.metric(hooks.context, desktop_width));
        const auto budget = static_cast<int32_t>(height * width * display_pair_bytes);

        struct WindowSize {
            uint32_t width{};
            uint32_t height{};
        };

        constexpr WindowSize sizes[] = {
            {320, 240},
            {512, 384},
            {640, 480},
            {800, 600},
            {960, 720},
            {1024, 768},
            {1280, 1024},
            {1600, 1200}
        };
        for (const auto size : sizes)
            render_append_sized_mode(modes, count, size.width, size.height, budget);
        return count;
    }

    constexpr uint32_t mode_filter = 0x1021;
    constexpr uint32_t pixel_format_size = 32;
    constexpr uint32_t rgb_pixels = 0x40;
    constexpr uint32_t flipping_surface = 0x4218;
    constexpr uint32_t primary_surface = 0x0200;
    constexpr uint32_t video_memory = 0x4000;
    constexpr uint32_t local_video_memory = 0x10000000;
    constexpr uint32_t primary_caps = primary_surface | video_memory | local_video_memory;
    SurfaceDescription filter{};
    filter.size = sizeof(SurfaceDescription);
    filter.flags = mode_filter;
    filter.back_buffers = 1;
    filter.format_size = pixel_format_size;
    filter.format_flags = rgb_pixels;
    filter.bit_count = display_depth;
    filter.caps = flipping_surface;
    uint32_t total = 0;
    uint32_t available = 0;
    if (!hooks.memory)
        not_implemented("display memory");
    hooks.memory(
        hooks.context, software_fields(backend).display.device, primary_caps, total, available
    );
    const auto settings = draw_settings(backend);
    const auto budget = total + static_cast<uint32_t>(settings.width) *
                                    static_cast<uint32_t>(settings.height) * display_buffer_bytes;
    if (!hooks.enumerate)
        not_implemented("display mode enumeration");
    const auto result = hooks.enumerate(
        hooks.context,
        software_fields(backend).display.device,
        0,
        filter,
        modes,
        count,
        budget,
        render_enum_display_modes
    );
    return result < 0 ? 0 : count;
}

namespace {

constexpr uint32_t frame_sample_bytes = sizeof(uint16_t);

/// Copies groups in forward order, reading one complete group before each store.
void copy_frame_row(
    const uint8_t* source, uint8_t* target, uint32_t bytes, uint32_t group
) noexcept {
    while (bytes >= group) {
        std::memmove(target, source, group);
        source += group;
        target += group;
        bytes -= group;
    }
    for (uint32_t i = 0; i < bytes; ++i)
        target[i] = source[i];
}

/// Expands two 1-5-5-5 samples while keeping their five blue bits in place.
uint32_t expand_display_pair(uint32_t samples) noexcept {
    constexpr uint32_t colors = 0x7fff7fff;
    constexpr uint32_t blues = 0x001f001f;
    return ((samples & colors) << 1) - (samples & blues);
}

} // namespace

uint32_t SoftwareBackend::write_bmp(
    const KingdomsSoftwareBackend& backend,
    std::span<const uint8_t> frame,
    const std::filesystem::path& path
) {
    std::ofstream file(path, std::ios::binary);
    if (!file)
        return 0;
    constexpr uint32_t file_header_size = 14;
    constexpr uint32_t info_header_size = 40;
    constexpr uint32_t file_size_field = 2;
    constexpr uint32_t pixels_field = 10;
    constexpr uint32_t width_field = 4;
    constexpr uint32_t height_field = 8;
    constexpr uint32_t planes_field = 12;
    constexpr uint32_t depth_field = 14;
    constexpr uint32_t image_size_field = 20;
    constexpr uint16_t planes = 1;
    constexpr uint16_t depth = 24;
    constexpr int32_t bits_per_byte = 8;
    constexpr uint32_t pixel_bytes = 3;
    constexpr unsigned red_shift = 7;
    constexpr unsigned green_shift = 2;
    constexpr unsigned blue_shift = 3;
    constexpr uint8_t channel_mask = 0xf8;
    std::array<uint8_t, file_header_size> header{'B', 'M'};
    file.write(reinterpret_cast<const char*>(header.data()), header.size());
    const auto settings = draw_settings(backend);
    const auto width = static_cast<uint32_t>(settings.width);
    const auto height = static_cast<uint32_t>(settings.height);
    const auto image_bits = static_cast<int32_t>(height * width * depth);
    std::array<uint8_t, info_header_size> info{};
    base::bytes::store_le32(info.data(), info_header_size);
    base::bytes::store_le32(info.data() + width_field, width);
    base::bytes::store_le32(info.data() + height_field, height);
    base::bytes::store_le16(info.data() + planes_field, planes);
    base::bytes::store_le16(info.data() + depth_field, depth);
    base::bytes::store_le32(
        info.data() + image_size_field, static_cast<uint32_t>(image_bits / bits_per_byte)
    );
    file.write(reinterpret_cast<const char*>(info.data()), info.size());
    base::bytes::store_le32(header.data() + pixels_field, static_cast<uint32_t>(file.tellp()));
    std::vector<uint8_t> line(width * pixel_bytes);
    for (int32_t y = settings.height; y > 0;) {
        --y;
        const auto* in = frame.data() + static_cast<uint32_t>(y) * width * frame_sample_bytes;
        auto out = line.begin();
        for (int32_t x = 0; x < settings.width; ++x) {
            const auto sample = base::bytes::load_le16(in);
            *out++ = static_cast<uint8_t>(sample << blue_shift);
            *out++ = static_cast<uint8_t>((sample >> green_shift) & channel_mask);
            *out++ = static_cast<uint8_t>((sample >> red_shift) & channel_mask);
            in += frame_sample_bytes;
        }
        file.write(
            reinterpret_cast<const char*>(line.data()), static_cast<std::streamsize>(line.size())
        );
    }
    base::bytes::store_le32(header.data() + file_size_field, static_cast<uint32_t>(file.tellp()));
    file.seekp(0);
    file.write(reinterpret_cast<const char*>(header.data()), header.size());
    return 1;
}

void SoftwareBackend::read_rect(
    const KingdomsSoftwareBackend& backend,
    std::span<const uint8_t> frame,
    int32_t x,
    int32_t y,
    uint32_t width,
    int32_t rows,
    std::span<uint8_t> destination
) noexcept {
    const auto pitch = static_cast<uint32_t>(draw_settings(backend).width);
    const auto bytes = width * frame_sample_bytes;
    for (int32_t i = 0; i < rows; ++i) {
        const auto row = static_cast<uint32_t>(y) + static_cast<uint32_t>(i);
        const auto start = (row * pitch + static_cast<uint32_t>(x)) * frame_sample_bytes;
        copy_frame_row(
            frame.data() + start,
            destination.data() + static_cast<uint32_t>(i) * bytes,
            bytes,
            sizeof(uint32_t)
        );
    }
}

void SoftwareBackend::copy_rows(
    const KingdomsSoftwareBackend& backend,
    std::span<const uint8_t> frame,
    const SurfaceDescription& surface,
    std::span<uint8_t> destination
) noexcept {
    constexpr uint32_t alignment_mask = 7;
    constexpr uint32_t wide_group = 2 * sizeof(uint64_t);
    const auto width = static_cast<uint32_t>(draw_settings(backend).width);
    const auto bytes = width * frame_sample_bytes;
    const bool aligned = ((surface.pixels | width) & alignment_mask) == 0;
    const uint32_t group = aligned ? wide_group : sizeof(uint32_t);
    for (uint32_t y = 0; y < surface.height; ++y) {
        const auto offset = static_cast<int32_t>(y * static_cast<uint32_t>(surface.pitch));
        copy_frame_row(frame.data() + y * bytes, destination.data() + offset, bytes, group);
    }
}

void SoftwareBackend::convert_rows(
    const KingdomsSoftwareBackend& backend,
    std::span<const uint8_t> frame,
    const SurfaceDescription& surface,
    std::span<uint8_t> destination,
    bool paired
) noexcept {
    constexpr int32_t samples_per_pair = 2;
    constexpr uint32_t pair_bytes = sizeof(uint32_t);
    const auto width = draw_settings(backend).width;
    const auto pairs = width / samples_per_pair;
    const int32_t step = paired ? 2 : 1;
    for (uint32_t y = 0; y < surface.height; ++y) {
        const auto* in = frame.data() + y * static_cast<uint32_t>(width) * frame_sample_bytes;
        auto* out =
            destination.data() + static_cast<int32_t>(y * static_cast<uint32_t>(surface.pitch));
        for (int32_t left = pairs; left >= step; left -= step) {
            const auto first = base::bytes::load_le32(in);
            if (paired) {
                const auto second = base::bytes::load_le32(in + pair_bytes);
                base::bytes::store_le32(out, expand_display_pair(first));
                base::bytes::store_le32(out + pair_bytes, expand_display_pair(second));
            } else {
                base::bytes::store_le32(out, expand_display_pair(first));
            }
            in += static_cast<uint32_t>(step) * pair_bytes;
            out += static_cast<uint32_t>(step) * pair_bytes;
        }
    }
}
} // namespace oa::kingdoms::present::core
