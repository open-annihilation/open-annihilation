// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Image slots and the fire surface.
#include "oa/kingdoms/present/core.hpp"
#include "oa/kingdoms/present/core/require_hook.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <istream>
#include <ostream>
#include <string>

namespace oa::kingdoms::present::core {

std::span<const std::string_view> pending_render_core_08() noexcept {
    return {};
}

namespace {

constexpr int32_t no_image = -1;
constexpr int32_t empty_flags = 9;
constexpr int32_t transient_image = 0x800;
constexpr int32_t initial_references = 2;
constexpr int32_t entry_version = 1;
constexpr int32_t name_capacity =
    sizeof(KingdomsImageSlot::mark) + sizeof(KingdomsImageSlot::block_before_name);
using ImageName = std::array<char, name_capacity>;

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

/// Folds English letters while leaving all other file-name bytes alone.
char folded(char c) noexcept {
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c + ('a' - 'A')) : c;
}

/// Compares both names without depending on the host locale.
bool same_name(std::string_view a, std::string_view b) noexcept {
    return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](char lhs, char rhs) {
        return folded(lhs) == folded(rhs);
    });
}

/// Increments the stored count with 32-bit wraparound.
void retain(KingdomsImageSlot& slot) noexcept {
    slot.cleared_after_name =
        static_cast<int32_t>(static_cast<uint32_t>(slot.cleared_after_name) + 1);
}

/// Reads a counted string, keeping embedded spaces.
bool read_name(std::istream& input, ImageName& name) {
    int32_t length{};
    if (!(input >> length) || length < 0 || length >= name_capacity) {
        input.setstate(std::ios::failbit);
        return false;
    }
    input.ignore(INT32_MAX, ' ');
    if (!input.read(name.data(), length))
        return false;
    name[static_cast<std::size_t>(length)] = '\0';
    return true;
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
        if (same_name(file_name(slot), file) && same_name(name_text(buffers, slot.name), part) &&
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

int32_t ImageHandler::load_file(const char* path, int32_t flags) {
    if (!path)
        return no_image;
    return load(path, "", 0, flags);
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

int32_t ImageHandler::read_entry(std::istream& input) {
    int32_t version{}, tag{}, flags{};
    ImageName file;
    ImageName part;
    if (!(input >> version) || !read_name(input, file) || !read_name(input, part) ||
        !(input >> tag >> flags) || !file.front())
        return no_image;
    if (!part.front())
        return load_file(file.data(), flags);
    return load(file.data(), part.data(), tag, flags);
}

void ImageHandler::write_entry(std::ostream& output, int32_t index) const {
    output << entry_version << ' ';
    if (!live(record, index)) {
        output << "0 0 0 0 ";
    } else {
        const auto& slot = record.slots[index];
        const auto file = file_name(slot);
        const std::string_view part(name_text(buffers, slot.name));
        output << file.size() << ' ' << file << ' ' << part.size() << ' ' << part << ' '
               << slot.name_tag << ' ' << slot.kind_code << ' ';
    }
    output << std::endl;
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

void ImageHandler::image_extent(int32_t index, int32_t* width, int32_t* height) const {
    if (live(record, index) && record.tail)
        require_hook(loader.extent, "image extent", not_implemented)(
            loader.context,
            static_cast<oa_ref32>(record.tail),
            record.slots[index].second_tag,
            width,
            height
        );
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

namespace {

/// Resolves a circular list link in the surface store.
FireLink& link(ImageBuffers& buffers, oa_ref32 ref) {
    return *reinterpret_cast<FireLink*>(buffers.bytes(ref).data());
}

/// Unlinks elements in forward order, leaving the empty head in place.
void erase_links(KingdomsFireNode& node, ImageBuffers& buffers) {
    const auto head = node.list;
    auto current = link(buffers, head).next;
    while (current != head) {
        const auto item = link(buffers, current);
        link(buffers, item.previous).next = item.next;
        link(buffers, item.next).previous = item.previous;
        buffers.release(current);
        node.list_count = static_cast<int32_t>(static_cast<uint32_t>(node.list_count) - 1);
        current = item.next;
    }
}

} // namespace

KingdomsFireSurface* SurfaceHandler::init(
    KingdomsFireSurface& fire, ImageBuffers& buffers, oa_ref32 base_calls, oa_ref32 calls
) {
    fire.calls = base_calls;
    for (auto& node : fire.nodes) {
        node.mark = 0;
        const auto head = buffers.allocate(sizeof(FireLink));
        auto& sentinel = link(buffers, head);
        sentinel.next = head;
        sentinel.previous = head;
        node.list = head;
        node.list_count = 0;
    }
    fire.calls = calls;
    for (auto& tail : fire.tails)
        tail = {0xff, {}};
    for (auto& node : fire.nodes) {
        erase_links(node, buffers);
        node.cleared_first = 0;
        node.cleared_second = 0;
        node.cleared_third = 0;
        node.cleared_fourth = 0;
    }
    fire.stored_limit = OA_KINGDOMS_FIRE_STORED_LIMIT;
    fire.spare_after_limit = 0;
    std::fill_n(fire.tail, std::size(fire.tail), uint8_t{});
    return &fire;
}

void FireSurfHandler::destroy(
    KingdomsFireSurface& fire,
    ImageBuffers& buffers,
    const FireDeviceHooks& device,
    oa_ref32 calls,
    oa_ref32 base_calls
) {
    fire.calls = calls;
    const auto holder = require_hook(device.holder, "renderer holder", not_implemented);
    const auto owner = holder(device.context);
    const auto renderer =
        require_hook(device.lock, "renderer lock", not_implemented)(device.context, owner);
    require_hook(device.unlock_frame, "renderer frame unlock", not_implemented)(
        device.context, renderer
    );
    for (auto& node : fire.nodes) {
        if (node.list_count) {
            for (auto current = link(buffers, node.list).next; current != node.list;
                 current = link(buffers, current).next) {
                const auto piece = link(buffers, current).piece;
                auto& item = *reinterpret_cast<FirePiece*>(buffers.bytes(piece).data());
                if (item.surface && item.owned) {
                    require_hook(device.release_surface, "renderer surface release", not_implemented)(
                        device.context, renderer, item
                    );
                }
                buffers.release(piece);
            }
        }
        erase_links(node, buffers);
    }
    const auto locked = holder(device.context);
    require_hook(device.leave, "renderer leave", not_implemented)(device.context, locked);
    for (auto it = std::rbegin(fire.nodes); it != std::rend(fire.nodes); ++it) {
        erase_links(*it, buffers);
        buffers.release(it->list);
        it->list = 0;
        it->list_count = 0;
    }
    fire.calls = base_calls;
}

} // namespace oa::kingdoms::present::core
