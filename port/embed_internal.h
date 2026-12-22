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
 *  embed_internal.h: hooks the engine sources use when built with COLDITZ_EMBEDDED
 */
#pragma once
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <sys/stat.h>

#define AUTOSAVE_NAME "autosave.sav"

int      colditz_main(int argc, char* argv[]);

/* Virtual clock, in ms */
uint64_t embed_mtime(void);

/* Settings and saves go to the user directory, everything else is game data */
FILE*    embed_fopen(const char* name, const char* mode);
int      embed_stat(const char* name, struct stat* st);
int      embed_remove(const char* name);
int      embed_rename(const char* from, const char* to);

/* Stops the engine and reports an error to the host. Does not return. */
void     embed_fatal(const char* file, int line) __attribute__((noreturn));

/* Leaves the menu for the title screen */
void     embed_go_to_title(void);

void     embed_set_mute(bool mute);
