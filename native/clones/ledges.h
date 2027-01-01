#pragma once
#include "motion_math.h"

// Ledge search adapted from game_57738.c (Copyright 2026 esp-cpp, MIT; see ../LICENSE).
// A missed reach leaves the previous hold intact for the camera and terrain.
static u32 ledgeFace;
static unsigned char ledgeTag;

static s32 ledgeFraction(s32 numerator, s32 area) {
    // Wrap before signed division. The sole overflowing quotient is outside
    // both segments, so reject it without trapping on the host.
    s32 scaled = (s32)((uint32_t)numerator << 12);
    if (scaled == INT32_MIN && area == -1) return -1;
    return scaled / area;
}

// Return the fraction of the reach in units of 1/4096, or -1 on a miss.
static s32 ledgeIntersection(const SVec *at, const SVec *to, const SVec *start,
                             const SVec *end, s32 heading, s32 tolerance,
                             s32 *edgeFraction, s32 *angle) {
    // Each difference narrows separately, before the cross products.
    s16 reachX = to->x - at->x, reachY = to->y - at->y;
    s16 edgeX = end->x - start->x, edgeY = end->y - start->y;
    s16 dx = at->x - start->x, dy = at->y - start->y;
    s32 area = reachX * edgeY - edgeX * reachY;
    if (!area) return -1;
    s32 alongReach = ledgeFraction(edgeX * dy - dx * edgeY, area);
    s32 alongEdge = ledgeFraction(reachX * dy - dx * reachY, area);
    if (alongReach < 0 || alongReach > 4096 || alongEdge < 0 || alongEdge > 4096)
        return -1;

    *angle = ratan2(-edgeX, edgeY) + 1024;
    s32 turn = computeShortestAngleDelta(heading, *angle);
    if (ABS(turn) >= tolerance) return -1;
    *edgeFraction = alongEdge;
    return alongReach;
}

s32 findNearestGrabbableEdge(SVec *at, SVec *to, SVec *edge, s32 radius,
                             s32 heightLimit, s32 heading, s32 tolerance) {
    s32 nearest = FAR_AWAY, angle = FAR_AWAY;
    SVec point = {0};
    const LedgeSurface *surface;
    HoldSearch search;
    int perimeter = useHoldPerimeters();
    if (perimeter) search = nearbyHolds(at, to, 4);
    else beginFaceSearch(at, radius, SEARCH_NEAR_SEGMENT, to, 4);
    while ((surface = perimeter ? nextHold(&search) : findNextMatchingFace(FACE_HOLD, 1, 0))) {
        const SVec *corners = surface->corners;
        if (ABS(corners[0].z - to->z) > heightLimit) continue;
        for (int i = 0; i < 4; i++) {
            const SVec *start = &corners[i], *end = &corners[(i + 3) % 4];
            if (start->x == end->x && start->y == end->y) break;
            s32 fraction, candidateAngle;
            s32 distance = ledgeIntersection(at, to, start, end, heading, tolerance,
                                             &fraction, &candidateAngle);
            if (distance < 0 || distance >= nearest) continue;
            // The iterator reuses its corners. Interpolate with full-width
            // differences and keep the first edge on equal distances.
            nearest = distance;
            angle = candidateAngle;
            point.x = start->x + (((end->x - start->x) * fraction) >> 12);
            point.y = start->y + (((end->y - start->y) * fraction) >> 12);
            edge->z = start->z;
            ledgeFace = surface->face;
            ledgeTag = (unsigned char)corners[0].pad;
        }
    }
    if (nearest != FAR_AWAY) {
        edge->x = point.x;
        edge->y = point.y;
    }
    return angle;
}
