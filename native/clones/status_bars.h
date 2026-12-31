#pragma once

// Light above full brightness extends the hold before the visible fade.
enum { BAR_WIDTH = 52,
       PIECE_FRAME = 58, PIECE_BAR = 59, PIECE_DIGIT = 243 };

static s32 hudFollow(s32 shown, s32 value) {
    return shown + (shown < value) - (shown > value);
}

static void hudFade(HudFade *fade, s32 time, int hold) {
    s32 light = fade->light;
    if (light <= fade->target) {
        light += time * 4;
        if (light >= fade->target) {
            light = fade->target;
            if (!hold) fade->target = 0;
        }
    } else {
        light -= time * 819 >> 12;
        if (light < 0) light = 0;
    }
    fade->light = light;
}

static void statusTick(s32 time) {
    const NativeStatus *player = activePlayerStatus();
    campaignHud.shownHealth = hudFollow(campaignHud.shownHealth, player->health);
    campaignHud.shownForce = hudFollow(campaignHud.shownForce, player->force);
    campaignHud.shownEnemy = hudFollow(campaignHud.shownEnemy, campaignHud.enemyHealth);
    campaignHud.clock += time;
    // Cinematics pause fades, but the meters and blink clock keep moving.
    if (cinematicBars) return;
    hudFade(&campaignHud.health, time, player->health < 16 || player->weapon != 0);
    hudFade(&campaignHud.force, time, 0);
    hudFade(&campaignHud.weapon, time, 0);
    hudFade(&campaignHud.enemy, time, campaignHud.enemyHealth != 0);
}

static void hudFill(s32 x, s32 y, s32 fraction, u8 *color) {
    if (!fraction) return;
    s32 width = fraction * BAR_WIDTH >> 12;
    if (width < 3) width = 3;
    drawOverlaySprite(x, y, width - 51, PIECE_BAR, color);
}

static void hudFrame(s32 y, s32 light, const u8 *tint, int blink, s32 clock) {
    u8 color[4] = {0};
    if (blink) {
        s32 sine = lookupFixedSine(clock & 0xfff);
        color[0] = (((ABS(sine) - 1) >> 5) + 20) * light >> 12;
        color[1] = tint[1] * light >> 11;
        color[2] = tint[2] * light >> 11;
    } else {
        for (int i = 0; i < 3; ++i) color[i] = tint[i] * light >> 12;
    }
    drawOverlaySprite(20, y, 0, PIECE_FRAME, color);
}

// Pilots supply their own health and clock, independently of the campaign.
static void drawPlayerHealth(s32 light, s32 health, s32 shown, s32 clock, const u8 *tint) {
    if (light > BRIGHT) light = BRIGHT;
    hudFrame(208, light, tint, health < 16, clock);
    s32 fraction = shown * BRIGHT / 100;
    s32 high = fraction >= BRIGHT / 2;
    s32 channel = (high ? BRIGHT - fraction : fraction) * 2 >> 4;
    if (channel > 255) channel = 255;
    if (channel < 0) channel = 0;
    u8 color[4] = {(high ? channel : 127) * light >> 12,
                   (high ? 127 : channel) * light >> 12, 0};
    hudFill(25, 210, fraction, color);
}

static void hudWeapon(const NativeStatus *player, s32 light) {
    s32 slot = player->weapon;
    if (light > BRIGHT) light = BRIGHT;
    // Slot 12 has ammunition but no entry in the icon table.
    s32 icon = slot < 12 ? campaignHud.weaponIcons[slot] : 0;
    if (icon) {
        u8 gray = light * 200 >> 12;
        u8 color[4] = {gray, gray, gray};
        drawOverlaySprite(260, 208, 0, icon, color);
    }
    if (slot == 1 || slot == 9) return;
    u8 digits[4] = {light * 20 >> 12, light * 150 >> 12, light * 20 >> 12};
    s32 x = 251;
    for (s32 ammo = player->ammo[slot]; ammo > 0; ammo /= 10) {
        drawOverlaySprite(x, 212, 0, PIECE_DIGIT + ammo % 10, digits);
        x -= 8;
    }
}

static void statusDraw(void) {
    const NativeStatus *player = activePlayerStatus();
    s32 character = activeCharacterIndex();
    s32 light = campaignHud.health.light;
    if (light)
        drawPlayerHealth(light, player->health, campaignHud.shownHealth,
                         campaignHud.clock, campaignHud.frameColors[character]);
    light = campaignHud.force.light;
    if (light && (u32)character < 2) {
        if (light > BRIGHT) light = BRIGHT;
        hudFrame(194, light, campaignHud.frameColors[character], 0, 0);
        u8 blue[4] = {0, 0, light * 255 >> 12};
        hudFill(25, 196, campaignHud.shownForce * BRIGHT / 100, blue);
    }
    light = campaignHud.weapon.light;
    if (light && player->weapon > 0 && player->weapon <= 12) hudWeapon(player, light);
    light = campaignHud.enemy.light;
    if (light) {
        // The enemy frame uses eight bits of the fixed-point light directly.
        if (light >= BRIGHT) light = BRIGHT - 1;
        u8 gray = light >> 4;
        u8 frame[4] = {gray, gray, gray};
        u8 red[4] = {light * 255 >> 12, 0, 0};
        drawOverlaySprite(140, 20, 0, PIECE_FRAME, frame);
        hudFill(145, 22, campaignHud.shownEnemy * BRIGHT / 100, red);
    }
}
