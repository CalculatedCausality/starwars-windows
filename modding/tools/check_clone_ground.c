// Feed the production selector faces in a known order, without a renderer.
#include <assert.h>
#define M2CTX
#include "../../native/include/game.h"

static SVec origin;
static int heights[8], count, cursor, sweeps;

static void beginFaceSearch(SVec *at, int radius, int how, SVec *to, int margin) {
    assert(at == &origin && !radius && !how && !to && !margin);
    cursor = 0;
}
static void *findNextMatchingFace(int mask, int b, int c) {
    assert(mask == 9 && !b && !c);
    return cursor == count ? NULL : &heights[cursor++];
}
static int isPointInsideFaceXY(SVec *at, void *face) {
    assert(at == &origin);
    return *(int *)face != FAR_AWAY;
}
static int getFaceHeightAboveSearchPoint(void) { return heights[cursor - 1]; }
static void copyFoundFaceToHit(void *face, FaceHit *hit) {
    hit->face = 1 + ((int *)face - heights);
    hit->crate = cursor;
}
static int findSphereSweepHitFace(SVec *a, SVec *b, int up, int radius, int mask, int how, int all) {
    assert(a && b && up == 0 && radius == 1 && how == 3 && !all);
    ++sweeps;
    return 100 + mask;
}
#include "../../native/clones/ground.h"

int main(void) {
    FaceHit hit = {.face = 1, .crate = 27};
    heights[0] = FAR_AWAY;
    heights[1] = 256;
    count = 2;
    findGroundFaceAtPoint(&origin, &hit);
    assert(!hit.face && hit.crate == 27 && hit.distance == FAR_AWAY);
    assert(hit.size == FAR_AWAY && hit.nearest == FAR_AWAY && hit.below == FAR_AWAY);
    heights[2] = 255;
    heights[3] = -65;
    heights[4] = -64;
    heights[5] = 64;
    count = 6;
    findGroundFaceAtPoint(&origin, &hit);
    assert(hit.face == 5 && hit.distance == -64 && hit.size == 64);
    heights[6] = 63;
    heights[7] = 63;
    count = 8;
    findGroundFaceAtPoint(&origin, &hit);
    assert(hit.face == 7 && hit.crate == 7 && hit.below == -64);
    heights[5] = -1;
    findGroundFaceAtPoint(&origin, &hit);
    assert(hit.distance == 63 && hit.nearest == -1 && hit.below == -1);

    SVec end = {16383, -16383, 0, 0};
    assert(traceSegmentAgainstAllFaces(&origin, &end) == 100);
    end.z = -16384;
    assert(traceSegmentAgainstActorBlockingFaces(&origin, &end) == FAR_AWAY);
    end.z = 16384;
    assert(traceSegmentAgainstAllFaces(&origin, &end) == FAR_AWAY);
    end.z = 32767;
    origin.z = -32768;
    assert(traceSegmentAgainstActorBlockingFaces(&origin, &end) == 118 && sweeps == 2);
}
