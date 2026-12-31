#pragma once

// Weapon records adapted from level.c (Copyright 2026 esp-cpp, MIT;
// see ../LICENSE). Each disc record has one damage value per skill level.
enum { FIRST_HIT_KIND = 41, HIT_KIND_COUNT = 21, NORMAL_HIT_SKILL = 4 };
typedef struct {
    s32 damage[10], force;
    u32 flags;
} HitProfile;
SIZE(HitProfile, 0x30);
static HitProfile hitProfiles[HIT_KIND_COUNT];

s32 lookupHitDamageAndFlags(s32 kind, s32 bySkill, s32 *damage, s32 *twice,
                            s32 *bends, s32 *force) {
    u32 index = (u32)kind - FIRST_HIT_KIND;
    if (index >= HIT_KIND_COUNT) return 0;
    const HitProfile *hit = &hitProfiles[index];
    if (damage) {
        u32 skill = bySkill == 1 ? combatStats.skill : NORMAL_HIT_SKILL;
        if (skill >= 10) return 0;
        *damage = hit->damage[skill];
    }
    if (twice) *twice = hit->flags & 1;
    if (bends) *bends = (hit->flags >> 1) & 1;
    if (force) *force = hit->force;
    return 1;
}
