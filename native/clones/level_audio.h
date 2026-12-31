#pragma once

// Level and animation playback rules adapted from src/sound.c and src/body.c
// (Copyright 2026 esp-cpp, MIT; see ../LICENSE). Mixer bindings: ../audio.h.
enum { SOUND_TRACK_CHANNEL = 0x10, KEY_STOP_SOUND = 1, KEY_START_SOUND = 2 };

void playActorLevelSound(s32 sound, s16 *owner, s16 *at) {
    playLevelSoundWithMode(sound, owner, at, 1);
}

void requestLevelMusicOrSpeechTrack(s32 sound, s16 *owner) {
    if (sound <= 0 || sound >= audioLevel->soundCount) return;
    const SoundDef *def = &audioLevel->sounds[sound];
    // Speech-marked entries select fallback music, even with both bits set.
    if (def->flags & SND_SPEECH) {
        if (!levelTracksEnabled || fallbackTrackNumber == def->track) return;
        fallbackTrackNumber = def->track;
        fallbackTrackId = def->id;
        *owner = 1;
        setFallbackMusicTrack(def->id);
    } else if (def->flags & SND_MUSIC) {
        if (!levelTracksEnabled) {
            *owner = -1;
            return;
        }
        if (priorityTrackNumber == def->track) return;
        priorityTrackNumber = def->track;
        priorityTrackId = def->id;
        *owner = 1;
        setPriorityMusicTrack(def->id);
    }
}

s32 shouldActorTrackSoundChannel(s32 sound) {
    return sound > 0 && sound < audioLevel->soundCount &&
           (audioLevel->sounds[sound].flags & SOUND_TRACK_CHANNEL);
}

static void scheduleEmitter(Emitter *emitter, s32 delay) {
    emitter->next = (s32)((u32)audioLevel->time + delay);
    if (emitter->random) {
        // Wrap the product before the signed fixed-point shift.
        s32 jitter = (s32)((rand() & 0xfffu) * emitter->random);
        emitter->next = (s32)((u32)emitter->next + (jitter >> 12));
    }
}

void enableSoundEmitter(Emitter *emitter) {
    if (!emitter || emitter->on || !audioLevel) return;
    emitter->on = 1;
    scheduleEmitter(emitter, 0);
}

void disableSoundEmitter(Emitter *emitter) {
    if (emitter) emitter->on = 0;
}

void setSoundEmitterEnabledByIndex(s32 index, s32 on) {
    if (!audioLevel || !audioLevel->emitters || index < 0 || index >= audioLevel->emitterCount) return;
    Emitter *emitter = &audioLevel->emitters[index];
    if (on) enableSoundEmitter(emitter);
    else disableSoundEmitter(emitter);
}

void updateLevelSoundEmitters(void) {
    const SVec origin = {audioListener.x, audioListener.y, audioListener.z, 0};
    Emitter *emitter = audioLevel->emitters;
    for (s32 left = audioLevel->emitterCount; left > 0; --left, ++emitter) {
        if (!emitter->on || audioLevel->time < emitter->next) continue;
        // Busy and distant emitters still consume their scheduled random draw.
        scheduleEmitter(emitter, emitter->every);
        if (emitter->channel >= 0) continue;

        SoundDef *def = &audioLevel->sounds[emitter->sound];
        s32 range = def->range;
        // The box uses short offsets from tick start. The sphere uses the
        // current listener, full offsets and a wrapping 32-bit squared distance.
        if (ABS((s16)(origin.x - emitter->x)) > range ||
            ABS((s16)(origin.z - emitter->z)) > range ||
            ABS((s16)(origin.y - emitter->y)) > range) continue;
        u32 dx = emitter->x - audioListener.x;
        u32 dy = emitter->y - audioListener.y;
        u32 dz = emitter->z - audioListener.z;
        if (dx*dx + dy*dy + dz*dz >= (u32)range * range) continue;

        def->flags |= SND_FADES;
        playLevelSoundWithMode(emitter->sound, &emitter->channel, &emitter->x, 2);
    }
}

void playBodyAnimationKeySounds(Body *body, s32 trackIndex, s32 step) {
    const AnimTrack *track = &body->skeleton->anim->tracks[trackIndex];
    for (s32 i = 0; i < body->kind->animCount; ++i) {
        const AnimSounds *list = &body->kind->anims[i];
        if (list->anim != track->anim || list->count <= 0) continue;
        s32 start = (s32)((u32)track->time - step);
        for (s32 j = 0; j < list->count; ++j) {
            AnimSound *event = &list->sounds[j];
            s32 time = (s32)((u32)event->key << 12);
            if (time < start || time >= track->time) continue;
            if ((event->what & KEY_START_SOUND) && body->skeleton->flags >= 0) {
                s16 *owner = (event->flags & SOUND_TRACK_CHANNEL) ? &body->sound : NULL;
                playSoundFromDefinition(event->sound, owner, &body->x);
            }
            // A combined event stops the channel just assigned by playback.
            if ((event->what & KEY_STOP_SOUND) && body->sound >= 0)
                stopSoundChannel(body->sound);
        }
        return;
    }
}
