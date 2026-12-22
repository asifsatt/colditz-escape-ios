/*
 *  Headless driver for the embedded engine (GPLv3+, see LICENSING.txt)
 *
 *  Reads commands from stdin, one per line:
 *    run N            advance by N 60ths of a second
 *    stick X Y        hold the stick
 *    tap X Y          tap at game coordinates
 *    press NAME       press and release a button
 *    new | continue | autosave | status
 *    save F | load F  engine savegame, bypassing the menus
 *    shot FILE        write a PPM screenshot
 *    audio N FILE     render N frames of sound as raw 16 bit stereo, print the peak
 *    fuzz SEED N      N steps of random play
 *    wild SEED N      same, but also hands out items and walks through random exits
 *    warp ROOM        move the current prisoner into a room, by one of its exits
 *    outside ROOM     walk out to the courtyard from the first room, starting at ROOM, that allows it
 *    give ITEM N      add items to the current prisoner's inventory
 *    shoot            shoot the current prisoner, as a guard would
 *    opendoor         look for a locked door nearby and start opening it
 *    legacysave F     write a savegame like v1.3 did
 *    expect KEY VALUE check a status field
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../low-level.h"
#include "../../colditz.h"
#include "../../graphics.h"
#include "../../game.h"
#include "../colditz_embed.h"
/* Test files are ours, not the engine's */
#undef fopen

static const char* button_name[CE_BUTTON_COUNT] = { "action", "cancel", "menu", "pause", "run", "sleep",
    "stooge", "pickup", "drop", "itemprev", "itemnext", "prisonerprev", "prisonernext", "p1", "p2", "p3", "p4" };

static void run(int n)
{
    int16_t buf[2*735];
    while (n-- > 0)
    {
        ce_advance(1.0/60.0);
        ce_audio_render(buf, 735);
        if (ce_error())
        {
            printf("ENGINE ERROR: %s\n", ce_error());
            exit(3);
        }
    }
}

static int field(const char* k)
{
    ce_status s;
    ce_get_status(&s);
    if (!strcmp(k, "phase")) return s.phase;
    if (!strcmp(k, "prisoner")) return s.prisoner;
    if (!strcmp(k, "item")) return s.item;
    if (!strcmp(k, "count")) return s.item_count;
    if (!strcmp(k, "pickup")) return s.can_pick_up;
    if (!strcmp(k, "sleep")) return s.can_sleep;
    if (!strcmp(k, "sleeping")) return s.sleeping;
    if (!strcmp(k, "running")) return s.running;
    if (!strcmp(k, "canContinue")) return ce_can_continue();
    if (!strcmp(k, "scale")) return ce_scale_mode();
    if (!strcmp(k, "haptics")) return ce_haptics_enabled();
    if (!strcmp(k, "killed")) return p_event[current_nation].killed;
    if (!strcmp(k, "kneeling")) return (prisoner_state & STATE_KNEELING) != 0;
    if (!strcmp(k, "keys")) return can_consume_key;
    if (!strcmp(k, "room")) return current_room_index;
    if (!strcmp(k, "hour")) return hours_digit_h*10 + hours_digit_l;
    printf("unknown field %s\n", k);
    exit(2);
}

void prisoner_killed(uint32_t p);
extern uint8_t hours_digit_h, hours_digit_l, minutes_digit_h, minutes_digit_l, palette_index;
extern uint32_t next_timed_event_ptr, authorized_ptr;
extern uint64_t last_ctime, last_atime, last_ptime;
extern bool can_consume_key;

static void shoot(void)
{
    guy(current_nation).state = STATE_SHOT|STATE_ANIMATED;
    guy(current_nation).animation.end_of_ani_parameter = current_nation;
    guy(current_nation).animation.end_of_ani_function = prisoner_killed;
    guy(current_nation).animation.index = SHOT_ANI;
    guy(current_nation).animation.framecount = 0;
}

/* Walk around with every key until a door starts opening */
static bool open_door(void)
{
    static const int key[3] = { ITEM_LOCKPICK, ITEM_KEY_ONE, ITEM_KEY_TWO };
    static const int dir[8][2] = { {0,-1}, {-1,-1}, {1,-1}, {-1,0}, {1,0}, {0,1}, {1,1}, {-1,1} };
    int i, j;
    srand(7);
    for (i = 0; i < 600; i++)
    {
        int d = rand() % 8;
        ce_set_stick((float)dir[d][0], (float)dir[d][1]);
        for (j = 0; j < 12; j++)
        {
            int k = key[j % 3];
            props[current_nation][k] = 5;
            selected_prop[current_nation] = k;
            ce_set_button(CE_BUTTON_ACTION, true);
            ce_set_button(CE_BUTTON_ACTION, false);
            run(4);
            if (!can_consume_key)
            {
                ce_set_stick(0, 0);
                return true;
            }
        }
    }
    ce_set_stick(0, 0);
    return false;
}

static void legacy_save(const char* path)
{
#define W1(x) fwrite(&x, sizeof(x), 1, f)
    FILE* f = fopen(path, "wb");
    int i;
    W1(current_nation); W1(palette_index); W1(hours_digit_h); W1(hours_digit_l); W1(minutes_digit_h); W1(minutes_digit_l);
    W1(next_timed_event_ptr); W1(authorized_ptr); W1(game_time); W1(last_ctime); W1(last_atime); W1(last_ptime);
    fwrite(guybrush, sizeof(guybrush), 1, f);
    fwrite(p_event, sizeof(p_event[0]), NB_NATIONS, f);
    fwrite(selected_prop, 1, NB_NATIONS, f);
    fwrite(props, 1, NB_NATIONS*NB_PROPS, f);
    for (i = 0; i < NB_FILES_TO_SAVE; i++) fwrite(fbuffer[i], 1, fsize[i], f);
    fclose(f);
}

static uint16_t exit_target(int room, int i)
{
    return readword(fbuffer[ROOMS], ROOMS_EXITS_BASE + (room << 4) + 2*i);
}

/* Go through a random exit of the current room, like a prisoner with all the keys would */
static void random_exit(void)
{
    int i, first = rand() % 8;
    if (in_tunnel || is_outside || !(prisoner_state == 0 || prisoner_state == STATE_MOTION))
        return;
    for (i = 0; i < 8; i++)
    {
        uint16_t t = exit_target(current_room_index, (first + i) % 8);
        /* only take exits that lead outside, or have a way back */
        if (t != 0 && ((t & 0x8000) || (t < ROOM_TUNNEL && exit_target(t, (first + i) % 8) == current_room_index)))
        {
            switch_room((int16_t)((first + i) % 8 + 1), false);
            return;
        }
    }
}

/* Enter a given room from one of its neighbours */
static bool warp(int room)
{
    int i, j;
    for (i = 0; i < ROOM_TUNNEL; i++)
        for (j = 0; j < 8; j++)
            if (exit_target(i, j) == room && exit_target(room, j) == i)
            {
                current_room_index = (uint16_t)i;
                switch_room((int16_t)(j + 1), false);
                return true;
            }
    return false;
}

static bool outside(int room)
{
    int j;
    for (; room < ROOM_TUNNEL; room++)
        for (j = 0; j < 8; j++)
            if (exit_target(room, j) & 0x8000)
            {
                current_room_index = (uint16_t)room;
                switch_room((int16_t)(j + 1), false);
                return true;
            }
    return false;
}

static void fuzz(unsigned seed, int n, bool wild)
{
    /* weighted towards actually playing */
    static const ce_button b[] = { CE_BUTTON_ACTION, CE_BUTTON_ACTION, CE_BUTTON_ACTION, CE_BUTTON_RUN,
        CE_BUTTON_PICK_UP, CE_BUTTON_PICK_UP, CE_BUTTON_DROP, CE_BUTTON_ITEM_NEXT, CE_BUTTON_ITEM_PREV,
        CE_BUTTON_PRISONER_1, CE_BUTTON_PRISONER_2, CE_BUTTON_PRISONER_3, CE_BUTTON_PRISONER_4,
        CE_BUTTON_PRISONER_NEXT, CE_BUTTON_STOOGE, CE_BUTTON_SLEEP, CE_BUTTON_PAUSE, CE_BUTTON_MENU };
    int phases[6] = { 0 }, saves = 0, i;
    ce_status s;
    srand(seed);
    for (i = 0; i < n; i++)
    {
        int r = rand() % 1000;
        if (wild && ce_error() == NULL)
        {
            ce_get_status(&s);
            if (s.phase == CE_PHASE_PLAYING && rand() % 200 == 0) random_exit();
            if (s.phase == CE_PHASE_PLAYING && rand() % 400 == 0) props[current_nation][1 + rand() % 13] += 1;
        }
        ce_get_status(&s);
        phases[s.phase]++;
        if (s.phase == CE_PHASE_TITLE)
        {
            if (r < 20 && ce_can_continue()) ce_continue();
            else if (r < 40) ce_new_game();
        }
        else if (r < 25) ce_set_stick((float)(rand()%3 - 1), (float)(rand()%3 - 1));
        else if (r < 60)
        {
            ce_button k = b[rand() % (sizeof(b)/sizeof(b[0]))];
            ce_set_button(k, true);
            ce_set_button(k, false);
        }
        else if (r < 66) ce_tap((float)(rand() % 480), (float)(rand() % 272));
        else if (r < 67) saves += ce_autosave();
        run(1);
    }
    printf("fuzz %u: title %d, playing %d, picture %d, paused %d, menu %d, ended %d, autosaves %d\n", seed,
        phases[0], phases[1], phases[2], phases[3], phases[4], phases[5], saves);
}

int main(int argc, char** argv)
{
    char line[256], a[128], c[128];
    float x, y;
    int n, i;
    unsigned seed;

    if (argc < 3)
    {
        printf("usage: %s <game data dir> <user dir>\n", argv[0]);
        return 2;
    }
    if (!ce_init(argv[1], argv[2], 1))
    {
        printf("init failed: %s\n", ce_error());
        return 1;
    }
    while (fgets(line, sizeof(line), stdin))
    {
        if (line[0] == '#' || line[0] == '\n') continue;
        if (sscanf(line, "run %d", &n) == 1) run(n);
        else if (sscanf(line, "stick %f %f", &x, &y) == 2) ce_set_stick(x, y);
        else if (sscanf(line, "tap %f %f", &x, &y) == 2) { ce_tap(x, y); run(6); }
        else if (sscanf(line, "fuzz %u %d", &seed, &n) == 2) fuzz(seed, n, false);
        else if (sscanf(line, "wild %u %d", &seed, &n) == 2) fuzz(seed, n, true);
        else if (sscanf(line, "warp %d", &n) == 1) printf("warp %d: %d\n", n, warp(n));
        else if (sscanf(line, "outside %d", &n) == 1) printf("outside: %d\n", outside(n));
        else if (sscanf(line, "give %d %d", &i, &n) == 2) { props[current_nation][i] += n; selected_prop[current_nation] = i; }
        else if (sscanf(line, "press %127s", a) == 1)
        {
            for (i = 0; i < CE_BUTTON_COUNT; i++)
                if (!strcmp(a, button_name[i])) { ce_set_button((ce_button)i, true); ce_set_button((ce_button)i, false); break; }
            if (i == CE_BUTTON_COUNT) { printf("unknown button %s\n", a); return 2; }
            run(6);
        }
        else if (!strncmp(line, "opendoor", 8)) { if (!open_door()) { printf("FAIL: no door found\n"); return 1; } printf("opening a door in room %d\n", current_room_index); }
        else if (!strncmp(line, "shoot", 5)) shoot();
        else if (sscanf(line, "legacysave %127s", a) == 1) legacy_save(a);
        else if (!strncmp(line, "new", 3)) ce_new_game();
        else if (!strncmp(line, "continue", 8)) printf("continue: %d\n", ce_continue());
        else if (!strncmp(line, "autosave", 8)) printf("autosave: %d\n", ce_autosave());
        else if (sscanf(line, "save %127s", a) == 1) printf("save: %d\n", save_game(a));
        else if (sscanf(line, "load %127s", a) == 1) printf("load: %d\n", load_game(a));
        else if (sscanf(line, "shot %127s", a) == 1)
        {
            const uint32_t* p = ce_frame();
            FILE* f = fopen(a, "wb");
            fprintf(f, "P6 %d %d 255\n", CE_WIDTH, CE_HEIGHT);
            for (i = 0; i < CE_WIDTH*CE_HEIGHT; i++) fwrite(&p[i], 1, 3, f);
            fclose(f);
        }
        else if (sscanf(line, "audio %d %127s", &n, a) == 2)
        {
            int16_t* buf = malloc((size_t)n*4);
            int peak = 0;
            FILE* f = fopen(a, "wb");
            ce_audio_render(buf, (unsigned)n);
            for (i = 0; i < 2*n; i++) if (abs(buf[i]) > peak) peak = abs(buf[i]);
            fwrite(buf, 4, (size_t)n, f);
            fclose(f);
            free(buf);
            printf("audio peak: %d\n", peak);
        }
        else if (sscanf(line, "expect %127s %127s", a, c) == 2)
        {
            int v = field(a);
            if (v != atoi(c)) { printf("FAIL: %s is %d, expected %s\n", a, v, c); return 1; }
        }
        else if (!strncmp(line, "status", 6))
        {
            ce_status s;
            ce_get_status(&s);
            printf("phase %d prisoner %d item %d x%d pickup %d sleep %d running %d pursued %d%d%d%d\n", s.phase, s.prisoner,
                s.item, s.item_count, s.can_pick_up, s.can_sleep, s.running, s.pursued[0], s.pursued[1], s.pursued[2], s.pursued[3]);
        }
        else { printf("unknown command: %s", line); return 2; }
        fflush(stdout);
    }
    return 0;
}
