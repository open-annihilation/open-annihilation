// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Campaign book lifetime and the cached check for both expansion files.

#include "oa/kingdoms/data/campaign_runtime.hpp"
#include "oa/kingdoms/data/tdf/lists.hpp"

#include "oa/formats/hpi.hpp"

#include <algorithm>
#include <optional>
#include <stdexcept>
#include <iterator>
#include <new>
#include <utility>

namespace oa::kingdoms::data::campaign_runtime::progress {
namespace {

constexpr std::string_view k_pending[] = {"tdf_load_campaign_directory"};
static_assert(std::size(k_pending) == not_implemented_count);

constexpr uint8_t books_released = 1;
constexpr std::size_t path_bytes = 256;

/// Requires the service only on paths that use it.
template <typename Function>
Function require(Function function, const char* name) {
    if (!function)
        not_implemented(name);
    return function;
}

/// Drops this owner's hold on a counted string, preserving the leading bytes.
void release_text(KingdomsStringObject& text, CampaignStore store) {
    tdf::lists::CountedString held{};
    if (text.characters)
        held.text = std::exchange(store.characters[text.characters], nullptr);
    tdf::lists::release_counted_string(held);
    text.characters = 0;
    text.length = 0;
    text.capacity = 0;
}

/// Unlinks each node before releasing its contents, then frees the sentinel.
template <typename Node, typename Release>
void clear_list(CampaignList& list, std::span<Node*> slots, Release release) {
    const oa_ref32 head = list.sentinel;
    oa_ref32 current = slots[head]->links.next;
    while (current != head) {
        Node& node = *slots[current];
        const oa_ref32 next = node.links.next;
        slots[node.links.previous]->links.next = next;
        slots[next]->links.previous = node.links.previous;
        release(node);
        ::operator delete(std::exchange(slots[current], nullptr));
        --list.count;
        current = next;
    }
    ::operator delete(std::exchange(slots[head], nullptr));
    list.sentinel = 0;
    list.count = 0;
}

} // namespace

void campaign_free_file_list(uint8_t& flags, CampaignBooks& set, CampaignStore store) {
    if ((flags & books_released) != 0)
        return;
    flags |= books_released;
    clear_list(set.books, store.books, [&](BookNode& book) {
        clear_list(book.missions, store.missions, [&](MissionNode& mission) {
            clear_list(mission.entries, store.entries, [&](EntryNode& entry) {
                for (auto it = std::rbegin(entry.texts); it != std::rend(entry.texts); ++it)
                    release_text(*it, store);
            });
            release_text(mission.name, store);
        });
        release_text(book.name, store);
    });
    release_text(set.player, store);
}

uint8_t campaign_has_iron_plague(ExpansionCache& cache, const ExpansionHooks& hooks) {
    if (cache.checked)
        return cache.available;

    cache.checked = 1;
    if (!require(hooks.pretend_no_expansion, "pretend_no_expansion")(hooks.context)) {
        char book[path_bytes];
        char alternate[path_bytes];
        auto build = require(hooks.build_path, "vfs_build_variant_path");
        build(hooks.context, nullptr, std::span{book}, "camps", "the iron plague", "tdf");
        build(hooks.context, nullptr, std::span{alternate}, "camps", "IPalt", "tdf");
        auto open = require(hooks.open, "vfs_open_rb_skip_loose_if_keyed");
        if (const oa_ref32 first = open(hooks.context, book)) {
            auto close = require(hooks.close, "vfs_close_locked_file");
            close(hooks.context, first);
            if (const oa_ref32 second = open(hooks.context, alternate)) {
                close(hooks.context, second);
                cache.available = 1;
                return 1;
            }
        }
    }
    cache.available = 0;
    return 0;
}

namespace {
/// Retains file bytes only while the requesting reader has the file open.
struct Files {
    const AssetStore& store;
    bool suppressed{};
    std::optional<AssetData> current{};

    /// Opens a single campaign asset by its mounted path.
    static oa_ref32 open(void* context, const char* path) {
        auto& self = *static_cast<Files*>(context);
        self.current = self.store.read_if_present(path);
        return self.current ? 1 : 0;
    }

    /// Releases the current asset.
    static void close(void* context, oa_ref32) { static_cast<Files*>(context)->current.reset(); }
};

} // namespace

/// Checks both expansion tables before offering the expansion.
bool iron_plague_installed(const AssetStore& store, ExpansionCache& cache, bool suppressed) {
    Files files{store, suppressed};
    return campaign_has_iron_plague(
               cache,
               {.context = &files,
                .pretend_no_expansion = [](void* p) -> uint8_t {
                    return static_cast<Files*>(p)->suppressed;
                },
                .build_path =
                    [](void*,
                       const char*,
                       std::span<char> path,
                       const char* directory,
                       const char* stem,
                       const char* extension) {
                        const auto name = std::string(directory) + "/" + stem + "." + extension;
                        if (name.size() >= path.size())
                            throw std::length_error("Campaign path too long.");
                        std::copy_n(name.c_str(), name.size() + 1, path.begin());
                    },
                .open = Files::open,
                .close = Files::close}
           ) != 0;
}

std::span<const std::string_view> not_implemented_routines() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::data::campaign_runtime::progress
