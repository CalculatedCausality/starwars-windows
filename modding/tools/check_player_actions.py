"""Exercise native jumps, ledge hangs and strikes without loading a level."""
from pathlib import Path
import subprocess
import tempfile


NATIVE = Path(__file__).resolve().parents[2] / "native"
CHECK = r"""
#include "clones/player_actions.c"
extern int printf(const char*, ...);
#define CHECK(test) do { if (!(test)) { printf("line %d: %s\n", __LINE__, #test); return 1; } } while (0)

static Body body;
static Player player;
static AnimTrack track;
Player* D_8007A7A8 = &player;
PlayerFunc STATE_JUMP[1], STATE_JEDI_JUMP[1], STATE_FALL[1], STATE_HANG[1];
PlayerFunc STATE_STAND[1], STATE_SABRE_ATTACK[1], STATE_FIXED_JUMP[1];
s32 D_80086814, D_8007A6F8[4] = {40, 41, 42, 43};
s32 D_8007A798[4] = {2048, 2048, 1536, 1536};
PlayerStrike playerStrikes[28];
s32 D_8007A738[4];
static int ceiling, pose, axis, reads, choice, calls, continuation, eased, overlay;
static int sideAxis, poseMode, blocked, edgeQueries, edgeHeading;
static SVec sweepFrom, sweepTo, edgePoint;

s32 findLowCeilingClearance(SVec* at, s32 height) { return ceiling; }
AnimTrack* getBodyAnimationTrack(Body* b, s32 second) { return &track; }
s32 playBodyAnimation(Body* b, s32 n, s32 mode) { poseMode = mode; b->anim = n; return pose = n; }
s32 playBodyOverlayAnimation(Body* b, s32 n, s32 mode) { return overlay = n; }
void setPlayerSpeedLimits(s32 forward, s32 back) { player.most=forward; player.mostBack=back; }
s32 readStickAxis(s32 n) { ++reads; return n == 2 ? axis : n == 1 ? sideAxis : 0; }
int saberNext(int chain) { ++calls; continuation = chain; return choice; }
int saberSpeed(int speed) { return speed + 17; }
void easePlayerSpeedLimits(s32 forward, s32 back, s32 step) { eased = forward; }
s32 findBodyBoneByKind(Body* b, s32 kind) { return kind + 1; }
s32 getBoneBoundingSphere(Body* b, s32 bone, SVec* at) { *at = (SVec){0}; return 0; }
s32 findSphereSweepHitFace(SVec* a, SVec* b, s32 h, s32 r, s32 m, s32 f, s32 mode) {
    sweepFrom = *a;
    sweepTo = *b;
    return blocked;
}
s32 findNearestGrabbableEdge(SVec* a, SVec* b, SVec* edge, s32 r, s32 reach, s32 heading, s32 limit) {
    ++edgeQueries;
    *edge = edgePoint;
    return edgeHeading;
}
// Forward and perpendicular headings used by this fixture.
s32 lookupFixedSine(s32 angle) { return (angle & 4095) == 3072 ? -4096 : 0; }
s32 lookupFixedCosine(s32 angle) { return (angle & 4095) == 3072 ? 0 : 4096; }
void playNonPositionalSound(s32 id, s32 flags) {}
void spawnImpactEffectAtCoords(s32 n, s32 x, s32 y, s32 z, s32 kind) {}
void requestControllerVibration(s32 n) {}

static void startHang(int who) {
    body = (Body){0};
    track = (AnimTrack){0};
    player = (Player){.body=&body, .time=137, .who=who, .unk7C=9,
                      .at={.z=300}, .to={.z=310}};
    axis = sideAxis = D_80086814 = blocked = edgeQueries = pose = 0;
    beginPlayerLedgeHang();
}

static int checkHanging(void) {
    Player* p = &player;
    startHang(OBI_WAN);
    CHECK(p->state == STATE_HANG && !p->unk7C && pose == 51 && poseMode == 4);
    pose = 0;
    axis = 4096; // Forward alone neither shimmies nor climbs.
    updatePlayerLedgeHang();
    CHECK(p->state == STATE_HANG && !pose && !edgeQueries && p->at.z == 300);

    axis = 0;
    sideAxis = 4096;
    blocked = 1;
    updatePlayerLedgeHang();
    CHECK(pose == 52 && poseMode == 4 && sweepTo.x == -5 && !edgeQueries);
    CHECK(p->state == STATE_HANG && !p->at.x && p->at.z == 300);
    blocked = 0;
    edgeHeading = 0x7fffffff;
    track.marks = MARK_PASSED;
    updatePlayerLedgeHang();
    CHECK(edgeQueries == 1 && pose == 52 && poseMode == 2);
    CHECK(p->state == STATE_HANG && !p->at.x && p->at.z == 300);
    track.marks = 0;
    sideAxis = -4096;
    edgeHeading = 0;
    edgePoint = (SVec){.x=5, .y=42, .z=544};
    updatePlayerLedgeHang();
    CHECK(edgeQueries == 2 && sweepTo.x == 5 && p->state == STATE_HANG);
    CHECK(p->at.x == 5 && p->at.y == 2 && p->at.z == 301);

    for (int hurt = 0; hurt <= 1; ++hurt) {
        startHang(PANAKA);
        p->hurt = hurt;
        D_80086814 = hurt ? 0 : ACTION_USE;
        updatePlayerLedgeHang();
        CHECK(p->state == STATE_FALL && p->at.z == 172 && p->to.z == 182 && pose == 51);
    }
    for (int who = OBI_WAN; who <= QUEEN; ++who) {
        int jedi = who == OBI_WAN || who == QUI_GON;
        startHang(who);
        D_80086814 = ACTION_JUMP;
        blocked = 1;
        updatePlayerLedgeHang();
        CHECK(p->state == STATE_HANG && pose == 51 && sweepTo.y == (jedi ? 128 : 51));
        blocked = 0; // Still holding Jump.
        updatePlayerLedgeHang();
        CHECK(p->state == STATE_FIXED_JUMP && pose == 53 && poseMode == 4);
        CHECK(p->jump.z == (jedi ? 2048 : 384) && p->gravity == (jedi ? 5120 : 256));
        CHECK(!p->jump.x && p->jump.y == (jedi ? 256 : 38));
        track.marks = MARK_ENDED;
        updatePlayerFixedJump();
        CHECK(p->state == STATE_FALL && p->at.z > 300);
    }
    startHang(QUEEN);
    D_80086814 = ACTION_USE | ACTION_JUMP;
    updatePlayerLedgeHang();
    CHECK(sweepFrom.z == 172 && p->to.z == 182 && p->state == STATE_FIXED_JUMP && pose == 53);
    return 0;
}

int main(void) {
    Player* p = &player;
    p->body = &body;
    p->time = 137;
    p->jumpWait = 1;
    beginPlayerJediJump();
    CHECK(!p->state && !p->jumpHolds);
    p->jumpWait = 0;
    track.time = 32 << 12;
    beginPlayerJediJump();
    CHECK(p->state == STATE_JEDI_JUMP && p->up == 2048 && pose == 21);
    CHECK(p->most == 614 && p->mostBack == 256 && p->jumpHolds == 4096);
    p->anim = pose;
    axis = -4096;
    updatePlayerJediJump();
    CHECK(p->up == 1877 && p->at.z == 62 && p->speed == -1024 && pose == 88 && reads == 1);
    p->up = 1450;
    pose = 0;
    updatePlayerJediJump();
    CHECK(p->up == 1279 && !pose && reads == 1);
    p->jumpHolds = 1;
    p->up = 170;
    updatePlayerJediJump();
    CHECK(p->up == -1 && p->at.z == 103 && pose == 89 && p->anim == 89);
    CHECK(p->state == STATE_FALL && p->gravity == 1280);
    track.time--;
    ceiling = 1;
    beginPlayerJump();
    CHECK(p->state == STATE_JUMP && p->lowJump && p->up == 1228 && pose == 20);
    p->up = 171;
    updatePlayerJump();
    CHECK(!p->up && p->state == STATE_JUMP);
    updatePlayerJump();
    CHECK(p->state == STATE_FALL && p->gravity == 1280); // snapshot still holds flip
    p->anim = 20;
    beginPlayerFall();
    CHECK(p->gravity == 10240 && pose == 22);

    choice = -1;
    CHECK(!tryBeginPlayerSaberAttack() && calls == 1 && !continuation);
    playerStrikes[12] = (PlayerStrike){.animation=85, .bone=8, .reach=13, .speed=200};
    choice = 12;
    CHECK(tryBeginPlayerSaberAttack() && calls == 2 && !continuation);
    CHECK(p->state == STATE_SABRE_ATTACK && body.part == 9 && body.reach == 13 && overlay == 85);
    updatePlayerSaberAttack();
    CHECK(eased == 217 && calls == 2);
    track.marks = MARK_PASSED;
    choice = 17;
    updatePlayerSaberAttack();
    CHECK(p->strike == 17 && continuation && calls == 3);
    choice = 18;
    updatePlayerSaberAttack();
    updatePlayerSaberAttack();
    CHECK(p->strike == 18 && calls == 4);
    track.marks |= MARK_ENDED;
    choice = -1;
    updatePlayerSaberAttack();
    CHECK(calls == 5 && p->state == STATE_STAND && body.weapon == 41 && !body.part);
    return checkHanging();
}
"""


def main():
    # Host pointers are wider. Use the normal host layout and keep only the
    # tested callbacks; both 32-bit targets check the actual offsets separately.
    with tempfile.TemporaryDirectory(prefix="player-actions-") as tmp:
        exe = Path(tmp) / "check"
        subprocess.run([
            "cc", "-std=gnu11", "-DM2CTX", "-ffreestanding", "-fwrapv",
            "-Wno-pointer-to-int-cast", "-Wno-int-to-pointer-cast",
            "-ffunction-sections", "-Wl,--gc-sections", "-Iinclude", "-I.",
            "-x", "c", "-", "-o", str(exe),
        ], cwd=NATIVE, input=CHECK, text=True, check=True)
        subprocess.run([exe], check=True)
    print("Player actions: jump timing, flip, fall, ledge hanging and native saber chaining passed")


if __name__ == "__main__":
    main()
