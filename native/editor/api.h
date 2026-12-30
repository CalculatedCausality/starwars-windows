#ifndef NATIVE_EDITOR_API_H
#define NATIVE_EDITOR_API_H

/* The editor and game are linked into the same Windows application. A
   playtest gets its own process so the paused level stays in memory. */
int nativeEditor(HWND game,const char *base,int original,int test);
/* NULL on success; offline checks decode the same PCM without opening WinMM. */
#ifdef __EMSCRIPTEN__
#define ED_DISC_IMAGE "refs/FILE.001"
#else
#define ED_DISC_IMAGE "disc/Star Wars - Episode I - The Phantom Menace (Europe).bin"
#endif
const char *editorRecordingPlay(int speech,int offline);
int editorRecordingStop(void);
int editorRecordingDone(void);
DWORD editorPlayStart(const char *base,int original,HANDLE *process);
/* Keep the exact texture bytes verified against an edited model table. */
typedef struct {unsigned char *data;unsigned size;} EdTextures;
int editorPlayData(const char *base,int original,unsigned char **data,unsigned *size,
                   FILE **script,EdTextures *extra,char error[160]);
int editorModelsLoad(const unsigned char *lvl,unsigned bytes,const char *art,int built,
                     const EdTextures *extra,char error[160]);
void editorModelsFree(void);
int editorPlayerKind(int who);
int editorModelBounds(int kind,float low[3],float high[3]);
int editorModelOffset(int kind,int xyz[3]);
int editorModelDraw(int kind,int x,int y,int z,int facing);

#endif
