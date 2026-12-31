#pragma once

// Ground selection uses the host's triangle iterator. The closest face,
// the closest below, and the one a body stands on may all be different.
void findGroundFaceAtPoint(SVec *at, FaceHit *hit) {
    enum { GROUND_MASK = 9, STEP_HEIGHT = 64, SEARCH_HEIGHT = 256 };
    hit->face = 0;
    hit->distance = hit->size = hit->nearest = hit->below = FAR_AWAY;
    beginFaceSearch(at, 0, 0, NULL, 0);
    void *face;
    while ((face = findNextMatchingFace(GROUND_MASK, 0, 0))) {
        if (!isPointInsideFaceXY(at, face)) continue;
        int height = getFaceHeightAboveSearchPoint();
        if (height >= SEARCH_HEIGHT) continue;
        int gap = ABS(height);
        if (height < 0 && gap < ABS(hit->below)) hit->below = height;
        if (gap < ABS(hit->nearest)) hit->nearest = height;

        // Within one step, prefer the higher surface. Equal heights keep
        // the first hit, including its crate, mover and corner tag.
        int closer = hit->size > STEP_HEIGHT && gap < hit->size;
        int higher = height < STEP_HEIGHT && height > hit->distance;
        if (closer || higher) {
            copyFoundFaceToHit(face, hit);
            hit->distance = height;
            hit->size = gap;
        }
    }
}

static s32 traceLevelSegment(SVec *from, SVec *to, int mask) {
    // Subtraction wraps to a signed level coordinate before the range test.
    s16 dx = from->x - to->x, dy = from->y - to->y, dz = from->z - to->z;
    if (ABS(dx) >= 16384 || ABS(dy) >= 16384 || ABS(dz) >= 16384) return FAR_AWAY;
    return findSphereSweepHitFace(from, to, 0, 1, mask, 3, 0);
}

s32 traceSegmentAgainstAllFaces(SVec *from, SVec *to) {
    return traceLevelSegment(from, to, 0);
}

s32 traceSegmentAgainstActorBlockingFaces(SVec *from, SVec *to) {
    return traceLevelSegment(from, to, FACE_FALL | FACE_SLIDES);
}
