#pragma once

// Player status and pickups adapted from hud.c (Copyright 2026 esp-cpp,
// MIT; see ../LICENSE). The campaign keeps one display across player changes.
enum { BRIGHT = 4096, BAR_BRIGHT = 3 * BRIGHT };
enum { PICKUP_HEALTH = 13, PICKUP_FULL_HEALTH = 14, PICKUP_FIRST_AMMO = 17 };
enum { MESSAGE_HEALTH = 10, MESSAGE_FULL_HEALTH = 11, MESSAGE_ALREADY_HEALTHY = 13,
       MESSAGE_FIRST_AMMO = 14 };
typedef struct HudFade { s32 light, target; } HudFade;
static struct CampaignHud {
    HudFade health, force, weapon, enemy;
    s32 shownHealth, shownForce, shownEnemy, enemyHealth, clock;
    u8 frameColors[4][4];
    s16 weaponIcons[12];
    s32 ammoPerPickup[12];
} campaignHud;

void setPlayerHealth(s32 health) {
    activePlayerStatus()->health = health;
    campaignHud.health.target = BAR_BRIGHT;
}

void setPlayerHealthAndDisplay(s32 health) {
    campaignHud.shownHealth = health;
    setPlayerHealth(health);
}

void decreasePlayerHealth(s32 less) {
    s32 health = activePlayerStatus()->health - less;
    setPlayerHealth(health < 0 ? 0 : health);
}

void restorePlayerHealth(s32 more) {
    s32 health = activePlayerStatus()->health + more;
    setPlayerHealth(health > 100 ? 100 : health);
}

// The second message argument is fixed by hud.c. notices.h owns the lifetime.
s32 tryCollectHealth(s32 item) {
    if (activePlayerStatus()->health >= 100) {
        if (!isLastHudMessageItem(MESSAGE_ALREADY_HEALTHY))
            showItemHudMessage(MESSAGE_ALREADY_HEALTHY, 0x4000);
        return 0;
    }
    if (item == PICKUP_HEALTH) {
        showItemHudMessage(MESSAGE_HEALTH, 0x4000);
        restorePlayerHealth(25);
    } else if (item == PICKUP_FULL_HEALTH) {
        showItemHudMessage(MESSAGE_FULL_HEALTH, 0x4000);
        setPlayerHealth(100);
    }
    // Pickup 15 is taken silently without changing health.
    return 1;
}

void setStatusWeapon(s32 weapon) {
    NativeStatus *player = activePlayerStatus();
    if (player->weapon != weapon) campaignHud.weapon.target = BAR_BRIGHT;
    player->weapon = weapon;
}

void addWeaponAmmo(s32 weapon, s32 more) {
    campaignHud.weapon.target = BAR_BRIGHT;
    activePlayerStatus()->ammo[weapon] += more;
}

void spendWeaponAmmo(s32 weapon, s32 less) {
    campaignHud.weapon.target = BAR_BRIGHT;
    activePlayerStatus()->ammo[weapon] -= less;
}

s32 collectWeaponAmmo(s32 item) {
    // Items 17 through 27 supply weapon slots 2 through 12.
    s32 pickup = item - PICKUP_FIRST_AMMO;
    addWeaponAmmo(2 + pickup, campaignHud.ammoPerPickup[pickup]);
    showItemHudMessage(MESSAGE_FIRST_AMMO + pickup, 0x4000);
    return 1;
}

void setPlayerForceMeter(s32 force) {
    campaignHud.shownForce = force;
    campaignHud.force.target = BAR_BRIGHT;
    activePlayerStatus()->force = force;
}

void setEnemyHealthBar(s32 percent) {
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;
    campaignHud.enemyHealth = percent;
    campaignHud.enemy.target = percent ? BAR_BRIGHT : 0;
    // On dismissal skip the hold, preserving any fade already in progress.
    if (!percent && campaignHud.enemy.light > BRIGHT) campaignHud.enemy.light = BRIGHT;
}
