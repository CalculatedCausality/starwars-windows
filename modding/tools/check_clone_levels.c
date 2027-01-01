// The game and this test both require four-byte pointers (Wasm or i686).
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "clones/level_data.h"
#include "world_data.h"

static void checkLevel(const char *archive, const char *key, const char *reference) {
    size_t size;
    u8 *raw = worldRead(archive, key, 16u << 20, &size);
    assert(raw && size >= sizeof(Level));
    u8 *data = malloc(size);
    assert(data);
    if (strcmp(reference, "-")) {
        FILE *file = fopen(reference, "rb");
        assert(file && fread(data, 1, size, file) == size);
        assert(fgetc(file) == EOF && !ferror(file));
        fclose(file);
        assert(!memcmp(raw, data, size));
    }
    LevelImage image = {data, size};
    Level *level = (Level *)data;
    const Level *disk = (const Level *)raw;
    WorldSections world;
    memcpy(data, raw, size);
    assert(resolveLevel(image, &world));
    // Compare to the original file, including zero offsets and optional labels.
    #define CHECK_OFFSET(field) assert((u8 *)level->field == data + (u32)disk->field)
    CHECK_OFFSET(modelPoints);
    CHECK_OFFSET(modelFaces);
    CHECK_OFFSET(kinds);
    CHECK_OFFSET(scripts);
    CHECK_OFFSET(spawns);
    CHECK_OFFSET(dialogueIndex);
    CHECK_OFFSET(dialogueText);
    CHECK_OFFSET(soundIds);
    CHECK_OFFSET(sounds);
    CHECK_OFFSET(emitters);
    CHECK_OFFSET(triggers);
    CHECK_OFFSET(world);
    #undef CHECK_OFFSET
    const u32 *header = (const u32 *)(raw + (u32)disk->world);
    assert(world.cells == data + (u32)disk->world + 28 && world.firstRow == (header[1] & 255));
    assert(world.textures == world.cells + header[2] && world.materials == world.cells + header[3]);
    assert(world.rows == world.cells + header[4] && world.lights == world.cells + header[5]);
    assert(world.movers == world.cells + header[6]);
    const u32 *spawns = (const u32 *)(raw + (u32)disk->spawns);
    for (int i = 0; i < disk->spawnCount; ++i)
        assert((u8 *)level->spawns[i] == data + spawns[i]);
    const u32 *scripts = (const u32 *)(raw + (u32)disk->scripts);
    for (int i = 0; i < disk->scriptCount; ++i) {
        const Script *script = level->scripts[i], *original = (const Script *)(raw + scripts[i]);
        assert((u8 *)script == data + scripts[i]);
        assert((u8 *)script->data == data + (u32)original->data);
        assert((u8 *)script->labels == (original->labels ? data + (u32)original->labels : NULL));
    }
    const u32 *kinds = (const u32 *)(raw + (u32)disk->kinds);
    for (int i = 0; i < disk->kindCount; ++i) {
        const BodyKind *kind = level->kinds[i], *original = (const BodyKind *)(raw + kinds[i]);
        assert((u8 *)kind == data + kinds[i]);
        assert((u8 *)kind->model.parts == data + (u32)original->model.parts);
        assert((u8 *)kind->model.bones == data + (u32)original->model.bones);
        assert((u8 *)kind->anims == data + (u32)original->anims);
        const AnimSounds *clips = (const AnimSounds *)(raw + (u32)original->anims);
        for (int j = 0; j < original->animCount; ++j) {
            assert((u8 *)kind->anims[j].sounds == data + (u32)clips[j].sounds);
            assert((u8 *)kind->anims[j].anim == data + (u32)clips[j].anim);
        }
    }
    // Loading a donor bank must leave scripts, spawns and world offsets alone.
    memcpy(data, raw, size);
    assert(resolveLevelModels(image));
    assert(level->world == disk->world && level->scripts == disk->scripts && level->spawns == disk->spawns);
    memcpy(data, raw, size);
    level->scriptCount = -1;
    assert(!resolveLevel(image, &world));
    memcpy(data, raw, size);
    ((BodyKind *)(data + kinds[0]))->anims = (AnimSounds *)(size + 1);
    assert(!resolveLevelModels(image));
    memcpy(data, raw, size);
    ((LevelWorldHeader *)(data + (u32)disk->world))->lights = header[4] + 511;
    assert(!resolveLevel(image, &world));
    free(data);
    free(raw);
}

int main(int argc, char **argv) {
    assert(argc == 2 + 2 * 17);
    for (int i = 2; i < argc; i += 2) checkLevel(argv[1], argv[i], argv[i+1]);
    printf("%d levels: models, scripts, spawns, dialogue, audio, triggers and world offsets passed\n", (argc-2)/2);
}
