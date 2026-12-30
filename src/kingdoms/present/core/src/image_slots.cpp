// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Image slots.
#include "oa/kingdoms/present/core.hpp"
#include "oa/kingdoms/present/core/require_hook.hpp"

#include "oa/base/text.hpp"

#include <cstring>
#include <istream>
#include <ostream>
#include <string>

namespace oa::kingdoms::present::core {
using base::text::iequals;

namespace {

constexpr int32_t no_image = -1;
constexpr int32_t empty_flags = 9;
constexpr int32_t transient_image = 0x800;
constexpr int32_t initial_references = 2;
constexpr int32_t name_capacity =
    sizeof(KingdomsImageSlot::mark) + sizeof(KingdomsImageSlot::block_before_name);

/// Selects a slot only while it has references.
bool live(const KingdomsImageHandler& images, int32_t index) noexcept {
    return index >= 0 && index < OA_KINGDOMS_IMAGE_SLOTS &&
           images.slots[index].cleared_after_name != 0;
}

/// Stores a plain NUL-terminated name in the cache's storage.
oa_ref32 store_name(ImageBuffers& buffers, const char* text) {
    const auto bytes = std::strlen(text) + 1;
    const auto block = buffers.allocate(bytes);
    std::memcpy(buffers.bytes(block).data(), text, bytes);
    return block;
}

/// Resolves a prefix or sequence name.
const char* name_text(const ImageBuffers& buffers, oa_ref32 block) {
    return reinterpret_cast<const char*>(buffers.bytes(block).data());
}

/// Reads the inline name as one bounded string, including its leading byte.
std::string_view file_name(const KingdomsImageSlot& slot) noexcept {
    const std::string_view name(reinterpret_cast<const char*>(&slot), name_capacity);
    return name.substr(0, name.find('\0'));
}

/// Increments the stored count with 32-bit wraparound.
void retain(KingdomsImageSlot& slot) noexcept {
    slot.cleared_after_name =
        static_cast<int32_t>(static_cast<uint32_t>(slot.cleared_after_name) + 1);
}

} // namespace

KingdomsImageHandler* ImageHandler::construct(oa_ref32 calls) {
    record.calls = calls;
    record.prefix = store_name(buffers, "");
    for (auto& slot : record.slots) {
        slot.mark = 0;
        slot.name = store_name(buffers, "");
        slot.name_tag = no_image;
        slot.cleared_after_name = 0;
        slot.kind_code = empty_flags;
        slot.second_tag = no_image;
        slot.tail = 0;
    }
    record.tail = 0;
    return &record;
}

void ImageHandler::destroy(oa_ref32 calls, oa_ref32 base_calls) {
    record.calls = calls;
    buffers.release(record.prefix);
    record.prefix = 0;
    render_visit_live_image_slots(*this);
    for (const auto& slot : record.slots) {
        buffers.release(slot.name);
        if (record.tail)
            require_hook(loader.release, "image surface release", not_implemented)(
                loader.context, static_cast<oa_ref32>(record.tail), slot.second_tag
            );
    }
    record.calls = base_calls;
}

void render_clear_image_slot(ImageHandler& images, int32_t index) {
    auto& slot = images.record.slots[index];
    slot.mark = 0;
    images.buffers.release(slot.name);
    slot.name = store_name(images.buffers, "");
    slot.name_tag = no_image;
    slot.cleared_after_name = 0;
    slot.kind_code = empty_flags;
    if (images.record.tail)
        require_hook(images.loader.release, "image surface release", not_implemented)(
            images.loader.context, static_cast<oa_ref32>(images.record.tail), slot.second_tag
        );
    slot.second_tag = no_image;
    slot.tail = 0;
}

int32_t ImageHandler::load(const char* path, const char* part, int32_t tag, int32_t flags) {
    if (!path || !part)
        return no_image;
    const std::string_view file(path);
    int32_t index = 0;
    for (auto& slot : record.slots) {
        if (iequals(file_name(slot), file) && iequals(name_text(buffers, slot.name), part) &&
            slot.name_tag == tag && slot.kind_code == flags) {
            retain(slot);
            return index;
        }
        ++index;
    }
    index = 0;
    while (record.slots[index].cleared_after_name != 0) {
        if (++index == OA_KINGDOMS_IMAGE_SLOTS)
            return no_image;
    }
    const std::string joined = std::string(name_text(buffers, record.prefix)) + path;
    auto& slot = record.slots[index];
    int32_t handle = no_image;
    if (record.tail) {
        handle = require_hook(loader.open, "image surface open", not_implemented)(
            loader.context, static_cast<oa_ref32>(record.tail), joined.c_str(), part, tag
        );
        slot.tail = static_cast<int32_t>(require_hook(loader.frame, "image frame", not_implemented)(
            loader.context, static_cast<oa_ref32>(record.tail), joined.c_str(), part, 0, tag
        ));
    }
    // A name that doesn't fit leaves the last byte of the slot's name untouched.
    const auto bytes = file.size() < name_capacity ? file.size() + 1 : name_capacity - 1;
    std::memcpy(&slot, path, bytes);
    buffers.release(slot.name);
    slot.name = store_name(buffers, part);
    slot.name_tag = tag;
    slot.cleared_after_name = initial_references;
    slot.second_tag = handle;
    slot.kind_code = flags;
    return index;
}

void ImageHandler::release(int32_t index) {
    if (!live(record, index))
        return;
    auto& slot = record.slots[index];
    const auto refs = static_cast<uint32_t>(slot.cleared_after_name) - 1;
    slot.cleared_after_name = static_cast<int32_t>(refs);
    if (refs == 0 || (refs == 1 && (slot.kind_code & transient_image) != 0))
        render_clear_image_slot(*this, index);
}

void ImageHandler::add_ref(int32_t index) {
    if (live(record, index))
        retain(record.slots[index]);
}

uint32_t ImageHandler::load_joined(const char* path, const char* part, int32_t tag) const {
    const std::string joined = std::string(name_text(buffers, record.prefix)) + path;
    if (!record.tail)
        return 0;
    return require_hook(loader.joined, "image sequence lookup", not_implemented)(
        loader.context, static_cast<oa_ref32>(record.tail), joined.c_str(), part, tag
    );
}

uint32_t render_image_slot_dword(const KingdomsImageHandler& images, int32_t index) noexcept {
    return live(images, index) ? static_cast<uint32_t>(images.slots[index].tail) : 0;
}

void ImageHandler::draw_image(
    int32_t x, int32_t y, int32_t width, int32_t height, int32_t index
) const {
    if (live(record, index) && record.tail) {
        const auto& slot = record.slots[index];
        require_hook(loader.draw, "image draw", not_implemented)(
            loader.context,
            static_cast<oa_ref32>(record.tail),
            slot.second_tag,
            x,
            y,
            width,
            height,
            slot.kind_code
        );
    }
}

void render_visit_live_image_slots(ImageHandler& images) {
    int32_t index = 0;
    for (const auto& slot : images.record.slots) {
        if (slot.cleared_after_name == 1)
            images.release(index);
        ++index;
    }
}

} // namespace oa::kingdoms::present::core
