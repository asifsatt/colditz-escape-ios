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
 *  colditz_embed.h: the interface between the game engine and a host application
 */
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Everything except ce_audio_render() must be called from one thread. */

#define CE_WIDTH        480
#define CE_HEIGHT       272
#define CE_SAMPLE_RATE  44100
#define CE_PRISONERS    4

typedef enum {
    CE_PHASE_TITLE,         /* title pictures */
    CE_PHASE_PLAYING,
    CE_PHASE_PICTURE,       /* event picture, or fading in or out of one */
    CE_PHASE_PAUSED,        /* four way split view */
    CE_PHASE_MENU,
    CE_PHASE_ENDED          /* game over or everybody escaped */
} ce_phase;

typedef enum {
    CE_BUTTON_ACTION,
    CE_BUTTON_CANCEL,
    CE_BUTTON_MENU,
    CE_BUTTON_PAUSE,
    CE_BUTTON_RUN,
    CE_BUTTON_SLEEP,
    CE_BUTTON_STOOGE,
    CE_BUTTON_PICK_UP,      /* also "up" in menus */
    CE_BUTTON_DROP,         /* also "down" in menus */
    CE_BUTTON_ITEM_PREV,
    CE_BUTTON_ITEM_NEXT,
    CE_BUTTON_PRISONER_PREV,
    CE_BUTTON_PRISONER_NEXT,
    CE_BUTTON_PRISONER_1,
    CE_BUTTON_PRISONER_2,
    CE_BUTTON_PRISONER_3,
    CE_BUTTON_PRISONER_4,
    CE_BUTTON_COUNT
} ce_button;

typedef struct {
    ce_phase phase;
    int      prisoner;              /* 0 to 3: British, French, American, Polish */
    int      face[CE_PRISONERS];    /* sprite to show for each prisoner */
    bool     pursued[CE_PRISONERS];
    bool     shot[CE_PRISONERS];
    bool     in_solitary[CE_PRISONERS];
    bool     escaped[CE_PRISONERS];
    int      item;                  /* selected item, 0 for none */
    int      item_sprite;
    int      item_count;
    bool     can_pick_up;
    bool     can_sleep;             /* in own quarters, or already in bed */
    bool     sleeping;
    bool     running;
    bool     crawling;
    bool     stooging;
} ce_status;

typedef enum {
    CE_SCALE_SHARP,
    CE_SCALE_SMOOTH,
    CE_SCALE_5XBR
} ce_scale;

/* data_dir holds the game files (read only), user_dir the settings and saves.
 * seed feeds the random number generator. Returns false on error, see ce_error(). */
bool ce_init(const char* data_dir, const char* user_dir, uint32_t seed);
const char* ce_error(void);         /* NULL if all is well */

/* Advance by elapsed real time. Returns true if there is a new picture. */
bool ce_advance(double seconds);
const uint32_t* ce_frame(void);     /* CE_WIDTH*CE_HEIGHT pixels, R,G,B,A bytes */

/* Input. Stick axes go from -1 to 1, with y pointing down. */
void ce_set_stick(float x, float y);
void ce_set_button(ce_button button, bool down);
void ce_release_all(void);
void ce_tap(float x, float y);      /* in game pixels */

void ce_get_status(ce_status* status);
bool ce_copy_sprite(int sprite, uint32_t* pixels, size_t max_pixels, int* w, int* h);

/* Title screen and suspend/resume */
void ce_new_game(void);
bool ce_can_continue(void);
bool ce_continue(void);
bool ce_autosave(void);

/* Options picked in the game menu */
ce_scale ce_scale_mode(void);
bool ce_haptics_enabled(void);

/* Audio thread: interleaved stereo at CE_SAMPLE_RATE */
void ce_audio_render(int16_t* out, unsigned int frames);

#ifdef __cplusplus
}
#endif
