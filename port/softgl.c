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
 *  softgl.c: software implementation of the handful of 2D OpenGL calls used by the engine
 */
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <GL/glut.h>
#include "softgl.h"

#define W SOFTGL_WIDTH
#define H SOFTGL_HEIGHT
#define MAX_VERTICES 16

typedef struct { int w, h; uint32_t* px; } s_texture;
typedef struct { float x, y, s, t; } s_vertex;

/* Pixels are R,G,B,A bytes in memory (little endian 0xAABBGGRR) */
static uint32_t   frame[W*H];
static s_texture* tex = NULL;
static unsigned   nb_tex = 1, max_tex = 0, bound = 0;
static bool       texturing = true, blending = true;
static uint8_t    colour[4] = { 255, 255, 255, 255 };
static s_vertex   vtx[MAX_VERTICES];
static int        nb_vtx;
static float      cur_s, cur_t;
static GLenum     prim;

const uint32_t* softgl_frame(void) { return frame; }

static inline uint8_t to_byte(float v)
{
    return (v <= 0.0f) ? 0 : (v >= 1.0f) ? 255 : (uint8_t)(v*255.0f + 0.5f);
}

static inline unsigned mul8(unsigned a, unsigned b)
{
    unsigned t = a*b + 128;
    return (t + (t >> 8)) >> 8;
}

static inline void put(uint32_t* d, uint32_t src)
{
    unsigned a = src >> 24;
    if (!blending || a == 255)
        *d = src | 0xFF000000u;
    else if (a != 0)
    {
        unsigned ia = 255 - a, o = *d;
        unsigned r = mul8(src & 0xFF, a)         + mul8(o & 0xFF, ia);
        unsigned g = mul8((src >> 8) & 0xFF, a)  + mul8((o >> 8) & 0xFF, ia);
        unsigned b = mul8((src >> 16) & 0xFF, a) + mul8((o >> 16) & 0xFF, ia);
        if (r > 255) r = 255;
        if (g > 255) g = 255;
        if (b > 255) b = 255;
        *d = 0xFF000000u | (b << 16) | (g << 8) | r;
    }
}

static inline uint32_t pack(const uint8_t c[4])
{
    return (uint32_t)c[0] | ((uint32_t)c[1] << 8) | ((uint32_t)c[2] << 16) | ((uint32_t)c[3] << 24);
}

static inline uint32_t modulate(uint32_t p)
{
    return mul8(p & 0xFF, colour[0]) | (mul8((p >> 8) & 0xFF, colour[1]) << 8) |
        (mul8((p >> 16) & 0xFF, colour[2]) << 16) | (mul8(p >> 24, colour[3]) << 24);
}

/* First pixel whose centre is at or right of/below v, clamped to the screen */
static inline int first_pixel(float v, int limit)
{
    int i = (int)ceilf(v - 0.5f);
    return (i < 0) ? 0 : (i > limit) ? limit : i;
}

/* Axis aligned rectangle. a and c are opposite corners */
static void fill_rect(const s_vertex* a, const s_vertex* c)
{
    int x, y, x0, x1, y0, y1, u[W];
    uint32_t flat = pack(colour);
    const s_texture* t = (texturing && bound < nb_tex) ? &tex[bound] : NULL;
    bool plain = (flat == 0xFFFFFFFFu);

    if (a->x == c->x || a->y == c->y)
        return;
    x0 = first_pixel(fminf(a->x, c->x), W);
    x1 = first_pixel(fmaxf(a->x, c->x), W);
    y0 = first_pixel(fminf(a->y, c->y), H);
    y1 = first_pixel(fmaxf(a->y, c->y), H);
    if (x0 >= x1 || y0 >= y1)
        return;

    if (t == NULL)
    {
        for (y = y0; y < y1; y++)
            for (x = x0; x < x1; x++)
                put(&frame[y*W + x], flat);
        return;
    }
    if (t->px == NULL)
        return;

    for (x = x0; x < x1; x++)
    {
        float s = a->s + (c->s - a->s) * (x + 0.5f - a->x) / (c->x - a->x);
        int i = (int)floorf(s * t->w);
        u[x] = (i < 0) ? 0 : (i >= t->w) ? t->w - 1 : i;
    }
    for (y = y0; y < y1; y++)
    {
        float v = a->t + (c->t - a->t) * (y + 0.5f - a->y) / (c->y - a->y);
        int j = (int)floorf(v * t->h);
        const uint32_t* src = &t->px[((j < 0) ? 0 : (j >= t->h) ? t->h - 1 : j) * t->w];
        uint32_t* dst = &frame[y*W];
        if (plain)
            for (x = x0; x < x1; x++)
                put(&dst[x], src[u[x]]);
        else
            for (x = x0; x < x1; x++)
                put(&dst[x], modulate(src[u[x]]));
    }
}

/* Flat colour triangle (only used for the corner crops) */
static void fill_triangle(const s_vertex* a, const s_vertex* b, const s_vertex* c)
{
    uint32_t flat = pack(colour);
    int x, y;
    int x0 = first_pixel(fminf(a->x, fminf(b->x, c->x)), W), x1 = first_pixel(fmaxf(a->x, fmaxf(b->x, c->x)), W);
    int y0 = first_pixel(fminf(a->y, fminf(b->y, c->y)), H), y1 = first_pixel(fmaxf(a->y, fmaxf(b->y, c->y)), H);
    for (y = y0; y < y1; y++)
        for (x = x0; x < x1; x++)
        {
            float px = x + 0.5f, py = y + 0.5f;
            float e0 = (b->x - a->x)*(py - a->y) - (b->y - a->y)*(px - a->x);
            float e1 = (c->x - b->x)*(py - b->y) - (c->y - b->y)*(px - b->x);
            float e2 = (a->x - c->x)*(py - c->y) - (a->y - c->y)*(px - c->x);
            if ((e0 >= 0 && e1 >= 0 && e2 >= 0) || (e0 <= 0 && e1 <= 0 && e2 <= 0))
                put(&frame[y*W + x], flat);
        }
}

/* The engine only draws horizontal and vertical lines */
static void draw_line(const s_vertex* a, const s_vertex* b)
{
    uint32_t flat = pack(colour);
    int x, y;
    int x0 = (int)floorf(fminf(a->x, b->x)), x1 = (int)floorf(fmaxf(a->x, b->x));
    int y0 = (int)floorf(fminf(a->y, b->y)), y1 = (int)floorf(fmaxf(a->y, b->y));
    for (y = (y0 < 0) ? 0 : y0; y <= y1 && y < H; y++)
        for (x = (x0 < 0) ? 0 : x0; x <= x1 && x < W; x++)
            put(&frame[y*W + x], flat);
}

void glEnable(GLenum cap)
{
    if (cap == GL_TEXTURE_2D) texturing = true;
    if (cap == GL_BLEND) blending = true;
}

void glDisable(GLenum cap)
{
    if (cap == GL_TEXTURE_2D) texturing = false;
    if (cap == GL_BLEND) blending = false;
}

void glClear(GLbitfield mask)
{
    int i;
    (void)mask;
    for (i = 0; i < W*H; i++)
        frame[i] = 0xFF000000u;
}

void glGenTextures(GLsizei n, GLuint* ids)
{
    int i;
    if (nb_tex + n > max_tex)
    {
        unsigned new_max = nb_tex + n + 256;
        s_texture* p = realloc(tex, new_max * sizeof(s_texture));
        if (p == NULL)
            abort();
        memset(&p[max_tex], 0, (new_max - max_tex) * sizeof(s_texture));
        tex = p;
        max_tex = new_max;
    }
    for (i = 0; i < n; i++)
        ids[i] = nb_tex++;
}

void glBindTexture(GLenum target, GLuint id)
{
    (void)target;
    bound = id;
}

static uint32_t* alloc_bound(int w, int h)
{
    s_texture* t;
    if (bound == 0 || bound >= nb_tex || w <= 0 || h <= 0)
        return NULL;
    t = &tex[bound];
    if (t->px == NULL || t->w != w || t->h != h)
    {
        free(t->px);
        t->px = malloc((size_t)w * h * sizeof(uint32_t));
        t->w = w;
        t->h = h;
    }
    return t->px;
}

void glTexImage2D(GLenum target, GLint level, GLint internal_format, GLsizei w, GLsizei h,
                  GLint border, GLenum format, GLenum type, const void* pixels)
{
    const uint8_t* s = pixels;
    uint32_t* d = alloc_bound(w, h);
    int i, n = w*h;
    (void)target; (void)level; (void)internal_format; (void)border;

    if (d == NULL || s == NULL)
        return;
    if (type == GL_UNSIGNED_SHORT_4_4_4_4_REV)
        for (i = 0; i < n; i++, s += 2)     /* bytes are [G|R] [A|B] */
            d[i] = (s[0] & 0x0Fu)*0x11u | ((s[0] >> 4)*0x11u) << 8 |
                ((s[1] & 0x0Fu)*0x11u) << 16 | ((uint32_t)(s[1] >> 4)*0x11u) << 24;
    else if (format == GL_RGB)
        for (i = 0; i < n; i++, s += 3)
            d[i] = s[0] | (uint32_t)s[1] << 8 | (uint32_t)s[2] << 16 | 0xFF000000u;
    else
        for (i = 0; i < n; i++, s += 4)
            d[i] = s[0] | (uint32_t)s[1] << 8 | (uint32_t)s[2] << 16 | (uint32_t)s[3] << 24;
}

void glCopyTexImage2D(GLenum target, GLint level, GLenum internal_format, GLint x, GLint y,
                      GLsizei w, GLsizei h, GLint border)
{
    uint32_t* d = alloc_bound(w, h);
    int i, j;
    (void)target; (void)level; (void)internal_format; (void)border;

    if (d == NULL)
        return;
    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++)
        {   /* OpenGL counts framebuffer rows from the bottom */
            int fx = x + i, fy = H - 1 - (y + j);
            d[j*w + i] = (fx >= 0 && fx < W && fy >= 0 && fy < H) ? frame[fy*W + fx] : 0xFF000000u;
        }
}

void glColor4f(GLfloat r, GLfloat g, GLfloat b, GLfloat a)
{
    colour[0] = to_byte(r);
    colour[1] = to_byte(g);
    colour[2] = to_byte(b);
    colour[3] = to_byte(a);
}

void glColor3f(GLfloat r, GLfloat g, GLfloat b) { glColor4f(r, g, b, 1.0f); }

void glColor3ub(GLubyte r, GLubyte g, GLubyte b)
{
    colour[0] = r; colour[1] = g; colour[2] = b; colour[3] = 255;
}

void glBegin(GLenum mode)
{
    prim = mode;
    nb_vtx = 0;
}

void glTexCoord2f(GLfloat s, GLfloat t)
{
    cur_s = s;
    cur_t = t;
}

void glVertex2f(GLfloat x, GLfloat y)
{
    if (nb_vtx < MAX_VERTICES)
        vtx[nb_vtx++] = (s_vertex){ x, y, cur_s, cur_t };
}

void glVertex3f(GLfloat x, GLfloat y, GLfloat z)
{
    (void)z;
    glVertex2f(x, y);
}

void glEnd(void)
{
    int i;
    switch (prim)
    {
    case GL_TRIANGLE_FAN:   /* always a 4 vertex axis aligned rectangle */
        if (nb_vtx == 4)
            fill_rect(&vtx[0], &vtx[2]);
        break;
    case GL_TRIANGLES:
        for (i = 0; i + 2 < nb_vtx; i += 3)
            fill_triangle(&vtx[i], &vtx[i+1], &vtx[i+2]);
        break;
    case GL_LINES:
        for (i = 0; i + 1 < nb_vtx; i += 2)
            draw_line(&vtx[i], &vtx[i+1]);
        break;
    case GL_LINE_STRIP:
        for (i = 0; i + 1 < nb_vtx; i++)
            draw_line(&vtx[i], &vtx[i+1]);
        break;
    default:
        break;
    }
    nb_vtx = 0;
}
