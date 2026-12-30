// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Desktop, picture and text requests. Each result is a reference case.

#include "oa/kingdoms/ui/gui/gui_services.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstddef>
#include <cstdint>
#include <ios>
#include <iterator>
#include <span>
#include <sstream>

namespace {
namespace gui = oa::kingdoms::ui::gui;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/ui/gui/tests/cases/gui_services_test.txt"
};

enum ReadFrameIdBuffer : int8_t { read_frame_id_pictures };

struct ReadFrameIdCase {
    const char* name{};
    int32_t stream{};
    uint32_t pictures_calls{};
    oa::test::Ref installed{};
    int32_t result{};
    /// Index into read_frame_id_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReadFrameIdCalled : uint8_t { read_frame_id_calls_read_slot };

inline const auto& read_frame_id_cases = reference_file.cases<ReadFrameIdCase, 56>("read_frame_id");
inline const auto& read_frame_id_calls =
    reference_file.calls<ReadFrameIdCalled, 2, 54>("read_frame_id");

enum ReadTextIdBuffer : int8_t { read_text_id_text };

struct ReadTextIdCase {
    const char* name{};
    int32_t stream{};
    uint32_t text_calls{};
    oa::test::Ref installed{};
    int32_t result{};
    /// Index into read_text_id_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReadTextIdCalled : uint8_t { read_text_id_calls_read_slot };

inline const auto& read_text_id_cases = reference_file.cases<ReadTextIdCase, 4>("read_text_id");
inline const auto& read_text_id_calls =
    reference_file.calls<ReadTextIdCalled, 2, 3>("read_text_id");

enum class Which : uint8_t {
    none,
    read_frame,
    read_text,
};

struct Seen {
    const void* object = nullptr;
    const void* stream = nullptr;
    int32_t words[3]{};
    int count{};
    int calls{};
    int32_t answer{};
    Which which = Which::none;
};

Seen seen{};
const void* expected_handler = nullptr;
bool expect_text = false;
oa::kingdoms::KingdomsImageHandler picture_block{};
oa::kingdoms::KingdomsTextHandler text_block{};
std::stringstream forwarded_stream;
gui::GuiServiceHooks hooks{};

/// The signed word for a number that may be wider than 32 bits.
int32_t word_of(int64_t offset) {
    return static_cast<int32_t>(static_cast<uint32_t>(offset));
}

/// One address for a stream, whichever side of the stream was forwarded.
const void* stream_object(const std::ios& stream) {
    return &stream;
}

/// Stores the stream the picture read forwarded and returns the prepared result.
int32_t
on_read_frame(void* context, oa::kingdoms::KingdomsImageHandler& pictures, std::istream& stream) {
    OA_CHECK(static_cast<const void*>(&pictures) == expected_handler);
    if (static_cast<const void*>(&pictures) != expected_handler) {
        return seen.answer;
    }
    OA_CHECK(&stream == &forwarded_stream);
    auto& record = *static_cast<Seen*>(context);
    record.which = Which::read_frame;
    record.object = &pictures;
    record.stream = stream_object(stream);
    record.calls += 1;
    return record.answer;
}

/// Stores the stream the text read forwarded and returns the prepared result.
int32_t
on_read_text(void* context, oa::kingdoms::KingdomsTextHandler& texts, std::istream& stream) {
    OA_CHECK(static_cast<const void*>(&texts) == expected_handler);
    if (static_cast<const void*>(&texts) != expected_handler) {
        return seen.answer;
    }
    OA_CHECK(&stream == &forwarded_stream);
    auto& record = *static_cast<Seen*>(context);
    record.which = Which::read_text;
    record.object = &texts;
    record.stream = stream_object(stream);
    record.calls += 1;
    return record.answer;
}

/// Points every call at the records above.
void bind_hooks() {
    hooks = {};
    hooks.context = &seen;
    hooks.read_frame = on_read_frame;
    hooks.read_text = on_read_text;
}

/// Checks the object, the forwarded words and the result of one call.
template <typename Call>
void check_call(
    const Call& call,
    const Seen& record,
    const void* marker,
    int8_t object_buffer,
    int32_t stub_result,
    Which which,
    bool has_stream
) {
    OA_CHECK(record.which == which);
    OA_CHECK(record.calls == 1);
    OA_CHECK(record.object == marker);
    OA_CHECK(std::size(call.arguments) == call.argument_count);
    const int stack_words = record.count + (has_stream ? 1 : 0);
    OA_CHECK(call.argument_count == static_cast<uint8_t>(stack_words + 1));
    if (call.argument_count != static_cast<uint8_t>(stack_words + 1) ||
        std::size(call.arguments) != call.argument_count) {
        return;
    }
    OA_CHECK(call.arguments[0].buffer == object_buffer);
    OA_CHECK(call.arguments[0].offset == 0);
    int word = 0;
    for (int index = 0; index < stack_words; ++index) {
        const auto& argument = call.arguments[index + 1];
        OA_CHECK(argument.buffer == -1);
        if (has_stream && index == 0) {
            OA_CHECK(record.stream == stream_object(forwarded_stream));
            continue;
        }
        OA_CHECK(word_of(argument.offset) == record.words[word]);
        word += 1;
    }
    OA_CHECK(word == record.count);
    OA_CHECK(call.result.buffer == -1);
    OA_CHECK(word_of(call.result.offset) == stub_result);
}

/// Runs every case. The handler comes from the case's installed input.
template <
    bool HasCalls,
    bool HasStream,
    typename Case,
    std::size_t CaseCount,
    typename Call,
    std::size_t CallCount,
    typename Handler,
    typename Installed,
    typename Calls,
    typename Invoke>
void drive(
    std::span<const Case, CaseCount> cases,
    std::span<const Call, CallCount> calls,
    int8_t object_buffer,
    Which which,
    Handler* handler,
    Installed installed_of,
    Calls calls_of,
    Invoke invoke
) {
    if constexpr (!HasCalls) {
        (void)calls_of;
    }
    OA_CHECK(!cases.empty());
    uint32_t next_call = 0;
    for (const Case& item : cases) {
        seen = {};
        expect_text = false;
        const auto slot = installed_of(item);
        OA_CHECK(slot.offset == 0);
        const bool present = slot.buffer != -1;
        if (present) {
            OA_CHECK(slot.buffer == object_buffer);
        } else {
            OA_CHECK(slot.buffer == -1);
        }
        if constexpr (HasCalls) {
            OA_CHECK(calls_of(item) == calls_of(cases.front()));
        }
        OA_CHECK(item.first_call == next_call);
        next_call += item.call_count;
        Handler* installed = present ? handler : nullptr;
        expected_handler = installed;
        const Call* call = nullptr;
        if (present) {
            OA_CHECK(item.call_count == 1);
            OA_CHECK(item.first_call < calls.size());
            if (item.call_count == 1 && item.first_call < calls.size()) {
                call = &calls[item.first_call];
                seen.answer = word_of(call->result.offset);
            }
        } else {
            OA_CHECK(item.call_count == 0);
        }
        if constexpr (requires { invoke(item, installed) == item.result; }) {
            OA_CHECK(invoke(item, installed) == item.result);
        } else {
            invoke(item, installed);
        }
        OA_CHECK(seen.calls == static_cast<int>(item.call_count));
        if (!present) {
            OA_CHECK(seen.which == Which::none);
            OA_CHECK(seen.object == nullptr);
            continue;
        }
        if (call == nullptr) {
            continue;
        }
        OA_CHECK(call->called == calls.front().called);
        const int32_t stub = [&]() -> int32_t {
            if constexpr (requires { item.result; }) {
                return item.result;
            } else {
                return word_of(call->result.offset);
            }
        }();
        check_call(*call, seen, handler, object_buffer, stub, which, HasStream);
    }
}

void end_on_read_frame() {
    const gui::GuiServiceHooks unset{};
    (void)gui::gui_read_frame_id(&picture_block, forwarded_stream, unset);
}

void end_on_read_text() {
    const gui::GuiServiceHooks unset{};
    (void)gui::gui_read_text_id(&text_block, forwarded_stream, unset);
}

/// An open handler whose call is unset ends the program and names that call.
void check_unset() {
    oa::test::expect_not_implemented("picture read frame", end_on_read_frame);
    oa::test::expect_not_implemented("text read id", end_on_read_text);
}

void run_gui_service_checks() {
    bind_hooks();
    drive<true, true>(
        std::span(read_frame_id_cases),
        std::span(read_frame_id_calls),
        read_frame_id_pictures,
        Which::read_frame,
        &picture_block,
        [](const auto& item) { return item.installed; },
        [](const auto& item) { return item.pictures_calls; },
        [](const auto& item, auto* pictures) {
            (void)item;
            return gui::gui_read_frame_id(pictures, forwarded_stream, hooks);
        }
    );
    drive<true, true>(
        std::span(read_text_id_cases),
        std::span(read_text_id_calls),
        read_text_id_text,
        Which::read_text,
        &text_block,
        [](const auto& item) { return item.installed; },
        [](const auto& item) { return item.text_calls; },
        [](const auto& item, auto* texts) {
            (void)item;
            return gui::gui_read_text_id(texts, forwarded_stream, hooks);
        }
    );
    check_unset();
}

} // namespace

void check_gui_services() {
    run_gui_service_checks();
}
