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
 *  files.c: files in memory for the web version, and helpers for the page
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../port/colditz_embed.h"
#include "../port/embed_internal.h"

#define MAX_FILES 80
#define EXPORT(name) __attribute__((export_name(#name)))

typedef struct { char name[40]; char* data; size_t size; double mtime; bool user; } s_file;
static s_file file[MAX_FILES];
static int nb_files, changes;
extern uint16_t game_state;
#define STATIC_PICTURE 4     /* GAME_STATE_STATIC_PIC */

/* Local time, in seconds since 1970 */
double web_time(void) __attribute__((import_module("env"), import_name("web_time")));

static s_file* find(const char* name)
{
    int i;
    for (i = 0; i < nb_files; i++)
        if (!strcmp(file[i].name, name))
            return &file[i];
    return NULL;
}

static s_file* create(const char* name)
{
    s_file* f = find(name);
    if (f == NULL)
        f = find("");       /* reuse a deleted one */
    if (f == NULL && nb_files < MAX_FILES)
        f = &file[nb_files++];
    if (f == NULL)
        return NULL;
    free(f->data);
    memset(f, 0, sizeof(*f));
    snprintf(f->name, sizeof(f->name), "%s", name);
    return f;
}

FILE* embed_fopen(const char* name, const char* mode)
{
    s_file* f;
    if (mode[0] == 'r')
    {
        f = find(name);
        return (f != NULL && f->size > 0) ? fmemopen(f->data, f->size, "rb") : NULL;
    }
    if ((f = create(name)) == NULL)
        return NULL;
    f->user = true;
    f->mtime = web_time();
    changes++;
    return open_memstream(&f->data, &f->size);
}

int embed_stat(const char* name, struct stat* st)
{
    s_file* f = find(name);
    memset(st, 0, sizeof(*st));
    if (f == NULL)
        return -1;
    st->st_size = (off_t)f->size;
    st->st_mtim.tv_sec = (time_t)f->mtime;
    return 0;
}

int embed_remove(const char* name)
{
    s_file* f = find(name);
    if (f == NULL || !f->user)
        return -1;
    free(f->data);
    memset(f, 0, sizeof(*f));
    changes++;
    return 0;
}

int embed_rename(const char* from, const char* to)
{
    s_file* f;
    embed_remove(to);
    if ((f = find(from)) == NULL)
        return -1;
    snprintf(f->name, sizeof(f->name), "%s", to);
    changes++;
    return 0;
}

/* For the page */
EXPORT(web_alloc) void* web_alloc(size_t size) { return malloc(size); }
EXPORT(web_add_file) void web_add_file(const char* name, char* data, size_t size, double mtime, int user)
{
    s_file* f = create(name);
    if (f == NULL)
        return;
    f->data = data;
    f->size = size;
    f->mtime = mtime;
    f->user = user != 0;
}
EXPORT(web_changes) int web_changes(void) { return changes; }
EXPORT(web_file_count) int web_file_count(void) { return nb_files; }
EXPORT(web_file_name) const char* web_file_name(int i) { return file[i].user ? file[i].name : ""; }
EXPORT(web_file_data) const char* web_file_data(int i) { return file[i].data; }
EXPORT(web_file_size) size_t web_file_size(int i) { return file[i].size; }
EXPORT(web_file_time) double web_file_time(int i) { return file[i].mtime; }
EXPORT(web_init) int web_init(uint32_t seed) { return ce_init("", "", seed); }

/* The status as plain integers, in the order used in index.html */
EXPORT(web_status) const int32_t* web_status(void)
{
    static int32_t v[40];
    ce_status s;
    int i, n = 0;
    ce_get_status(&s);
    v[n++] = s.phase;
    v[n++] = s.prisoner;
    v[n++] = s.item_sprite;
    v[n++] = s.item;
    v[n++] = s.item_count;
    v[n++] = s.can_pick_up;
    v[n++] = s.can_sleep;
    v[n++] = s.sleeping;
    v[n++] = s.running;
    v[n++] = s.crawling;
    v[n++] = s.stooging;
    for (i = 0; i < CE_PRISONERS; i++) v[n++] = s.face[i];
    for (i = 0; i < CE_PRISONERS; i++) v[n++] = s.pursued[i];
    for (i = 0; i < CE_PRISONERS; i++) v[n++] = s.shot[i] || s.escaped[i];
    v[n++] = !(game_state & STATIC_PICTURE);    /* the castle is on screen, not a full screen picture */
    return v;
}

/* Sprite pixels are at the returned address, after two integers with the width and height */
EXPORT(web_sprite) const uint32_t* web_sprite(int sprite)
{
    static uint32_t v[2 + 64*64];
    return ce_copy_sprite(sprite, v + 2, 64*64, (int*)&v[0], (int*)&v[1]) ? v : NULL;
}
