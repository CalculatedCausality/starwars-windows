#include "platform.h"
#include "draw.h"

/* Follow the sequence used by the Windows build, including at wraparound.
   Actor scripts consume these values; a different libc breaks replay. */
static uint32_t seed=1;
int tpmRand(void){seed=seed*214013u+2531011u;return (seed>>16)&32767;}
void tpmSrand(unsigned value){seed=value;}

static WebProc dispatch;
static HWND capture;
static int visible,width=1280,height=720;
static HWND window=(HWND)1;
static DWORD lastError;
static MSG pending[128];
static unsigned head,tail;

HWND webWindow(WebProc handler){dispatch=handler;return window;}
DWORD GetTickCount(void){return (DWORD)emscripten_get_now();}
int QueryPerformanceCounter(LARGE_INTEGER *v){v->QuadPart=emscripten_get_now()*1000;return 1;}
int QueryPerformanceFrequency(LARGE_INTEGER *v){v->QuadPart=1000000;return 1;}
int GetClientRect(HWND w,RECT *r){*r=(RECT){0,0,width,height};return 1;}
int SetWindowPos(HWND w,HWND after,int x,int y,int a,int b,int flags){width=a;height=b;return 1;}
int IsWindowVisible(HWND w){return visible;}
int ShowWindow(HWND w,int mode){int old=visible;visible=!!mode;return old;}
EM_JS(int,SetWindowTextA,(HWND w,const char *name),{
    self.postMessage({type:'title',title:UTF8ToString(name)});
    return 1;
});
EM_JS(HWND,GetForegroundWindow,(void),{return self.active?1:0;});
HWND GetCapture(void){return capture;}
HWND SetCapture(HWND w){HWND old=capture;capture=w;return old;}
int ReleaseCapture(void){capture=NULL;return 1;}
EM_JS(int,GetAsyncKeyState,(int key),{
    return self.keys.has(key) || self.touchHeld.has(key) || self.touchTaps.has(key) ? 32768 : 0;
});
EM_JS(int,GetCursorPos,(POINT *p),{
    HEAP32[p>>2]=640+self.dx;HEAP32[(p>>2)+1]=360+self.dy;
    return 1;
});
EM_JS(int,SetCursorPos,(int x,int y),{self.dx=self.dy=0;return 1;});
EM_JS(void,SetCursor,(void *p),{
    if(self.aiming!==!p){
        self.aiming=!p;
        self.postMessage({type:'aim',on:!p});
    }
});
EM_JS(int,popInput,(MSG *msg),{
    const q=self.inputs.shift();
    if(!q)return 0;
    HEAP32.set(q,msg>>2);
    return 1;
});
int PeekMessageA(MSG *msg,HWND w,UINT first,UINT last,UINT remove){
    if(head==tail)return !first && popInput(msg);
    MSG next=pending[head%128];
    if(first && (next.message<first || next.message>last))return 0;
    *msg=next;
    if(remove)head++;
    return 1;
}
int SendMessageA(HWND w,UINT msg,WPARAM key,LPARAM data){return dispatch(w,msg,key,data);}
int DispatchMessageA(const MSG *m){return dispatch(window,m->message,m->wParam,m->lParam);}
int PostMessageA(HWND w,UINT msg,WPARAM key,LPARAM data){
    if(tail-head==128)return 0;
    pending[tail++%128]=(MSG){msg,key,data};
    return 1;
}
void PostQuitMessage(int code){PostMessageA(window,WM_QUIT,code,0);}
void webControls(void);
int SwapBuffers(HDC dc){
    webPresent();
    webControls();
    EM_ASM({
        if(!self.frames++)self.postMessage({type:'paint'});
    });
    return 1;
}
PROC wglGetProcAddress(const char *name){
    return !strcmp(name,"glBlendEquation")?(PROC)webBlendEquation:NULL;
}

/* Child levels run in fresh workers. A parent waiting for a short battle
   retains its Wasm memory, GPU resources and audio queue until it returns. */
enum { LOCK=1, AUDIO=2, READY=3, CHILD=4 };
static int locked;
static int token(HANDLE h){return (int)(uintptr_t)h;}
void webLaunch(const char *command,HANDLE ready,HANDLE *process){
    *process=(HANDLE)CHILD;
    EM_ASM({
        self.child=({ready:false,exit:null});
        self.postMessage({type:'launch',args:UTF8ToString($0).split(' ').filter(Boolean).slice(1)});
    },command);
}
HANDLE CreateEventW(void *attr,int manual,int state,const void *name){
    return attr?(HANDLE)READY:(HANDLE)AUDIO;
}
int GetHandleInformation(HANDLE h,DWORD *flags){*flags=HANDLE_FLAG_INHERIT;return token(h)==READY;}
int SetEvent(HANDLE h){
    if(token(h)!=READY)return 0;
    EM_ASM({self.postMessage({type:'restored'});});
    return 1;
}
int CloseHandle(HANDLE h){if(token(h)==LOCK)locked=0;return 1;}
int GetExitCodeProcess(HANDLE h,DWORD *code){
    if(token(h)!=CHILD)return 0;
    *code=EM_ASM_INT({return self.child.exit===null?259:self.child.exit;});
    return 1;
}
DWORD WaitForMultipleObjects(int n,HANDLE *handles,int all,DWORD ms){
    for(int i=0;i<n;i++){
        if(token(handles[i])==READY && EM_ASM_INT({return +self.child.ready;}))return i;
        if(token(handles[i])==CHILD && EM_ASM_INT({return +(self.child.exit!==null);}))return i;
    }
    return WAIT_TIMEOUT;
}
DWORD WaitForSingleObject(HANDLE h,DWORD ms){
    int result=webAudioWait(h,ms);
    if(result>=0)return result;
    DWORD start=GetTickCount();
    while(WaitForMultipleObjects(1,&h,0,0)==WAIT_TIMEOUT){
        if(GetTickCount()-start>=ms)return WAIT_TIMEOUT;
        emscripten_sleep(16);
    }
    return WAIT_OBJECT_0;
}
DWORD MsgWaitForMultipleObjects(int n,HANDLE *h,int all,DWORD ms,DWORD mask){
    if(n)return WaitForSingleObject(*h,ms);
    emscripten_sleep(ms);
    return WAIT_TIMEOUT;
}
EM_ASYNC_JS(int,MessageBoxA,(HWND w,const char *text,const char *title,int flags),{
    return await self.ask(UTF8ToString(text),UTF8ToString(title),flags);
});
int MessageBoxW(HWND w,const wchar_t *text,const wchar_t *title,int flags){
    char line[512],heading[128];
    snprintf(line,sizeof line,"%ls",text);snprintf(heading,sizeof heading,"%ls",title);
    return MessageBoxA(w,line,heading,flags);
}
int MultiByteToWideChar(int cp,int flags,const char *src,int len,WCHAR *dst,int cap){
    if(len<0)len=strlen(src)+1;
    if(len>cap)return 0;
    for(int i=0;i<len;i++)dst[i]=(unsigned char)src[i];
    return len;
}

/* Only MEMFS paths are visible from the worker. Source files are served
   read-only; the save pair is committed in one IndexedDB transaction. */
DWORD GetLastError(void){return lastError;}
DWORD GetFileAttributesA(const char *path){
    struct stat s;
    if(stat(path,&s)){lastError=ERROR_FILE_NOT_FOUND;return INVALID_FILE_ATTRIBUTES;}
    return S_ISDIR(s.st_mode)?FILE_ATTRIBUTE_DIRECTORY:FILE_ATTRIBUTE_NORMAL;
}
DWORD GetFullPathNameA(const char *path,DWORD size,char *out,void *end){
    return snprintf(out,size,"%s",path);
}
DWORD GetEnvironmentVariableW(const WCHAR *name,WCHAR *path,DWORD size){
    if(wcscmp(name,L"LOCALAPPDATA") || size<2)return 0;
    wcscpy(path,L".");return 1;
}
static int pathName(char *out,const WCHAR *path){
    int n=snprintf(out,MAX_PATH,"%ls",path);
    if(n<0 || n>=MAX_PATH)return 0;
    for(int i=0;i<n;i++)if(out[i]=='\\')out[i]='/';
    return 1;
}
int CreateDirectoryW(const WCHAR *path,void *attrs){
    char name[MAX_PATH];
    return pathName(name,path) && (!mkdir(name,0700) || errno==EEXIST);
}
FILE *_wfopen(const WCHAR *path,const WCHAR *mode){
    char name[MAX_PATH],how[MAX_PATH];
    return pathName(name,path) && pathName(how,mode)?fopen(name,how):NULL;
}
int MoveFileExW(const WCHAR *src,const WCHAR *dst,DWORD flags){
    char from[MAX_PATH],to[MAX_PATH];
    return pathName(from,src) && pathName(to,dst) && !rename(from,to);
}
HANDLE CreateFileW(const WCHAR *path,int access,int share,void *sa,int open,int attr,void *tmp){
    if(locked){lastError=ERROR_SHARING_VIOLATION;return INVALID_HANDLE_VALUE;}
    locked=1;return (HANDLE)LOCK;
}
int CopyFileA(const char *from,const char *to,int exclusive){
    return EM_ASM_INT({
        try{FS.writeFile(UTF8ToString($1),FS.readFile(UTF8ToString($0)));return 1;}
        catch(e){return 0;}
    },from,to);
}
EM_ASYNC_JS(int,webPersist,(void),{return await self.storeSlot(FS);});
EM_ASYNC_JS(int,checkFreight,(const unsigned char *bytes),{
    const digest=await crypto.subtle.digest('SHA-256',HEAPU8.slice(bytes,bytes+9576));
    const hex=Array.from(new Uint8Array(digest),c=>c.toString(16).padStart(2,'0')).join("");
    return +(hex==='88cfe4dab0a8c95a39a35c082b990aaad7ad960b9c3578a453a6acde97d58b74');
});
int webFreight(FILE *f){
    unsigned char data[9576];
    return ftell(f)==sizeof data && !fseek(f,0,SEEK_SET) &&
           fread(data,1,sizeof data,f)==sizeof data && checkFreight(data);
}
