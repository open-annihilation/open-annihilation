// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Image cache keys, references, loads and draws.
#include "oa/kingdoms/present/core.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::present::core;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/present/core/tests/cases/image_slots_test.txt"
};

enum ClaimImageBuffer : int8_t {
    claim_image_cache,
    claim_image_loader,
    claim_image_ops,
    claim_image_prefix,
    claim_image_file,
    claim_image_part,
    claim_image_copy
};

struct ClaimImageCase {
    oa::test::Ref self{};
    oa::test::Ref path{};
    oa::test::Ref section{};
    int32_t tag{};
    int32_t flags{};
    oa::test::Ref cache_prefix{};
    oa::test::Ref cache_loader{};
    int32_t cache_handle{};
    oa::test::Ref cache_old{};
    int32_t result{};
    /// Index into claim_image_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into claim_image_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ClaimImageCalled : uint8_t {
    claim_image_calls_open,
    claim_image_calls_frame,
    claim_image_calls_length,
    claim_image_calls_dispose,
    claim_image_calls_allocate
};

inline const auto& claim_image_cases = reference_file.cases<ClaimImageCase, 2>("claim_image");
inline const auto& claim_image_changes = reference_file.changes<51>("claim_image");
inline const auto& claim_image_calls = reference_file.calls<ClaimImageCalled, 5, 10>("claim_image");

enum ClaimSlotBuffer : int8_t {
    claim_slot_cache,
    claim_slot_loader,
    claim_slot_ops,
    claim_slot_prefix,
    claim_slot_file,
    claim_slot_part,
    claim_slot_copy
};

struct ClaimSlotCase {
    oa::test::Ref self{};
    oa::test::Ref path{};
    oa::test::Ref section{};
    int32_t tag{};
    int32_t flags{};
    oa::test::Ref cache_prefix{};
    oa::test::Ref cache_loader{};
    int32_t cache_first{};
    int32_t cache_second{};
    uint8_t cache_prior[256]{};
    int32_t cache_handle{};
    int32_t cache_value{};
    oa::test::Ref cache_old_first{};
    oa::test::Ref cache_old_second{};
    oa::test::Ref cache_old_last{};
    uint8_t file_text[257]{};
    int32_t result{};
    /// Index into claim_slot_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into claim_slot_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ClaimSlotCalled : uint8_t {
    claim_slot_calls_open,
    claim_slot_calls_frame,
    claim_slot_calls_length,
    claim_slot_calls_dispose,
    claim_slot_calls_allocate
};

inline const auto& claim_slot_cases = reference_file.cases<ClaimSlotCase, 4>("claim_slot");
inline const auto& claim_slot_changes = reference_file.changes<594>("claim_slot");
inline const auto& claim_slot_calls = reference_file.calls<ClaimSlotCalled, 5, 20>("claim_slot");

enum ClearSlotBuffer : int8_t {
    clear_slot_cache,
    clear_slot_loader,
    clear_slot_ops,
    clear_slot_empty
};

struct ClearSlotCase {
    oa::test::Ref self{};
    int32_t index{};
    oa::test::Ref cache_loader{};
    int32_t cache_handle{};
    int32_t cache_flags{};
    int32_t cache_refs{};
    int32_t cache_tag{};
    int32_t cache_value{};
    oa::test::Ref cache_old{};
    /// Index into clear_slot_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into clear_slot_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ClearSlotCalled : uint8_t {
    clear_slot_calls_dispose,
    clear_slot_calls_allocate,
    clear_slot_calls_release
};

inline const auto& clear_slot_cases = reference_file.cases<ClearSlotCase, 2>("clear_slot");
inline const auto& clear_slot_changes = reference_file.changes<36>("clear_slot");
inline const auto& clear_slot_calls = reference_file.calls<ClearSlotCalled, 2, 5>("clear_slot");

enum DrawBuffer : int8_t { draw_cache, draw_loader, draw_ops };

struct DrawCase {
    oa::test::Ref self{};
    int32_t x{};
    int32_t y{};
    int32_t width{};
    int32_t height{};
    int32_t index{};
    oa::test::Ref cache_loader{};
    int32_t cache_handle{};
    int32_t cache_flags{};
    int32_t cache_refs{};
    /// Index into draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DrawCalled : uint8_t { draw_calls_draw };

inline const auto& draw_cases = reference_file.cases<DrawCase, 6>("draw");
inline const auto& draw_calls = reference_file.calls<DrawCalled, 7, 2>("draw");

enum DropBuffer : int8_t { drop_cache };

struct DropCase {
    oa::test::Ref self{};
    int32_t index{};
    int32_t cache_refs{};
    int32_t cache_last{};
    uint32_t cache_value{};
    uint32_t cache_end{};
    int32_t cache_flags{};
    /// Index into drop_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into drop_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DropCalled : uint8_t { drop_calls_clear };

inline const auto& drop_cases = reference_file.cases<DropCase, 17>("drop");
inline const auto& drop_changes = reference_file.changes<15>("drop");
inline const auto& drop_calls = reference_file.calls<DropCalled, 2, 3>("drop");

enum EndImagesBuffer : int8_t { end_images_cache };

struct EndImagesCase {
    oa::test::Ref self{};
    oa::test::Ref cache_prefix{};
    oa::test::Ref cache_first{};
    oa::test::Ref cache_last{};
    /// Index into end_images_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum EndImagesCalled : uint8_t { end_images_calls_dispose, end_images_calls_visit };

inline const auto& end_images_cases = reference_file.cases<EndImagesCase, 1>("end_images");
inline const auto& end_images_calls = reference_file.calls<EndImagesCalled, 1, 1026>("end_images");

enum FetchBuffer : int8_t { fetch_cache };

struct FetchCase {
    oa::test::Ref self{};
    int32_t index{};
    int32_t cache_refs{};
    int32_t cache_last{};
    uint32_t cache_value{};
    uint32_t cache_end{};
    uint32_t result{};
};

inline const auto& fetch_cases = reference_file.cases<FetchCase, 9>("fetch");

enum FindImageBuffer : int8_t {
    find_image_cache,
    find_image_loader,
    find_image_ops,
    find_image_prefix,
    find_image_file,
    find_image_part,
    find_image_saved
};

struct FindImageCase {
    oa::test::Ref self{};
    oa::test::Ref path{};
    oa::test::Ref section{};
    int32_t tag{};
    int32_t flags{};
    oa::test::Ref cache_prefix{};
    oa::test::Ref cache_loader{};
    oa::test::Ref cache_part{};
    int32_t cache_tag{};
    int32_t cache_flags{};
    int32_t cache_refs{};
    uint8_t cache_file[5]{};
    uint8_t file_text[5]{};
    uint8_t part_text[5]{};
    uint8_t saved_text[5]{};
    int32_t result{};
    /// Index into find_image_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& find_image_cases = reference_file.cases<FindImageCase, 4>("find_image");
inline const auto& find_image_changes = reference_file.changes<7>("find_image");

enum JoinedBuffer : int8_t {
    joined_cache,
    joined_loader,
    joined_ops,
    joined_prefix,
    joined_file,
    joined_part
};

struct JoinedCase {
    oa::test::Ref self{};
    oa::test::Ref path{};
    oa::test::Ref section{};
    int32_t tag{};
    oa::test::Ref cache_prefix{};
    oa::test::Ref cache_loader{};
    uint32_t result{};
    /// Index into joined_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum JoinedCalled : uint8_t { joined_calls_joined };

inline const auto& joined_cases = reference_file.cases<JoinedCase, 3>("joined");
inline const auto& joined_calls = reference_file.calls<JoinedCalled, 4, 2>("joined");

enum LiveDestroyBuffer : int8_t {
    live_destroy_cache,
    live_destroy_loader,
    live_destroy_ops,
    live_destroy_empty
};

struct LiveDestroyCase {
    oa::test::Ref self{};
    oa::test::Ref cache_loader{};
    oa::test::Ref cache_prefix{};
    int32_t cache_first_refs{};
    int32_t cache_first_handle{};
    int32_t cache_last_refs{};
    int32_t cache_last_handle{};
    /// Index into live_destroy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into live_destroy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LiveDestroyCalled : uint8_t {
    live_destroy_calls_dispose,
    live_destroy_calls_allocate,
    live_destroy_calls_release
};

inline const auto& live_destroy_cases = reference_file.cases<LiveDestroyCase, 1>("live_destroy");
inline const auto& live_destroy_changes = reference_file.changes<14>("live_destroy");
inline const auto& live_destroy_calls =
    reference_file.calls<LiveDestroyCalled, 2, 2052>("live_destroy");

enum NoRoomBuffer : int8_t {
    no_room_cache,
    no_room_loader,
    no_room_ops,
    no_room_prefix,
    no_room_file,
    no_room_part,
    no_room_saved
};

struct NoRoomCase {
    oa::test::Ref self{};
    oa::test::Ref path{};
    oa::test::Ref section{};
    int32_t tag{};
    int32_t flags{};
    int32_t cache_tag{};
    int32_t cache_flags{};
    oa::test::Ref cache_part{};
    uint8_t cache_file[5]{};
    uint8_t file_text[5]{};
    uint8_t part_text[5]{};
    uint8_t saved_text[5]{};
    int32_t result{};
};

inline const auto& no_room_cases = reference_file.cases<NoRoomCase, 8>("no_room");

enum RetainBuffer : int8_t { retain_cache };

struct RetainCase {
    oa::test::Ref self{};
    int32_t index{};
    int32_t cache_refs{};
    int32_t cache_last{};
    uint32_t cache_value{};
    uint32_t cache_end{};
    /// Index into retain_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& retain_cases = reference_file.cases<RetainCase, 9>("retain");
inline const auto& retain_changes = reference_file.changes<10>("retain");

enum StartImagesBuffer : int8_t { start_images_cache, start_images_names };

struct StartImagesCase {
    oa::test::Ref self{};
    oa::test::Ref result{};
    /// Index into start_images_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum StartImagesCalled : uint8_t { start_images_calls_allocate };

inline const auto& start_images_cases = reference_file.cases<StartImagesCase, 1>("start_images");
inline const auto& start_images_calls =
    reference_file.calls<StartImagesCalled, 1, 1025>("start_images");

enum UnboundLoadBuffer : int8_t {
    unbound_load_cache,
    unbound_load_loader,
    unbound_load_ops,
    unbound_load_prefix,
    unbound_load_file,
    unbound_load_part,
    unbound_load_copy
};

struct UnboundLoadCase {
    oa::test::Ref self{};
    oa::test::Ref path{};
    oa::test::Ref section{};
    int32_t tag{};
    int32_t flags{};
    oa::test::Ref cache_prefix{};
    oa::test::Ref cache_loader{};
    int32_t cache_handle{};
    int32_t cache_value{};
    oa::test::Ref cache_old{};
    int32_t result{};
    /// Index into unbound_load_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into unbound_load_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum UnboundLoadCalled : uint8_t {
    unbound_load_calls_length,
    unbound_load_calls_dispose,
    unbound_load_calls_allocate
};

inline const auto& unbound_load_cases = reference_file.cases<UnboundLoadCase, 1>("unbound_load");
inline const auto& unbound_load_changes = reference_file.changes<21>("unbound_load");
inline const auto& unbound_load_calls =
    reference_file.calls<UnboundLoadCalled, 1, 3>("unbound_load");

enum VisitBuffer : int8_t { visit_cache, visit_table };

struct VisitCase {
    oa::test::Ref self{};
    oa::test::Ref cache_methods{};
    int32_t cache_first{};
    int32_t cache_middle{};
    int32_t cache_last{};
    /// Index into visit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum VisitCalled : uint8_t { visit_calls_release };

inline const auto& visit_cases = reference_file.cases<VisitCase, 1>("visit");
inline const auto& visit_calls = reference_file.calls<VisitCalled, 2, 2>("visit");

template <class Case, class Change, class Record>
void apply_changes(const Case& c, const Change* changes, int buffer, Record& expected) {
    auto* bytes = reinterpret_cast<uint8_t*>(&expected);
    for (const auto& change : std::span(changes + c.first_change, c.change_count)) {
        if (change.buffer == buffer) {
            OA_CHECK(change.offset < sizeof expected);
            if (change.offset < sizeof expected)
                bytes[change.offset] = change.value;
        }
    }
}

struct Loader {
    std::vector<int32_t> released{};
    std::vector<std::string> actions{};
    std::vector<int32_t> arguments{};
    std::string file{};
    std::string part{};
    int32_t tag{};
    int32_t handle{751};
    uint32_t frame_result{3246900011u};
    const KingdomsImageHandler* destroying{};

    static Loader& get(void* context, oa_ref32 receiver) {
        OA_CHECK(receiver == 87);
        return *static_cast<Loader*>(context);
    }

    static int32_t
    open(void* context, oa_ref32 receiver, const char* path, const char* name, int32_t tag) {
        auto& l = get(context, receiver);
        l.actions.emplace_back("open");
        l.file = path;
        l.part = name;
        l.tag = tag;
        return l.handle;
    }

    static uint32_t frame(
        void* context,
        oa_ref32 receiver,
        const char* path,
        const char* name,
        int32_t sequence,
        int32_t tag
    ) {
        auto& l = get(context, receiver);
        l.actions.emplace_back("frame");
        OA_CHECK(l.file == path && l.part == name && l.tag == tag);
        OA_CHECK(sequence == 0);
        return l.frame_result;
    }

    static void release(void* context, oa_ref32 receiver, int32_t handle) {
        auto& loader = get(context, receiver);
        if (loader.destroying) {
            OA_CHECK(loader.destroying->calls == 71);
            OA_CHECK(loader.destroying->prefix == 0);
        }
        loader.released.push_back(handle);
    }

    static uint32_t
    joined(void* context, oa_ref32 receiver, const char* path, const char* name, int32_t tag) {
        auto& l = get(context, receiver);
        l.actions.emplace_back("joined");
        l.file = path;
        l.part = name;
        l.tag = tag;
        return 3265893341u;
    }

    static void
    extent(void* context, oa_ref32 receiver, int32_t handle, int32_t* width, int32_t* height) {
        auto& l = get(context, receiver);
        l.arguments.push_back(handle);
        if (handle == -1)
            return;
        *width = 318;
        *height = 210;
    }

    static void draw(
        void* context,
        oa_ref32 receiver,
        int32_t handle,
        int32_t x,
        int32_t y,
        int32_t width,
        int32_t height,
        int32_t flags
    ) {
        auto& l = get(context, receiver);
        l.actions.emplace_back("draw");
        l.arguments = {handle, x, y, width, height, flags};
    }
};

struct Cache {
    std::unique_ptr<KingdomsImageHandler> table{std::make_unique<KingdomsImageHandler>()};
    ImageBuffers storage{};
    Loader loader{};
    ImageHandler images{
        *table,
        storage,
        {&loader,
         Loader::open,
         Loader::frame,
         Loader::release,
         Loader::joined,
         Loader::extent,
         Loader::draw}
    };

    oa_ref32 text(const char* s) {
        const auto bytes = std::strlen(s) + 1;
        const auto ref = storage.allocate(bytes);
        std::memcpy(storage.bytes(ref).data(), s, bytes);
        return ref;
    }

    void set_slot(
        int32_t index, const char* path, const char* part, int32_t tag, int32_t flags, int32_t refs
    ) {
        auto& slot = table->slots[index];
        std::memcpy(&slot, path, std::min<std::size_t>(std::strlen(path) + 1, 256));
        storage.release(slot.name);
        slot.name = text(part);
        slot.name_tag = tag;
        slot.kind_code = flags;
        slot.cleared_after_name = refs;
    }

    template <class Case>
    void counts(const Case& c) {
        table->slots[0].cleared_after_name = c.cache_refs;
        table->slots[0].tail = static_cast<int32_t>(c.cache_value);
        table->slots[1023].cleared_after_name = c.cache_last;
        table->slots[1023].tail = static_cast<int32_t>(c.cache_end);
    }

    template <class Case>
    void surface(const Case& c) {
        table->tail = c.cache_loader.buffer < 0 ? 0 : 87;
        table->slots[0].second_tag = c.cache_handle;
        table->slots[0].kind_code = c.cache_flags;
        table->slots[0].cleared_after_name = c.cache_refs;
    }
};

void check_lifetime() {
    for (const auto& c : start_images_cases) {
        Cache f;
        auto& table = *f.table;
        std::memset(&table, 0xab, sizeof table);
        OA_CHECK(f.images.construct(71) == &table);
        OA_CHECK(table.calls == 71 && table.tail == 0);
        OA_CHECK(c.call_count == 1025);
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& allocation = start_images_calls[c.first_call + i];
            const auto name = i ? table.slots[i - 1].name : table.prefix;
            OA_CHECK(name == allocation.result.offset + 1);
            const auto bytes = f.storage.bytes(name);
            OA_CHECK(bytes.size() == static_cast<std::size_t>(allocation.arguments[0].offset));
            OA_CHECK(bytes.front() == 0);
        }
        for (const auto& slot : table.slots) {
            OA_CHECK(slot.mark == 0);
            for (auto byte : slot.block_before_name)
                OA_CHECK(byte == 0xab);
            OA_CHECK(slot.name_tag == -1 && slot.cleared_after_name == 0);
            OA_CHECK(slot.kind_code == 9 && slot.second_tag == -1 && slot.tail == 0);
        }
    }
    for (const auto& c : live_destroy_cases) {
        Cache f;
        auto& table = *f.table;
        f.images.construct(59);
        table.tail = 87;
        table.slots[0].cleared_after_name = c.cache_first_refs;
        table.slots[0].second_tag = c.cache_first_handle;
        table.slots[1023].cleared_after_name = c.cache_last_refs;
        table.slots[1023].second_tag = c.cache_last_handle;
        auto expected = std::make_unique<KingdomsImageHandler>(table);
        apply_changes(c, live_destroy_changes, live_destroy_cache, *expected);
        // Map the base operations and the new empty string back to this store.
        expected->calls = 82;
        expected->slots[0].name = static_cast<oa_ref32>(c.cache_prefix.offset);
        f.loader.destroying = &table;
        f.images.destroy(71, 82);
        OA_CHECK(std::memcmp(&table, expected.get(), sizeof table) == 0);
        std::vector<int32_t> releases;
        for (const auto& call : std::span(live_destroy_calls + c.first_call, c.call_count)) {
            if (call.called == live_destroy_calls_release) {
                releases.push_back(static_cast<int32_t>(call.arguments[1].offset));
            } else if (call.called == live_destroy_calls_dispose) {
                const auto ref = call.arguments[0];
                const auto name = ref.buffer == live_destroy_empty
                                      ? expected->slots[0].name
                                      : static_cast<oa_ref32>(ref.offset);
                OA_CHECK(f.storage.bytes(name).empty());
            }
        }
        OA_CHECK(f.loader.released == releases);
    }
    for (const auto& c : end_images_cases) {
        Cache f;
        auto& table = *f.table;
        table.prefix = static_cast<oa_ref32>(c.cache_prefix.offset);
        table.slots[0].name = static_cast<oa_ref32>(c.cache_first.offset);
        table.slots[1023].name = static_cast<oa_ref32>(c.cache_last.offset);
        for (int i = 0; i < 1025; ++i)
            static_cast<void>(f.storage.allocate(1));
        f.images.destroy(71, 82);
        OA_CHECK(table.prefix == 0 && table.calls == 82);
        for (const auto& call : std::span(end_images_calls + c.first_call, c.call_count)) {
            if (call.called == end_images_calls_dispose && call.arguments[0].offset)
                OA_CHECK(f.storage.bytes(static_cast<oa_ref32>(call.arguments[0].offset)).empty());
        }
        OA_CHECK(f.storage.bytes(3).size() == 1);
        OA_CHECK(table.slots[1023].name == 1025);
    }
}

void check_references() {
    for (const auto& c : fetch_cases) {
        Cache f;
        f.counts(c);

        // An invalid index must not pick up a live-looking record following the table.
        struct Storage {
            KingdomsImageHandler images{};
            KingdomsImageSlot adjacent{};
        };

        auto storage = std::make_unique<Storage>();
        storage->images = *f.table;
        if (c.index == 1024)
            std::memset(&storage->adjacent, 0xa5, sizeof storage->adjacent);
        OA_CHECK(render_image_slot_dword(storage->images, c.index) == c.result);
    }
    for (const auto& c : retain_cases) {
        Cache f;
        f.counts(c);
        auto expected = std::make_unique<KingdomsImageHandler>(*f.table);
        apply_changes(c, retain_changes, retain_cache, *expected);
        f.images.add_ref(c.index);
        OA_CHECK(std::memcmp(f.table.get(), expected.get(), sizeof *expected) == 0);
    }
    for (const auto& c : drop_cases) {
        Cache f;
        f.counts(c);
        f.table->tail = 87;
        f.table->slots[0].kind_code = c.cache_flags;
        f.table->slots[0].second_tag = 831;
        auto expected = std::make_unique<KingdomsImageHandler>(*f.table);
        apply_changes(c, drop_changes, drop_cache, *expected);
        f.images.release(c.index);
        OA_CHECK(f.loader.released.size() == c.call_count);
        if (c.call_count) {
            const auto index = drop_calls[c.first_call].arguments[1].offset;
            OA_CHECK(index == c.index);
            OA_CHECK(f.loader.released == std::vector<int32_t>{831});
            OA_CHECK(f.table->slots[index].cleared_after_name == 0);
            OA_CHECK(f.table->slots[index].kind_code == 9);
        } else {
            OA_CHECK(std::memcmp(f.table.get(), expected.get(), sizeof *expected) == 0);
        }
    }
    for (const auto& c : visit_cases) {
        Cache f;
        f.table->tail = 87;
        f.table->slots[0].cleared_after_name = c.cache_first;
        f.table->slots[1].cleared_after_name = c.cache_middle;
        f.table->slots[1023].cleared_after_name = c.cache_last;
        for (int i = 0; i < 1024; ++i)
            f.table->slots[i].second_tag = i;
        render_visit_live_image_slots(f.images);
        std::vector<int32_t> handles;
        for (const auto& call : std::span(visit_calls + c.first_call, c.call_count))
            handles.push_back(static_cast<int32_t>(call.arguments[1].offset));
        OA_CHECK(f.loader.released == handles);
        OA_CHECK(f.table->slots[1].cleared_after_name == 2);
    }
    for (const auto& c : clear_slot_cases) {
        Cache f;
        f.surface(c);
        auto& slot = f.table->slots[0];
        for (int i = 0; i < c.cache_old.offset; ++i)
            slot.name = f.text("old");
        slot.name_tag = c.cache_tag;
        slot.tail = c.cache_value;
        std::memcpy(&slot, "rain", 5);
        auto expected = std::make_unique<KingdomsImageHandler>(*f.table);
        apply_changes(c, clear_slot_changes, clear_slot_cache, *expected);
        uint8_t empty = 0x33;
        apply_changes(c, clear_slot_changes, clear_slot_empty, empty);
        render_clear_image_slot(f.images, c.index);
        const auto* calls = clear_slot_calls + c.first_call;
        OA_CHECK(slot.name == calls[0].arguments[0].offset);
        OA_CHECK(
            f.storage.bytes(slot.name).size() ==
            static_cast<std::size_t>(calls[1].arguments[0].offset)
        );
        OA_CHECK(f.storage.bytes(slot.name).front() == empty);
        // The replacement string has a store reference in this table.
        expected->slots[0].name = 7;
        OA_CHECK(std::memcmp(f.table.get(), expected.get(), sizeof *expected) == 0);
        std::vector<int32_t> handles;
        if (c.call_count == 3)
            handles.push_back(static_cast<int32_t>(calls[2].arguments[1].offset));
        OA_CHECK(f.loader.released == handles);
    }
}

const char* text(const uint8_t* value) {
    return reinterpret_cast<const char*>(value);
}

template <class Case, class Call, class Change>
void check_claim(
    Cache& f,
    const Case& c,
    const Call* calls,
    const Change* changes,
    int cache,
    int copy_buffer,
    const char* file,
    const char* joined
) {
    calls += c.first_call;
    f.loader.handle = static_cast<int32_t>(calls[0].result.offset);
    f.loader.frame_result = static_cast<uint32_t>(calls[1].result.offset);
    auto expected = std::make_unique<KingdomsImageHandler>(*f.table);
    apply_changes(c, changes, cache, *expected);
    // The store reuses the old sequence's block for the new name.
    expected->slots[c.result].name = static_cast<oa_ref32>(calls[3].arguments[0].offset);
    std::array<uint8_t, 8> copy{};
    apply_changes(c, changes, copy_buffer, copy);
    OA_CHECK(f.images.load(file, "drop", c.tag, c.flags) == c.result);
    OA_CHECK((f.loader.actions == std::vector<std::string>{"open", "frame"}));
    OA_CHECK(f.loader.file == joined && f.loader.part == "drop");
    OA_CHECK(f.loader.tag == static_cast<int32_t>(calls[0].arguments[3].offset));
    OA_CHECK(f.loader.tag == static_cast<int32_t>(calls[1].arguments[4].offset));
    OA_CHECK(std::memcmp(f.table.get(), expected.get(), sizeof *expected) == 0);
    const auto bytes = f.storage.bytes(f.table->slots[c.result].name);
    OA_CHECK(bytes.size() == static_cast<std::size_t>(calls[4].arguments[0].offset));
    OA_CHECK(bytes.size() <= copy.size() && std::equal(bytes.begin(), bytes.end(), copy.begin()));
}

void check_loads() {
    for (const auto& c : claim_image_cases) {
        Cache f;
        auto& table = *f.table;
        table.prefix = f.text("art/");
        table.tail = 87;
        f.set_slot(0, "Embers", "old", 0, 0, 0);
        table.slots[0].second_tag = c.cache_handle;
        check_claim(
            f,
            c,
            claim_image_calls,
            claim_image_changes,
            claim_image_cache,
            claim_image_copy,
            "RaiN\0!",
            "art/RaiN"
        );
    }
    for (const auto& c : claim_slot_cases) {
        Cache f;
        auto& table = *f.table;
        table.prefix = f.text("");
        table.tail = 87;
        const auto old = f.text("old");
        auto& first = table.slots[0];
        std::memcpy(&first, c.cache_prior, sizeof c.cache_prior);
        first.second_tag = c.cache_handle;
        first.tail = c.cache_value;
        first.cleared_after_name = c.cache_first;
        for (int i = 1; i < 1023; ++i)
            table.slots[i].cleared_after_name = c.cache_second;
        first.name = c.cache_old_first.offset ? old : 0;
        table.slots[1].name = c.cache_old_second.offset ? old : 0;
        table.slots[1023].name = c.cache_old_last.offset ? old : 0;
        check_claim(
            f,
            c,
            claim_slot_calls,
            claim_slot_changes,
            claim_slot_cache,
            claim_slot_copy,
            text(c.file_text),
            text(c.file_text)
        );
    }
    for (const auto& c : unbound_load_cases) {
        Cache f;
        f.table->prefix = f.text("art/");
        f.set_slot(0, "Embers", "old", 0, 0, 0);
        f.table->slots[0].second_tag = c.cache_handle;
        f.table->slots[0].tail = c.cache_value;
        auto expected = std::make_unique<KingdomsImageHandler>(*f.table);
        apply_changes(c, unbound_load_changes, unbound_load_cache, *expected);
        expected->slots[c.result].name = static_cast<oa_ref32>(c.cache_old.offset);
        OA_CHECK(f.images.load("RaiN", "drop", c.tag, c.flags) == c.result);
        OA_CHECK(f.loader.actions.empty());
        OA_CHECK(std::memcmp(f.table.get(), expected.get(), sizeof *expected) == 0);
        std::array<uint8_t, 8> copy{};
        apply_changes(c, unbound_load_changes, unbound_load_copy, copy);
        const auto bytes = f.storage.bytes(f.table->slots[c.result].name);
        const auto& allocation = unbound_load_calls[c.first_call + c.call_count - 1];
        OA_CHECK(bytes.size() == static_cast<std::size_t>(allocation.arguments[0].offset));
        OA_CHECK(
            bytes.size() <= copy.size() && std::equal(bytes.begin(), bytes.end(), copy.begin())
        );
    }
    for (const auto& c : find_image_cases) {
        Cache f;
        f.images.construct(11);
        f.set_slot(
            1023, text(c.cache_file), text(c.saved_text), c.cache_tag, c.cache_flags, c.cache_refs
        );
        auto expected = std::make_unique<KingdomsImageHandler>(*f.table);
        apply_changes(c, find_image_changes, find_image_cache, *expected);
        OA_CHECK(f.images.load(text(c.file_text), text(c.part_text), c.tag, c.flags) == c.result);
        OA_CHECK(std::memcmp(f.table.get(), expected.get(), sizeof *expected) == 0);
    }
    for (const auto& c : no_room_cases) {
        Cache f;
        std::memset(f.table.get(), 1, sizeof *f.table);
        if (c.cache_part.buffer == no_room_saved) {
            f.table->slots[0].name = 0;
            f.set_slot(
                0,
                text(c.cache_file),
                text(c.saved_text),
                c.cache_tag,
                c.cache_flags,
                f.table->slots[0].cleared_after_name
            );
        }
        const char* path = c.path.buffer < 0 ? nullptr : text(c.file_text);
        const char* part = c.section.buffer < 0 ? nullptr : text(c.part_text);
        OA_CHECK(f.images.load(path, part, c.tag, c.flags) == c.result);
    }
    for (const auto& c : joined_cases) {
        Cache f;
        f.table->prefix = f.text("art/");
        f.table->tail = c.cache_loader.buffer < 0 ? 0 : 87;
        OA_CHECK(f.images.load_joined("RaiN", "drop", c.tag) == c.result);
        OA_CHECK(f.loader.actions.size() == c.call_count);
        if (c.call_count) {
            OA_CHECK(f.loader.file == "art/RaiN" && f.loader.part == "drop");
            OA_CHECK(
                f.loader.tag == static_cast<int32_t>(joined_calls[c.first_call].arguments[3].offset)
            );
        }
    }
}

void check_surface_calls() {
    for (const auto& c : draw_cases) {
        Cache f;
        f.surface(c);
        f.images.draw_image(c.x, c.y, c.width, c.height, c.index);
        OA_CHECK(f.loader.actions.size() == c.call_count);
        if (c.call_count) {
            std::vector<int32_t> args;
            const auto& call = draw_calls[c.first_call];
            for (int i = 1; i < call.argument_count; ++i)
                args.push_back(static_cast<int32_t>(call.arguments[i].offset));
            OA_CHECK(f.loader.arguments == args);
        }
    }
}

} // namespace

void check_image_slots() {
    check_lifetime();
    check_references();
    check_loads();
    check_surface_calls();
}
