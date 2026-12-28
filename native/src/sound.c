#include "common.h"
#include "file.h"
#include "snd.h"
#include "game.h"

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", triggerMoversFromGroundFace);
#else
/* Up to four numbers, a byte each: a bit is set for them in a table of the level's. */
extern u32* D_8009A9A4;
void triggerMoversFromGroundFace(u32* what) {
    if (what != NULL) {
        u32* p = ADDR24(what[0]);
        if ((what[0] & 0xFFFFFF) != 0 && (p[0] & 0x40000)) {
            s32 list = p[2];
            s32 i;
            for (i = 0; i < 4; i++) {
                s32 n = list & 0xFF;
                list >>= 8;
                if (n == 0) {
                    break;
                }
                D_8009A9A4[n - 1] |= 0x4000;
            }
        }
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", triggerPackedMoverList);
#else
void triggerPackedMoverList(s32 list) {
    s32 i;
    for (i = 0; i < 4; i++) {
        s32 n = list & 0xFF;
        list >>= 8;
        if (n == 0) {
            break;
        }
        D_8009A9A4[n - 1] |= 0x4000;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", saveLevelBlockState);
#else
/* What has become of the level's blocks, in saved games (hand-written: packMoversAndGlows packs it, how far; unpackMoversAndGlows) */
u8* packMoversAndGlows(void* to);
void unpackMoversAndGlows(void* from);
struct Task;
s32 writeTaskSaveHeader(struct Task* task, s32 size, s32 version);
s32 writeTaskSaveData(void* data, s32 size);
s32 readTaskSaveData(void* to, s32 size);
#define BLOCKS_VERSION 0x100
s32 saveLevelBlockState(struct Task* task) {
    u32 packed[128];
    s16 size = packMoversAndGlows(packed) - (u8*)packed;
    writeTaskSaveHeader(task, size, BLOCKS_VERSION);
    writeTaskSaveData(&size, sizeof(size));
    writeTaskSaveData(packed, size);
    return 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", loadLevelBlockState);
#else
s32 loadLevelBlockState(s32 version) {
    u32 packed[128];
    s16 size;
    if (version != BLOCKS_VERSION) {
        return 1;
    }
    if (readTaskSaveData(&size, sizeof(size)) != sizeof(size)) {
        return 1;
    }
    if (readTaskSaveData(packed, size) != size) {
        return 1;
    }
    unpackMoversAndGlows(packed);
    return 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", findGroundFaceAtPoint);
#else
/* What a point stands on or is near: the level's faces near it, the nearest is kept. */
void beginFaceSearch(SVec* at, s32 radius, s32 how, SVec* to, s32 margin); /* the faces of a part of the level, */
void* findNextMatchingFace(s32 a, s32 b, s32 c);           /* one after the other */
void copyFoundFaceToHit(void* face, FaceHit* hit);
s32 getSignedFaceDistanceAtPoint(void* face, SVec* at);
void findGroundFaceAtPoint(SVec* at, FaceHit* hit) {
    void* face;
    hit->face = 0;
    hit->distance = FAR_AWAY;
    hit->size = FAR_AWAY;
    hit->nearest = FAR_AWAY;
    hit->below = FAR_AWAY;
    beginFaceSearch(at, 0, 0, NULL, 0);
    while ((face = findNextMatchingFace(9, 0, 0)) != NULL) {
        s32 d = getSignedFaceDistanceAtPoint(face, at);
        s32 size = ABS(d);
        if (d < 0 && size < ABS(hit->below)) {
            hit->below = d;
        }
        if (size < ABS(hit->nearest) && d < 0x100) {
            hit->nearest = d;
        }
        if ((hit->size > 64 && size < hit->size && d < 0x100) || (d < 64 && hit->distance < d)) {
            copyFoundFaceToHit(face, hit);
            hit->distance = d;
            hit->size = size;
        }
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", getSignedFaceDistanceAtPoint);
#else
s32 isPointInsideFaceXY(SVec* at, void* face); /* is the point over the face? */
s32 getFaceHeightAboveSearchPoint(void);                 /* and how far from it */
s32 getSignedFaceDistanceAtPoint(void* face, SVec* at) {
    if (isPointInsideFaceXY(at, face) == 0) {
        return FAR_AWAY;
    }
    return getFaceHeightAboveSearchPoint();
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", traceSegmentAgainstAllFaces);
#else
s32 findSphereSweepHitFace(SVec* a, SVec* b, s32 c, s32 d, s32 e, s32 f, s32 g);
/* is there a face between the two (0: no), FAR_AWAY if they are too far apart */
static s32 are_near(SVec* a, SVec* b) {
    s16 dx = a->x - b->x;
    s16 dy = a->y - b->y;
    s16 dz = a->z - b->z;
    return ABS(dx) < 0x4000 && ABS(dy) < 0x4000 && ABS(dz) < 0x4000;
}
s32 traceSegmentAgainstAllFaces(SVec* a, SVec* b) {
    if (!are_near(a, b)) {
        return FAR_AWAY;
    }
    return findSphereSweepHitFace(a, b, 0, 1, 0, 3, 0);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", traceSegmentAgainstActorBlockingFaces);
#else
s32 traceSegmentAgainstActorBlockingFaces(SVec* a, SVec* b) {
    if (!are_near(a, b)) {
        return FAR_AWAY;
    }
    return findSphereSweepHitFace(a, b, 0, 1, 18, 3, 0);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", scaleAndClampEffectVolume);
#else
#define VOICE_VOLUME_MOST 14417
s32 scaleAndClampEffectVolume(s32 volume) {
    u32 v = (u32)(volume * D_80077B3C) >> 2;
    return v > VOICE_VOLUME_MOST ? VOICE_VOLUME_MOST : v;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", resolveLevelSoundId);
#else
/* the sound's number in the bank (0x8000: by the level's list) */
s32 resolveLevelSoundId(s32 id) {
    if (id & 0x8000) {
        return D_8009A9A0->soundIds[id & 0x7FFF];
    }
    return id;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", handleSoundSystemEvent);
#else
s32 initSoundSystem(void);
s32 shutDownSoundSystem(void);
s32 initLevelAudio(void);
s32 disableLevelSounds(void);
s32 updateSoundEffects(void);
void updateSpuEffectVoices(void);
void pulseMenuHighlightColor(void);
/* the sound's part of what the main loop tells everybody */
s32 handleSoundSystemEvent(s32 what) {
    s32 r = 2;
    switch (what) {
    case 1:
        r = initSoundSystem();
        break;
    case 2:
        r = shutDownSoundSystem();
        break;
    case 5:
        r = initLevelAudio();
        break;
    case 6:
        r = disableLevelSounds();
        break;
    case 8:
    case 9:
        r = 0;
        break;
    case 13:
        r = 0;
        if (D_8007A0F4 == 1) {
            r = updateSoundEffects();
        }
        updateSpuEffectVoices();
        pulseMenuHighlightColor();
        break;
    }
    return r;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", initSoundSystem);
#else
extern s32 D_8007A0E4;
void resetSoundChannels(void);
s32 initSoundSystem(void) {
    if (D_8007A0F4 == 1) {
        return 1;
    }
    D_8007A0E4 = -1;
    resetSoundChannels();
    D_8007A0F4 = 1;
    return 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", shutDownSoundSystem);
#else
void stopAllSoundEffects(void);
s32 shutDownSoundSystem(void) {
    if (D_8007A0F4 != 0) {
        stopAllSoundEffects();
        D_8007A0F4 = 0;
    }
    return 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", initLevelAudio);
#else
extern s32 D_8007A0EC; /* a level's sounds are to be heard */
s32 enableLevelSounds(void);
void setSoundListenerSource(s16* at);
void requestMasterMute(s32 a);
s32 initLevelAudio(void) {
    if (D_8007A0F4 != 0) {
        resetSoundChannels();
        if (enableLevelSounds() == 0) {
            setSoundListenerSource(D_8007A08C->at);
            requestMasterMute(0);
            return 0;
        }
    }
    return 1;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", disableLevelSounds);
#else
s32 disableLevelSounds(void) {
    if (D_8007A0F4 != 0) {
        stopAllSoundEffects();
        D_8007A0EC = 0;
        return 0;
    }
    return 1;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", updateSoundEffects);
#else
extern s32 D_8007A0EC;
void updateSoundListenerPosition(void);
void updateLevelSoundEmitters(void);
void updateSoundChannel(s32 voice);
/* the sounds, each frame (the first six voices are the music's) */
s32 updateSoundEffects(void) {
    s32 i;
    if (D_8007A0EC == 1) {
        updateSoundListenerPosition();
        updateLevelSoundEmitters();
    }
    for (i = 6; i < 24; i++) {
        updateSoundChannel(i);
    }
    return 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", enableLevelSounds);
#else
s32 enableLevelSounds(void) {
    if (D_8007A0F4 != 0) {
        stopAllSoundEffects();
        D_8007A0EC = 1;
        return 0;
    }
    return 1;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", setSoundListenerSource);
#else
/* sounds are heard from there */
void setSoundListenerSource(s16* at) {
    D_800B7024.source = at;
    D_800B7024.unkC = D_8007A08C->unk1C;
    if (at != NULL) {
        D_800B7024.x = at[0];
        D_800B7024.y = at[1];
        D_800B7024.z = at[2];
    } else {
        D_800B7024.x = 0;
        D_800B7024.y = 0;
        D_800B7024.z = 0;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", resetSoundChannels);
#else
void stopSpuEffectVoices(void);
#define VOICES 24
#define FIRST_VOICE 6 /* (those before it are the music's) */
void resetSoundChannels(void) {
    s32 i;
    stopSpuEffectVoices();
    for (i = FIRST_VOICE; i < VOICES; i++) {
        SndChannel* ch = &D_800B70C0[i];
        stopSoundChannel(i);
        ch->unk0 = 0;
        ch->id = 0;
        ch->flags = SND_FREE;
        ch->voice = i;
        ch->volume = 0;
        ch->unk14 = 0;
        ch->range = 0;
        ch->distance = 0;
        ch->x = 0;
        ch->y = 0;
        ch->z = 0;
        ch->unk28 = 0;
        ch->owner = NULL;
        ch->source = NULL;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", playLevelSoundWithMode);
#else
void requestLevelMusicOrSpeechTrack(s32 sound, s16* owner);
s32 startSoundOnFreeChannel(SoundDef* def, s16* at);
/* one of the level's sounds; the owner gets its channel */
void playLevelSoundWithMode(s32 sound, s16* owner, s16* at, s32 what) {
    if (sound > 0 && sound < D_8009A9A0->soundCount) {
        SoundDef* def = &D_8009A9A0->sounds[sound];
        if (def->flags & (SND_SPEECH | SND_MUSIC)) {
            requestLevelMusicOrSpeechTrack(sound, owner);
        } else {
            s32 voice = startSoundOnFreeChannel(def, at);
            if (voice >= FIRST_VOICE) {
                if (what == 16) {
                    D_800B70C0[voice].flags |= 0x100000;
                }
                D_800B70C0[voice].owner = owner;
                if (owner != NULL) {
                    *owner = voice;
                }
            }
        }
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", playMoverKeyframeSound);
#else
void playMoverKeyframeSound(s32 sound, s16* owner, s16* at) {
    if (D_8009A9A0->sounds[sound].flags & 1) {
        at = NULL;
    }
    playLevelSoundWithMode(sound, owner, at, 16);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", playActorLevelSound);
#else
void playActorLevelSound(s32 sound, s16* owner, s16* at) {
    playLevelSoundWithMode(sound, owner, at, 1);
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", requestLevelMusicOrSpeechTrack);
#else
extern s32 D_8007A0D4, D_8007A0D8; /* the last piece of music: its track, its number */
extern s32 D_8007A0DC, D_8007A0E0; /* and of speech */
extern u8 D_80077B35;              /* music and speech on (options) */
void setFallbackMusicTrack(s32 id);
void setPriorityMusicTrack(s32 id);
void requestLevelMusicOrSpeechTrack(s32 sound, s16* owner) {
    if (sound > 0 && sound < D_8009A9A0->soundCount) {
        SoundDef* def = &D_8009A9A0->sounds[sound];
        if (def->flags & SND_SPEECH) {
            if (D_8007A0DC != def->track && D_80077B35 != 0) {
                D_8007A0DC = def->track;
                D_8007A0E0 = def->id;
                *owner = 1;
                setFallbackMusicTrack(def->id);
            }
        } else if (def->flags & SND_MUSIC) {
            if (D_80077B35 == 0) {
                *owner = -1;
            } else if (D_8007A0D4 != def->track) {
                D_8007A0D4 = def->track;
                D_8007A0D8 = def->id;
                *owner = 1;
                setPriorityMusicTrack(def->id);
            }
        }
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", startSoundOnFreeChannel);
#else
s32 configureSoundChannelFromDefinition(s32 voice, SoundDef* def);
s32 scaleAndClampEffectVolume(s32 volume);
s32 resolveLevelSoundId(s32 id);
s32 playSpuBankSound(s32 id, s32 volume, s32 c, s32 d, s32 voice);
/* a sound begins, on a channel that is free: which one; -1: none, or it is too far away */
s32 startSoundOnFreeChannel(SoundDef* def, s16* at) {
    s32 fixed = 0;
    s32 found = -1;
    s32 id = def->id;
    s32 i;
    if (D_8007A0F4 == 0) {
        return -1;
    }
    if (at != NULL) {
        s32 dx = at[0] - D_800B7024.x;
        s32 dy = at[1] - D_800B7024.y;
        s32 dz = at[2] - D_800B7024.z;
        if (def->range * def->range < dx * dx + dy * dy + dz * dz) {
            return -1;
        }
    }
    if (id == -1) {
        return -1;
    }
    id = resolveLevelSoundId(id);
    if (def->flags & SND_ONCE) {
        for (i = FIRST_VOICE; i < VOICES; i++) {
            if (D_800B70C0[i].id == id) {
                return -1;
            }
        }
    }
    if ((def->flags & (SND_FADES | SND_FIXED)) == SND_FIXED) {
        fixed = 1;
    }
    for (i = FIRST_VOICE; i < VOICES; i++) {
        SndChannel* ch = &D_800B70C0[i];
        if (getSoundChannelPlaybackState(i) == 2 && ch->id != -1) {
            releaseSoundChannel(ch);
        }
        if (ch->flags & SND_FREE) {
            s32 volume;
            ch->id = id;
            ch->source = at;
            at = OR_RAM(at);
            ch->x = at[0];
            ch->y = at[1];
            ch->z = at[2];
            if (configureSoundChannelFromDefinition(i, def) == 0) {
                return -1;
            }
            volume = 0;
            if (!(ch->flags & SND_FADES)) {
                volume = scaleAndClampEffectVolume(ch->volume);
            }
            i = playSpuBankSound(def->id, volume, 0, 0, i);
            if (i == VOICES) {
                return -1;
            }
            updateSoundPositionAndRange(i, 1);
            found = i;
            break;
        }
    }
    if (fixed == 1) {
        D_800B70C0[found].flags |= SND_FIXED;
    }
    return found;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", stopSoundChannel);
#else
void keyOffSpuVoice(s32 voice);
/* silence */
void stopSoundChannel(s32 voice) {
    if ((u32)voice < VOICES) {
        SndChannel* ch = &D_800B70C0[voice];
        keyOffSpuVoice(voice);
        if (ch->id != 0) {
            releaseSoundChannel(ch);
        }
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", releaseSoundChannel);
#else
/* the channel is free */
void releaseSoundChannel(SndChannel* ch) {
    if (ch->owner != NULL) {
        *ch->owner = -1;
        ch->owner = NULL;
    }
    ch->id = -1;
    ch->source = NULL;
    ch->flags = 0x80000;
    ch->distance = 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", stopAllSoundEffects);
#else
void stopAllSoundEffects(void) {
    s32 i;
    stopSpuEffectVoices();
    for (i = FIRST_VOICE; i < VOICES; i++) {
        stopSoundChannel(i);
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", setCustomSoundParameter);
#else
/* for the next sound that is made up (SND_OWN_VOLUME): 0 how loud, 3 how far it is heard */
extern s32 D_8007A0C0, D_8007A0C4, D_8007A0C8, D_8007A0CC;
void setCustomSoundParameter(s32 what, s32 value) {
    switch (what) {
    case 0:
        D_8007A0C0 = value;
        break;
    case 1:
        D_8007A0C4 = value;
        break;
    case 2:
        D_8007A0C8 = value;
        break;
    case 3:
        D_8007A0CC = value;
        break;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", playCustomSoundEffect);
#else
extern SoundDef D_8007A0B0; /* a made up sound's first values */
s32 playCustomSoundEffect(s32 unused, s32 id, s16* owner, s16* at, s32 flags) {
    if (!(flags & SND_SPEECH) && !(flags & SND_MUSIC)) {
        SoundDef def;
        s32 voice;
        if (D_8007A0F4 == 0) {
            return -1;
        }
        def = D_8007A0B0;
        def.flags = flags;
        if (flags & SND_OWN_VOLUME) {
            def.volume = D_8007A0C0;
            def.range = D_8007A0CC;
        }
        def.id = id & 0xFFFF;
        voice = startSoundOnFreeChannel(&def, at);
        if (owner != NULL) {
            *owner = voice;
        }
        if (voice >= 0) {
            D_800B70C0[voice].owner = owner;
            return voice;
        }
    }
    return -1;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", playSoundFromDefinition);
#else
void playSoundFromDefinition(void* sound, s16* owner, s16* at) {
    if (D_8007A0F4 != 0) {
        s32 voice = startSoundOnFreeChannel(sound, at);
        if (owner != NULL) {
            *owner = voice;
        }
        if (voice >= 0) {
            D_800B70C0[voice].owner = owner;
        }
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", updateSoundListenerPosition);
#else
void updateSoundListenerPosition(void) {
    D_800B7024.x = D_800B7024.source[0];
    D_800B7024.y = D_800B7024.source[1];
    D_800B7024.z = D_800B7024.source[2];
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", updateSoundChannel);
#else
void updateSoundChannel(s32 voice) {
    switch (getSoundChannelPlaybackState(voice)) {
    case 4:
        updateSoundPositionAndRange(voice, 0);
        break;
    case 2:
        if (D_800B70C0[voice].id != -1) {
            releaseSoundChannel(&D_800B70C0[voice]);
        }
        break;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", updateSoundPositionAndRange);
#else
/* where the sound is now, and how loud; 1: too far away, it is stopped */
s32 updateSoundPositionAndRange(s32 voice, s32 moved) {
    s32 dx, dy;
    u32 range;
    if (D_800B70C0[voice].source != NULL) {
        if (!(D_800B70C0[voice].flags & SND_FIXED) || moved) {
            D_800B70C0[voice].x = D_800B70C0[voice].source[0];
            D_800B70C0[voice].y = D_800B70C0[voice].source[1];
            D_800B70C0[voice].z = D_800B70C0[voice].source[2];
        }
        dx = D_800B70C0[voice].x - D_800B7024.x;
        dy = D_800B70C0[voice].y - D_800B7024.y;
        range = D_800B70C0[voice].range;
        D_800B70C0[voice].distance = SquareRoot0(dx * dx + dy * dy);
        if (range < D_800B70C0[voice].distance) {
            stopSoundChannel(voice);
            return 1;
        }
    }
    applySoundDistanceAttenuation(voice, &D_800B70C0[voice].x, &D_800B7024.x);
    return 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", applySoundDistanceAttenuation);
#else
void markSoundChannelFinished(s32 voice);
/* how loud a sound is by its distance; one whose voice is done gets marked for releaseSoundChannel */
void applySoundDistanceAttenuation(s32 voice, s16* at, s16* listener) {
    if (D_800B70C0[voice].flags & 2) {
        SpuVolume volume;
        u32 loud = D_800B70C0[voice].range - D_800B70C0[voice].distance;
        if (loud > D_800B70C0[voice].range) {
            loud = 0;
        } else {
            loud = (loud << 14) / D_800B70C0[voice].range;
        }
        loud = loud * D_80077B3C >> 8;
        if (loud > 14417) {
            loud = 14417;
        }
        volume.left = loud;
        volume.right = loud;
        setSpuEffectVoiceVolume(voice, &volume);
    }
    switch (getSoundChannelPlaybackState(voice)) {
    case 4:
    case 8:
        break;
    default:
        markSoundChannelFinished(voice);
        break;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", getSoundChannelPlaybackState);
#else
/* what a channel is at: 2 its voice is done, 4 it plays, 8 it plays on and on */
s32 getSoundChannelPlaybackState(s32 voice) {
    if (!isSpuVoiceInUse(voice)) {
        return 2;
    }
    return (D_800B70C0[voice].flags & SND_LOOPS) ? 8 : 4;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", configureSoundChannelFromDefinition);
#else
/* the channel gets the sound's values */
s32 configureSoundChannelFromDefinition(s32 voice, SoundDef* def) {
    SndChannel* ch = &D_800B70C0[voice];
    ch->unk0 = voice;
    ch->flags = def->flags & ~4 & ~SND_FREE;
    ch->id = def->id;
    ch->volume = def->volume;
    ch->range = def->range;
    ch->distance = 0;
    return 1;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", markSoundChannelFinished);
#else
void markSoundChannelFinished(s32 voice) {
    SndChannel* ch = &D_800B70C0[voice];
    ch->unk0 = voice;
    ch->flags |= 0x20000;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", updateLevelSoundEmitters);
#else
void playLevelSoundWithMode(s32 sound, s16* owner, s16* at, s32 what);
/* the level's own sounds: each now and then, if its place is not too far away */
void updateLevelSoundEmitters(void) {
    SVec here;
    Emitter* e = D_8009A9A0->emitters;
    s32 count = D_8009A9A0->emitterCount;
    s32 i;
    here.x = D_800B7024.x;
    here.y = D_800B7024.y;
    here.z = D_800B7024.z;
    for (i = 0; i < count; i++, e++) {
        s32 now, dx, dy, dz;
        SoundDef* s;
        if (!e->on) {
            continue;
        }
        now = D_8009A9A0->time;
        if (now < e->next) {
            continue;
        }
        e->next = now + e->every;
        if (e->random != 0) {
            e->next += ((rand() & 0xFFF) * e->random) >> 12;
        }
        s = &D_8009A9A0->sounds[e->sound];
        if (e->channel >= 0) {
            continue;
        }
        dx = (s16)(here.x - e->x);
        dy = (s16)(here.y - e->y);
        dz = (s16)(here.z - e->z);
        if (s->range < (dx < 0 ? -dx : dx) || s->range < (dz < 0 ? -dz : dz) || s->range < (dy < 0 ? -dy : dy)) {
            continue;
        }
        dx = e->x - D_800B7024.x;
        dy = e->y - D_800B7024.y;
        dz = e->z - D_800B7024.z;
        if ((u32)(dx * dx + dy * dy + dz * dz) < (u32)(s->range * s->range)) {
            s->flags |= 2;
            playLevelSoundWithMode(e->sound, &e->channel, &e->x, 2);
        }
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", playNonPositionalSound);
#else
void playNonPositionalSound(s32 id, s32 flags) {
    if (D_8007A0F4 != 0) {
        playCustomSoundEffect(-1, resolveLevelSoundId(id) & 0xFFFF, NULL, NULL, flags);
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", playNonPositionalSoundAtVolume);
#else
/* one of the level's sounds, or of the bank, that loud, from nowhere */
s32 playNonPositionalSoundAtVolume(s32 id, s32 volume, s32 flags) {
    s32 voice;
    if (D_8007A0F4 == 0) {
        return -1;
    }
    setCustomSoundParameter(0, volume);
    voice = playCustomSoundEffect(-1, id & 0xFFFF, NULL, NULL, flags | SND_OWN_VOLUME);
    setCustomSoundParameter(0, 204);
    return voice;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", enableSoundEmitter);
#else
/* a place's sound is on, or off again */
void enableSoundEmitter(Emitter* e) {
    if (e != NULL && !e->on && D_8009A9A0 != NULL) {
        e->on = 1;
        e->next = D_8009A9A0->time;
        if (e->random != 0) {
            e->next += ((rand() & 0xFFF) * e->random) >> 12;
        }
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", disableSoundEmitter);
#else
void disableSoundEmitter(Emitter* e) {
    if (e != NULL) {
        e->on = 0;
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", setSoundEmitterEnabledByIndex);
#else
void enableSoundEmitter(Emitter* e);
void disableSoundEmitter(Emitter* e);
void setSoundEmitterEnabledByIndex(s32 n, s32 on) {
    if (D_8009A9A0 != NULL && D_8009A9A0->emitters != NULL && n >= 0 && n < D_8009A9A0->emitterCount) {
        if (on) {
            enableSoundEmitter(&D_8009A9A0->emitters[n]);
        } else {
            disableSoundEmitter(&D_8009A9A0->emitters[n]);
        }
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", shouldActorTrackSoundChannel);
#else
s32 shouldActorTrackSoundChannel(s32 sound) {
    if (sound > 0 && sound < D_8009A9A0->soundCount) {
        return (D_8009A9A0->sounds[sound].flags & 16) != 0;
    }
    return 0;
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", saveAndMuteEffectVolumes);
#else
extern SpuVolume D_800B705C[VOICES - FIRST_VOICE];
/* silent for a while (a menu), and as loud as before */
void saveAndMuteEffectVolumes(void) {
    SpuVolume none;
    u32 i;
    none.left = 0;
    none.right = 0;
    for (i = FIRST_VOICE; i < VOICES; i++) {
        getSpuVoiceVolume(i, &D_800B705C[i - FIRST_VOICE]);
        setSpuEffectVoiceVolume(i, &none);
    }
}
#endif

#ifndef NON_MATCHING
INCLUDE_ASM("asm/us/nonmatchings/sound", restoreEffectVolumes);
#else
void restoreEffectVolumes(void) {
    u32 i;
    for (i = FIRST_VOICE; i < VOICES; i++) {
        setSpuEffectVoiceVolume(i, &D_800B705C[i - FIRST_VOICE]);
    }
}
#endif
