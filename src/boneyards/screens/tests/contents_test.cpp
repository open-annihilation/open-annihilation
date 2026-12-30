// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A contents list against known answers: where a record joins the list, the
// rows it is shown as, a search by keyword and the fields of a page.

#include "contents_cases.hpp"

#include "oa/boneyards/screens/contents.hpp"
#include "oa/boneyards/screens/widgets.hpp"
#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>
#include <iterator>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace oa::boneyards::screens;
using namespace by_test;

// How far apart the recorded lists keep their categories and headlines.
constexpr int64_t kCategoryStep = 314;
constexpr int64_t kHeadlineStep = 560;
constexpr int64_t kTitlePlace = 8;
// Where a category keeps its headlines, and where the console keeps the page it shows.
constexpr int64_t kHeadlinesPlace = 296;
constexpr uint32_t kPagePlace = 327708;
// Headlines of each category of the list a record joins, after the first.
constexpr int64_t kKeptHeadlines = 2;

/// Returns the text a case left in a buffer from a place on.
template <typename Case, typename Change, typename Buffer>
std::string written(const Case& c, const Change* changes, Buffer buffer, uint32_t place) {
    std::string text;
    for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i)
        if (changes[i].buffer == buffer && changes[i].offset == place + text.size())
            text += static_cast<char>(changes[i].value);
    return text;
}

/// Checks a text, and prints both when they differ.
void check_text(std::string_view got, std::string_view expected) {
    if (got != expected)
        std::fprintf(
            stderr, "\"%s\", not \"%s\"\n", std::string(got).c_str(), std::string(expected).c_str()
        );
    OA_CHECK(got == expected);
}

/// Writes one record as a contents file holds it.
std::string record_text(
    std::string_view command,
    std::string_view id,
    std::string_view name,
    std::string_view sort,
    std::string_view parent,
    std::string_view headline,
    std::string_view file,
    const char* keywords
) {
    std::string text = "{[ContentsItem";
    const auto field = [&](std::string_view key, std::string_view value) {
        text += "<T:" + std::string(key) + "=" + std::string(value) + ">\r\n";
    };
    field("command", command);
    field("id", id);
    field("name", name);
    field("sort", sort);
    field("category", parent);
    field("headline", headline);
    field("file", file);
    if (keywords != nullptr)
        field("keywords", keywords);
    return text + "]}\r\n";
}

void test_records() {
    struct Given {
        const char* command;
        const char* id;
        const char* sort;
        const char* parent;
        const char* keywords;
    };

    constexpr Given given[] = {
        {"category", "12", "5", "0", "A B"},
        {"category", "12", "10", "0", "A B"},
        {"category", "12", "99", "0", "A B"},
        {"category", "12", "15", "0", nullptr},
        {"headline", "31", "5", "7", "Red MAP"},
        {"headline", "31", "10", "7", "Red MAP"},
        {"headline", "31", "15", "7", "Red MAP"},
        {"headline", "31", "1", "5", "Red MAP"},
        {"headline", "31", "15", "7", nullptr},
        {"footline", "31", "15", "7", nullptr},
    };
    static_assert(std::size(given) == oa::test::row_count<decltype(contents_record_cases)>);
    std::string list;
    list += record_text("category", "4", "Kept", "10", "", "", "", nullptr);
    list += record_text("category", "7", "Kept", "20", "", "", "", nullptr);
    list += record_text("category", "9", "Kept", "30", "", "", "", nullptr);
    for (const char* parent : {"7", "9"})
        for (const char* sort : {"10", "20"})
            list += record_text("headline", "1", "", sort, parent, "Kept", "", nullptr);

    for (std::size_t i = 0; i < std::size(given); ++i) {
        const ContentsRecordCase& c = contents_record_cases[i];
        const Given& g = given[i];
        const auto contents = std::make_unique<Contents>();
        contents_read_records(
            list + record_text(
                       g.command, g.id, "Title", g.sort, g.parent, "A Headline", "h.htm", g.keywords
                   ),
            contents.get()
        );
        // The place the record was put at, and the category it was put in.
        int64_t category = -1;
        int64_t headline = -1;
        for (uint32_t at = c.first_call; at < c.first_call + c.call_count; ++at) {
            const ContentsRecordCall& call = contents_record_calls[at];
            if (call.called == contents_record_calls_add_category)
                category = call.arguments[1].offset / kCategoryStep;
            if (call.called == contents_record_calls_add_headline) {
                category = (call.arguments[0].offset - kHeadlinesPlace) / kCategoryStep;
                headline = call.arguments[1].offset / kHeadlineStep - kKeptHeadlines * category;
            }
        }
        std::size_t categories = 0;
        std::size_t headlines = 0;
        for (std::size_t ci = 0; ci < contents->category_count; ++ci) {
            const ContentsCategory& shown = contents->categories[ci];
            if (std::string_view(shown.name) == "Title") {
                ++categories;
                OA_CHECK(headline == -1 && category == static_cast<int64_t>(ci));
            }
            for (std::size_t hi = 0; hi < shown.headline_count; ++hi)
                if (std::string_view(shown.headlines[hi].title) == "A Headline") {
                    ++headlines;
                    OA_CHECK(category == static_cast<int64_t>(ci));
                    OA_CHECK(headline == static_cast<int64_t>(hi));
                    // The words are the only text the record leaves in memory of its own.
                    const std::string words = written(
                        c,
                        contents_record_changes,
                        contents_record_heap,
                        c.change_count == 0 ? 0 : contents_record_changes[c.first_change].offset
                    );
                    check_text(shown.headlines[hi].keywords, words);
                }
        }
        OA_CHECK(categories == (category >= 0 && headline < 0 ? 1U : 0U));
        OA_CHECK(headlines == (headline >= 0 ? 1U : 0U));
    }
}

/// Makes the list the row and keyword cases were recorded with.
template <typename Case>
std::unique_ptr<Contents> recorded_list(const Case& c) {
    constexpr const char* locators[] = {"a1.htm", "a2.htm", "b1.htm", "b2.htm", "b3.htm", "c1.htm"};
    constexpr const char* keywords[] = {
        "basics start",
        "locator map radar",
        "find locate locator",
        "",
        "unit units",
        "rules, relocator",
    };
    auto contents = std::make_unique<Contents>();
    const auto add = [&](int32_t id, const auto& first, const auto& last, uint8_t open) {
        ContentsCategory& made = contents->categories[contents->category_count++];
        made.id = id;
        made.expanded = open != 0;
        for (int64_t n = first.offset / kHeadlineStep; n < last.offset / kHeadlineStep; ++n) {
            const ContentsField field{
                "headline",
                nullptr,
                nullptr,
                nullptr,
                nullptr,
                locators[n],
                locators[n],
                keywords[n]
            };
            Contents one{};
            one.category_count = 1;
            contents_apply_field(&one, &field);
            made.headlines[made.headline_count++] = one.categories[0].headlines[0];
        }
    };
    const int64_t count = c.console_end.offset / kCategoryStep;
    if (count > 0)
        add(1, c.categories_first0, c.categories_last0, c.categories_open0);
    if (count > 1)
        add(2, c.categories_first1, c.categories_last1, c.categories_open1);
    if (count > 2)
        add(3, c.categories_first2, c.categories_last2, c.categories_open2);
    return contents;
}

constexpr std::size_t kRowCapacity = 16;

void test_rows() {
    for (const ContentsRowsCase& c : contents_rows_cases) {
        const auto contents = recorded_list(c);
        ContentsRow rows[kRowCapacity];
        char first[kContentsTextCapacity] = {};
        const std::size_t count = contents_build_rows(
            contents.get(), c.open_first != 0, rows, kRowCapacity, first, sizeof first
        );
        std::size_t row = 0;
        int64_t before = 0; // headlines of the categories above
        for (uint32_t at = c.first_call; at < c.first_call + c.call_count; ++at) {
            const ContentsRowsCall& call = contents_rows_calls[at];
            const int64_t title = call.arguments[1].offset - kTitlePlace;
            if (call.called == contents_rows_calls_category_row) {
                OA_CHECK(row < count && rows[row].is_category);
                OA_CHECK(rows[row].category == static_cast<std::size_t>(title / kCategoryStep));
                before = 0;
                for (std::size_t i = 0; i < rows[row].category; ++i)
                    before += static_cast<int64_t>(contents->categories[i].headline_count);
                ++row;
            } else if (call.called == contents_rows_calls_headline_row) {
                OA_CHECK(row < count && !rows[row].is_category);
                OA_CHECK(
                    before + static_cast<int64_t>(rows[row].headline) == title / kHeadlineStep
                );
                ++row;
            }
        }
        OA_CHECK(row == count);
        check_text(first, written(c, contents_rows_changes, contents_rows_console, kPagePlace));
    }
}

void test_keywords() {
    constexpr const char* words[] = {
        "locator",
        "locator",
        "locator",
        "locator",
        "locator",
        "locator",
        "locator",
        "locator",
        "locator",
        "locator",
        "LOCATOR",
        "loc",
        "unit",
        "s, r",
        "dragon",
        "Dragon Lord",
        "map",
    };
    static_assert(std::size(words) == oa::test::row_count<decltype(contents_keyword_cases)>);
    for (std::size_t i = 0; i < std::size(words); ++i) {
        const ContentsKeywordCase& c = contents_keyword_cases[i];
        const auto contents = recorded_list(c);
        ContentsRow found{true, 9, 9};
        const bool any = contents_find_keyword(
            contents.get(), words[i], static_cast<std::size_t>(c.nth), &found
        );
        OA_CHECK(any == (c.result != 0));
        if (!any) {
            OA_CHECK(found.is_category && found.category == 9 && found.headline == 9);
            continue;
        }
        OA_CHECK(!found.is_category);
        check_text(
            contents->categories[found.category].headlines[found.headline].locator,
            written(c, contents_keyword_changes, contents_keyword_console, kPagePlace)
        );
        // The row recorded counts the headlines of closed categories as well, so
        // it is the headline's own row in a list whose categories are all open.
        for (ContentsCategory& category : std::span(contents->categories, contents->category_count))
            category.expanded = true;
        ContentsRow rows[kRowCapacity];
        const std::size_t count =
            contents_build_rows(contents.get(), false, rows, kRowCapacity, nullptr, 0);
        const ContentsKeywordCall& selected =
            contents_keyword_calls[c.first_call + c.call_count - 1];
        OA_CHECK(selected.called == contents_keyword_calls_select_row);
        const auto row = static_cast<std::size_t>(selected.arguments[1].offset);
        OA_CHECK(row < count && !rows[row].is_category);
        OA_CHECK(rows[row].category == found.category && rows[row].headline == found.headline);
    }
}

void test_page_fields() {
    constexpr std::string_view with_fields = " with fields";
    // What a text the recorded pages gather a field in is given.
    constexpr int64_t gathered = 33;
    for (const PageFieldsCase& c : page_fields_cases) {
        std::string page = c.name;
        if (page.ends_with(with_fields))
            page.resize(page.size() - with_fields.size());
        // Only a page with one field was given a value for it.
        bool named = c.console_table != 0 && page.find("NONE") == std::string::npos;
        std::string expected = "?";
        for (uint32_t at = c.first_call; at < c.first_call + c.call_count; ++at) {
            const PageFieldsCall& call = page_fields_calls[at];
            if (call.called == page_fields_calls_allocate && call.arguments[0].offset != gathered) {
                expected = written(
                    c,
                    page_fields_changes,
                    page_fields_heap,
                    static_cast<uint32_t>(call.result.offset)
                );
                OA_CHECK(expected.size() + 1 == static_cast<std::size_t>(call.arguments[0].offset));
            }
        }
        char out[64] = {};
        std::size_t size = sizeof out;
        OA_CHECK(expand_template_tags(
            out,
            &size,
            page.c_str(),
            [](void* context, const char* tag, const char** value) {
                if (!*static_cast<bool*>(context) || std::string_view(tag) != "NAME")
                    return false;
                *value = "Oa_test";
                return true;
            },
            &named
        ));
        check_text(out, expected);
    }
}

} // namespace

int main() {
    test_records();
    test_rows();
    test_keywords();
    test_page_fields();
    return oa::test::check_exit_status();
}
