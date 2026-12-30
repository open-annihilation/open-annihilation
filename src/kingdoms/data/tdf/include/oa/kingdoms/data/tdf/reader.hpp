// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A campaign book and a definition file.
#pragma once

#include <cstddef>
#include <cstdint>

namespace oa::kingdoms::data::tdf::reader {

/// Rows addressed by an index. `rows` is the first row.
struct CursorRows {
    uint32_t unused{};
    uint32_t* rows{};
};

/// The book screen the load refreshes.
struct BookWindow {};

/// The session kept for the duration of one book load.
struct SessionMarker {};

/// The save whose Victory key decides how far the missions advance.
struct SaveHeader {};

/// The document a definition file is described into.
struct DefinitionDocument {};

/// The open book and how many missions it holds.
///
/// This layout is the hook's own. The campaign's record replaces it when
/// that record is declared. `name` is the book file name. A null name is
/// treated as empty.
struct CampaignBook {
    const char* name{};
    int32_t mission_count{};
};

/// The mission currently selected in the open book.
///
/// This layout is the hook's own. The campaign's record replaces it when
/// that record is declared.
struct MissionPlace {
    int32_t index{};
};

/// Calls that open one definition file.
///
/// `context` is the file layer. Each function must be set before it is called.
/// A call through an unset one ends the program and names the hook. The file
/// layer binds the opens, the size, the seek, the read, the close and the
/// flag. The definition parser binds `describe`.
///
/// `open_archived` and `open_loose` return the open file, or null when the
/// open fails. Null does not close.
///
/// `file_size` returns the signed size. Zero and any negative size close the
/// file and skip the read.
///
/// `seek` is called with position 0. Its result is ignored.
///
/// `read` returns the signed result of the read. Zero still describes the
/// buffer. A negative result frees the buffer, closes, and does not describe.
///
/// `file_flag` returns every bit of its result. That value is passed to
/// `describe` unchanged. The file layer's call is 0 when the file reports 0
/// and 1 otherwise.
///
/// `describe` receives the buffer, the size, the flag and the path. Its result
/// is ignored. The buffer is freed after it returns.
struct OpenPathHooks {
    void* context{};

    /// Opens `path` from the archives. Must be set when the low byte of the
    /// flag is 0. Returns the file, or null.
    void* (*open_archived)(void* context, const char* path){};

    /// Opens `path` as a loose file. Must be set when the low byte of the
    /// flag is not 0. Returns the file, or null.
    void* (*open_loose)(void* context, const char* path){};

    /// Signed size of `file`. Must be set after an open succeeds.
    int32_t (*file_size)(void* context, void* file){};

    /// Moves `file` to `position`. Must be set when the size is above 0.
    /// The result is ignored.
    void (*seek)(void* context, void* file, int32_t position){};

    /// Reads `size` bytes into `buffer`. Must be set when the size is above 0.
    ///
    /// Returns the signed read result. Every bit is tested: negative fails.
    int32_t (*read)(void* context, void* file, void* buffer, int32_t size){};

    /// Flag stored with the description. Must be set when the read result is
    /// not negative. Every bit is passed on.
    int32_t (*file_flag)(void* context, void* file){};

    /// Describes `buffer` into `document`. Must be set when the read succeeds.
    /// The result is ignored.
    void (*describe)(
        void* context,
        DefinitionDocument& document,
        void* buffer,
        int32_t size,
        int32_t flag,
        const char* path
    ){};

    /// Closes `file`. Must be set after an open succeeds. The result is ignored.
    void (*close)(void* context, void* file){};
};

/// Calls that load one campaign book onto its screen.
///
/// `context` is the campaign. Each function must be set before it is called.
/// A call through an unset one ends the program and names the hook.
///
/// `make_directories` creates each component of the book path. The result is
/// ignored. The file layer binds it.
///
/// `prepare_session` and `release_session` bracket the load. The front end
/// binds them. `arm_session` is called with mode 1. The mission session binds
/// it. Results are ignored.
///
/// `load_book_files` receives the book-file argument and the detail argument.
/// The campaign catalogue binds it. The result is ignored.
///
/// `refresh_window` runs after the book files load and before the label is
/// set. The window binds it. The result is ignored.
///
/// `find_static` looks up a label by name and class. It is called with
/// BookName, then Static. Null means the label is absent and the caption is
/// skipped. The interface binds it.
///
/// `set_caption` receives the book-file argument and 1. The result is ignored.
///
/// `current_book` returns the open book. `current_mission` returns the
/// selected mission. Both are read again on every step of the walk. The
/// campaign's book cursor binds them.
///
/// `advance_mission` steps the book. The campaign page binds it. The result
/// is ignored.
///
/// `loose_file_size` returns the signed size of a loose file, or 0 when the
/// file is missing or empty. The file layer binds it.
///
/// `read_save_header` returns the save, or null. Null skips the chapter and
/// the mission walk. The saved-game bank binds it, once that bank is shared.
///
/// `save_key_present` returns 0 when the key is absent and any other value
/// when it is present. Every bit is tested.
///
/// `save_key_value` returns the integer stored for the key, or `fallback`
/// when the caller passes one. Every bit is tested: 0 stops one mission
/// short of the count, and any other value walks the whole count.
///
/// `release_save_header` releases the records inside the save. The result is
/// ignored. The save is then freed.
///
/// `show_chapter` runs after a walk, and is skipped when the save is null.
/// The chapter screen binds it. The result is ignored.
///
/// `release_session` runs on every path, including a null save.
struct BookLoadHooks {
    void* context{};

    /// Creates each directory in `path`. Must be set. The result is ignored.
    void (*make_directories)(void* context, const char* path){};

    /// Prepares `session`. Must be set. The result is ignored.
    void (*prepare_session)(void* context, SessionMarker* session){};

    /// Arms `session` in `mode`. Must be set. The result is ignored.
    /// `mode` is 1.
    void (*arm_session)(void* context, SessionMarker* session, int32_t mode){};

    /// Loads the book named `book_file`. Must be set. The result is ignored.
    void (*load_book_files)(void* context, const char* book_file, const char* detail){};

    /// Refreshes `window` after the book files load. Must be set.
    /// The result is ignored.
    void (*refresh_window)(void* context, BookWindow* window){};

    /// Finds the label `name` of class `kind`. Must be set.
    ///
    /// Returns the label, or null when it is absent. Called with BookName
    /// and Static.
    void* (*find_static)(void* context, BookWindow* window, const char* name, const char* kind){};

    /// Sets the label text to `text`. Must be set when a label was found.
    /// The result is ignored. `shown` is 1.
    void (*set_caption)(void* context, void* label, const char* text, int32_t shown){};

    /// The open book. Must be set. The name may be null, which means empty.
    const CampaignBook* (*current_book)(void* context){};

    /// The selected mission. Must be set when a mission walk runs.
    const MissionPlace* (*current_mission)(void* context){};

    /// Steps `book` to the next mission. Must be set when the walk advances.
    /// The result is ignored.
    void (*advance_mission)(void* context, const CampaignBook* book){};

    /// Signed size of the loose file `path`. Must be set.
    /// Zero means the file is missing or empty.
    int32_t (*loose_file_size)(void* context, const char* path){};

    /// Reads the save at `path`. Must be set when the loose file is not empty.
    ///
    /// Returns the save, or null. Null skips the chapter and the walk.
    SaveHeader* (*read_save_header)(void* context, const char* path){};

    /// 0 when `key` is absent, otherwise nonzero. Must be set when a save
    /// was read. Every bit is tested.
    int32_t (*save_key_present)(void* context, SaveHeader* header, const char* key){};

    /// Integer stored for `key`, or `fallback`. Must be set when the key is
    /// present. Every bit is tested.
    int32_t (*save_key_value)(
        void* context, SaveHeader* header, const char* key, int32_t fallback
    ){};

    /// Releases the records inside `header`. Must be set when a save was read.
    /// The result is ignored.
    void (*release_save_header)(void* context, SaveHeader* header){};

    /// Shows the chapter on `window`. Must be set when the save was read or
    /// the loose file was empty. The result is ignored.
    void (*show_chapter)(void* context, BookWindow* window){};

    /// Ends `session`. Must be set. Runs on every path. The result is ignored.
    void (*release_session)(void* context, SessionMarker* session){};
};

/// The row at `index`, which may be negative and walk back from `rows`.
///
/// A null row pointer and a zero index return null. A null row pointer and
/// any other index return that index times four, as an address.
///
/// @param rows record holding the first row
/// @param index signed row index
/// @return the row address
[[nodiscard]] uint32_t* index_cursor(const CursorRows& rows, int32_t index) noexcept;

/// Opens `path`, reads it, and describes the bytes into `document`.
///
/// The low byte of `loose` chooses the open: 0 uses the archives and any
/// other byte uses a loose file. The rest of `loose` is ignored. A failed
/// open returns 0. A size of 0 or below closes and returns 0. The read starts
/// at position 0. Returns 1 only when a read was performed and its result was
/// not negative.
///
/// @param document document the description is stored on
/// @param path file to open
/// @param loose low byte 0 archives the open; any other low byte is a loose file
/// @param hooks file calls; an unset call ends the program and names the hook
/// @return 1 when the bytes were described, otherwise 0
[[nodiscard]] int32_t open_path(
    DefinitionDocument& document, const char* path, uint32_t loose, const OpenPathHooks& hooks
) noexcept;

/// Loads one campaign book and advances its mission from the saved Victory.
///
/// The book path is SavedGames and the book-file argument. The caption is
/// that same argument, on the BookName label of class Static. The save file
/// is highwater.tak when the book record's name matches book of darien.tdf,
/// and highwaterEXP plus that name plus .tak otherwise. Each of those three
/// paths is 256 bytes, which is the engine's limit: a path that does not fit
/// ends the program and names that path. A null account is an empty directory
/// component. Victory 0 advances while the mission index is below the count
/// minus 1. A missing Victory, or any other value, advances while the index
/// is below the count. A null save skips the chapter.
///
/// @param window book screen
/// @param book_file file name of the book, used in the path and the caption
/// @param detail passed to the book-file load
/// @param account player account; null means an empty name
/// @param hooks campaign calls; an unset call ends the program and names the hook
/// @quirk Only A to Z change case in the book-name match, so a punctuation
///        difference does not select highwater.tak.
/// @quirk Victory stored as 0 stops one mission short of the count.
void load_campaign_book(
    BookWindow& window,
    const char* book_file,
    const char* detail,
    const char* account,
    const BookLoadHooks& hooks
) noexcept;

} // namespace oa::kingdoms::data::tdf::reader
