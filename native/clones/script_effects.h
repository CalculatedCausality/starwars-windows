#pragma once

// STEP_SPECIAL commands from hud.c (Copyright 2026 esp-cpp, MIT; see ../LICENSE).
// These values are part of the level scripts. Unassigned commands do nothing.
enum {
    SCRIPT_WIN = 1,
    SCRIPT_ADD_HALO = 2,
    SCRIPT_REMOVE_HALO = 3,
    SCRIPT_HALO_MODE = 4,
    SCRIPT_HALO_SIZE = 5,
    SCRIPT_SABER_OFF = 8,
    SCRIPT_SABER_ON = 9,
    SCRIPT_FAIL = 14,
    SCRIPT_ENEMY_HEALTH = 15,
    SCRIPT_STOP_SOUND = 17,
    SCRIPT_ITEM_MESSAGE = 18,
    SCRIPT_SABER_IMPACT = 19
};

static void addScriptHalo(Actor *actor, s32 color) {
    static const u8 colors[][3] = {
        {255, 0, 0}, {0, 0, 255}, {96, 0, 96}, {255, 255, 0}, {0, 255, 255}
    };
    Body *body = actor->body;
    if (body->halo >= 0) return;
    body->halo = createBodyHalo(body, actor);
    if (color > 0 && (u32)color <= sizeof colors / sizeof colors[0]) {
        const u8 *rgb = colors[color - 1];
        setHaloColorRgb(body->halo, rgb[0], rgb[1], rgb[2], 255);
    }
}

static void setScriptSaber(Body *body, int on) {
    if (body == getTargetablePlayerBody()) {
        if (on) igniteScriptedPlayerSaber();
        else extinguishScriptedPlayerSaber();
    } else if (on) {
        enableBodyBone(body, findBodyBoneByKind(body, 8));
    } else {
        disableChildBones(body, findBodyBoneByKind(body, 7));
    }
}

s32 applyLevelScriptEffect(Actor *actor, u32 command, s32 value, s32 size) {
    enum { LEVEL_PLAYING = 2, LEVEL_WON = 3, FIRST_FAILURE = 5, NO_HALO = -1 };
    Body *body = actor->body;
    switch (command) {
    case SCRIPT_WIN:
        scriptOutcome = LEVEL_WON;
        break;
    case SCRIPT_ADD_HALO:
        addScriptHalo(actor, value);
        break;
    case SCRIPT_REMOVE_HALO:
        if (body->halo != NO_HALO) removeBodyHalo(body->halo);
        body->halo = NO_HALO;
        break;
    case SCRIPT_HALO_MODE:
        setHaloMode(body->halo, value);
        break;
    case SCRIPT_HALO_SIZE:
        setHaloSize(body->halo, size);
        break;
    case SCRIPT_SABER_OFF:
    case SCRIPT_SABER_ON:
        setScriptSaber(body, command == SCRIPT_SABER_ON);
        break;
    case SCRIPT_FAIL:
        if (scriptOutcome == LEVEL_PLAYING) scriptOutcome = FIRST_FAILURE + value;
        break;
    case SCRIPT_ENEMY_HEALTH: {
        // A spawn without a health pool cannot supply a percentage.
        s32 initial = actor->spawn ? actor->spawn->startingHealth : 0;
        setEnemyHealthBar(initial ? actor->health * 100 / initial : 0);
        break;
    }
    case SCRIPT_STOP_SOUND:
        stopSoundChannel(actor->sound);
        break;
    case SCRIPT_ITEM_MESSAGE:
        showItemHudMessage(value, 0x4000);
        break;
    case SCRIPT_SABER_IMPACT: {
        s32 kind = value == 0 ? 9 : value == 1 ? 11 : 12;
        SVec point = {0};
        getBoneBoundingSphere(body, findBodyBoneByKind(body, kind), &point);
        playPlayerSaberImpactEffects(&point);
        break;
    }
    }
    // The script interpreter uses this result to choose its next step.
    return 0;
}
