#pragma once

// Adapted from src/level.c (Copyright 2026 esp-cpp, MIT; see ../LICENSE).
void updateEffectTriggers(void) {
    for (s32 i = 0; i < D_8009A9A0->triggerCount; ++i) {
        Trigger *trigger = &D_8009A9A0->triggers[i];
        s32 effect = trigger->what;
        if (effect == -1) continue;
        if (effect & 0x8000) {
            if (!trigger->state) trigger->state = 1;
            continue;
        }

        // A single signed coordinate difference can be 65535. Widen before
        // squaring, and keep the existing state exactly on the boundary.
        int64_t dx = trigger->x - D_8007A08C->x;
        int64_t dy = trigger->y - D_8007A08C->y;
        int64_t dz = trigger->z - D_8007A08C->z;
        int64_t radius = trigger->radius;
        int64_t distance2 = dx*dx + dy*dy + dz*dz;
        if (!trigger->state) {
            if (distance2 > radius*radius) trigger->state = 1;
        } else if (distance2 < radius*radius) {
            // A successful attached source clears the fourth word (state).
            spawnTriggeredEffect((SVec *)trigger, effect);
        }
    }
}
