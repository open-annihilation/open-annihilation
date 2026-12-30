// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// File probes for the expansion and their remembered answers.

#include "oa/kingdoms/data/campaign_runtime.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstdio>
#include <cstdlib>
#include <string_view>

namespace {

using namespace oa::kingdoms::data::campaign_runtime::progress;
using oa::kingdoms::oa_ref32;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/data/campaign-runtime/tests/cases/progress_test.txt"
};

struct ExpansionCase {
    const char* name{};
    uint8_t checked{};
    uint8_t available{};
    uint8_t disabled{};
    uint8_t result{};
    bool checked_written{};
    uint8_t checked_after{};
    bool available_written{};
    uint8_t available_after{};
    bool disabled_written{};
    uint8_t disabled_after{};
    /// Index into expansion_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ExpansionCalled : uint8_t { expansion_calls_open, expansion_calls_close };

using ExpansionCall = oa::test::Call<ExpansionCalled, 1>;

inline const auto& expansion_cases = reference_file.cases<ExpansionCase, 7>("expansion");
inline const auto& expansion_calls = reference_file.calls<ExpansionCalled, 1, 8>("expansion");

struct ProbeCase {
    const char* name{};
    uint8_t checked{};
    uint8_t available{};
    uint8_t result{};
    bool checked_written{};
    uint8_t checked_after{};
    bool available_written{};
    uint8_t available_after{};
    /// Index into probe_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ProbeCalled : uint8_t {
    probe_calls_disabled,
    probe_calls_path,
    probe_calls_open,
    probe_calls_close
};

using ProbeCall = oa::test::Call<ProbeCalled, 5>;

inline const auto& probe_cases = reference_file.cases<ProbeCase, 3>("probe");
inline const auto& probe_calls = reference_file.calls<ProbeCalled, 5, 8>("probe");

struct Files {
    ExpansionCache cache{};
    uint8_t disabled{};
    std::span<const ExpansionCall> files{};
    std::span<const ProbeCall> probes{};
    unsigned builds{};
    unsigned opens{};

    const ProbeCall& next(ProbeCalled kind, int count) {
        OA_CHECK(!probes.empty());
        if (probes.empty())
            std::abort();
        const auto& call = probes.front();
        probes = probes.subspan(1);
        OA_CHECK(call.called == kind);
        OA_CHECK(call.argument_count == count);
        return call;
    }

    static uint8_t option(void* context) {
        auto& f = *static_cast<Files*>(context);
        OA_CHECK(f.cache.checked == 1);
        OA_CHECK(f.cache.available == 77);
        return f.probes.empty()
                   ? f.disabled
                   : static_cast<uint8_t>(f.next(probe_calls_disabled, 0).result.offset);
    }

    static void path(
        void* context,
        const char* variant,
        std::span<char> out,
        const char* directory,
        const char* stem,
        const char* extension
    ) {
        auto& f = *static_cast<Files*>(context);
        if (!f.probes.empty()) {
            const auto& call = f.next(probe_calls_path, 5);
            OA_CHECK(call.arguments[0].offset == 0 && variant == nullptr);
            OA_CHECK(call.arguments[1].buffer == -2 && out.size() == 256);
            OA_CHECK(call.arguments[2].buffer == -3 && std::string_view(directory) == "camps");
            OA_CHECK(
                call.arguments[3].buffer == -3 &&
                std::string_view(stem) == (f.builds ? "IPalt" : "the iron plague")
            );
            OA_CHECK(call.arguments[4].buffer == -3 && std::string_view(extension) == "tdf");
        }
        ++f.builds;
        std::snprintf(out.data(), out.size(), "%s\\%s.%s", directory, stem, extension);
    }

    static oa_ref32 open(void* context, const char* name) {
        auto& f = *static_cast<Files*>(context);
        OA_CHECK(f.builds == 2);
        OA_CHECK(
            std::string_view(name) == (f.opens ? "camps\\IPalt.tdf" : "camps\\the iron plague.tdf")
        );
        ++f.opens;
        if (!f.probes.empty()) {
            const auto& call = f.next(probe_calls_open, 1);
            OA_CHECK(call.arguments[0].buffer == -2);
            return static_cast<oa_ref32>(call.result.offset);
        }
        OA_CHECK(!f.files.empty());
        if (f.files.empty())
            return 0;
        const auto& call = f.files.front();
        f.files = f.files.subspan(1);
        OA_CHECK(call.called == expansion_calls_open && call.argument_count == 1);
        OA_CHECK(call.arguments[0].buffer == -2);
        return static_cast<oa_ref32>(call.result.offset);
    }

    static void close(void* context, oa_ref32 file) {
        auto& f = *static_cast<Files*>(context);
        OA_CHECK(f.cache.available == 77);
        if (!f.probes.empty()) {
            OA_CHECK(f.next(probe_calls_close, 1).arguments[0].offset == file);
        } else {
            OA_CHECK(!f.files.empty());
            if (f.files.empty())
                return;
            const auto& call = f.files.front();
            f.files = f.files.subspan(1);
            OA_CHECK(call.called == expansion_calls_close && call.argument_count == 1);
            OA_CHECK(call.arguments[0].offset == file);
        }
    }

    template <typename Case>
    void check(const Case& c) {
        cache = {c.checked, c.available};
        const ExpansionHooks hooks{this, option, path, open, close};
        OA_CHECK(campaign_has_iron_plague(cache, hooks) == c.result);
        OA_CHECK(cache.checked == (c.checked_written ? c.checked_after : c.checked));
        OA_CHECK(cache.available == (c.available_written ? c.available_after : c.available));
        OA_CHECK(files.empty() && probes.empty());
        OA_CHECK(builds == (opens ? 2u : 0u));
        OA_CHECK(campaign_has_iron_plague(cache, {}) == c.result);
    }
};

void test_expansion() {
    for (const auto& c : expansion_cases) {
        Files f{};
        f.disabled = c.disabled;
        f.files = std::span(expansion_calls).subspan(c.first_call, c.call_count);
        f.check(c);
        OA_CHECK(f.disabled == (c.disabled_written ? c.disabled_after : c.disabled));
    }
    for (const auto& c : probe_cases) {
        Files f{};
        f.probes = std::span(probe_calls).subspan(c.first_call, c.call_count);
        f.check(c);
    }
}

} // namespace

int main() {
    test_expansion();
    return oa::test::check_exit_status();
}
