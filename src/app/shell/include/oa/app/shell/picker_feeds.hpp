// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the mutator picker and the brain picker are opened with, and where
// they read what they list. A request is what a caller hands a picker and
// what the picker hands back. A feed is the engine's: the mutators and
// brains are its packages, whichever game is running. The pickers are
// screens of the OA layer (oa/ui/oa_layer/setup_pickers.hpp), which reaches
// the feeds through EngineServices (engine_services.hpp).
#pragma once

#include "oa/data/brain_library/seats.hpp"
#include "oa/ui/brain_picker/model.hpp"
#include "oa/ui/mutator_picker/model.hpp"

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app {

/// What a caller hands the mutator picker, and what the picker hands back.
struct MutatorPickerRequest {
    /// Which setup opened the picker.
    oa::ui::mutator_picker::Setup setup{oa::ui::mutator_picker::Setup::skirmish};
    /// The set the picker opens with, in order, each with its options.
    std::vector<oa::ui::mutator_picker::Chosen> set{};
    /// True when a guest is looking: only the host can change the set.
    bool read_only{false};
    /// Called with the set, in order with its options, when USE THESE closes
    /// the picker and every mutator in the set is installed.
    std::function<void(std::vector<oa::ui::mutator_picker::Chosen>)> used{};
    /// Called when the picker closes without handing a set.
    std::function<void()> cancelled{};
    /// True when `set` is the setup's remembered last set, not a set already
    /// chosen. The picker then says so. Callers that leave it false open on
    /// a chosen set, or on none.
    bool remembered{false};
    /// The mod being played, as the picker's header names it. Empty says No
    /// Mod.
    std::string mod_name{};
};

/// Where the mutator picker reads what it lists, and where it queues a download.
///
/// The engine's own feed is installed until a check replaces it.
struct MutatorPickerFeed {
    void* context{nullptr};
    /// The mutators the picker can show. The screen fills the setup, the set,
    /// the mod's name and the clash default itself.
    oa::ui::mutator_picker::Inputs (*inputs)(void* context, oa::ui::mutator_picker::Setup setup){
        nullptr
    };
    /// A count that moves on when `inputs` would give something else.
    uint64_t (*generation)(void* context){nullptr};
    /// Queues one package. Nothing is fetched on this thread. Null queues
    /// none, and the picker then offers no download.
    std::optional<uint64_t> (*enqueue)(
        void* context, std::string_view registry, std::string_view key, std::string* why
    ){nullptr};
    /// Cancels a download that is still waiting.
    void (*cancel)(void* context, std::string_view registry, std::string_view key){nullptr};
    /// Asks for a check of one mutator with these options, never doing the
    /// work on the main thread. True when a check was started. False when
    /// the list cannot be resolved, and the caller then does not say the
    /// mutator is being checked. The verdict arrives in a later `inputs`,
    /// the generation moving on. Null checks nothing.
    bool (*check)(void* context, std::string_view id, const oa::ui::mutator_picker::Chosen& chosen){
        nullptr
    };
    /// Retries a download that stopped. Null leaves it stopped.
    void (*retry)(void* context, std::string_view registry, std::string_view key){nullptr};
};

/// What a caller hands the brain picker, and what the picker hands back.
struct BrainPickerRequest {
    /// Which setup opened the picker.
    oa::data::brain_library::Setup setup{};
    /// The seat, as a player reads it.
    std::string seat_name{};
    /// The seat's choice as the setup remembered it.
    oa::ui::brain_picker::Choice current{};
    /// The setup's difficulty. A new brain starts at the level of this
    /// difficulty, and the built-in player uses it while the level is fixed.
    oa::data::brain_library::Difficulty setup_difficulty{};
    /// True in a skirmish or a campaign, where the Difficulty button sets
    /// every built-in seat's level.
    bool built_in_level_fixed{};
    /// True when the picker offers to put the choice on every computer seat.
    bool offer_every_seat{};
    /// Called with the choice and whether it is for every computer seat,
    /// on a seat menu change or when USE THIS closes the picker.
    std::function<void(oa::ui::brain_picker::Choice, bool every_seat)> used{};
    /// Called when the picker closes without handing a choice.
    std::function<void()> cancelled{};
    /// The mod being played, as the picker names it. Empty says No Mod.
    std::string mod_name{};
    /// The built-in player's three levels as the game names them, easy then
    /// medium then hard, in the language shown. All empty when that player
    /// has no levels.
    std::array<std::string, 3> built_in_level_names{};
    /// The name of the one modal screen of the layer the picker may open
    /// over, which is the screen that asks for it. Empty opens over no
    /// modal screen.
    std::string_view over_modal{};
    /// A seat menu opens under this button, in picture pixels. Empty opens the full picker.
    oa::ui::kit::Rect menu_button{};
};

/// Where the brain picker reads the brains it lists.
///
/// The brains are in the order the picker lists them, the built-in player
/// first. The generation moves on when that list would differ. The engine's
/// own feed is installed until a check replaces it.
struct BrainPickerFeed {
    void* context{nullptr};
    /// The brains the picker can show. Null gives no list.
    std::vector<oa::ui::brain_picker::Brain> (*brains)(void* context){nullptr};
    /// A count that moves on when `brains` would give something else.
    uint64_t (*generation)(void* context){nullptr};
    /// Open a short menu before the full picker on setup buttons.
    bool seat_menus{};
    /// Leaves a skirmish for the Library at Brains. Null omits that row.
    void (*get_brains)(void* context){};
};

} // namespace oa::app
