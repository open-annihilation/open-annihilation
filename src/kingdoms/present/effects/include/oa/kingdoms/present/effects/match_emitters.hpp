// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The smoke and splash rings and damage flames that last for one match.
#pragma once

#include "oa/kingdoms/data/defs_effects.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"

#include <algorithm>
#include <span>

namespace oa::kingdoms::present::effects {

/// Match-wide limits on live spots and puffs. Each ring also holds one sentinel.
inline constexpr uint32_t splash_capacity = 2048;
inline constexpr uint32_t smoke_capacity = 300;

/// Match slots used to identify emitters during updates and release.
enum class MatchEmitter : oa_ref32 { splash = 1, smoke };

/// Operation table slots for projected spots and smoke animations.
enum class ParticleOperations : oa_ref32 { smoke = 1, splash };

#pragma pack(push, 1)

/// A smoke or steam animation in the wind.
struct SmokePuff {
    uint8_t kind{};
    sim::map::CellPoint position{};
    int32_t period{};
    int32_t limit{};
    int32_t countdown{};
    int32_t frame{};
    uint8_t steam{};
};

/// A spot left on the ground by a falling drop.
struct SplashParticle {
    int32_t screen_x{};
    int32_t screen_y{};
    int32_t depth{};
    uint32_t colour{};
    sim::map::CellPoint position{};
};

/// One link in an emitter's ring. Slots start at one, zero ends the free chain.
template <class Particle>
struct ParticleNode {
    oa_ref32 next{};
    oa_ref32 previous{};
    Particle particle{};
};

/// A smoke node leaves two bytes untouched between consecutive puffs.
template <>
struct ParticleNode<SmokePuff> {
    oa_ref32 next{};
    oa_ref32 previous{};
    SmokePuff particle{};
    uint8_t reserved[2]{};
};

/// The live list and its maximum particle count.
struct ParticleEmitter {
    oa_ref32 operations{};
    uint32_t list_storage{};
    oa_ref32 head{};
    uint32_t count{};
    uint32_t limit{};
};

OA_ASSERT_SIZE(ParticleEmitter, 0x14);
OA_ASSERT_OFFSET(ParticleEmitter, operations, 0x0);
OA_ASSERT_OFFSET(ParticleEmitter, list_storage, 0x4);
OA_ASSERT_OFFSET(ParticleEmitter, head, 0x8);
OA_ASSERT_OFFSET(ParticleEmitter, count, 0xc);
OA_ASSERT_OFFSET(ParticleEmitter, limit, 0x10);

/// Common emitter prefix. Both links of an empty list point to its sentinel.
struct ParticleChain {
    oa_ref32 calls{};
    uint32_t allocator{};
    oa_ref32 sentinel{1};
    uint32_t count{};
    uint32_t cap{};
};

/// Projected vertices use one-based byte positions. The limit is exclusive.
struct SplashEmitter {
    ParticleChain list{};
    uint8_t tag{};
    uint8_t reserved[3]{};
    oa_ref32 vertex_begin{};
    oa_ref32 vertex_end{};
    oa_ref32 vertex_limit{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(SmokePuff, 30);
OA_ASSERT_OFFSET(SmokePuff, kind, 0);
OA_ASSERT_OFFSET(SmokePuff, position, 1);
OA_ASSERT_OFFSET(SmokePuff, period, 13);
OA_ASSERT_OFFSET(SmokePuff, limit, 17);
OA_ASSERT_OFFSET(SmokePuff, countdown, 21);
OA_ASSERT_OFFSET(SmokePuff, frame, 25);
OA_ASSERT_OFFSET(SmokePuff, steam, 29);
OA_ASSERT_SIZE(SplashParticle, 28);
OA_ASSERT_OFFSET(SplashParticle, screen_x, 0);
OA_ASSERT_OFFSET(SplashParticle, screen_y, 4);
OA_ASSERT_OFFSET(SplashParticle, depth, 8);
OA_ASSERT_OFFSET(SplashParticle, colour, 12);
OA_ASSERT_OFFSET(SplashParticle, position, 16);
OA_ASSERT_SIZE(ParticleNode<SmokePuff>, 40);
OA_ASSERT_OFFSET(ParticleNode<SmokePuff>, next, 0);
OA_ASSERT_OFFSET(ParticleNode<SmokePuff>, previous, 4);
OA_ASSERT_OFFSET(ParticleNode<SmokePuff>, particle, 8);
OA_ASSERT_OFFSET(ParticleNode<SmokePuff>, reserved, 38);
OA_ASSERT_SIZE(ParticleNode<SplashParticle>, 36);
OA_ASSERT_OFFSET(ParticleNode<SplashParticle>, next, 0);
OA_ASSERT_OFFSET(ParticleNode<SplashParticle>, previous, 4);
OA_ASSERT_OFFSET(ParticleNode<SplashParticle>, particle, 8);
OA_ASSERT_SIZE(ParticleChain, 20);
OA_ASSERT_OFFSET(ParticleChain, calls, 0);
OA_ASSERT_OFFSET(ParticleChain, allocator, 4);
OA_ASSERT_OFFSET(ParticleChain, sentinel, 8);
OA_ASSERT_OFFSET(ParticleChain, count, 12);
OA_ASSERT_OFFSET(ParticleChain, cap, 16);
OA_ASSERT_SIZE(SplashEmitter, 36);
OA_ASSERT_OFFSET(SplashEmitter, list, 0);
OA_ASSERT_OFFSET(SplashEmitter, tag, 20);
OA_ASSERT_OFFSET(SplashEmitter, reserved, 21);
OA_ASSERT_OFFSET(SplashEmitter, vertex_begin, 24);
OA_ASSERT_OFFSET(SplashEmitter, vertex_end, 28);
OA_ASSERT_OFFSET(SplashEmitter, vertex_limit, 32);

/// The match reserves one node per live particle plus the sentinel. Each
/// new block of slots joins the free chain in descending order.
template <class Particle, class Node = ParticleNode<Particle>>
struct ParticleStore {
    std::span<Node> nodes{};
    oa_ref32 free_head{};
    uint32_t used{};

    /// Adds the next block of slots to the free chain.
    ///
    /// @param base number of list heads stored separately before the first node
    /// @return false if the owner has no space left for particles
    [[nodiscard]] bool refill(oa_ref32 base = 0) noexcept {
        constexpr uint32_t block_bytes = 8192;
        constexpr uint32_t per_block = block_bytes / sizeof(Node);
        if (used >= nodes.size())
            return false;
        const auto count = std::min<std::size_t>(per_block, nodes.size() - used);
        for (std::size_t i = 0; i < count; ++i) {
            nodes[used].next = free_head;
            free_head = base + ++used;
        }
        return true;
    }
};

/// The match keeps the animation lists until both emitters are released.
struct SprayState {
    oa_ref32 smoke{};
    oa_ref32 splash{};
    data::defs_effects::FlameTable flames{};
};

/// A null record means that emitter could not be allocated. Splash vertices
/// have one slot per live spot. Both free lists survive between matches.
struct MatchEmitters {
    SplashEmitter* splash{};
    ParticleChain* smoke{};
    ParticleStore<SplashParticle> spots{};
    ParticleStore<SmokePuff> puffs{};
    std::span<sim::map::TerrainVertex> vertices{};
};

/// Starts the two particle rings and reads the three damage-flame lists.
///
/// @param[in,out] state links to the two match emitters and the flame pools
/// @param[in,out] records match-owned storage retained through the last draw
/// @param game supplies the effect picture sheet
/// @param store mounted game files
/// @param[in,out] animations cache shared with explosions
/// @param initial high byte carried as the vertex allocator tag
/// @quirk The flame lists load even when neither emitter could be allocated.
void create_smoke_and_spray_emitters(
    SprayState& state,
    MatchEmitters& records,
    const KingdomsGame& game,
    const AssetStore& store,
    data::defs_effects::AnimationCache& animations,
    uint32_t initial
);

/// Advances the smoke ring using the current wind and the runtime stream.
/// @param[in,out] emitters live chain and free list
/// @param game wind and gravity
/// @param context random stream owner
/// @param draw next 15-bit draw
/// @return whether any smoke is still active
[[nodiscard]] bool render_cull_dead_effects(
    MatchEmitters& emitters, const KingdomsGame& game, void* context, int32_t (*draw)(void*)
);

} // namespace oa::kingdoms::present::effects
