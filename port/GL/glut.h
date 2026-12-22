/*
 *  Colditz Escape - Rewritten Engine for "Escape From Colditz"
 *  Embedded/iOS port layer, derived from work copyright (C) 2008-2025 Aperture Software
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 3 of the License, or
 *  (at your option) any later version. See docs/licenses/GPL/LICENSE.txt.
 *  It comes with ABSOLUTELY NO WARRANTY.
 *
 *  GL/glut.h: the small subset of OpenGL + GLUT the engine uses, implemented in softgl.c and embed.c
 */
#pragma once
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef unsigned int  GLenum;
typedef unsigned int  GLuint;
typedef int           GLint;
typedef int           GLsizei;
typedef float         GLfloat;
typedef unsigned char GLubyte;
typedef unsigned int  GLbitfield;

#define GL_LINES                        0x0001
#define GL_LINE_STRIP                   0x0003
#define GL_TRIANGLES                    0x0004
#define GL_TRIANGLE_FAN                 0x0006
#define GL_SRC_ALPHA                    0x0302
#define GL_ONE_MINUS_SRC_ALPHA          0x0303
#define GL_DEPTH_TEST                   0x0B71
#define GL_BLEND                        0x0BE2
#define GL_TEXTURE_2D                   0x0DE1
#define GL_UNSIGNED_BYTE                0x1401
#define GL_MODELVIEW                    0x1700
#define GL_PROJECTION                   0x1701
#define GL_RGB                          0x1907
#define GL_RGBA                         0x1908
#define GL_SMOOTH                       0x1D01
#define GL_NEAREST                      0x2600
#define GL_LINEAR                       0x2601
#define GL_TEXTURE_MAG_FILTER           0x2800
#define GL_TEXTURE_MIN_FILTER           0x2801
#define GL_TEXTURE_WRAP_S               0x2802
#define GL_TEXTURE_WRAP_T               0x2803
#define GL_COLOR_BUFFER_BIT             0x4000
#define GL_CLAMP_TO_EDGE                0x812F
#define GL_UNSIGNED_SHORT_4_4_4_4_REV   0x8365

/* The engine always draws to a fixed 480x272 surface with a top-left origin, so
 * matrix, viewport, filter and wrap state carry no information here. */
#define glShadeModel(m)             ((void)0)
#define glMatrixMode(m)             ((void)0)
#define glLoadIdentity()            ((void)0)
#define glOrtho(l,r,b,t,n,f)        ((void)0)
#define glViewport(x,y,w,h)         ((void)0)
#define glBlendFunc(s,d)            ((void)0)
#define glTexParameterf(t,p,v)      ((void)0)
#define glFlush()                   ((void)0)
#define glFinish()                  ((void)0)

void glEnable(GLenum cap);
void glDisable(GLenum cap);
void glClear(GLbitfield mask);
void glGenTextures(GLsizei n, GLuint* ids);
void glBindTexture(GLenum target, GLuint id);
void glTexImage2D(GLenum target, GLint level, GLint internal_format, GLsizei w, GLsizei h,
                  GLint border, GLenum format, GLenum type, const void* pixels);
void glCopyTexImage2D(GLenum target, GLint level, GLenum internal_format, GLint x, GLint y,
                      GLsizei w, GLsizei h, GLint border);
void glBegin(GLenum mode);
void glEnd(void);
void glTexCoord2f(GLfloat s, GLfloat t);
void glVertex2f(GLfloat x, GLfloat y);
void glVertex3f(GLfloat x, GLfloat y, GLfloat z);
void glColor3f(GLfloat r, GLfloat g, GLfloat b);
void glColor4f(GLfloat r, GLfloat g, GLfloat b, GLfloat a);
void glColor3ub(GLubyte r, GLubyte g, GLubyte b);

/* GLUT */
#define GLUT_RGBA                       0x0000
#define GLUT_DOUBLE                     0x0002
#define GLUT_ALPHA                      0x0008
#define GLUT_KEY_F1                     0x0001
#define GLUT_KEY_F2                     0x0002
#define GLUT_KEY_F3                     0x0003
#define GLUT_KEY_F4                     0x0004
#define GLUT_KEY_F5                     0x0005
#define GLUT_KEY_F6                     0x0006
#define GLUT_KEY_F7                     0x0007
#define GLUT_KEY_F8                     0x0008
#define GLUT_KEY_F9                     0x0009
#define GLUT_KEY_F10                    0x000A
#define GLUT_KEY_F11                    0x000B
#define GLUT_KEY_F12                    0x000C
#define GLUT_KEY_LEFT                   0x0064
#define GLUT_KEY_UP                     0x0065
#define GLUT_KEY_RIGHT                  0x0066
#define GLUT_KEY_DOWN                   0x0067
#define GLUT_KEY_PAGE_UP                0x0068
#define GLUT_KEY_PAGE_DOWN              0x0069
#define GLUT_KEY_HOME                   0x006A
#define GLUT_KEY_END                    0x006B
#define GLUT_KEY_INSERT                 0x006C
#define GLUT_LEFT_BUTTON                0x0000
#define GLUT_MIDDLE_BUTTON              0x0001
#define GLUT_RIGHT_BUTTON               0x0002
#define GLUT_DOWN                       0x0000
#define GLUT_ACTIVE_SHIFT               0x0001
#define GLUT_ACTIVE_CTRL                0x0002
#define GLUT_ACTIVE_ALT                 0x0004
#define GLUT_CURSOR_NONE                0x0065

#define glutInitDisplayMode(m)      ((void)0)
#define glutInitWindowSize(w,h)     ((void)0)
#define glutInitWindowPosition(x,y) ((void)0)
#define glutCreateWindow(n)         ((void)0)
#define glutSetCursor(c)            ((void)0)
#define glutFullScreen()            ((void)0)
#define glutReshapeWindow(w,h)      ((void)0)
#define glutSwapBuffers()           ((void)0)
#define glutGetModifiers()          (0)
#define glutInit(pargc, argv)       ((void)0)
#define glutReshapeFunc(f)          ((void)(f))
#define glutSpecialFunc(f)          ((void)(f))
#define glutSpecialUpFunc(f)        ((void)(f))
#define glutMouseFunc(f)            ((void)(f))
#define glutMainLoop()              ((void)0)   /* the host calls ce_advance() instead */

void glutIdleFunc(void (*f)(void));
void glutDisplayFunc(void (*f)(void));
void glutKeyboardFunc(void (*f)(unsigned char, int, int));
void glutKeyboardUpFunc(void (*f)(unsigned char, int, int));
void glutJoystickFunc(void (*f)(unsigned int, int, int, int), int interval);
void glutForceJoystickFunc(void);
void glutPostRedisplay(void);

#ifdef __cplusplus
}
#endif
