// gles1.h - the few OpenGL ES 1.1 calls the host itself makes, loaded through SDL_GL_GetProcAddress (no link-time
// GLES dependency: the game's own GL imports resolve through the loader).
#ifndef POP_GLES1_H
#define POP_GLES1_H
#include <SDL2/SDL.h>
typedef unsigned int GLenum, GLuint, GLbitfield; typedef int GLint, GLsizei; typedef float GLfloat;
typedef unsigned char GLboolean, GLubyte; typedef void GLvoid;
#define GL_VERSION 0x1F02
#define GL_RENDERER 0x1F01
#define GL_RGBA 0x1908
#define GL_UNSIGNED_BYTE 0x1401
#define GL_FLOAT 0x1406
#define GL_TRIANGLES 0x0004
#define GL_TEXTURE_2D 0x0DE1
#define GL_COLOR_ARRAY 0x8076
#define GL_TEXTURE_COORD_ARRAY 0x8078
#define GL_VERTEX_ARRAY 0x8074
#define GL_ARRAY_BUFFER 0x8892
#define GL_ARRAY_BUFFER_BINDING 0x8894
#define GL_PROJECTION 0x1701
#define GL_MODELVIEW 0x1700
#define GL_TEXTURE_BINDING_2D 0x8069
#define GL_BLEND 0x0BE2
#define GL_COLOR_BUFFER_BIT 0x00004000
#define GL_TRIANGLE_STRIP 0x0005
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_TEXTURE_MAG_FILTER 0x2800
#define GL_TEXTURE_WRAP_S 0x2802
#define GL_TEXTURE_WRAP_T 0x2803
#define GL_LINEAR 0x2601
#define GL_CLAMP_TO_EDGE 0x812F
#define GL_DEPTH_TEST 0x0B71
#define GL_ALPHA_TEST 0x0BC0
#define GL_SCISSOR_TEST 0x0C11
#define GL_CULL_FACE 0x0B44
#define GL_DEPTH_BUFFER_BIT 0x00000100
#define GL_TEXTURE_ENV 0x2300
#define GL_TEXTURE_ENV_MODE 0x2200
#define GL_REPLACE 0x1E01
#define GL_MODULATE 0x2100
#define GL_FRAMEBUFFER_OES 0x8D40
#define GL_FRAMEBUFFER_BINDING_OES 0x8CA6
#define GLFN(X) \
  X(const GLubyte *, glGetString, (GLenum n)) \
  X(void, glViewport, (GLint x, GLint y, GLsizei w, GLsizei h)) \
  X(void, glReadPixels, (GLint x, GLint y, GLsizei w, GLsizei h, GLenum f, GLenum t, GLvoid *p)) \
  X(void, glGetIntegerv, (GLenum n, GLint *v)) \
  X(GLboolean, glIsEnabled, (GLenum c)) \
  X(void, glBindBuffer, (GLenum t, GLuint b)) \
  X(void, glEnable, (GLenum c)) \
  X(void, glDisable, (GLenum c)) \
  X(void, glEnableClientState, (GLenum c)) \
  X(void, glDisableClientState, (GLenum c)) \
  X(void, glMatrixMode, (GLenum m)) \
  X(void, glPushMatrix, (void)) \
  X(void, glPopMatrix, (void)) \
  X(void, glLoadIdentity, (void)) \
  X(void, glOrthof, (GLfloat l, GLfloat r, GLfloat b, GLfloat t, GLfloat n, GLfloat f)) \
  X(void, glVertexPointer, (GLint s, GLenum t, GLsizei st, const GLvoid *p)) \
  X(void, glColor4f, (GLfloat r, GLfloat g, GLfloat b, GLfloat a)) \
  X(void, glDrawArrays, (GLenum m, GLint f, GLsizei c)) \
  X(void, glGenTextures, (GLsizei n, GLuint *t)) \
  X(void, glDeleteTextures, (GLsizei n, const GLuint *t)) \
  X(void, glBindTexture, (GLenum t, GLuint x)) \
  X(void, glTexParameteri, (GLenum t, GLenum p, GLint v)) \
  X(void, glTexImage2D, (GLenum t, GLint l, GLint i, GLsizei w, GLsizei h, GLint b, GLenum f, GLenum ty, const GLvoid *p)) \
  X(void, glTexSubImage2D, (GLenum t, GLint l, GLint x, GLint y, GLsizei w, GLsizei h, GLenum f, GLenum ty, const GLvoid *p)) \
  X(void, glClear, (GLbitfield m)) \
  X(void, glClearColor, (GLfloat r, GLfloat g, GLfloat b, GLfloat a)) \
  X(void, glTexCoordPointer, (GLint s, GLenum t, GLsizei st, const GLvoid *p)) \
  X(void, glTexEnvi, (GLenum t, GLenum p, GLint v))
#define GLDECL(r, n, a) typedef r (*PFN_##n) a; extern PFN_##n p_##n;
GLFN(GLDECL)
#define glGetString p_glGetString
#define glViewport p_glViewport
#define glReadPixels p_glReadPixels
#define glGetIntegerv p_glGetIntegerv
#define glIsEnabled p_glIsEnabled
#define glBindBuffer p_glBindBuffer
#define glEnable p_glEnable
#define glDisable p_glDisable
#define glEnableClientState p_glEnableClientState
#define glDisableClientState p_glDisableClientState
#define glMatrixMode p_glMatrixMode
#define glPushMatrix p_glPushMatrix
#define glPopMatrix p_glPopMatrix
#define glLoadIdentity p_glLoadIdentity
#define glOrthof p_glOrthof
#define glVertexPointer p_glVertexPointer
#define glColor4f p_glColor4f
#define glDrawArrays p_glDrawArrays
#define glTexEnvi p_glTexEnvi
#define glTexCoordPointer p_glTexCoordPointer
#define glClearColor p_glClearColor
#define glClear p_glClear
#define glTexSubImage2D p_glTexSubImage2D
#define glTexImage2D p_glTexImage2D
#define glTexParameteri p_glTexParameteri
#define glBindTexture p_glBindTexture
#define glDeleteTextures p_glDeleteTextures
#define glGenTextures p_glGenTextures
int gl_load(void);   // after the context exists; 0 = ok
#endif
