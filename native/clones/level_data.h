#pragma once
#include <stddef.h>
#include "actor.h"

// Both targets load a writable LVL once. Discard the buffer on failure:
// resolved pointers replace file offsets in place, including in nested tables.
_Static_assert(sizeof(void *) == 4, "LVL records contain four-byte pointers");
typedef struct {
    u8 *data;
    u32 bytes;
} LevelImage;

static void *levelRegion(LevelImage image, const void *offset, u32 size) {
    u32 start = (u32)offset;
    if (start > image.bytes || size > image.bytes - start) return NULL;
    return image.data + start;
}

// Tables and records accessed during relocation contain aligned words.
// The payloads they point at may use byte or half-word offsets instead.
static void *levelRecord(LevelImage image, const void *offset, u32 size) {
    if (size && ((u32)offset < sizeof(Level) || (u32)offset % 4)) return NULL;
    return levelRegion(image, offset, size);
}

// Donor model banks use this path without changing the active level.
static int resolveLevelModels(LevelImage image) {
    Level *level = (Level *)image.data;
    if (image.bytes < sizeof *level || (u32)level->kindCount > 65535) return 0;
    level->modelPoints = levelRegion(image, level->modelPoints, 0);
    level->modelFaces = levelRegion(image, level->modelFaces, 0);
    level->kinds = levelRecord(image, level->kinds, level->kindCount * sizeof *level->kinds);
    if (!level->modelPoints || !level->modelFaces || !level->kinds) return 0;

    for (int i = 0; i < level->kindCount; ++i) {
        // Keep the loader's 116-byte minimum even though BodyKind uses 112.
        BodyKind *kind = levelRecord(image, level->kinds[i], 116);
        if (!kind || kind->animCount < 0) return 0;
        level->kinds[i] = kind;
        kind->model.bones = levelRegion(image, kind->model.bones, 0);
        kind->model.parts = levelRegion(image, kind->model.parts, 0);
        kind->anims = levelRecord(image, kind->anims, kind->animCount * sizeof *kind->anims);
        if (!kind->model.bones || !kind->model.parts || !kind->anims) return 0;
        for (int j = 0; j < kind->animCount; ++j) {
            AnimSounds *clip = &kind->anims[j];
            clip->sounds = levelRegion(image, clip->sounds, 0);
            clip->anim = levelRegion(image, clip->anim, 0);
            if (!clip->sounds || !clip->anim) return 0;
        }
    }
    return 1;
}

// World offsets use the end of this header as their origin.
typedef struct {
    u8 bounds[4], firstRow, reserved[3];
    u32 textures, materials, rows, lights, movers;
} LevelWorldHeader;
SIZE(LevelWorldHeader, 0x1C);

typedef struct {
    u8 *cells, *textures, *materials, *rows, *lights, *movers;
    int firstRow;
} WorldSections;

static int resolveLevelWorld(LevelImage image, Level *level, WorldSections *out) {
    LevelWorldHeader *header = levelRecord(image, level->world, sizeof *header);
    if (!header) return 0;
    u8 *cells = (u8 *)(header + 1);
    if (!header->textures || header->textures >= header->materials ||
        header->materials >= header->rows || header->rows >= header->lights ||
        header->lights - header->rows < 256 * sizeof(u16) ||
        header->lights >= header->movers || header->movers > image.bytes - (cells - image.data))
        return 0;
    level->world = header;
    *out = (WorldSections){
        .cells = cells, .firstRow = header->firstRow,
        .textures = cells + header->textures, .materials = cells + header->materials,
        .rows = cells + header->rows, .lights = cells + header->lights,
        .movers = cells + header->movers
    };
    return 1;
}

static int resolveLevel(LevelImage image, WorldSections *world) {
    Level *level = (Level *)image.data;
    if (!resolveLevelModels(image) || (u32)level->spawnCount > 65535 ||
        (u32)level->scriptCount > 65535 || (u32)level->triggerCount > 65535) return 0;
    level->spawns = levelRecord(image, level->spawns, level->spawnCount * sizeof *level->spawns);
    level->scripts = levelRecord(image, level->scripts, level->scriptCount * sizeof *level->scripts);
    if (!level->spawns || !level->scripts) return 0;
    for (int i = 0; i < level->spawnCount; ++i) {
        level->spawns[i] = levelRecord(image, level->spawns[i], offsetof(Spawn, way));
        if (!level->spawns[i]) return 0;
    }
    for (int i = 0; i < level->scriptCount; ++i) {
        Script *script = levelRecord(image, level->scripts[i], offsetof(Script, steps));
        if (!script) return 0;
        level->scripts[i] = script;
        script->data = levelRegion(image, script->data, 0);
        if (!script->data) return 0;
        // Only the optional label table treats offset zero as a null pointer.
        if (script->labels) {
            script->labels = levelRegion(image, script->labels, 0);
            if (!script->labels) return 0;
        }
    }
    level->dialogueIndex = levelRegion(image, level->dialogueIndex, 0);
    level->dialogueText = levelRegion(image, level->dialogueText, 0);
    level->soundIds = levelRegion(image, level->soundIds, 0);
    level->emitters = levelRegion(image, level->emitters, 0);
    level->sounds = levelRegion(image, level->sounds, 0);
    level->triggers = levelRegion(image, level->triggers, level->triggerCount * sizeof(Trigger));
    return level->dialogueIndex && level->dialogueText && level->soundIds &&
           level->emitters && level->sounds && level->triggers &&
           resolveLevelWorld(image, level, world);
}
