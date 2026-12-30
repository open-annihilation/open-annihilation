// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The shared definition-text cursor takes the document and nothing else. A null cursor means the
// root.

#include "oa/kingdoms/audio/music.hpp"

#include "oa/formats/tdf.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstdint>
#include <type_traits>

namespace {
inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/audio/music/tests/cases/music_test.txt"
};

enum SectionCursorBuffer : int8_t {
    section_cursor_document,
    section_cursor_root,
    section_cursor_side,
    section_cursor_panel
};

struct SectionCursorCase {
    const char* name{};
    oa::test::Ref doc{};
    oa::test::Ref document_root{};
    oa::test::Ref document_cursor{};
    oa::test::Ref result{};
};

inline const auto& section_cursor_cases =
    reference_file.cases<SectionCursorCase, 4>("section_cursor");

/// Checks that reading the selected section preserves both document pointers.
void check_shared_cursor() {
    namespace text = oa::formats::tdf;
    static_assert(
        std::is_same_v<decltype(text::cursor), const text::Block*(const text::Document*) noexcept>
    );
    text::OwnedDocument document;
    OA_CHECK(document.parse("[Side0]\n{\n[Panel]\n{\nx=1;\n}\n}\n"));
    const auto* root = document.root();
    const auto* side = text::child_at(root, 0);
    const auto* panel = text::child_at(side, 0);
    OA_CHECK(panel != nullptr);
    if (panel == nullptr)
        return;

    const auto block = [&](oa::test::Ref ref) -> const text::Block* {
        OA_CHECK(ref.offset == 0);
        switch (ref.buffer) {
        case section_cursor_root:
            return root;
        case section_cursor_side:
            return side;
        case section_cursor_panel:
            return panel;
        default:
            OA_CHECK(ref.buffer == -1);
            return nullptr;
        }
    };

    for (const auto& sample : section_cursor_cases) {
        OA_CHECK(sample.doc.buffer == section_cursor_document);
        OA_CHECK(sample.doc.offset == 0);
        const auto* selected = block(sample.document_cursor);
        text::set_cursor(document.get(), selected);
        OA_CHECK(text::cursor(document.get()) == block(sample.result));
        OA_CHECK(document.root() == block(sample.document_root));
        OA_CHECK(document.get()->cursor == selected);
    }
    text::reset_cursor(document.get());
    OA_CHECK(text::cursor(document.get()) == nullptr);
}

// No routine is declared. The call proves the printer ends the program and
// writes the name it was given.
void check_not_implemented_ends_the_program() {
    oa::test::expect_abort_with("not implemented: pending", [] {
        oa::kingdoms::audio::music::not_implemented("pending");
    });
}

} // namespace

int main() {
    check_shared_cursor();
    check_not_implemented_ends_the_program();
    return oa::test::check_exit_status();
}
