#pragma once
#include <stdint.h>

// Movement and camera arithmetic adapted from object2.c
// (Copyright 2026 esp-cpp, MIT; see ../LICENSE).
s32 computeShortestAngleDelta(s32 from, s32 to) {
    // Mask each endpoint separately. An exact half turn keeps its sign.
    s32 delta = (to & 4095) - (from & 4095);
    if (delta > 2048) return delta - 4096;
    if (delta < -2048) return delta + 4096;
    return delta;
}

// Keep retention/4096 of the remaining distance. Wrap the product to a
// signed word before the arithmetic shift, including for negative motion.
s32 smoothTowardTarget(s32 retention, s32 value, s32 target) {
    s32 distance = (s32)((uint32_t)value - (uint32_t)target);
    if (distance >= -2 && distance <= 2) return target;
    s32 product = (s32)((uint32_t)distance * (uint32_t)retention);
    return (s32)((uint32_t)target + (product >> 12));
}
