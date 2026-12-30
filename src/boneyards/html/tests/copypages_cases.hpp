// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/test/reference_cases.hpp"

#include <cstdint>

namespace html_recorded_cases {

inline constexpr oa::test::ReferenceCases copypages_cases_file{
    "src/boneyards/html/tests/cases/copypages_cases.txt"
};

enum HtmlCopyKeyedPicturePagesBuffer : int8_t {
    html_copy_keyed_picture_pages_owner,
    html_copy_keyed_picture_pages_page0_desc,
    html_copy_keyed_picture_pages_page1_desc,
    html_copy_keyed_picture_pages_doc,
    html_copy_keyed_picture_pages_dib,
    html_copy_keyed_picture_pages_source,
    html_copy_keyed_picture_pages_device,
    html_copy_keyed_picture_pages_device_table
};

struct HtmlCopyKeyedPicturePagesCase {
    const char* name{};
    oa::test::Ref obj{};
    oa::test::Ref owner_page0_desc{};
    oa::test::Ref owner_page1_desc{};
    oa::test::Ref owner_doc{};
    int32_t owner_max_rows{};
    uint32_t owner_tex0{};
    uint32_t owner_tex1{};
    int32_t owner_scroll_idx{};
    int32_t owner_scroll_rng{};
    int32_t page0_desc_width{};
    int32_t page1_desc_width{};
    oa::test::Ref doc_dib{};
    oa::test::Ref dib_pixels{};
    int32_t dib_width{};
    int32_t dib_height{};
    oa::test::Ref device_first_word{};
    uint32_t device_submit_word{};
    /// Index into html_copy_keyed_picture_pages_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into html_copy_keyed_picture_pages_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum HtmlCopyKeyedPicturePagesCalled : uint8_t {
    html_copy_keyed_picture_pages_calls_get_mgr,
    html_copy_keyed_picture_pages_calls_lock_dev,
    html_copy_keyed_picture_pages_calls_unlock_dev,
    html_copy_keyed_picture_pages_calls_submit_tex
};

inline const auto& html_copy_keyed_picture_pages_cases =
    copypages_cases_file.cases<HtmlCopyKeyedPicturePagesCase, 3>("html_copy_keyed_picture_pages");
inline const auto& html_copy_keyed_picture_pages_changes =
    copypages_cases_file.changes<4096>("html_copy_keyed_picture_pages");
inline const auto& html_copy_keyed_picture_pages_calls =
    copypages_cases_file.calls<HtmlCopyKeyedPicturePagesCalled, 2, 12>(
        "html_copy_keyed_picture_pages"
    );

} // namespace html_recorded_cases
