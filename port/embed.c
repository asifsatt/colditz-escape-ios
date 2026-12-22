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
 *  embed.c: GLUT stand-in, fixed step clock, file lookup, input queue and host API
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#if defined(__wasm__)
/* embed_fatal() throws a JavaScript exception instead */
typedef int jmp_buf;
#define setjmp(env) (0)
void web_throw(void) __attribute__((noreturn, import_module("env"), import_name("web_throw")));
#define longjmp(env, value) do { running = false; web_throw(); } while (0)
#else
#include <setjmp.h>
#endif
#include "../low-level.h"
#include "../colditz.h"
#include "../graphics.h"
#include "../game.h"
#include "../soundplayer.h"
#include "../conf.h"
#include "softgl.h"
#include "colditz_embed.h"
#include "embed_internal.h"

/* This file implements the replacements, so it needs the real ones */
#undef fopen
#undef remove
#undef rename

/* The engine moves everything by one step whenever more than REPOSITION_INTERVAL (15 ms) went by,
 * without catching up. So we run it on a virtual clock: one 60th of a second of real time is
 * always 16 ms of game time, which is exactly one step, whatever the display refresh rate is. */
#define STEP_SECONDS    (1.0/60.0)
#define TICK_MS         4
#define TICKS_PER_STEP  4
#define MAX_CATCH_UP    6
/* The engine polls keys, so make sure that it sees even the shortest press */
#define MIN_HOLD_STEPS  3
#define QUEUE_SIZE      64

/* Engine globals that have no header */
extern bool     key_down[256], key_readonce[256];
extern uint8_t  last_key_used;
extern uint8_t  picture_state;
extern bool     game_restart;
extern int      current_picture;
extern float    fade_value;
extern void     (*static_screen_func)(uint32_t);
extern uint32_t static_screen_param;
void static_screen(uint8_t picture_id, void (*func)(uint32_t), uint32_t param);

typedef struct { uint8_t key; bool down; } s_key_event;

static void     (*idle_func)(void);
static void     (*display_func)(void);
static void     (*key_func)(unsigned char, int, int);
static void     (*key_up_func)(unsigned char, int, int);
static void     (*joystick_func)(unsigned int, int, int, int);

static uint64_t clock_ms;
static uint64_t step_nr;
static double   backlog;
static bool     redisplay;
static int      stick_x, stick_y;
static s_key_event queue[QUEUE_SIZE];
static unsigned queue_start, queue_len;
static uint64_t pressed_at[256];
static bool     host_down[CE_BUTTON_COUNT];

static char*    data_path;
static char*    user_path;
static char     error[256];
static bool     running;
static bool     ended;
static jmp_buf  fatal_jump;

/*
 * GLUT stand-in
 */
void glutIdleFunc(void (*f)(void)) { idle_func = f; }
void glutDisplayFunc(void (*f)(void)) { display_func = f; }
void glutKeyboardFunc(void (*f)(unsigned char, int, int)) { key_func = f; }
void glutKeyboardUpFunc(void (*f)(unsigned char, int, int)) { key_up_func = f; }
void glutJoystickFunc(void (*f)(unsigned int, int, int, int), int interval) { (void)interval; joystick_func = f; }
void glutForceJoystickFunc(void) { if (joystick_func) joystick_func(0, stick_x, stick_y, 0); }
void glutPostRedisplay(void) { redisplay = true; }

uint64_t embed_mtime(void) { return clock_ms; }

#if !defined(__wasm__)     /* web/files.c has the web version */
/*
 * Files
 */
static char* join(const char* dir, const char* name)
{
    size_t len = strlen(dir) + strlen(name) + 2;
    char* path = malloc(len);
    if (path != NULL)
        snprintf(path, len, "%s/%s", dir, name);
    return path;
}

static bool is_user_file(const char* name)
{
    const char* ext = strrchr(name, '.');
    return ext != NULL && (!strcmp(ext, ".ini") || !strcmp(ext, ".sav") || !strcmp(ext, ".tmp"));
}

FILE* embed_fopen(const char* name, const char* mode)
{
    bool user = is_user_file(name);
    char* path;
    FILE* f;

    if (!user && mode[0] != 'r')
        return NULL;    /* the game data is read only */
    path = join(user ? user_path : data_path, name);
    f = path ? fopen(path, mode) : NULL;
    free(path);
    return f;
}

int embed_stat(const char* name, struct stat* st)
{
    char* path = join(is_user_file(name) ? user_path : data_path, name);
    int r = path ? stat(path, st) : -1;
    free(path);
    return r;
}

int embed_remove(const char* name)
{
    char* path = is_user_file(name) ? join(user_path, name) : NULL;
    int r = path ? remove(path) : -1;
    free(path);
    return r;
}

int embed_rename(const char* from, const char* to)
{
    char* a = join(user_path, from);
    char* b = join(user_path, to);
    int r = (a && b) ? rename(a, b) : -1;
    free(a);
    free(b);
    return r;
}

#endif

/*
 * Errors
 */
void embed_fatal(const char* file, int line)
{
    const char* base = strrchr(file, '/');
    snprintf(error, sizeof(error), "The game engine stopped (%s:%d).", base ? base + 1 : file, line);
    longjmp(fatal_jump, 1);
}

const char* ce_error(void) { return error[0] ? error : NULL; }

/*
 * Start up and main loop
 */
static void apply_options(void)
{
    embed_set_mute(!opt_sound);
}

bool ce_init(const char* data_dir, const char* user_dir, uint32_t seed)
{
    static char  name[] = "colditz";
    static char* argv[] = { name, NULL };

    if (running)
        return true;
    error[0] = 0;
    free(data_path);
    free(user_path);
    data_path = strdup(data_dir);
    user_path = strdup(user_dir);
    clock_ms = (uint64_t)seed + 1;
    if (setjmp(fatal_jump))
        return false;
    colditz_main(1, argv);
    apply_options();
    running = true;
    if (display_func)
        display_func();
    return true;
}

static void push_key(uint8_t key, bool down)
{
    if (queue_len >= QUEUE_SIZE)
        return;
    queue[(queue_start + queue_len) % QUEUE_SIZE] = (s_key_event){ key, down };
    queue_len++;
}

static void process_queue(void)
{
    while (queue_len > 0)
    {
        s_key_event e = queue[queue_start];
        if (e.down)
        {
            pressed_at[e.key] = step_nr;
            key_func(e.key, 0, 0);
        }
        else
        {
            if (step_nr < pressed_at[e.key] + MIN_HOLD_STEPS)
                return;     /* too early: hold the queue so that the order is kept */
            key_up_func(e.key, 0, 0);
        }
        queue_start = (queue_start + 1) % QUEUE_SIZE;
        queue_len--;
    }
}

bool ce_advance(double seconds)
{
    int i, steps;
    double whole;
    volatile bool drawn = false;

    if (!running || !(seconds > 0.0))
        return false;
    /* Smooth out display timing jitter, else we'd randomly get 0 or 2 steps in a frame */
    whole = floor(seconds/STEP_SECONDS + 0.5) * STEP_SECONDS;
    if (fabs(seconds - whole) < 0.002)
        seconds = whole;
    backlog += seconds;
    steps = (int)(backlog/STEP_SECONDS + 1e-6);
    backlog -= steps * STEP_SECONDS;
    if (steps > MAX_CATCH_UP)
        steps = MAX_CATCH_UP;

    if (setjmp(fatal_jump))
    {
        running = false;
        return false;
    }
    while (steps-- > 0)
    {
        step_nr++;
        process_queue();
        for (i = 0; i < TICKS_PER_STEP; i++)
        {
            clock_ms += TICK_MS;
            idle_func();
        }
        if (redisplay)
        {   /* Drawing also drives animations, so it must happen on every step */
            redisplay = false;
            display_func();
            drawn = true;
        }
    }
    apply_options();
    if ((game_over || game_won) && !intro)
    {   /* the suspended game, if any, is now over */
        if (!ended)
            embed_remove(AUTOSAVE_NAME);
        ended = true;
    }
    else
        ended = false;
    return drawn;
}

const uint32_t* ce_frame(void) { return softgl_frame(); }

/*
 * Input
 */
void ce_set_stick(float x, float y)
{
    /* 8 equal sectors. A diagonal moves along the castle's isometric walls. */
    static const int8_t sector[8][2] = { {1,0}, {1,1}, {0,1}, {-1,1}, {-1,0}, {-1,-1}, {0,-1}, {1,-1} };
    float length = sqrtf(x*x + y*y);
    stick_x = stick_y = 0;
    if (length > 0.3f)
    {
        int s = (int)floorf(atan2f(y, x) / (float)(M_PI/4.0) + 0.5f) & 7;
        stick_x = sector[s][0] * 1000;
        stick_y = sector[s][1] * 1000;
    }
}

static uint8_t button_key(ce_button button)
{
    switch (button)
    {
    case CE_BUTTON_ACTION:        return KEY_ACTION;
    case CE_BUTTON_CANCEL:        return KEY_CANCEL;
    case CE_BUTTON_MENU:          return KEY_ESCAPE;
    case CE_BUTTON_PAUSE:         return KEY_PAUSE;
    case CE_BUTTON_RUN:           return KEY_TOGGLE_WALK_RUN;
    case CE_BUTTON_SLEEP:         return KEY_SLEEP;
    case CE_BUTTON_STOOGE:        return KEY_STOOGE;
    /* The menus only know about the arrow keys */
    case CE_BUTTON_PICK_UP:       return KEY_INVENTORY_PICKUP;
    case CE_BUTTON_DROP:          return KEY_INVENTORY_DROP;
    case CE_BUTTON_ITEM_PREV:     return KEY_INVENTORY_LEFT;
    case CE_BUTTON_ITEM_NEXT:     return KEY_INVENTORY_RIGHT;
    case CE_BUTTON_PRISONER_PREV: return KEY_PRISONER_LEFT;
    case CE_BUTTON_PRISONER_NEXT: return KEY_PRISONER_RIGHT;
    case CE_BUTTON_PRISONER_1:    return KEY_PRISONER_BRITISH;
    case CE_BUTTON_PRISONER_2:    return KEY_PRISONER_FRENCH;
    case CE_BUTTON_PRISONER_3:    return KEY_PRISONER_AMERICAN;
    case CE_BUTTON_PRISONER_4:    return KEY_PRISONER_POLISH;
    default:                      return 0;
    }
}

void ce_set_button(ce_button button, bool down)
{
    if (!running || (unsigned)button >= CE_BUTTON_COUNT || host_down[button] == down)
        return;
    host_down[button] = down;
    push_key(button_key(button), down);
}

static void press(ce_button button)
{
    ce_set_button(button, false);
    ce_set_button(button, true);
    ce_set_button(button, false);
}

void ce_release_all(void)
{
    int i;
    for (i = 0; i < CE_BUTTON_COUNT; i++)
        ce_set_button((ce_button)i, false);
    ce_set_stick(0.0f, 0.0f);
}

void ce_tap(float x, float y)
{
    ce_status status;
    int row;

    if (!running)
        return;
    if (game_menu)
    {   /* pick a menu line directly */
        if (picture_state < PICTURE_FADE_IN_START || picture_state > PICTURE_WAIT)
            return;
        row = (int)floorf((y - MENU_TOP + (MENU_PITCH - 16)/2) / MENU_PITCH);
        if (row >= FIRST_MENU_ITEM && row < NB_MENU_ITEMS && enabled_menus[selected_menu][row])
        {
            selected_menu_item = row;
            press(CE_BUTTON_ACTION);
        }
        return;
    }
    if (paused)
    {   /* pick a prisoner from the split view, and resume */
        if (picture_state == PICTURE_WAIT)
        {
            switch_nation((uint8_t)((y >= PSP_SCR_HEIGHT/2 ? 2 : 0) + (x >= PSP_SCR_WIDTH/2 ? 1 : 0)));
            press(CE_BUTTON_ACTION);
        }
        return;
    }
    if (intro)
        return;             /* the host shows its own title buttons */
    if (!(game_state & GAME_STATE_ACTION))
    {
        press(CE_BUTTON_ACTION);
        return;
    }
    if (y < PANEL_TOP_Y - 8)
        return;
    /* The status panel */
    if (x >= PANEL_FACES_X - 8 && x < PANEL_FACES_X + NB_NATIONS*PANEL_FACES_W)
    {
        row = (int)((x - PANEL_FACES_X) / PANEL_FACES_W);
        press((ce_button)(CE_BUTTON_PRISONER_1 + (row < 0 ? 0 : row)));
    }
    else if (x >= PANEL_PROPS_X && x < PANEL_STATE_X)
        press(CE_BUTTON_ITEM_NEXT);
    else if (x >= PANEL_STATE_X && x < PANEL_STATE_X + PANEL_ITEMS_W)
    {
        ce_get_status(&status);
        press(status.can_pick_up ? CE_BUTTON_PICK_UP : CE_BUTTON_RUN);
    }
}

/*
 * What the host needs to know to show the right controls
 */
void ce_get_status(ce_status* s)
{
    int i;

    memset(s, 0, sizeof(*s));
    if (!running)
        return;
    if (intro)
        s->phase = CE_PHASE_TITLE;
    else if (game_over || game_won)
        s->phase = CE_PHASE_ENDED;
    else if (game_menu)
        s->phase = CE_PHASE_MENU;
    else if (paused)
        s->phase = CE_PHASE_PAUSED;
    else if (game_state & GAME_STATE_ACTION)
        s->phase = CE_PHASE_PLAYING;
    else
        s->phase = CE_PHASE_PICTURE;
    if (!game_restart)
        return;             /* no game was ever started */

    s->prisoner = current_nation;
    for (i = 0; i < CE_PRISONERS; i++)
    {
        s->shot[i] = (guy(i).state & STATE_SHOT) != 0;
        s->escaped[i] = p_event[i].escaped;
        s->in_solitary[i] = (guy(i).state & STATE_IN_PRISON) != 0;
        s->pursued[i] = (guy(i).state & STATE_IN_PURSUIT) != 0;
        s->face[i] = s->shot[i] ? PANEL_FACE_SHOT : s->escaped[i] ? PANEL_FACE_FREE :
            s->in_solitary[i] ? PANEL_FACE_IN_PRISON : 0xd5 + i;
    }
    s->item = selected_prop[current_nation];
    s->item_sprite = PANEL_PROPS_BASE + s->item;
    s->item_count = s->item ? props[current_nation][s->item] : 0;
    s->crawling = (prisoner_state & STATE_TUNNELING) != 0;
    s->sleeping = (prisoner_state & STATE_SLEEPING) != 0;
    s->stooging = (prisoner_state & STATE_STOOGING) != 0;
    s->running = (prisoner_speed != 1);
    s->can_pick_up = (over_prop != 0) && !s->crawling;
    s->can_sleep = s->sleeping || (!(prisoner_state & MOTION_DISALLOWED) && (current_room_index ==
        readword(fbuffer[LOADER], INITIAL_POSITION_BASE + 10*current_nation + 4)));
}

bool ce_copy_sprite(int sid, uint32_t* pixels, size_t max_pixels, int* w, int* h)
{
    int x, y;
    if (!running || sid < 0 || sid >= NB_SPRITES || (size_t)sprite[sid].w * sprite[sid].h > max_pixels)
        return false;
    *w = sprite[sid].w;
    *h = sprite[sid].h;
    for (y = 0; y < *h; y++)
        for (x = 0; x < *w; x++)
        {
            const uint8_t* p = sprite[sid].data + 2*(y*sprite[sid].corrected_w + x);
            uint32_t a = (p[1] >> 4) * 0x11u;
            /* premultiplied, as sprites are either opaque or fully transparent */
            pixels[y * *w + x] = a ? ((p[0] & 0xFu)*0x11u | (p[0] >> 4)*0x1100u | (p[1] & 0xFu)*0x110000u | a << 24) : 0;
        }
    return true;
}

/*
 * Title screen, suspend and resume
 */
void ce_new_game(void)
{
    if (running && intro)
        press(CE_BUTTON_ACTION);
}

bool ce_can_continue(void)
{
    struct stat st;
    return data_path != NULL && embed_stat(AUTOSAVE_NAME, &st) == 0 && st.st_size > 0;
}

bool ce_continue(void)
{
    bool ok;
    if (!running || !intro)
        return false;
    if (setjmp(fatal_jump))
    {
        running = false;
        return false;
    }
    mod_release();
    newgame_init();
    ok = load_game(AUTOSAVE_NAME);
    if (!ok)
    {   /* damaged, or from an incompatible version */
        embed_remove(AUTOSAVE_NAME);
        newgame_init();
    }
    picture_state = PICTURE_FADE_OUT_START;
    game_state = GAME_STATE_STATIC_PIC;
    last_key_used = 0;
    return ok;
}

bool ce_autosave(void)
{
    if (!running || intro || !game_restart)
        return false;
    if (game_over || game_won)
    {   /* nothing left to go back to */
        embed_remove(AUTOSAVE_NAME);
        return false;
    }
    /* Apply what the current event picture was about to do (e.g. go to solitary) */
    if (static_screen_func != NULL)
    {
        void (*f)(uint32_t) = static_screen_func;
        static_screen_func = NULL;
        f(static_screen_param);
    }
    return save_game(AUTOSAVE_NAME);
}

void embed_go_to_title(void)
{
    ce_autosave();
    game_state = GAME_STATE_INTRO | GAME_STATE_STATIC_PIC | GAME_STATE_PICTURE_LOOP;
    fade_value = 0.0f;
    static_screen(INTRO_SCREEN_START, NULL, 0);
}

/*
 * Options
 */
ce_scale ce_scale_mode(void)
{
    int mode = running ? opt_gl_smoothing : CE_SCALE_5XBR;
    return (mode < 0 || mode > CE_SCALE_5XBR) ? CE_SCALE_5XBR : (ce_scale)mode;
}

bool ce_haptics_enabled(void) { return running && opt_haptics; }
