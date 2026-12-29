// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <cstddef>

// One verified executable. Core and compare_adanos.py read the same identity.
#define ADANOS_TARGET "1.3.1 (1e5bb572)"
#define ADANOS_BYTES 25343488
#define ADANOS_SHA256 "39abd3fa9f0986911f644f0a9de4bcfb30f50707ad795a90d65ff9dd78808e7e"
#define ADANOS_WIDE_IMPL(x) L##x
#define ADANOS_WIDE(x) ADANOS_WIDE_IMPL(x)

namespace adanos::profile {
inline constexpr wchar_t label[]=L"Adanos " ADANOS_WIDE(ADANOS_TARGET);
static_assert(sizeof(ADANOS_SHA256)==65);

namespace app {
inline constexpr size_t journal=0x2fa8;
inline constexpr size_t hover=0x2b38, hasHover=0x2b78;
inline constexpr size_t npcBodies=0x3748;
inline constexpr size_t progressOwner=0x2f38;
inline constexpr size_t vitals=0x15b0, focusNpc=0x1b20;
inline constexpr size_t simulation=0xfc0, poses=0x1478, player=0x1490, playerValid=0x1630;
inline constexpr size_t objects=0x2880, interaction=0x28a0, bodies=0x37b0;
inline constexpr size_t menu=0x2fd0, page=0x2b10, running=0x741, escape=0x129;
// Byte guards in the normal gameplay and top-level pause menu paths.
inline constexpr size_t blockers[]{0x640,0x1228,0x1f68,0x1db1,0x392e,0x1df4,0xb7b4};
inline constexpr size_t menuBlockers[]{0x30,0x556,0x528,0xb08};
}
namespace progress {
inline constexpr size_t questStates=0x740+0x218;
inline constexpr size_t data=0x5e8;
}
namespace interaction {
inline constexpr size_t heroStacks=0xc40+8;
inline constexpr size_t digSpots=0xc30;
inline constexpr size_t world=0xf0, containers=0xbe8, usedPoints=0xc18, stackSize=40;
}
namespace npc {
inline constexpr size_t equipment=0x80, catalog=0x128;
inline constexpr size_t maxHealth=0x700, health=0x710;
inline constexpr size_t lifeFlags=0x94, following=0x9a, leader=0x1b8, member=0x1d8, waiting=0x1d9;
inline constexpr unsigned deadMask=0x10;
}
namespace simulation {
inline constexpr size_t nameBlocks=0x130, nameCount=0x8130;
inline constexpr size_t actors=0x10278, state=0x10600, usePoints=0xa70, thread=0x107f8, clock=0x10800;
inline constexpr size_t heroDead=0x944, heroKnockedOut=0xa6b; // offsets inside state
}
namespace clock {
inline constexpr size_t mutex=0x9d8, epoch=0x1248, paused=0x1250, stopping=0x1268;
}
} // namespace adanos::profile
