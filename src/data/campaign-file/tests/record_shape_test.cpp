// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A short campaign name, six narrow paths and the description before the name.
#include "oa/data/campaign_file.hpp"
#include "oa/base/text.hpp"
#include "oa/test/check.hpp"

#include <cstdio>
#include <iterator>
#include <string>
#include <string_view>

#ifdef OA_CHECK_CAMPAIGN_STORAGE
namespace {
volatile std::size_t allocated_bytes{};
void* volatile previous_allocation{};
} // namespace

extern "C" void* __real_malloc(std::size_t size);
extern "C" void __real_free(void* data);

extern "C" void* __wrap_malloc(std::size_t size) {
    allocated_bytes = size;
    return __real_malloc(size);
}

extern "C" void __wrap_free(void* data) {
    if (data == previous_allocation)
        previous_allocation = nullptr;
    __real_free(data);
}
#endif

namespace {

using namespace oa::data::campaign_file;
namespace tdf = oa::formats::tdf;

struct Volume {
    char description[19]{"Synopsis"};
    char paths[6][23]{};
    char* briefing_text{};
    int32_t mission_file_size{93};
    char campaign_name[8]{};
    tdf::Document campaign{};
    uint8_t kind{};
    int32_t selected{-1};
};

template <bool Pad>
struct Library {
    static constexpr bool pad_strings = Pad;
    static constexpr int campaign_slot = 3;
    std::string& log;

    void initialize(Volume& volume) const {
        log += "init ";
        volume.selected = -2;
    }

    void resolve(Volume& volume) const {
        log += "resolve ";
        auto& slot = volume.paths[campaign_slot];
        std::snprintf(slot, sizeof slot, "shelf/%s.vol", volume.campaign_name);
    }

    bool read(tdf::Document& doc, const char* name) const {
        log += std::string("read ") + name + " ";
        constexpr char contents[] = "[MISSION0]{missionname=First;}";
        return std::string_view(name) == "shelf/history.vol" &&
               tdf::parse_text(&doc, contents, sizeof contents - 1, true, nullptr);
    }

    void missing(const char* name) const { log += std::string("missing ") + name + " "; }

    void bind(Volume& volume, int32_t index) const {
        log += "bind ";
        volume.selected = index;
        OA_CHECK(volume.campaign.root != nullptr);
    }
};

template <bool Pad>
void check_volume() {
    Volume shelf[3]{};
    auto& book = shelf[1];
    std::memset(book.paths, 'p', sizeof book.paths);
    std::memset(book.campaign_name, 'n', sizeof book.campaign_name);
    std::string log;
    Library<Pad> library{log};
    construct(book, uint8_t{7}, library);
    OA_CHECK(log == "init ");
    OA_CHECK(book.kind == 7 && book.selected == -2);
    OA_CHECK(book.mission_file_size == 0);
    OA_CHECK(book.campaign_name[0] == 0);
    OA_CHECK(book.campaign_name[7] == (Pad ? 0 : 'n'));
    for (const auto& slot : book.paths) {
        OA_CHECK(slot[0] == 0);
        OA_CHECK(slot[22] == (Pad ? 0 : 'p'));
    }
    OA_CHECK(load_file(book, "history of", library));
    OA_CHECK(log == "init resolve read shelf/history.vol bind ");
    OA_CHECK(std::string_view(book.campaign_name) == "history");
    OA_CHECK(path(book, 3) == book.paths[3]);
    OA_CHECK(path(book, 0) == nullptr);
    OA_CHECK(book.selected == 0);
    OA_CHECK(description(book) == book.description);
    OA_CHECK(std::string_view(description(book)) == "Synopsis");
    log.clear();
    book.selected = 9;
    book.mission_file_size = 157;
    oa::base::text::copy_terminated(book.paths[5], "old");
    OA_CHECK(!load_file(book, "lost", library));
    OA_CHECK(log == "resolve read shelf/lost.vol missing shelf/lost.vol ");
    OA_CHECK(!book.campaign_name[0] && !book.campaign.root && !book.campaign.from_archive);
    OA_CHECK(!path(book, 3) && !path(book, 5));
    OA_CHECK(book.selected == 9 && book.mission_file_size == 0);
    OA_CHECK(load_file(book, "history", library));
#ifdef OA_CHECK_CAMPAIGN_STORAGE
    previous_allocation = book.campaign.arena.head;
    OA_CHECK(previous_allocation != nullptr);
#endif
    OA_CHECK(load_file(book, nullptr, library));
#ifdef OA_CHECK_CAMPAIGN_STORAGE
    OA_CHECK(previous_allocation == nullptr);
#endif
    OA_CHECK(!book.campaign.root && !book.campaign_name[0]);
    OA_CHECK(shelf[0].selected == -1 && shelf[2].mission_file_size == 93);
    tdf::document_free(&book.campaign);
}

// Reference cases, generated: set kxrzgswqys, 5 cases. Do not edit by hand.
enum ReadBriefBuffer : int8_t { read_brief_file, read_brief_text };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReadBriefRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReadBriefCase {
    ReadBriefRef self{};
    uint8_t text_bytes_in[6]{};
    ReadBriefRef result{};
    /// Index into read_brief_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into read_brief_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReadBriefCase read_brief_cases[] = {
    {{read_brief_file, 0}, {97u, 9u, 98u, 32u, 10u, 13u}, {read_brief_text, 0}, 0, 4, 0, 3},
    {{read_brief_file, 0}, {32u, 10u, 32u, 32u, 13u, 32u}, {read_brief_text, 0}, 4, 6, 3, 3},
    {{read_brief_file, 0}, {72u, 105u, 33u, 32u, 32u, 9u}, {read_brief_text, 0}, 10, 1, 6, 3},
    {{read_brief_file, 0}, {32u, 97u, 98u, 99u, 100u, 101u}, {read_brief_text, 0}, 11, 1, 9, 3},
    {{read_brief_file, 0}, {0u, 0u, 0u, 0u, 0u, 0u}, {read_brief_text, 0}, 12, 1, 12, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReadBriefChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReadBriefChange read_brief_changes[] = {
    {read_brief_text, 3, 0x00},
    {read_brief_text, 4, 0x00},
    {read_brief_text, 5, 0x00},
    {read_brief_text, 6, 0x00},
    {read_brief_text, 1, 0x00},
    {read_brief_text, 2, 0x00},
    {read_brief_text, 3, 0x00},
    {read_brief_text, 4, 0x00},
    {read_brief_text, 5, 0x00},
    {read_brief_text, 6, 0x00},
    {read_brief_text, 6, 0x00},
    {read_brief_text, 1, 0x00},
    {read_brief_text, 6, 0x00},
};

enum ReadBriefCalled : uint8_t {
    read_brief_calls_size,
    read_brief_calls_allocate,
    read_brief_calls_read
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReadBriefCall {
    ReadBriefCalled called{};
    uint8_t argument_count{};
    ReadBriefRef arguments[4]{};
    ReadBriefRef result{};
};

inline constexpr ReadBriefCall read_brief_calls[] = {
    {read_brief_calls_size, 1, {{read_brief_file, 1284}}, {-1, 6}},
    {read_brief_calls_allocate, 2, {{-3, 0}, {-1, 7}}, {read_brief_text, 0}},
    {read_brief_calls_read,
     4,
     {{read_brief_file, 1284}, {read_brief_text, 0}, {-1, 0}, {-1, 6}},
     {read_brief_text, 0}},
    {read_brief_calls_size, 1, {{read_brief_file, 1284}}, {-1, 6}},
    {read_brief_calls_allocate, 2, {{-3, 0}, {-1, 7}}, {read_brief_text, 0}},
    {read_brief_calls_read,
     4,
     {{read_brief_file, 1284}, {read_brief_text, 0}, {-1, 0}, {-1, 6}},
     {read_brief_text, 0}},
    {read_brief_calls_size, 1, {{read_brief_file, 1284}}, {-1, 6}},
    {read_brief_calls_allocate, 2, {{-3, 0}, {-1, 7}}, {read_brief_text, 0}},
    {read_brief_calls_read,
     4,
     {{read_brief_file, 1284}, {read_brief_text, 0}, {-1, 0}, {-1, 6}},
     {read_brief_text, 0}},
    {read_brief_calls_size, 1, {{read_brief_file, 1284}}, {-1, 1}},
    {read_brief_calls_allocate, 2, {{-3, 0}, {-1, 2}}, {read_brief_text, 0}},
    {read_brief_calls_read,
     4,
     {{read_brief_file, 1284}, {read_brief_text, 0}, {-1, 0}, {-1, 1}},
     {read_brief_text, 0}},
    {read_brief_calls_size, 1, {{read_brief_file, 1284}}, {-1, 6}},
    {read_brief_calls_allocate, 2, {{-3, 0}, {-1, 7}}, {read_brief_text, 0}},
    {read_brief_calls_read,
     4,
     {{read_brief_file, 1284}, {read_brief_text, 0}, {-1, 0}, {-1, 6}},
     {-1, 0}},
};
// End of reference cases kxrzgswqys.

struct Store {
    std::string contents{};
    std::string log{};
    int32_t reported{};
    int32_t received{};
    void* context{this};
    int32_t (*size)(void*, const char*){handle_size};
    int32_t (*read)(void*, const char*, char*, uint32_t){handle_read};
    int32_t (*count)(void*, const char*){handle_count};

    static int32_t handle_size(void* context, const char* name) {
        auto& store = *static_cast<Store*>(context);
        store.log += std::string("size ") + name + " ";
        return store.reported;
    }

    static int32_t handle_read(void* context, const char* name, char* out, uint32_t capacity) {
        auto& store = *static_cast<Store*>(context);
        store.log += std::string("read ") + name + " " + std::to_string(capacity);
        if (store.received != 0)
            store.contents.copy(out, capacity);
        return store.received;
    }

    static int32_t handle_count(void* context, const char* pattern) {
        static_cast<Store*>(context)->log += pattern;
        return 8;
    }
};

void check_refresh() {
    Volume book;
    Store store;
    oa::base::text::copy_terminated(book.paths[4], "a");
    for (const auto& sample : read_brief_cases) {
        const auto* calls = read_brief_calls + sample.first_call;
        store.contents.assign(std::begin(sample.text_bytes_in), std::end(sample.text_bytes_in));
        store.log.clear();
        store.reported = static_cast<int32_t>(calls[0].result.offset);
        // The refresh service reports success, not a byte count.
        store.received = calls[2].result.buffer == read_brief_text ? 1 : 0;
        OA_CHECK(sample.call_count == 3 && sample.result.buffer == read_brief_text);
        OA_CHECK(
            calls[0].called == read_brief_calls_size &&
            calls[1].called == read_brief_calls_allocate && calls[2].called == read_brief_calls_read
        );
#ifdef OA_CHECK_CAMPAIGN_STORAGE
        previous_allocation = book.briefing_text;
#endif
        const char* text = load_briefing_text(book, &store, 4, BriefingRead::refresh);
        OA_CHECK(text && text == briefing_text(book));
#ifdef OA_CHECK_CAMPAIGN_STORAGE
        OA_CHECK(previous_allocation == nullptr);
        OA_CHECK(allocated_bytes == static_cast<std::size_t>(calls[1].arguments[1].offset));
#endif
        OA_CHECK(store.log == "size a read a " + std::to_string(calls[2].arguments[3].offset));
        std::string expected = store.contents;
        expected.resize(static_cast<size_t>(calls[1].arguments[1].offset), '!');
        for (uint32_t i = 0; i < sample.change_count; ++i) {
            const auto change = read_brief_changes[sample.first_change + i];
            expected.at(change.offset) = static_cast<char>(change.value);
        }
        OA_CHECK(text && std::memcmp(text, expected.data(), expected.size()) == 0);
    }
    const char* saved = briefing_text(book);
#ifdef OA_CHECK_CAMPAIGN_STORAGE
    previous_allocation = book.briefing_text;
#endif
    store.reported = 0;
    OA_CHECK(load_briefing_text(book, &store, 4, BriefingRead::refresh) == saved);
    store.log.clear();
    OA_CHECK(load_briefing_text(book, &store, 1, BriefingRead::refresh) == saved);
    OA_CHECK(store.log.empty());
#ifdef OA_CHECK_CAMPAIGN_STORAGE
    OA_CHECK(previous_allocation != nullptr);
#endif
    std::free(book.briefing_text);
}

void check_bind() {
    Volume book;
    Store store;
    oa::base::text::copy_terminated(book.paths[2], "b");
    store.contents = "line \r\n";
    store.reported = store.received = 7;
    const auto bind = [&](std::string_view pack = {}) {
        return load_briefing_text(book, &store, 2, BriefingRead::bind, pack);
    };
    OA_CHECK(bind("pack ") != nullptr);
    OA_CHECK(std::string_view(briefing_text(book)) == "pack ");
    OA_CHECK(store.log.empty());
    OA_CHECK(bind() != nullptr);
    OA_CHECK(store.log == "size b read b 7");
    OA_CHECK(std::string_view(briefing_text(book)) == "line \r\n");
    store.received = 1;
    OA_CHECK(std::string_view(bind()) == "l");
    store.received = -1;
    OA_CHECK(std::string_view(bind()).empty());
    store.received = 8;
    OA_CHECK(std::string_view(bind()).empty());
    store.reported = 0;
    OA_CHECK(!bind() && !briefing_text(book));
    store.reported = 16777217;
    OA_CHECK(!bind());
    store.reported = 16777216;
    store.received = 4;
    OA_CHECK(std::string_view(bind()) == "line");
    store.read = nullptr;
    OA_CHECK(!bind());
    store.size = nullptr;
    OA_CHECK(!bind());
    book.paths[2][0] = 0;
    OA_CHECK(!bind("unused") && !briefing_text(book));
}

void check_count() {
    Store store;
    OA_CHECK(count_files(&store, "shelf/*.vol", true, 7) == 0);
    OA_CHECK(count_files(&store, "shelf/*.vol", true) == 0);
    OA_CHECK(count_files(&store, "shelf/*.vol", false, 3) == 3);
    OA_CHECK(store.log.empty());
    OA_CHECK(count_files(&store, "shelf/*.vol", false) == 8);
    OA_CHECK(store.log == "shelf/*.vol");
    store.count = nullptr;
    OA_CHECK(count_files(&store, "", false) == 0);
    OA_CHECK(count_files<Store>(nullptr, "", false) == 0);
}

} // namespace

int main() {
    check_volume<false>();
    check_volume<true>();
    check_refresh();
    check_bind();
    check_count();
    return oa::test::check_exit_status();
}
