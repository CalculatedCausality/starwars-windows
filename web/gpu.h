/* Worker-local WebGPU interface. The draw stream stays in WebAssembly
   memory until the renderer uploads it. Matrices are column-major. */
#ifndef TPM_GPU_H
#define TPM_GPU_H

#include <stdint.h>

typedef struct {
    float position[3], uvq[3]; /* s,t,q, with q=1 for ordinary UVs */
    uint8_t color[4];          /* modulated, including any vertex lighting */
} WebVertex;

enum {
    WEB_DRAW, WEB_CLEAR, WEB_COPY,
    WEB_COLOR = 1, WEB_DEPTH = 2, WEB_STENCIL = 4
};

typedef struct {
    uint32_t op, first, count, primitive; /* point, line or triangle list: GL enums */
    uint32_t texture, replace, filter, wrap; /* 0=white, replace=1, filter=min|(mag<<16), wrap=s|(t<<16) */
    uint32_t depth, depthWrite, cull, front; /* GL enums, depth/cull=0 if disabled */
    uint32_t src, dst, equation, mask; /* GL enums; equation=0 if disabled; RGBA=1,2,4,8 */
    uint32_t stencil, ref, stencilMask, pass; /* GL enums; 0 disabled */
    int32_t viewport[4], scissor[4]; /* GL bottom-left xywh; width -1 for disabled scissor */
    float projection[16], view[16]; /* GL projection and modelview */
    float fog[4], start, end, alpha, point; /* start=end: off; discard <= alpha, -1 off */
    float factor, units; /* polygon offset or 0 */
    /* CLEAR: count = WEB_* mask, fog holds clear color (depth=1, stencil=0).
       COPY: viewport=source rectangle, scissor[0..1]=destination xy, texture=target. */
} WebDraw;

_Static_assert(sizeof(WebVertex)==28 && sizeof(WebDraw)==280, "WebGPU stream layout");

/* Implemented by the C draw stream via EM_JS (HEAPU8 is a Uint8Array,
   pointers are byte offsets). Worker loads web/gpu.js as a classic script
   then sets self.tpmGPU = await createTPMGPU(offscreenCanvas) before main.

   tpmGPU.upload(HEAPU8, id, level, width, height, rgbaPointer)
       tightly packed RGBA8; zero pointer allocates an empty texture.
   tpmGPU.remove(id)
   tpmGPU.submit(HEAPU8, vertexPointer, vertexCount, drawPointer, drawCount)
       submit synchronously in order; calls may happen mid-frame before
       texture changes. The renderer uses a persistent color attachment.
   tpmGPU.present()   once per SwapBuffers, copies to the canvas.
   tpmGPU.info        serializable adapter information.
*/
void webPresent(void);
#endif
