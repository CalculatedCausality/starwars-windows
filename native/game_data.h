#ifndef NATIVE_GAME_DATA_H
#define NATIVE_GAME_DATA_H

// Choose once at startup. All readers use the same EU offsets, including
// the standalone editor and bonus games that run before loadTables().
#define EU_DISC_TABLES "disc/SLES_020.34"
#ifdef __EMSCRIPTEN__
enum { packedGame=1 };
#else
static int packedGame;
#endif
static inline const char *euTablePath(void){
    return packedGame?"refs/EU.DAT":EU_DISC_TABLES;
}
static inline FILE *openEUTables(void){
    return fopen(euTablePath(),"rb");
}

#endif
