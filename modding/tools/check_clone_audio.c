// Run with check_clones.py audio.
#include <assert.h>
#include <limits.h>
#define M2CTX
#include "../../native/include/game.h"

static Level level, *audioLevel = &level;
static SndListener audioListener;
static int levelTracksEnabled, priorityTrackNumber = -1, priorityTrackId = -1;
static int fallbackTrackNumber = -1, fallbackTrackId = -1;
static int draws, plays, stops, priority, fallback;
int rand(void) { return 0x1000 + ++draws; }
static void setPriorityMusicTrack(int id) { priority = id; }
static void setFallbackMusicTrack(int id) { fallback = id; }
void playLevelSoundWithMode(int sound, s16 *owner, s16 *at, int mode) {
    assert(sound == 1 && mode == 2 && owner == &level.emitters[2].channel);
    assert(at == &level.emitters[2].x && (level.sounds[1].flags & SND_FADES));
    ++plays;
}
void playSoundFromDefinition(void *sound, s16 *owner, s16 *at) {
    assert(*(s32 *)sound == 42 && owner && *at == 7);
    *owner = 12;
    ++plays;
}
void stopSoundChannel(int channel) { assert(channel == 12); ++stops; }
#include "../../native/clones/level_audio.h"

int main(void) {
    SoundDef sounds[2] = {{0}, {.id=5, .track=3, .flags=SND_MUSIC|SND_SPEECH|16, .range=5}};
    level.sounds = sounds;
    level.soundCount = 2;
    assert(shouldActorTrackSoundChannel(1) && !shouldActorTrackSoundChannel(2));
    s16 owner = 7;
    requestLevelMusicOrSpeechTrack(1, &owner);
    assert(owner == 7 && !fallback && !priority);
    levelTracksEnabled = 1;
    requestLevelMusicOrSpeechTrack(1, &owner);
    assert(owner == 1 && fallback == 5 && !priority);
    sounds[1].id = 6;
    requestLevelMusicOrSpeechTrack(1, &owner);
    assert(fallbackTrackId == 5 && fallback == 5);
    sounds[1].flags = SND_MUSIC;
    levelTracksEnabled = 0;
    requestLevelMusicOrSpeechTrack(1, &owner);
    assert(owner == -1 && !priority);
    levelTracksEnabled = 1;
    requestLevelMusicOrSpeechTrack(1, &owner);
    assert(owner == 1 && priority == 6 && priorityTrackId == 6);

    sounds[1].flags = 0;
    Emitter emitters[3] = {
        {.on=1, .sound=1, .random=4096, .every=10, .channel=0},
        {.on=1, .sound=1, .random=4096, .x=3, .y=4, .channel=-1},
        {.sound=1, .random=4096, .x=3, .y=3, .channel=-1}
    };
    level.emitters = emitters;
    level.emitterCount = 3;
    setSoundEmitterEnabledByIndex(2, 1);
    enableSoundEmitter(&emitters[2]);
    updateLevelSoundEmitters();
    assert(draws == 3 && !plays && !sounds[1].flags);
    assert(emitters[0].next == 12 && emitters[1].next == 3 && emitters[2].next == 1);
    level.time = 1;
    updateLevelSoundEmitters();
    assert(plays == 1 && draws == 4 && emitters[2].next == 5);
    disableSoundEmitter(&emitters[2]);
    level.time = INT_MAX;
    enableSoundEmitter(&emitters[2]);
    assert(emitters[2].next == INT_MIN + 4);
    // Short box offsets pass; full squared distance wraps to 28929.
    audioListener.x = SHRT_MIN;
    emitters[2].x = SHRT_MAX;
    emitters[2].y = 400;
    sounds[1].range = 400;
    level.time = 0;
    updateLevelSoundEmitters();
    assert(plays == 2 && draws == 6);

    plays = 0;
    AnimSound keys[] = {{.key=0,.what=2}, {.key=1,.what=3,.flags=16,.sound={42}}, {.key=2,.what=2}};
    AnimSounds lists[] = {{0}, {.sounds=keys,.count=3}, {.sounds=keys,.count=3}};
    BodyKind kind = {.anims=lists,.animCount=3};
    AnimState state = {.tracks={[1]={.time=8192}}};
    Skeleton skeleton = {.anim=&state};
    Body body = {.skeleton=&skeleton,.kind=&kind,.x=7,.sound=-1};
    playBodyAnimationKeySounds(&body, 1, 4096);
    assert(plays == 1 && stops == 1);
    skeleton.flags = -1;
    playBodyAnimationKeySounds(&body, 1, 4096);
    assert(plays == 1 && stops == 2);
}
