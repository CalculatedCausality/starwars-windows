#ifndef TPM_BROWSER_PLATFORM_H
#define TPM_BROWSER_PLATFORM_H
/* Common vocabulary used by the existing event handlers. Each level has
   its own worker and one fixed-size canvas. No OS window or process. */
#include <emscripten.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include <wchar.h>
#include <string.h>
#include <strings.h>
#include <limits.h>
#include <unistd.h>
#include <errno.h>
#include <sys/stat.h>

typedef uint32_t UINT,DWORD,DWORD_PTR,UINT_PTR,WPARAM;
typedef int BOOL,LRESULT,LPARAM;
typedef uint16_t WORD;
typedef uint8_t BYTE;
typedef wchar_t WCHAR;
typedef void *HWND, *HANDLE, *HDC, *HGLRC;
typedef void (*PROC)(void);
typedef struct {int x,y;} POINT;
typedef struct {int left,top,right,bottom;} RECT;
typedef struct {POINT ptMinTrackSize;} MINMAXINFO;
typedef struct {int64_t QuadPart;} LARGE_INTEGER;
typedef struct {UINT message;WPARAM wParam;LPARAM lParam;} MSG;
typedef LRESULT (*WebProc)(HWND,UINT,WPARAM,LPARAM);
typedef struct {int size;void *descriptor;int inherit;} SECURITY_ATTRIBUTES;

#define WINAPI
#ifndef APIENTRY
#define APIENTRY
#endif
#define CALLBACK
#define FALSE 0
#define TRUE 1
#define LOWORD(a) ((uint16_t)(a))
#define HIWORD(a) ((uint16_t)((uint32_t)(a)>>16))
#define MAKELPARAM(a,b) ((LPARAM)(LOWORD(a)|((uint32_t)LOWORD(b)<<16)))
#define MAKEWPARAM MAKELPARAM
#define min(a,b) ((a)<(b)?(a):(b))
#define max(a,b) ((a)>(b)?(a):(b))
#define _stricmp strcasecmp
#define _strnicmp strncasecmp
#define _fsopen(p,m,lock) fopen(p,m)
#define _wfsopen(p,m,lock) _wfopen(p,m)
#define _dup dup
#define _dup2 dup2
#define _fdopen fdopen
#define _fileno fileno
#define _setmode(fd,x) 0
#define lstrlenW wcslen
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define INVALID_FILE_ATTRIBUTES UINT32_MAX
#define INFINITE UINT32_MAX
#define WM_KEYDOWN 256
#define WM_KEYUP 257
#define WM_MOUSEMOVE 512
#define WM_LBUTTONDOWN 513
#define WM_LBUTTONUP 514
#define WM_RBUTTONDOWN 516
#define WM_RBUTTONUP 517
#define WM_MOUSEWHEEL 522
enum {
    WM_DESTROY=2,WM_KILLFOCUS=8,WM_PAINT=15,WM_CLOSE=16,WM_QUIT=18,
    WM_ACTIVATEAPP=28,WM_CANCELMODE=31,WM_SETCURSOR=32,WM_MOUSEACTIVATE=33,
    WM_GETMINMAXINFO=36,WM_TIMER=275,WM_ENTERMENULOOP=529,WM_EXITMENULOOP,
    WM_CAPTURECHANGED=533,WM_ENTERSIZEMOVE=561,WM_EXITSIZEMOVE,
    HTCLIENT=1,MA_ACTIVATE=1,MA_NOACTIVATEANDEAT=4,MK_LBUTTON=1,MK_RBUTTON=2,WHEEL_DELTA=120,
    VK_LBUTTON=1,VK_RBUTTON=2,VK_BACK=8,VK_TAB,VK_RETURN=13,VK_SHIFT=16,
    VK_CONTROL,VK_MENU,VK_ESCAPE=27,VK_SPACE=32,VK_PRIOR,VK_NEXT,VK_END,
    VK_HOME,VK_LEFT,VK_UP,VK_RIGHT,VK_DOWN,VK_DELETE=46,VK_NUMPAD0=96,
    VK_NUMPAD9=105,VK_ADD=107,VK_SUBTRACT=109,VK_DECIMAL=110,
    VK_OEM_PLUS=187,VK_OEM_MINUS=189,VK_OEM_PERIOD=190,
    MAX_PATH=260,ERROR_SUCCESS=0,ERROR_FILE_NOT_FOUND=2,ERROR_SHARING_VIOLATION=32,
    ERROR_INSUFFICIENT_BUFFER=122,FILE_ATTRIBUTE_DIRECTORY=16,
    FILE_ATTRIBUTE_NORMAL=128,MOVEFILE_REPLACE_EXISTING=1,MOVEFILE_WRITE_THROUGH=8,
    OPEN_ALWAYS=4,GENERIC_WRITE=1,HANDLE_FLAG_INHERIT=1,
    WAIT_OBJECT_0=0,WAIT_TIMEOUT=258,QS_ALLINPUT=1,PM_REMOVE=1,
    SW_HIDE=0,SW_SHOW=1,SW_SHOWNOACTIVATE=4,SWP_NOACTIVATE=16,SWP_NOMOVE=2,SWP_NOZORDER=4,
    IDYES=6,IDNO=7,IDRETRY=4,IDCANCEL=2,MB_OK=0,MB_RETRYCANCEL=5,MB_YESNO=4,
    MB_ICONERROR=16,MB_ICONWARNING=48,MB_ICONQUESTION=32,MB_ICONINFORMATION=64,MB_DEFBUTTON2=256,
    IDC_ARROW=1,CP_ACP=0
};
HWND webWindow(WebProc proc);
void webLaunch(const char *command,HANDLE ready,HANDLE *process);
DWORD GetLastError(void);
DWORD GetFileAttributesA(const char *path);
DWORD GetFullPathNameA(const char *path,DWORD size,char *out,void *end);
DWORD GetEnvironmentVariableW(const WCHAR *name,WCHAR *path,DWORD size);
int CreateDirectoryW(const WCHAR *path,void *attrs);
int MoveFileExW(const WCHAR *src,const WCHAR *dst,DWORD flags);
FILE *_wfopen(const WCHAR *path,const WCHAR *mode);
HANDLE CreateFileW(const WCHAR *path,int access,int share,void *sa,int open,int attr,void *tmp);
int CopyFileA(const char *from,const char *to,int exclusive);
int webPersist(void);
int webFreight(FILE *f);
int MessageBoxA(HWND,const char *,const char *,int);
int MessageBoxW(HWND,const wchar_t *,const wchar_t *,int);
int MultiByteToWideChar(int,int,const char *,int,WCHAR *,int);
HANDLE CreateEventW(void *,int,int,const void *);
#define CreateEvent CreateEventW
int GetHandleInformation(HANDLE h,DWORD *flags);
int GetExitCodeProcess(HANDLE h,DWORD *code);
int SetEvent(HANDLE h);
int CloseHandle(HANDLE h);
DWORD WaitForSingleObject(HANDLE h,DWORD ms);
int webAudioWait(HANDLE event,DWORD ms);
DWORD WaitForMultipleObjects(int n,HANDLE *h,int all,DWORD ms);
DWORD MsgWaitForMultipleObjects(int n,HANDLE *h,int all,DWORD ms,DWORD mask);
DWORD GetTickCount(void);
int QueryPerformanceCounter(LARGE_INTEGER *out);
int QueryPerformanceFrequency(LARGE_INTEGER *out);
int GetClientRect(HWND,RECT *);
#define GetWindowRect GetClientRect
int SetWindowPos(HWND,HWND,int,int,int,int,int);
int SetWindowTextA(HWND,const char *);
int IsWindowVisible(HWND);
int ShowWindow(HWND,int);
HWND GetForegroundWindow(void);
#define SetForegroundWindow(w) ((void)0) /* The page restores focus on child exit. */
HWND GetCapture(void);
HWND SetCapture(HWND);
int ReleaseCapture(void);
int GetAsyncKeyState(int);
int GetCursorPos(POINT *);
int SetCursorPos(int,int);
void SetCursor(void *);
int PeekMessageA(MSG *,HWND,UINT,UINT,UINT);
int SendMessageA(HWND,UINT,WPARAM,LPARAM);
int PostMessageA(HWND,UINT,WPARAM,LPARAM);
void PostQuitMessage(int);
int DispatchMessageA(const MSG *);
int SwapBuffers(HDC);
PROC wglGetProcAddress(const char *);
#define wglGetCurrentDC() ((HDC)1)
#define LoadCursor(a,b) ((void *)1)
#define IsIconic(w) 0
#define ClientToScreen(w,p) 1
#define SetTimer(w,id,t,c) 0
#define KillTimer(w,id) ((void)0)
#define DefWindowProcA(w,m,k,l) 0
#define TranslateMessage(m) ((void)0)

/* Keep Windows route/save randomness when compiling both translation units. */
int tpmRand(void);
void tpmSrand(unsigned);
#define rand tpmRand
#define srand tpmSrand
#endif
