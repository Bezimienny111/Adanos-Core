// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>

namespace adanos {

struct Vec3 {
    float x, y, z;
    float dot(Vec3 v) const { return x*v.x + y*v.y + z*v.z; }
    float squared() const { return dot(*this); }
    Vec3 operator+(Vec3 v) const { return {x+v.x, y+v.y, z+v.z}; }
    Vec3 operator*(float v) const { return {x*v, y*v, z*v}; }
    Vec3 operator-(Vec3 v) const { return {x-v.x, y-v.y, z-v.z}; }
};

// Adanos 1.3.1, x64. These are copies. Remote addresses are never dereferenced.
struct Array {
    uintptr_t begin, end, limit;
    bool valid(size_t stride) const {
        return begin > 65536 && begin <= end && end <= limit && limit < (1ull << 47)
            && limit-begin <= stride * 100000 && (end-begin)%stride == 0
            && (limit-begin)%stride == 0;
    }
};

struct Interactions {
    Array entries, visuals;
    uint8_t more[160];
    uint32_t liveCount;
    uint32_t adjacent{};
    size_t count() const { return (entries.end-entries.begin)/336; }
    bool valid() const {
        return entries.valid(336) && visuals.valid(232) && count() >= 1000
            && count() == (visuals.end-visuals.begin)/232 && liveCount == count();
    }
};
static_assert(offsetof(Interactions,liveCount)==208);

struct Object {
    uint32_t entity;
    uint8_t kind, flags[3];
    Vec3 position, low, high;
    uint8_t removed;
    uint8_t padding[29];
    uint8_t focusable, reserved[5];
    uint8_t name[24];
    uint8_t gap[52];
    uint8_t itemId[20];
    uint8_t hasItemId, flags2[3];
    uint32_t useType;
    uint8_t reserved2[24], usedByPlayer, padding2[17];
    uint8_t locked, reserved3;
    int32_t lockLevel;
    uint8_t keyId[20];
    uint8_t hasKey, reserved4[7];
    uint8_t lootGenerated;
    uint8_t reserved5[3];
    Array treasureSets;
    Array placedStacks;
    uint8_t tail[24];
    bool visible() const { return ((kind == 2 && focusable) || kind == 3) && removed == 0; }
    float topOffset(float fallback) const {
        float rise=high.y-position.y;
        if (!(rise>.01f && rise<=3.f && low.y<=position.y+.1f && high.y>low.y &&
            low.x<=position.x+.1f && high.x>=position.x-.1f &&
            low.z<=position.z+.1f && high.z>=position.z-.1f)) return fallback;
        return rise;
    }
};
static_assert(sizeof(Object) == 336 && offsetof(Object,name) == 80 && offsetof(Object,placedStacks)==0x120 &&
              offsetof(Object,focusable)==0x4a && offsetof(Object,useType)==0xb4 &&
              offsetof(Object,itemId)==0x9c && offsetof(Object,hasItemId)==0xb0 &&
              offsetof(Object,usedByPlayer)==0xd0 && offsetof(Object,locked)==0xe2 && offsetof(Object,lockLevel)==0xe4 &&
              offsetof(Object,hasKey)==0xfc && offsetof(Object,lootGenerated)==0x104);

struct Actor {
    uintptr_t state;
    uint8_t padding[532];
    Vec3 position;
    float scale;
    uint8_t gap[68];
    uint8_t active;
    uint8_t tail[1759];
};
static_assert(sizeof(Actor)==2384 && offsetof(Actor,active)==624);

// InterpolatedCharacter, coordinates in metres. See App::focusNameAnchor.
struct Pose {
    uint32_t id;
    float matrix[16];
    uint8_t gap[108];
    uint8_t attitude, party, lootable, reserved;
    float height;
    Vec3 offset, ragdoll;
    uint8_t hasRagdoll;
    uint8_t rest[9], bodyMode, tail[45];

    Vec3 feet() const { return {matrix[12],matrix[13],matrix[14]}; }
    Vec3 anchor(bool dead,bool center=false) const {
        float scale=std::sqrt(Vec3{matrix[4],matrix[5],matrix[6]}.squared())*100;
        if (!(scale>.05f && scale<10)) scale=1;
        if (hasRagdoll==1 && (ragdoll-feet()).squared()<2500)
            return ragdoll+Vec3{0,.1f*scale,0};
        if (!dead && center) {
            if (height>0 && height<10 && offset.squared()<100)
                return feet()+(offset+Vec3{0,height,0})*.55f;
            return feet()+Vec3{0,1.05f*scale,0};
        }
        if (height>0 && height<10 && offset.squared()<100)
            return feet()+offset+Vec3{0,height+.1f*scale,0};
        return feet()+Vec3{0,(dead?.5f:2.f)*scale,0};
    }
};
static_assert(sizeof(Pose)==264 && offsetof(Pose,ragdoll)==196 &&
              offsetof(Pose,attitude)==0xb0 && offsetof(Pose,party)==0xb1 &&
              offsetof(Pose,lootable)==0xb2 && offsetof(Pose,bodyMode)==0xda);

// App::heroUseRefused checks the flag in the point and the set of used entity IDs.
struct HeroUsePoint {
    uint8_t name[24];
    uint32_t type;
    uint8_t gap[200];
    Vec3 position;
    uint32_t entity;
    uint8_t tail[172], used, padding[7];
};
static_assert(sizeof(HeroUsePoint)==0x1a8 && offsetof(HeroUsePoint,position)==0xe4 &&
              offsetof(HeroUsePoint,entity)==0xf0 && offsetof(HeroUsePoint,used)==0x1a0);

struct UsedPointNode {
    uintptr_t left, right, parent;
    uint32_t color, id;
};
static_assert(offsetof(UsedPointNode,id)==0x1c);

struct InventoryNode {
    uintptr_t left, right, parent, color;
    uint32_t id, padding;
    uint64_t header;
    Array stacks;
};
static_assert(offsetof(InventoryNode,id)==32 && offsetof(InventoryNode,stacks)==48);

enum Category {
    Item, Plant, Gold, Weapon, Potion, RarePlant, BoostPotion, Tablet, Teleport, Egg,
    Ranged, Ammo, Armor, Shield, Helmet, Ring, Amulet, Scroll, Document, Food, Trophy,
    Bookstand, Boulder, RichChest, HeavyChest, OldChest, LockI, LockII, LockIII, KeyChest, Chest,
    Interactive, Npc, Friendly, Companion, Unfriendly, Hostile, Corpse, Count
};

inline constexpr int Important=-3, Bonuses=-2, AllItems=-1;
inline constexpr int QuestLayer=-8, MissionLayer=-7, BossLayer=-6, OreLayer=-5, TreasureLayer=-4;
enum MapFlag : uint8_t { Objective=1, Mission=2, Boss=4, Ore=8, Treasure=16 };
// Older Core and ItemMap binaries keep the original filter range.
inline bool mapLayers=false;
inline int firstFilter() { return mapLayers ? QuestLayer : Important; }

inline bool isPlant(Category kind) { return kind==Plant || kind==RarePlant; }
inline bool isLoose(Category kind) { return kind<Bookstand; }

inline bool isChest(Category kind) {
    return kind>=RichChest && kind<=Chest;
}

// canOpen accepts the right key instead of a lockpick for levels I to III.
inline Category chestLock(const Object& o) {
    if (o.locked!=1 || o.hasKey>1) return Chest;
    if (o.lockLevel>=1 && o.lockLevel<=3) return Category(int(LockI)+o.lockLevel-1);
    return o.hasKey ? KeyChest : Chest;
}

inline Category disposition(const Pose* pose) {
    if (!pose) return Npc;
    switch (pose->attitude) {
        case 1: return Friendly;
        case 3: return Unfriendly;
        case 4: return Hostile;
        default: return Npc;
    }
}

inline uint8_t iconAlpha(unsigned opacity, float distance, float range) {
    const float fade=std::clamp(1.0f-distance/range,0.f,1.f);
    return static_cast<uint8_t>(2.55f*opacity*(.55f+.45f*fade));
}
// All identifiers have already been normalized to lower case by Reader.
inline Category classify(unsigned kind, std::string_view name, unsigned useType=0, bool bonus=false) {
    auto has=[&](std::string_view s){return name.find(s)!=name.npos;};
    if (kind == 3) {
        if (useType==64 || has("bookstand")) return Bookstand;
        if (useType==102 || has("orcboulder")) return Boulder;
        if (has("chestpod_")) return Interactive;
        if (has("unique_weapon") || has("heavychest") || has("unique_1h_") || has("unique_2h_")
            || has("unique_bows") || has("unique_crossbows") || has("unique_halberds") || has("unique_spears")) return HeavyChest;
        if (has("unique_mage") || has("unique_magic") || has("oldchest") || has("unique_staffs_")) return OldChest;
        if (has("unique_gold") || has("goldchest") || has("chest_big") || has("chest_hidden")
            || has("chest_xxl") || has("chest_book")) return RichChest;
        return useType==0x6a || has("chest") || has("unique_")
            ? Chest : Interactive;
    }
    if (name.starts_with("it_plant") || useType==17)
        return has("perm") || has("_dex") || has("_str") ? RarePlant : Plant;
    if (name.starts_with("it_stoneplate_int") || name.starts_with("it_beliarrune_int")) return Tablet;
    if (name.starts_with("it_teleport_")) return Teleport;
    if (has("dragonegg") || has("dragon_egg")) return Egg;
    if (name.starts_with("it_gold")) return Gold;
    if (name.starts_with("it_potion") || (useType==16 && bonus)) return bonus ? BoostPotion : Potion;
    if (name.starts_with("it_scroll_")) return Scroll;
    if (name.starts_with("it_armor") || useType==114) return Armor;
    if (name.starts_with("it_shield") || useType==9) return Shield;
    if (name.starts_with("it_helmet") || useType==11) return Helmet;
    if (name.starts_with("it_ring_") || useType==14) return Ring;
    if (name.starts_with("it_am_") || useType==13) return Amulet;
    if (name.starts_with("it_bow") || name.starts_with("it_crossbow")) return Ranged;
    if (name.starts_with("bolt") || name.starts_with("arrow")) return Ammo;
    switch (useType) {
        case 2: case 3: case 12: case 51: case 52: return Weapon;
        case 4: case 7: return Ammo;
        case 5: case 6: return Ranged;
        case 16: case 18: case 19: case 20: case 22: case 23: return Food;
        case 30: case 41: case 50: return Trophy;
        case 42: case 43: case 44: return Document;
    }
    for (auto prefix : {"it_axe", "it_sword", "it_1h", "it_2h", "it_staff"})
        if (name.starts_with(prefix)) return Weapon;
    return Item;
}

struct Camera {
    float m[16];
    bool sameView(const Camera& other) const {
        return std::memcmp(m,other.m,sizeof(m))==0;
    }
    Vec3 axis(int i) const { return {m[i],m[i+4],m[i+8]}; }
    bool valid() const {
        const auto x=axis(0), y=axis(1), z=axis(3);
        return x.squared() > 0.02f && x.squared() < 36 && y.squared() > 0.1f && y.squared() < 36
            && std::abs(z.squared()-1) < .002f && std::abs(x.dot(z)) < .01f
            && std::abs(y.dot(z)) < .01f && std::abs(x.dot(y)) < .01f
            && axis(2).squared() < .0001f && std::abs(m[14]) < 4
            && std::abs(m[12])+std::abs(m[13])+std::abs(m[15]) < 100000;
    }
    Vec3 eye() const {
        const auto x=axis(0), y=axis(1), z=axis(3);
        const float u=-m[12]/x.squared(), v=-m[13]/y.squared(), w=-m[15];
        return {x.x*u+y.x*v+z.x*w, x.y*u+y.y*v+z.y*w, x.z*u+y.z*v+z.z*w};
    }
    bool project(Vec3 p, int width, int height, float& x, float& y) const {
        const float w=axis(3).dot(p)+m[15];
        if (!(w > .15f)) return false;
        const float u=(axis(0).dot(p)+m[12])/w, v=(axis(1).dot(p)+m[13])/w;
        if (!(std::abs(u) < 1 && std::abs(v) < 1)) return false;
        x=(1+u)*.5f*width;
        y=(1-v)*.5f*height;
        return true;
    }
    bool project(Vec3 p, int width, int height, int& x, int& y) const {
        float u,v;
        if (!project(p,width,height,u,v)) return false;
        x=int(u);
        y=int(v);
        return true;
    }
};

// world.hlsl: adanosSunMask, adanosFogCoverView, FogCover, GrassPush, Opening.
struct View {
    float before[4];
    Camera camera;
    float after[10];
    bool valid() const {
        if (after[1]!=1 || !camera.valid()) return false;
        const float fog=after[0];
        if (before[0]==1) {
            const float index=before[1];
            if (!(index>0 && index<100000) || before[2]!=index+1 ||
                before[3]!=index+2 || fog!=index+3) return false;
        } else {
            // RT shadows clear the raster mask. Verify the fog slices and next descriptor.
            if (before[0]!=0 || before[1]!=0 || before[2]!=0 || before[3]!=0 ||
                !(fog>0 && fog<100000 && std::floor(fog)==fog) || after[9]!=fog+1 ||
                !(after[2]>0 && after[2]<64) || after[3]!=64) return false;
        }
        const auto eye=camera.eye();
        if (std::abs(eye.x-after[4])<.2f && std::abs(eye.z-after[5])<.2f) return true;
        // Some 1.3.1 frames omit the eye coordinates. Require the complete
        // empty vector and the next texture descriptor, not just two zeros.
        return after[4]==0 && after[5]==0 && after[6]==0 && after[7]==0 &&
               after[9]==fog+1;
    }
};

// The renderer briefly clears the whole buffer between frames.
struct ViewCache {
    Camera last{};
    uint64_t validUntil{};
    bool update(const View& v, uint64_t now) {
        if (v.valid()) {
            last=v.camera;
            validUntil=now+200;
        }
        return now<validUntil;
    }
};

} // namespace adanos
