// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A campaign book and a definition file.

#include "oa/formats/hpi.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/data/tdf.hpp"
#include "oa/kingdoms/data/tdf/asset_open.hpp"
#include "oa/kingdoms/data/tdf/reader.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"
#include "oa/test/damaged_archive.hpp"
#include "oa/test/scratch_directory.hpp"

#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <new>
#include <source_location>
#include <string>
#include <string_view>

namespace {

namespace reader = oa::kingdoms::data::tdf::reader;
namespace formats = oa::formats::tdf;

constexpr int kLogCap = 32;

void* g_freed[kLogCap];
int g_freed_count = 0;

void clear_freed() {
    g_freed_count = 0;
}

bool was_freed(void* pointer) {
    for (int i = 0; i < g_freed_count; ++i) {
        if (g_freed[i] == pointer) {
            return true;
        }
    }
    return false;
}

void check_checksum_body() {
    const uint8_t one[] = {0x41, 0xff};
    OA_CHECK(formats::buffer_hash(one, 1) == 0x41414141u);
    OA_CHECK(formats::buffer_hash(one, 0) == 0u);
    OA_CHECK(formats::buffer_hash(nullptr, -1) == 0u);

    const uint8_t pair[] = {0x01, 0x02};
    OA_CHECK(formats::buffer_hash(pair, 2) == 0x02040303u);

    uint8_t ones[300];
    std::memset(ones, 0x01, sizeof ones);
    OA_CHECK(formats::buffer_hash(ones, 300) == 0x2c32002cu);

    const uint8_t five[] = {0x01, 0x00, 0x00, 0x00, 0xff};
    OA_CHECK(formats::buffer_hash(five, 5) == 0x0202fe00u);
}

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/data/tdf/tests/cases/reader_test.txt"
};

void check_index_cursor() {
    uint32_t pad[6] = {10, 11, 12, 13, 14, 15};
    reader::CursorRows rows{0x11111111u, pad + 2};
    OA_CHECK(reader::index_cursor(rows, 3) == pad + 5);
    OA_CHECK(*reader::index_cursor(rows, 3) == 15u);
    OA_CHECK(reader::index_cursor(rows, -1) == pad + 1);
    OA_CHECK(rows.unused == 0x11111111u);

    reader::CursorRows empty{0, nullptr};
    OA_CHECK(reader::index_cursor(empty, 0) == nullptr);
    OA_CHECK(reinterpret_cast<uintptr_t>(reader::index_cursor(empty, 3)) == 12u);
    OA_CHECK(reinterpret_cast<uintptr_t>(reader::index_cursor(empty, -1)) == 0xfffffffcU);
}

struct OpenLog {
    int archived = 0;
    int loose = 0;
    int size_calls = 0;
    int seek_at = -1;
    int read_size = -1;
    int read_result = 0;
    int flag_result = 0;
    int described = 0;
    int describe_flag = -1;
    int describe_size = -1;
    void* describe_buffer = nullptr;
    void* read_buffer = nullptr;
    const char* describe_path = nullptr;
    int closed = 0;
    int size_result = 0;
    void* opened = reinterpret_cast<void*>(static_cast<uintptr_t>(0x11));
};

OpenLog g_open;

void* open_archived(void*, const char* path) {
    g_open.archived += 1;
    OA_CHECK(std::strcmp(path, "units.tdf") == 0);
    return g_open.opened;
}

void* open_loose(void*, const char* path) {
    g_open.loose += 1;
    OA_CHECK(std::strcmp(path, "units.tdf") == 0);
    return g_open.opened;
}

int32_t file_size(void*, void* file) {
    g_open.size_calls += 1;
    OA_CHECK(file == g_open.opened);
    return g_open.size_result;
}

void seek_file(void*, void* file, int32_t position) {
    OA_CHECK(file == g_open.opened);
    g_open.seek_at = position;
}

int32_t read_file(void*, void* file, void* buffer, int32_t size) {
    OA_CHECK(file == g_open.opened);
    g_open.read_buffer = buffer;
    g_open.read_size = size;
    return g_open.read_result;
}

int32_t file_flag(void*, void* file) {
    OA_CHECK(file == g_open.opened);
    return g_open.flag_result;
}

void describe_file(
    void*, reader::DefinitionDocument&, void* buffer, int32_t size, int32_t flag, const char* path
) {
    g_open.described += 1;
    g_open.describe_buffer = buffer;
    g_open.describe_size = size;
    g_open.describe_flag = flag;
    g_open.describe_path = path;
}

void close_file(void*, void* file) {
    OA_CHECK(file == g_open.opened);
    g_open.closed += 1;
}

reader::OpenPathHooks open_hooks() {
    reader::OpenPathHooks hooks{};
    hooks.open_archived = open_archived;
    hooks.open_loose = open_loose;
    hooks.file_size = file_size;
    hooks.seek = seek_file;
    hooks.read = read_file;
    hooks.file_flag = file_flag;
    hooks.describe = describe_file;
    hooks.close = close_file;
    return hooks;
}

void check_open_path() {
    reader::DefinitionDocument document{};
    g_open = {};
    g_open.size_result = 4;
    g_open.read_result = 0;
    g_open.flag_result = 1;
    g_open.opened = reinterpret_cast<void*>(static_cast<uintptr_t>(0x11));
    OA_CHECK(reader::open_path(document, "units.tdf", 0, open_hooks()) == 1);
    OA_CHECK(g_open.archived == 1);
    OA_CHECK(g_open.loose == 0);
    OA_CHECK(g_open.seek_at == 0);
    OA_CHECK(g_open.read_size == 4);
    OA_CHECK(g_open.described == 1);
    OA_CHECK(g_open.describe_flag == 1);
    OA_CHECK(g_open.describe_size == 4);
    OA_CHECK(g_open.describe_buffer == g_open.read_buffer);
    OA_CHECK(g_open.describe_buffer != nullptr);
    OA_CHECK(std::strcmp(g_open.describe_path, "units.tdf") == 0);
    OA_CHECK(g_open.closed == 1);

    g_open = {};
    g_open.size_result = 4;
    g_open.read_result = 0;
    g_open.flag_result = 7;
    g_open.opened = reinterpret_cast<void*>(static_cast<uintptr_t>(0x11));
    OA_CHECK(reader::open_path(document, "units.tdf", 1, open_hooks()) == 1);
    OA_CHECK(g_open.archived == 0);
    OA_CHECK(g_open.loose == 1);
    OA_CHECK(g_open.describe_flag == 7);

    g_open = {};
    g_open.size_result = 4;
    g_open.read_result = 0;
    g_open.flag_result = 1;
    g_open.opened = reinterpret_cast<void*>(static_cast<uintptr_t>(0x11));
    OA_CHECK(reader::open_path(document, "units.tdf", 0x100u, open_hooks()) == 1);
    OA_CHECK(g_open.archived == 1);
    OA_CHECK(g_open.loose == 0);

    g_open = {};
    g_open.size_result = 0;
    g_open.opened = reinterpret_cast<void*>(static_cast<uintptr_t>(0x11));
    reader::OpenPathHooks no_read = open_hooks();
    no_read.seek = nullptr;
    no_read.read = nullptr;
    no_read.file_flag = nullptr;
    no_read.describe = nullptr;
    OA_CHECK(reader::open_path(document, "units.tdf", 1, no_read) == 0);
    OA_CHECK(g_open.closed == 1);
    OA_CHECK(g_open.described == 0);

    g_open = {};
    g_open.size_result = -1;
    g_open.opened = reinterpret_cast<void*>(static_cast<uintptr_t>(0x11));
    OA_CHECK(reader::open_path(document, "units.tdf", 1, no_read) == 0);
    OA_CHECK(g_open.closed == 1);

    g_open = {};
    g_open.size_result = 4;
    g_open.read_result = -1;
    g_open.opened = reinterpret_cast<void*>(static_cast<uintptr_t>(0x11));
    reader::OpenPathHooks failed_read = open_hooks();
    failed_read.file_flag = nullptr;
    failed_read.describe = nullptr;
    OA_CHECK(reader::open_path(document, "units.tdf", 0, failed_read) == 0);
    OA_CHECK(g_open.seek_at == 0);
    OA_CHECK(g_open.read_size == 4);
    OA_CHECK(g_open.closed == 1);
    OA_CHECK(g_open.described == 0);

    g_open = {};
    g_open.opened = nullptr;
    reader::OpenPathHooks failed_open = open_hooks();
    failed_open.file_size = nullptr;
    failed_open.close = nullptr;
    OA_CHECK(reader::open_path(document, "units.tdf", 0, failed_open) == 0);
    OA_CHECK(g_open.archived == 1);
    OA_CHECK(g_open.closed == 0);
}

enum FileArchivedBuffer : int8_t { file_archived_opened };

struct FileArchivedCase {
    const char* name{};
    oa::test::Ref file{};
    uint32_t opened_archive{};
    int32_t result{};
};

inline const auto& file_archived_cases = reference_file.cases<FileArchivedCase, 2>("file_archived");

/// What the description of a mounted file was handed.
struct AssetOpen : reader::AssetSource {
    int described = 0;
    int32_t flag = -1;
    std::string text;

    int32_t open(const char* path) {
        described = 0;
        flag = -1;
        text.clear();
        auto hooks = reader::asset_open_hooks(*this);
        hooks.describe = [](void* context,
                            reader::DefinitionDocument&,
                            void* buffer,
                            int32_t size,
                            int32_t archived,
                            const char*) {
            auto& log = static_cast<AssetOpen&>(*static_cast<reader::AssetSource*>(context));
            log.described += 1;
            log.flag = archived;
            log.text.assign(static_cast<const char*>(buffer), static_cast<std::size_t>(size));
        };
        reader::DefinitionDocument document{};
        return reader::open_path(document, path, 0, hooks);
    }
};

void check_asset_open() {
    namespace fs = std::filesystem;
    constexpr std::string_view loose = "[LOOSE]{Key=1;}";
    constexpr std::string_view packed = "[PACKED]{Key=22;}";
    const auto folder = oa::test::make_scratch_directory("definition-open");
    fs::create_directories(folder / "gamedata");
    fs::create_directories(folder / "pack");
    std::ofstream(folder / "gamedata" / "loose.tdf", std::ios::binary) << loose;
    std::ofstream(folder / "gamedata" / "empty.tdf", std::ios::binary);
    std::ofstream(folder / "pack" / "lost.tdf", std::ios::binary) << loose;
    const oa::HpiWriteFile file{"gamedata/packed.tdf", {packed.begin(), packed.end()}};
    const auto bytes = oa::write_hpi({&file, 1});
    std::ofstream(folder / "packed.hpi", std::ios::binary)
        .write(
            reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())
        );
    oa::test::write_damaged_archive(folder / "damaged.hpi", "gamedata/damaged.tdf", packed);
    {
        oa::AssetStore store(folder);
        store.mount(folder / "packed.hpi");
        store.mount(folder / "damaged.hpi");
        oa::PackLayerSpec layer{};
        layer.location = folder / "pack";
        layer.files.push_back({"gamedata/lost.tdf", "lost.tdf"});
        layer.label = "definitions";
        OA_CHECK(store.mount_pack_layer(std::move(layer)));
        fs::remove(folder / "pack" / "lost.tdf");

        AssetOpen opened;
        opened.store = &store;
        OA_CHECK(opened.open("gamedata/loose.tdf") == 1);
        OA_CHECK(opened.described == 1 && opened.text == loose);
        OA_CHECK(opened.flag == file_archived_cases[0].result);
        OA_CHECK(opened.open("GameData\\Packed.TDF") == 1);
        OA_CHECK(opened.described == 1 && opened.text == packed);
        OA_CHECK(opened.flag == file_archived_cases[1].result);
        OA_CHECK(!opened.failed);

        for (const char* path : {"gamedata/lost.tdf", "gamedata/damaged.tdf"}) {
            OA_CHECK(opened.open(path) == 0);
            OA_CHECK(opened.described == 0);
            OA_CHECK(opened.failed);
        }
        for (const char* path : {"gamedata/absent.tdf", "gamedata/empty.tdf"}) {
            OA_CHECK(opened.open(path) == 0);
            OA_CHECK(opened.described == 0);
            OA_CHECK(!opened.failed);
        }

        // A file shorter than the size asked for is not described from unset bytes.
        const auto hooks = reader::asset_open_hooks(opened);
        void* handle = hooks.open_archived(hooks.context, "gamedata/loose.tdf");
        OA_CHECK(handle != nullptr);
        if (handle != nullptr) {
            char buffer[loose.size() + 1]{};
            OA_CHECK(hooks.read(hooks.context, handle, buffer, sizeof buffer) == -1);
            OA_CHECK(opened.failed);
            hooks.close(hooks.context, handle);
        }
        OA_CHECK(hooks.open_loose == nullptr && hooks.describe == nullptr);
    }
    fs::remove_all(folder);

    char path[32]{};
    reader::write_base_path(nullptr, "side", path, "gamedata", "interface", "TDF");
    OA_CHECK(std::strcmp(path, "gamedata\\interface.TDF") == 0);
    OA_CHECK(reader::base_variant(nullptr) == nullptr);
}

struct BookLog {
    const char* steps[48]{};
    int count = 0;
    char directory[300]{};
    char save[300]{};
    int mode = -1;
    int shown = -1;
    const char* caption = nullptr;
    const char* label_name = nullptr;
    const char* label_kind = nullptr;
    reader::SessionMarker* prepared = nullptr;
    reader::SessionMarker* armed = nullptr;
    reader::SessionMarker* released = nullptr;
    reader::BookWindow* refreshed = nullptr;
    reader::BookWindow* chapter = nullptr;
    int key_fallback = -1;
    const char* key_name = nullptr;
    int present = 0;
    int value = 0;
    bool header_null = false;
    reader::SaveHeader* header = nullptr;
    bool header_released = false;
    reader::CampaignBook books[4]{};
    int book_count = 1;
    int book_index = 0;
    reader::MissionPlace mission{};
    void* label = reinterpret_cast<void*>(static_cast<uintptr_t>(1));
    int size = 0;
};

BookLog g_book;

void note(const char* step) {
    if (g_book.count < 48) {
        g_book.steps[g_book.count] = step;
        g_book.count += 1;
    }
}

void make_directories(void*, const char* path) {
    note("directories");
    std::snprintf(g_book.directory, sizeof g_book.directory, "%s", path);
}

void prepare_session(void*, reader::SessionMarker* session) {
    note("prepare");
    g_book.prepared = session;
}

void arm_session(void*, reader::SessionMarker* session, int32_t mode) {
    note("arm");
    g_book.armed = session;
    g_book.mode = mode;
}

void load_book_files(void*, const char* book_file, const char* detail) {
    note("load");
    OA_CHECK(std::strcmp(detail, "detail") == 0);
    OA_CHECK(book_file != nullptr);
}

void refresh_window(void*, reader::BookWindow* window) {
    note("refresh");
    g_book.refreshed = window;
}

void* find_static(void*, reader::BookWindow*, const char* name, const char* kind) {
    note("find");
    g_book.label_name = name;
    g_book.label_kind = kind;
    return g_book.label;
}

void set_caption(void*, void*, const char* text, int32_t shown) {
    note("caption");
    g_book.caption = text;
    g_book.shown = shown;
}

const reader::CampaignBook* current_book(void*) {
    note("book");
    const int index = g_book.book_index;
    if (g_book.book_index + 1 < g_book.book_count) {
        g_book.book_index += 1;
    }
    return &g_book.books[index];
}

const reader::MissionPlace* current_mission(void*) {
    note("mission");
    return &g_book.mission;
}

void advance_mission(void*, const reader::CampaignBook*) {
    note("advance");
    g_book.mission.index += 1;
}

int32_t loose_file_size(void*, const char* path) {
    note("size");
    std::snprintf(g_book.save, sizeof g_book.save, "%s", path);
    return g_book.size;
}

reader::SaveHeader* read_save_header(void*, const char*) {
    note("header");
    if (g_book.header_null) {
        return nullptr;
    }
    return g_book.header;
}

int32_t save_key_present(void*, reader::SaveHeader*, const char* key) {
    note("present");
    g_book.key_name = key;
    return g_book.present;
}

int32_t save_key_value(void*, reader::SaveHeader*, const char* key, int32_t fallback) {
    note("value");
    OA_CHECK(std::strcmp(key, "Victory") == 0);
    g_book.key_fallback = fallback;
    return g_book.value;
}

void release_save_header(void*, reader::SaveHeader* header) {
    note("release-save");
    OA_CHECK(header == g_book.header);
    g_book.header_released = true;
}

void show_chapter(void*, reader::BookWindow* window) {
    note("chapter");
    g_book.chapter = window;
}

void release_session(void*, reader::SessionMarker* session) {
    note("session");
    g_book.released = session;
}

reader::BookLoadHooks book_hooks() {
    reader::BookLoadHooks hooks{};
    hooks.make_directories = make_directories;
    hooks.prepare_session = prepare_session;
    hooks.arm_session = arm_session;
    hooks.load_book_files = load_book_files;
    hooks.refresh_window = refresh_window;
    hooks.find_static = find_static;
    hooks.set_caption = set_caption;
    hooks.current_book = current_book;
    hooks.current_mission = current_mission;
    hooks.advance_mission = advance_mission;
    hooks.loose_file_size = loose_file_size;
    hooks.read_save_header = read_save_header;
    hooks.save_key_present = save_key_present;
    hooks.save_key_value = save_key_value;
    hooks.release_save_header = release_save_header;
    hooks.show_chapter = show_chapter;
    hooks.release_session = release_session;
    return hooks;
}

void reset_book() {
    g_book = {};
    g_book.label = reinterpret_cast<void*>(static_cast<uintptr_t>(1));
    g_book.book_count = 1;
    g_book.header = new reader::SaveHeader{};
}

bool step_is(int index, const char* name) {
    return index < g_book.count && std::strcmp(g_book.steps[index], name) == 0;
}

int count_step(const char* name) {
    int count = 0;
    for (int i = 0; i < g_book.count; ++i) {
        if (std::strcmp(g_book.steps[i], name) == 0) {
            count += 1;
        }
    }
    return count;
}

void check_campaign_book() {
    reader::BookWindow window{};
    reset_book();
    g_book.books[0].name = "book of darien.tdf";
    g_book.books[0].mission_count = 0;
    g_book.mission.index = 5;
    g_book.size = 0;
    reader::load_campaign_book(window, "Book of Darien.tdf", "detail", "Ada", book_hooks());
    OA_CHECK(std::strcmp(g_book.directory, "SavedGames\\Book of Darien.tdf") == 0);
    OA_CHECK(g_book.mode == 1);
    OA_CHECK(std::strcmp(g_book.label_name, "BookName") == 0);
    OA_CHECK(std::strcmp(g_book.label_kind, "Static") == 0);
    OA_CHECK(std::strcmp(g_book.caption, "Book of Darien.tdf") == 0);
    OA_CHECK(g_book.shown == 1);
    OA_CHECK(std::strcmp(g_book.save, "SavedGames\\Ada\\highwater.tak") == 0);
    OA_CHECK(g_book.prepared == g_book.armed);
    OA_CHECK(g_book.prepared == g_book.released);
    OA_CHECK(g_book.refreshed == &window);
    OA_CHECK(g_book.chapter == &window);
    OA_CHECK(step_is(0, "directories"));
    OA_CHECK(step_is(1, "prepare"));
    OA_CHECK(step_is(2, "arm"));
    OA_CHECK(step_is(3, "load"));
    OA_CHECK(step_is(4, "refresh"));
    OA_CHECK(step_is(5, "find"));
    OA_CHECK(count_step("advance") == 0);
    OA_CHECK(count_step("header") == 0);
    OA_CHECK(count_step("chapter") == 1);
    OA_CHECK(count_step("session") == 1);
    ::operator delete(g_book.header);

    reset_book();
    g_book.books[0].name = "Book of Darien.tdf";
    g_book.books[0].mission_count = 0;
    g_book.mission.index = 9;
    g_book.size = 0;
    reader::load_campaign_book(window, "arg.tdf", "detail", "Ada", book_hooks());
    OA_CHECK(std::strcmp(g_book.directory, "SavedGames\\arg.tdf") == 0);
    OA_CHECK(std::strcmp(g_book.save, "SavedGames\\Ada\\highwater.tak") == 0);
    OA_CHECK(std::strcmp(g_book.caption, "arg.tdf") == 0);
    ::operator delete(g_book.header);

    reset_book();
    g_book.books[0].name = "BOOK OF DARIEN.TDF";
    g_book.books[0].mission_count = 0;
    g_book.mission.index = 9;
    g_book.size = 0;
    reader::load_campaign_book(window, "arg.tdf", "detail", "Ada", book_hooks());
    OA_CHECK(std::strcmp(g_book.save, "SavedGames\\Ada\\highwater.tak") == 0);
    ::operator delete(g_book.header);

    reset_book();
    g_book.books[0].name = "other.tdf";
    g_book.books[1].name = "iron.tdf";
    g_book.books[0].mission_count = 0;
    g_book.books[1].mission_count = 0;
    g_book.book_count = 2;
    g_book.size = 8;
    g_book.header_null = true;
    reader::load_campaign_book(window, "other.tdf", "detail", nullptr, book_hooks());
    OA_CHECK(std::strcmp(g_book.save, "SavedGames\\\\highwaterEXPiron.tdf.tak") == 0);
    OA_CHECK(count_step("book") == 2);
    OA_CHECK(count_step("header") == 1);
    OA_CHECK(count_step("chapter") == 0);
    OA_CHECK(count_step("advance") == 0);
    OA_CHECK(count_step("mission") == 0);
    OA_CHECK(count_step("session") == 1);
    OA_CHECK(g_book.released != nullptr);
    ::operator delete(g_book.header);

    reset_book();
    g_book.books[0].name = "iron.tdf";
    g_book.books[0].mission_count = 2;
    g_book.mission.index = 0;
    g_book.size = 4;
    g_book.present = 1;
    g_book.value = 0;
    clear_freed();
    reader::load_campaign_book(window, "other.tdf", "detail", "Ada", book_hooks());
    OA_CHECK(std::strcmp(g_book.save, "SavedGames\\Ada\\highwaterEXPiron.tdf.tak") == 0);
    OA_CHECK(std::strcmp(g_book.key_name, "Victory") == 0);
    OA_CHECK(g_book.key_fallback == 0);
    OA_CHECK(g_book.header_released);
    OA_CHECK(was_freed(g_book.header));
    OA_CHECK(count_step("advance") == 1);
    OA_CHECK(count_step("chapter") == 1);
    OA_CHECK(g_book.mission.index == 1);

    reset_book();
    g_book.books[0].name = "iron.tdf";
    g_book.books[0].mission_count = 2;
    g_book.mission.index = 0;
    g_book.size = 4;
    g_book.present = 0;
    g_book.value = 5;
    reader::BookLoadHooks absent = book_hooks();
    absent.save_key_value = nullptr;
    reader::load_campaign_book(window, "other.tdf", "detail", "Ada", absent);
    OA_CHECK(count_step("value") == 0);
    OA_CHECK(count_step("advance") == 2);
    OA_CHECK(g_book.mission.index == 2);
    OA_CHECK(was_freed(g_book.header));

    reset_book();
    g_book.books[0].name = "iron.tdf";
    g_book.books[0].mission_count = 1;
    g_book.mission.index = 0;
    g_book.size = 4;
    g_book.present = 1;
    g_book.value = 7;
    reader::load_campaign_book(window, "other.tdf", "detail", "Ada", book_hooks());
    OA_CHECK(count_step("advance") == 1);
    OA_CHECK(g_book.key_fallback == 0);
    OA_CHECK(was_freed(g_book.header));

    reset_book();
    g_book.books[0].name = "book of darien.tdf";
    g_book.books[0].mission_count = 3;
    g_book.mission.index = 0;
    g_book.size = 0;
    g_book.label = nullptr;
    reader::BookLoadHooks unlabeled = book_hooks();
    unlabeled.set_caption = nullptr;
    reader::load_campaign_book(window, "arg.tdf", "detail", "Ada", unlabeled);
    OA_CHECK(count_step("caption") == 0);
    OA_CHECK(count_step("advance") == 3);
    OA_CHECK(g_book.mission.index == 3);
    OA_CHECK(std::strcmp(g_book.save, "SavedGames\\Ada\\highwater.tak") == 0);
    ::operator delete(g_book.header);

    reset_book();
    g_book.books[0].name = "[ook of darien.tdf";
    g_book.books[0].mission_count = 0;
    g_book.size = 0;
    g_book.label = nullptr;
    reader::load_campaign_book(window, "arg.tdf", "detail", "Ada", unlabeled);
    OA_CHECK(std::strcmp(g_book.save, "SavedGames\\Ada\\highwaterEXP[ook of darien.tdf.tak") == 0);
    ::operator delete(g_book.header);

    char long_name[245];
    std::memset(long_name, 'n', 244);
    long_name[244] = '\0';
    reset_book();
    g_book.books[0].name = "book of darien.tdf";
    g_book.books[0].mission_count = 0;
    g_book.mission.index = 1;
    g_book.size = 0;
    reader::load_campaign_book(window, long_name, "detail", "Ada", book_hooks());
    char expected[256];
    std::memcpy(expected, "SavedGames\\", 11);
    std::memcpy(expected + 11, long_name, 244);
    expected[255] = '\0';
    OA_CHECK(std::memcmp(g_book.directory, expected, 256) == 0);
    ::operator delete(g_book.header);
}

int32_t read_after_seek(void* context, void* file, void* buffer, int32_t size) {
    OA_CHECK(g_open.seek_at == 0);
    return read_file(context, file, buffer, size);
}

void seek_before_read(void* context, void* file, int32_t position) {
    OA_CHECK(g_open.read_size == -1);
    seek_file(context, file, position);
}

const char* g_loaded_book = nullptr;

void load_book_files_noted(void* context, const char* book_file, const char* detail) {
    g_loaded_book = book_file;
    load_book_files(context, book_file, detail);
}

void release_save_before_free(void* context, reader::SaveHeader* header) {
    OA_CHECK(!was_freed(header));
    release_save_header(context, header);
}

bool steps_from(int first, const char* const* names, int count) {
    if (first + count != g_book.count) {
        return false;
    }
    for (int i = 0; i < count; ++i) {
        if (!step_is(first + i, names[i])) {
            return false;
        }
    }
    return true;
}

int first_step(const char* name) {
    for (int i = 0; i < g_book.count; ++i) {
        if (std::strcmp(g_book.steps[i], name) == 0) {
            return i;
        }
    }
    return -1;
}

void check_review_cases() {
    {
        reader::DefinitionDocument document{};
        const uint32_t loose_flags[] = {2u, 0x80u, 0xffu};
        for (uint32_t flag : loose_flags) {
            g_open = {};
            g_open.size_result = 4;
            OA_CHECK(reader::open_path(document, "units.tdf", flag, open_hooks()) == 1);
            OA_CHECK(g_open.loose == 1);
            OA_CHECK(g_open.archived == 0);
        }
        g_open = {};
        g_open.size_result = 4;
        OA_CHECK(reader::open_path(document, "units.tdf", 0x200u, open_hooks()) == 1);
        OA_CHECK(g_open.archived == 1);
        OA_CHECK(g_open.loose == 0);

        g_open = {};
        g_open.size_result = 1;
        reader::OpenPathHooks ordered = open_hooks();
        ordered.read = read_after_seek;
        ordered.seek = seek_before_read;
        OA_CHECK(reader::open_path(document, "units.tdf", 1, ordered) == 1);
        OA_CHECK(g_open.read_size == 1);
        OA_CHECK(g_open.describe_size == 1);
        OA_CHECK(g_open.closed == 1);

        const int32_t failed[] = {-2, INT32_MIN};
        for (int32_t result : failed) {
            g_open = {};
            g_open.size_result = 4;
            g_open.read_result = result;
            OA_CHECK(reader::open_path(document, "units.tdf", 0, open_hooks()) == 0);
            OA_CHECK(g_open.described == 0);
            OA_CHECK(g_open.closed == 1);
        }
        g_open = {};
        g_open.size_result = 4;
        g_open.read_result = INT32_MAX;
        OA_CHECK(reader::open_path(document, "units.tdf", 0, open_hooks()) == 1);
        OA_CHECK(g_open.described == 1);
    }
    reader::BookWindow window{};
    reset_book();
    g_book.books[0].name = "iron.tdf";
    g_book.books[0].mission_count = 2;
    g_book.size = INT32_MIN;
    g_book.present = 1;
    g_book.value = 0;
    reader::BookLoadHooks checked = book_hooks();
    checked.load_book_files = load_book_files_noted;
    checked.release_save_header = release_save_before_free;
    clear_freed();
    reader::load_campaign_book(window, "other.tdf", "detail", "Ada", checked);
    OA_CHECK(std::strcmp(g_loaded_book, "other.tdf") == 0);
    OA_CHECK(count_step("header") == 1);
    OA_CHECK(was_freed(g_book.header));
    {
        const char* const tail[] = {
            "release-save",
            "book",
            "mission",
            "book",
            "advance",
            "book",
            "mission",
            "chapter",
            "session"
        };
        OA_CHECK(steps_from(first_step("release-save"), tail, 9));
    }
    const int32_t presents[] = {0x100, -1};
    for (int32_t present : presents) {
        reset_book();
        g_book.books[0].name = "iron.tdf";
        g_book.books[0].mission_count = 2;
        g_book.size = 4;
        g_book.present = present;
        g_book.value = 0;
        reader::load_campaign_book(window, "other.tdf", "detail", "Ada", book_hooks());
        OA_CHECK(count_step("value") == 1);
        OA_CHECK(count_step("advance") == 1);
    }
    reset_book();
    g_book.books[0].name = "iron.tdf";
    g_book.books[0].mission_count = 2;
    g_book.size = 4;
    g_book.present = 1;
    g_book.value = INT32_MIN;
    reader::load_campaign_book(window, "other.tdf", "detail", "Ada", book_hooks());
    OA_CHECK(count_step("advance") == 2);
    reset_book();
    g_book.books[0].name = "iron.tdf";
    g_book.books[0].mission_count = 3;
    g_book.mission.index = 2;
    g_book.size = 4;
    g_book.present = 1;
    g_book.value = 0;
    reader::load_campaign_book(window, "other.tdf", "detail", "Ada", book_hooks());
    OA_CHECK(count_step("advance") == 0);
    OA_CHECK(count_step("chapter") == 1);
    reset_book();
    g_book.books[0].name = "iron.tdf";
    g_book.books[0].mission_count = 3;
    g_book.mission.index = 3;
    g_book.size = 0;
    reader::load_campaign_book(window, "other.tdf", "detail", "Ada", book_hooks());
    OA_CHECK(count_step("advance") == 0);
    ::operator delete(g_book.header);
    reset_book();
    g_book.books[0].name = "iron.tdf";
    g_book.books[0].mission_count = 2;
    g_book.size = 0;
    reader::load_campaign_book(window, "other.tdf", "detail", "Ada", book_hooks());
    {
        const char* const tail[] = {
            "size",
            "book",
            "mission",
            "book",
            "advance",
            "book",
            "mission",
            "book",
            "advance",
            "book",
            "mission",
            "chapter",
            "session"
        };
        OA_CHECK(steps_from(first_step("size"), tail, 13));
    }
    ::operator delete(g_book.header);
    reset_book();
    g_book.books[0].name = nullptr;
    g_book.books[0].mission_count = 0;
    g_book.size = 0;
    reader::load_campaign_book(window, "other.tdf", "detail", "Ada", book_hooks());
    OA_CHECK(std::strcmp(g_book.save, "SavedGames\\Ada\\highwaterEXP.tak") == 0);
    OA_CHECK(count_step("book") == 3);
    ::operator delete(g_book.header);
}

void check_unset_hook_ends_the_program() {
    oa::test::expect_abort_with("not implemented: make_directories", [] {
        reader::BookWindow window{};
        reader::BookLoadHooks hooks{};
        reader::load_campaign_book(window, "arg.tdf", "detail", "Ada", hooks);
    });
}

void check_overlong_book_path_ends_the_program() {
    oa::test::expect_abort_with("path full: book path", [] {
        char book_file[246];
        std::memset(book_file, 'n', 245);
        book_file[245] = '\0';
        reader::BookWindow window{};
        reader::BookLoadHooks hooks{};
        reader::load_campaign_book(window, book_file, "detail", "Ada", hooks);
    });
}

// Runs a book load in a child process and checks that it ends naming `message`.
void check_book_load_ends(
    const char* book_file,
    const char* book_name,
    const char* account,
    const char* message,
    std::source_location where = std::source_location::current()
) {
    oa::test::expect_abort_with(
        message,
        [&] {
            reset_book();
            g_book.books[0].name = book_name;
            g_book.books[0].mission_count = 0;
            g_book.size = 0;
            reader::BookWindow window{};
            reader::load_campaign_book(window, book_file, "detail", account, book_hooks());
        },
        where
    );
}

void check_overlong_save_paths_end_the_program() {
    // A save file of 255 characters fits; 256 ends the program.
    char name[241];
    std::memset(name, 'b', 240);
    name[240] = '\0';
    check_book_load_ends("arg.tdf", name, "Ada", "path full: save file");
    name[239] = '\0';
    check_book_load_ends("arg.tdf", name, "Ada", "path full: save path");

    // A save path of 255 characters fits; 256 ends the program.
    char account[232];
    std::memset(account, 'a', 231);
    account[231] = '\0';
    check_book_load_ends("arg.tdf", "book of darien.tdf", account, "path full: save path");
    account[230] = '\0';
    reset_book();
    g_book.books[0].name = "book of darien.tdf";
    g_book.books[0].mission_count = 0;
    g_book.size = 0;
    reader::BookWindow window{};
    reader::load_campaign_book(window, "arg.tdf", "detail", account, book_hooks());
    OA_CHECK(std::strlen(g_book.save) == 255);
    OA_CHECK(std::strncmp(g_book.save + 242, "highwater.tak", 14) == 0);
    ::operator delete(g_book.header);
}

} // namespace

// The release below hands blocks to std::free, so blocks come from std::malloc:
// allocation and release go through the same owner.
void* operator new(std::size_t size) {
    if (void* pointer = std::malloc(size == 0 ? 1 : size))
        return pointer;
    throw std::bad_alloc();
}

void operator delete(void* pointer) noexcept {
    if (pointer != nullptr && g_freed_count < kLogCap) {
        g_freed[g_freed_count] = pointer;
        g_freed_count += 1;
    }
    std::free(pointer);
}

void operator delete(void* pointer, std::size_t) noexcept {
    ::operator delete(pointer);
}

int main() {
    check_checksum_body();
    check_index_cursor();
    check_open_path();
    check_asset_open();
    check_campaign_book();
    check_review_cases();
    check_unset_hook_ends_the_program();
    check_overlong_book_path_ends_the_program();
    check_overlong_save_paths_end_the_program();
    return oa::test::check_exit_status();
}
