#ifndef TPM_DRAW_H
#define TPM_DRAW_H

/* Include this in place of GL/gl.h. Rename the declarations too, so no
   calls resolve to Emscripten's WebGL imports or legacy GL library. */
#define glAlphaFunc webAlphaFunc
#define glBegin webBegin
#define glBindTexture webBindTexture
#define glBlendEquation webBlendEquation
#define glBlendFunc webBlendFunc
#define glCallList webCallList
#define glCallLists webCallLists
#define glClear webClear
#define glClearColor webClearColor
#define glColor3f webColor3f
#define glColor3fv webColor3fv
#define glColor3ub webColor3ub
#define glColor4f webColor4f
#define glColor4ub webColor4ub
#define glColor4ubv webColor4ubv
#define glColorMask webColorMask
#define glColorPointer webColorPointer
#define glCopyTexSubImage2D webCopyTexSubImage2D
#define glCullFace webCullFace
#define glDeleteLists webDeleteLists
#define glDeleteTextures webDeleteTextures
#define glDepthFunc webDepthFunc
#define glDepthMask webDepthMask
#define glDisable webDisable
#define glDisableClientState webDisableClientState
#define glDrawArrays webDrawArrays
#define glDrawElements webDrawElements
#define glDrawPixels webDrawPixels
#define glEnable webEnable
#define glEnableClientState webEnableClientState
#define glEnd webEnd
#define glEndList webEndList
#define glFinish webFinish
#define glFogf webFogf
#define glFogfv webFogfv
#define glFogi webFogi
#define glFrontFace webFrontFace
#define glFrustum webFrustum
#define glGenLists webGenLists
#define glGenTextures webGenTextures
#define glGetError webGetError
#define glGetFloatv webGetFloatv
#define glGetIntegerv webGetIntegerv
#define glGetString webGetString
#define glGetTexImage webGetTexImage
#define glInterleavedArrays webInterleavedArrays
#define glIsEnabled webIsEnabled
void webTerrainCut(float z);
void webResetGeometry(void);
void webPreviewPass(int on);
#define glIsList webIsList
#define glLightModelfv webLightModelfv
#define glLightfv webLightfv
#define glLineWidth webLineWidth
#define glListBase webListBase
#define glLoadIdentity webLoadIdentity
#define glLoadMatrixf webLoadMatrixf
#define glMaterialfv webMaterialfv
#define glMatrixMode webMatrixMode
#define glMultMatrixf webMultMatrixf
#define glNewList webNewList
#define glNormalPointer webNormalPointer
#define glOrtho webOrtho
#define glPixelStorei webPixelStorei
#define glPixelZoom webPixelZoom
#define glPointSize webPointSize
#define glPolygonOffset webPolygonOffset
#define glPopAttrib webPopAttrib
#define glPopClientAttrib webPopClientAttrib
#define glPopMatrix webPopMatrix
#define glPushAttrib webPushAttrib
#define glPushClientAttrib webPushClientAttrib
#define glPushMatrix webPushMatrix
#define glRasterPos2f webRasterPos2f
#define glRasterPos2i webRasterPos2i
#define glReadBuffer webReadBuffer
#define glReadPixels webReadPixels
#define glRectf webRectf
#define glRecti webRecti
#define glRotatef webRotatef
#define glScalef webScalef
#define glScissor webScissor
#define glShadeModel webShadeModel
#define glStencilFunc webStencilFunc
#define glStencilOp webStencilOp
#define glTexCoord2f webTexCoord2f
#define glTexCoord2i webTexCoord2i
#define glTexCoord4f webTexCoord4f
#define glTexCoordPointer webTexCoordPointer
#define glTexEnvi webTexEnvi
#define glTexImage2D webTexImage2D
#define glTexParameteri webTexParameteri
#define glTranslatef webTranslatef
#define glVertex2f webVertex2f
#define glVertex2i webVertex2i
#define glVertex3f webVertex3f
#define glVertexPointer webVertexPointer
#define glViewport webViewport
#include <GL/gl.h>
#include "gpu.h"

#ifndef GL_BGRA_EXT
#define GL_BGRA_EXT 0x80e1
#endif
#ifndef GL_BGR_EXT
#define GL_BGR_EXT 0x80e0
#endif
void webBlendEquation(unsigned equation);
#endif
