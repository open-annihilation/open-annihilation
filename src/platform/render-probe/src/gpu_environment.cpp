// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the Graphics card setting asks of the environment on Linux, worked
// out from the cards the system lists, and the card an adapter's name is.
#include "oa/platform/render_probe/gpu_environment.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

namespace oa::platform::render_probe {
namespace {

/// The most a PCI vendor or device identifier can be.
constexpr uint32_t most_pci_identifier = 0xffff;

/// Counts the cards a choice can be made between: every one but a virtual
/// machine's adapter.
///
/// @param cards the machine's cards
/// @return the number of cards; 0 for a list that was not read
std::size_t real_card_count(const GraphicsCardList& cards) noexcept {
    if (!cards.listed || cards.identities.size() != cards.names.size())
        return 0;
    return static_cast<std::size_t>(std::count_if(
        cards.identities.begin(), cards.identities.end(), [](const CardIdentity& identity) {
            return identity.kind != CardKind::virtual_gpu;
        }
    ));
}

/// Writes a card's identifiers as Mesa and its Vulkan layer take them.
///
/// @param identity the card's identifiers
/// @return the vendor and device in lower-case hexadecimal, four digits
///     each, as 1002:73df; empty where either is 0 or past 16 bits
std::string pci_identifiers(const CardIdentity& identity) {
    if (identity.vendor_id == 0 || identity.device_id == 0 ||
        identity.vendor_id > most_pci_identifier || identity.device_id > most_pci_identifier)
        return {};
    std::array<char, 16> text{};
    std::snprintf(text.data(), text.size(), "%04x:%04x", identity.vendor_id, identity.device_id);
    return text.data();
}

/// Cuts a name into its lower-case words: runs of letters and digits, left
/// out where a single character, such as the R of a trademarked name.
///
/// @param name the name
/// @return the distinct words
std::set<std::string> words_of(std::string_view name) {
    std::set<std::string> words;
    std::string word;
    const auto end_word = [&] {
        if (word.size() > 1)
            words.insert(word);
        word.clear();
    };
    for (const char letter : name) {
        if (letter >= 'A' && letter <= 'Z')
            word += static_cast<char>(letter - 'A' + 'a');
        else if ((letter >= 'a' && letter <= 'z') || (letter >= '0' && letter <= '9'))
            word += letter;
        else
            end_word();
    }
    end_word();
    return words;
}

} // namespace

std::optional<std::size_t>
card_asked_for(std::optional<bool> low_power, const GraphicsCardList& cards) noexcept {
    if (!low_power || real_card_count(cards) < 2)
        return std::nullopt;
    const CardKind wanted = *low_power ? CardKind::integrated : CardKind::discrete;
    for (std::size_t index = 0; index < cards.identities.size(); ++index)
        if (cards.identities[index].kind == wanted)
            return index;
    return std::nullopt;
}

GpuEnvironment linux_gpu_environment(
    std::optional<bool> low_power,
    const GraphicsCardList& cards,
    const EnvironmentHooks& environment
) {
    GpuEnvironment asked;
    if (!low_power || real_card_count(cards) < 2)
        return asked;
    asked.card = card_asked_for(low_power, cards);
    std::vector<EnvironmentVariable> wanted;
    if (*low_power) {
        wanted.push_back({"DRI_PRIME", "0"});
    } else if (asked.card) {
        const CardIdentity& identity = cards.identities[*asked.card];
        const bool proprietary = identity.vendor_id == nvidia_vendor_id &&
                                 environment.can_load != nullptr &&
                                 environment.can_load(environment.context, nvidia_glx_library);
        const std::string identifiers = pci_identifiers(identity);
        if (proprietary) {
            wanted.push_back({"__NV_PRIME_RENDER_OFFLOAD", "1"});
            wanted.push_back({"__GLX_VENDOR_LIBRARY_NAME", "nvidia"});
            wanted.push_back({"__VK_LAYER_NV_optimus", "NVIDIA_only"});
        } else if (!identifiers.empty()) {
            wanted.push_back({"DRI_PRIME", identifiers});
            wanted.push_back({"MESA_VK_DEVICE_SELECT", identifiers});
        }
    }
    for (EnvironmentVariable& variable : wanted) {
        if (environment.is_set != nullptr && environment.is_set(environment.context, variable.name))
            asked.kept.push_back(std::move(variable.name));
        else
            asked.to_set.push_back(std::move(variable));
    }
    return asked;
}

void apply_gpu_environment(const GpuEnvironment& asked, const EnvironmentHooks& environment) {
    if (environment.set == nullptr)
        return;
    for (const EnvironmentVariable& variable : asked.to_set)
        environment.set(environment.context, variable.name, variable.value);
}

std::optional<std::size_t>
card_of_adapter(const GraphicsCardList& cards, std::string_view adapter) {
    const std::set<std::string> adapter_words = words_of(adapter);
    std::optional<std::size_t> best;
    std::size_t best_shared = 0;
    bool tied = false;
    for (std::size_t index = 0; index < cards.names.size(); ++index) {
        std::size_t shared = 0;
        for (const std::string& word : words_of(cards.names[index]))
            shared += adapter_words.count(word);
        if (shared > best_shared) {
            best = index;
            best_shared = shared;
            tied = false;
        } else if (shared == best_shared && shared > 0) {
            tied = true;
        }
    }
    return tied ? std::nullopt : best;
}

} // namespace oa::platform::render_probe
