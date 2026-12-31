/* Bloody Roar 3 modding API, in plain C. This is the only header a mod needs.
 *
 * A mod is a folder in mods/ with a mod.ini (name=, version=, author=, description=, dll=) and a .dll that exports
 * br3_mod_init. A mod that only replaces files of the game needs no .dll, just a folder "files". The table only grows: new functions come at the end and the version goes up. Check api->version
 * before you use something newer than the version you built with.
 *
 * Threads: on_frame, hooks, on_hit, on_damage, on_match, on_screen, on_file, on_camera, on_sound,
 * on_pad and call_game answers run on the game's thread.
 * on_draw and on_menu run on the window's thread, at the same time as the game. */
#ifndef BR3_MOD_API_H
#define BR3_MOD_API_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BR3_MOD_API_VERSION 8 /* 1: everything up to ui_same_line. 2: fights. 3: files. 4: camera, sound, effects, pads, HUD. 5: own motions. 6: text boxes and panels. 7: drawing inside the game. 8: more memory, the select screen, submenus */

#if defined(_WIN32)
#define BR3_MOD_EXPORT __declspec(dllexport)
#else
#define BR3_MOD_EXPORT __attribute__((visibility("default")))
#endif

/* ---- Hooks ---- */
typedef struct br3_call br3_call; /* one call of a game function */

#define BR3_REG_V0 2 /* what a function gives back */
#define BR3_REG_A0 4 /* values 1 to 4 are registers 4 to 7, values 5 to 8 are 8 to 11 */
#define BR3_REG_SP 29
#define BR3_REG_RA 31

#define BR3_HOOK_CONTINUE 0 /* run the game's function */
#define BR3_HOOK_SKIP 1     /* do not run it; set register 2 first if it gives something back */

typedef int (*br3_before_fn)(br3_call *call, void *user);
typedef void (*br3_after_fn)(br3_call *call, void *user);
typedef void (*br3_done_fn)(uint64_t result, void *user);
typedef void (*br3_frame_fn)(uint64_t frame, void *user);
typedef void (*br3_draw_fn)(void *user);

/* Red, green, blue and opacity, 0 to 255 each. */
#define BR3_RGBA(r, g, b, a) ((uint32_t)(r) | ((uint32_t)(g) << 8) | ((uint32_t)(b) << 16) | ((uint32_t)(a) << 24))

/* ---- Screens ---- */
#define BR3_SCREEN_START 1 /* memory card, company movies, legal text */
#define BR3_SCREEN_OPENING 2
#define BR3_SCREEN_TITLE 3
#define BR3_SCREEN_DEMO 4
#define BR3_SCREEN_MAKERS 5
#define BR3_SCREEN_GAME 6 /* select screens, fights, ending */
#define BR3_SCREEN_WATCH 7
#define BR3_SCREEN_VIEWERS 9

#define BR3_KIND_NONE 0
#define BR3_KIND_TITLE 1 /* title and demo */
#define BR3_KIND_ARCADE 2
#define BR3_KIND_VERSUS 3
#define BR3_KIND_PRACTICE 4
#define BR3_KIND_SURVIVAL 5
#define BR3_KIND_CPU_BATTLE 6

typedef struct br3_screen
{
    int32_t screen;     /* BR3_SCREEN_* */
    int32_t kind;       /* BR3_KIND_* */
    int32_t paused;     /* 1 while a pause menu is open */
    int32_t extra_mode; /* 0 none, 1 sudden death, 2 no guard, 3 highest difficulty, 4 knock down, 5 high speed, 6 low speed,
                           7 hyper beast, 8 sumo wrestling */
} br3_screen;
typedef void (*br3_screen_fn)(const br3_screen *now, const br3_screen *before, void *user);

/* ---- Fights ---- */
#define BR3_MATCH_NONE 0       /* no fight */
#define BR3_MATCH_WAITING 1    /* there are fighters, but the round is not running */
#define BR3_MATCH_FIGHTING 2   /* the round is running */
#define BR3_MATCH_ROUND_OVER 3 /* somebody won the round, or it was a draw */

typedef struct br3_match
{
    int32_t state;         /* BR3_MATCH_* */
    int32_t replay;        /* 1 while the end of the round is shown again. The game really fights it again, so hits and
                              damage are reported again too. Change them in the same way, or it goes differently */
    int32_t round;         /* 1 for the first, 0 for the deciding round after a draw */
    int32_t rounds_to_win;
    int32_t time_left;     /* in pictures, 60 are a second; -1 without a limit */
    int32_t stage;
    int32_t winner;        /* of the round that is over: 0 or 1, -1 for nobody */
    int32_t match_winner;  /* of the whole match: 0 or 1, -1 as long as nobody has won it */
    uint32_t address;      /* the round's data in the game's memory, 0 if there is none */
} br3_match;
typedef void (*br3_match_fn)(const br3_match *now, const br3_match *before, void *user);

#define BR3_FIGHTER_ALICE 1
#define BR3_FIGHTER_BAKURYU 2
#define BR3_FIGHTER_BUSUZIMA 3
#define BR3_FIGHTER_GADO 4
#define BR3_FIGHTER_JENNY 5
#define BR3_FIGHTER_LONG 6
#define BR3_FIGHTER_SHINA 7
#define BR3_FIGHTER_SHENLONG 8
#define BR3_FIGHTER_XION 9
#define BR3_FIGHTER_STUN 10
#define BR3_FIGHTER_URIKO 11
#define BR3_FIGHTER_YUGO 12
#define BR3_FIGHTER_KOHRYU 13
#define BR3_FIGHTER_URANUS 14

#define BR3_FORM_HUMAN 0
#define BR3_FORM_BEAST 2
#define BR3_FORM_SUPER_BEAST 3

#define BR3_GAUGE_BAR 7680  /* one full bar */
#define BR3_GAUGE_MAX 15359 /* two bars */

typedef struct br3_fighter
{
    int32_t player;    /* 0 or 1 */
    int32_t character; /* BR3_FIGHTER_* */
    int32_t costume;
    int32_t computer;  /* 1 if the computer plays him */
    int32_t form;      /* BR3_FORM_*, 1 if a mod or the game uses the first beast form */
    int32_t out;       /* 1 when he was knocked out. With life 0 he can still stand */
    int32_t life;      /* what is left, 0 to life_max. The game itself counts the damage instead */
    int32_t life_max;
    int32_t damage;    /* taken so far, also 0 to life_max */
    int32_t gauge;     /* 0 to BR3_GAUGE_MAX */
    int32_t gauge_gone; /* 1 when a super beast has used it up */
    int32_t rounds_lost;
    int32_t animation;
    int32_t attack;    /* number of the attack */
    uint32_t doing;    /* what he does, BR3_DOING_* and more, see documentation/game/fighter-values.md */
    float x, y, z;
    uint32_t address;  /* the fighter in the game's memory */
} br3_fighter;

#define BR3_DOING_CROUCH 0x10u
#define BR3_DOING_AIR 0x800u
#define BR3_DOING_IS_HIT 0x8000u
#define BR3_DOING_LIES 0x30000u
#define BR3_DOING_IS_THROWN 0x100000u
#define BR3_DOING_CHANGES_FORM 0x1000000u
#define BR3_DOING_GUARD 0x10000000u
#define BR3_DOING_THROW 0x40000000u
#define BR3_DOING_ATTACK 0x80000000u

/* For fighter_set */
#define BR3_VALUE_LIFE 0     /* what is left, 1 to life_max. 0 knocks him out, only while the round is running */
#define BR3_VALUE_LIFE_MAX 1 /* 1 to 100000. Goes back to normal in the next match */
#define BR3_VALUE_GAUGE 2    /* 0 to BR3_GAUGE_MAX */
/* For match_set */
#define BR3_MATCH_TIME_LEFT 0     /* in pictures, 0 to 5999. -1 takes the limit away */
#define BR3_MATCH_ROUNDS_TO_WIN 1 /* 1 to 5. Goes back to the options with the next game */

typedef struct br3_hit
{
    int32_t attacker, defender; /* players, 0 or 1 */
    int32_t guarded;            /* 1 if he guarded it */
    int32_t attack;             /* number of the attack */
    int32_t hits;               /* hits in a row, 1 for the first */
    int32_t damage;             /* you may change it. A guarded hit has 0, or a little if the attacker is a beast */
} br3_hit;
typedef void (*br3_hit_fn)(br3_hit *hit, void *user);

typedef struct br3_damage
{
    int32_t player;  /* who loses life, 0 or 1 */
    int32_t guarded; /* 1 if it got through a guard. That cannot knock him out */
    int32_t damage;  /* you may change it; 0 takes nothing. Extra modes with other damage change it after this */
} br3_damage;
typedef void (*br3_damage_fn)(br3_damage *damage, void *user);

/* ---- Files ---- */
/* Names are like "chr/yug/0000.ti". Big or small letters and / or \ make no difference. */
typedef struct br3_file
{
    const char *name; /* in small letters, with / */
    uint32_t address; /* where it is in the game's memory now. You may change it there */
    uint32_t size;    /* in bytes, 0 if it is not known */
    int32_t replaced; /* 1 if it came from a mod */
} br3_file;
typedef void (*br3_file_fn)(const br3_file *file, void *user);

/* ---- Camera ---- */
typedef struct br3_camera
{
    float x, y, z;          /* where it is. The game counts in centimeters, and up is below 0 */
    float to_x, to_y, to_z; /* what it looks at */
    float angle;            /* how much you see, in degrees. A bigger one looks further away */
    float tilt;             /* leans the picture to one side, in degrees */
    int32_t jump;           /* 1 goes there at once. Otherwise it moves there softly */
    int32_t kind;           /* 0 moved with the controller, 1 stands still, 2 a script moves it, 3 follows the fight. Only to read */
} br3_camera;
typedef void (*br3_camera_fn)(br3_camera *camera, void *user);

/* ---- Sound ---- */
#define BR3_SOUND_EFFECT 0      /* starts an effect */
#define BR3_SOUND_EFFECT_STOP 1 /* number -1 stops all */
#define BR3_SOUND_MUSIC 2       /* starts music */
#define BR3_SOUND_MUSIC_STOP 3
#define BR3_SOUND_MUSIC_HOLD 4
#define BR3_SOUND_MUSIC_GO_ON 5
#define BR3_SOUND_MUSIC_FADE 6 /* stops it slowly */
typedef struct br3_sound
{
    int32_t what;   /* BR3_SOUND_* */
    int32_t number; /* you may change it */
    int32_t skip;   /* set it to 1 and nothing happens */
} br3_sound;
typedef void (*br3_sound_fn)(br3_sound *sound, void *user);

/* ---- Effects ---- */
#define BR3_EFFECT_BLOOD 0x06
#define BR3_EFFECT_HIT 0x0A   /* the flash of a hit */
#define BR3_EFFECT_GUARD 0x0B /* a guarded hit */
#define BR3_EFFECT_SPARKS 0x13
#define BR3_EFFECT_BREAK 0x15 /* a broken guard */
#define BR3_EFFECT_GAUGE 0x16 /* the beast gauge is full */
typedef struct br3_effect
{
    int32_t number;         /* BR3_EFFECT_* or another number of the game */
    int32_t player;         /* the fighter it belongs to, 0 or 1 */
    float x, y, z;
    float dir_x, dir_y, dir_z; /* where it goes to, 1 long */
    int32_t strength;       /* 0 to 60, for hits */
} br3_effect;

/* ---- Controllers ---- */
#define BR3_PAD_L2 0x0001u
#define BR3_PAD_R2 0x0002u
#define BR3_PAD_L1 0x0004u
#define BR3_PAD_R1 0x0008u
#define BR3_PAD_TRIANGLE 0x0010u
#define BR3_PAD_CIRCLE 0x0020u
#define BR3_PAD_CROSS 0x0040u
#define BR3_PAD_SQUARE 0x0080u
#define BR3_PAD_SELECT 0x0100u
#define BR3_PAD_L3 0x0200u
#define BR3_PAD_R3 0x0400u
#define BR3_PAD_START 0x0800u
#define BR3_PAD_UP 0x1000u
#define BR3_PAD_RIGHT 0x2000u
#define BR3_PAD_DOWN 0x4000u
#define BR3_PAD_LEFT 0x8000u
typedef struct br3_pad
{
    uint32_t held;     /* BR3_PAD_* */
    uint32_t pressed;  /* since this picture */
    uint32_t released; /* since this picture */
    float left_x, left_y, right_x, right_y; /* sticks, -1 to 1. Right and down are above 0 */
} br3_pad;
typedef void (*br3_pad_fn)(int player, br3_pad *pad, void *user);

/* ---- The bars and texts of a fight ---- */
#define BR3_HUD_LIFE 0   /* life bar */
#define BR3_HUD_GAUGE 1  /* beast gauge and what is written at it */
#define BR3_HUD_NAME 2
#define BR3_HUD_ROUNDS 3 /* the lamps for won rounds */
#define BR3_HUD_TEXT 4   /* the line at the top: stage and time, PRESS START BUTTON */
#define BR3_HUD_TIMER 5  /* belongs to nobody */
#define BR3_HUD_CALL 6   /* ROUND 1, FIGHT, K.O. Belongs to nobody */

/* ---- Drawing inside the game ---- */
typedef struct br3_corner /* of a triangle */
{
    float x, y;     /* the picture of the game has 640 x 448 */
    uint32_t color; /* BR3_RGBA. With an image, 255 leaves it as it is */
    float u, v;     /* place in the image, 0 to 1 from its top left */
} br3_corner;

typedef struct br3_model_place
{
    /* Meters. On a fighter: to its right, up and forward from the bone, as if it stood straight. In the stage: x, y (up), z */
    float x, y, z;
    float turn_x, turn_y, turn_z; /* degrees: nods forward, turns around, leans to the side */
    float size;                   /* 1 is as in the file */
    int32_t hidden;
    int32_t not_beast; /* 1: not while the fighter is a beast */
    uint32_t color;    /* BR3_RGBA, white leaves it as it is */
} br3_model_place;

/* ---- Shapes in the stage ---- */
typedef struct br3_scene_corner
{
    float x, y, z; /* meters, y goes up */
    uint32_t color;
    float u, v;
} br3_scene_corner;

/* ---- Menus ---- */
enum
{
    BR3_MENU_PAUSE = 1, /* of fights and of practice */
    BR3_MENU_MAIN,      /* the title screen's. Lines of mods are in the list that R2 opens */
    BR3_MENU_OPTIONS    /* the game's options. Lines of mods are on its page MOD OPTIONS */
};
enum /* what happens after your function */
{
    BR3_AFTER_NOTHING, /* a line of the game does what it always does, one of yours leaves the menu open */
    BR3_AFTER_STAY,    /* nothing more, the menu stays open */
    BR3_AFTER_CLOSE    /* the pause menu closes. On the title screen: all pages of mods close */
};
typedef int (*br3_item_fn)(int item, void *user); /* on the game's thread */

/* ---- The functions ---- */
typedef struct br3_mod_api
{
    uint32_t size;       /* of this table in the running game */
    uint32_t version;    /* BR3_MOD_API_VERSION of the running game */
    const char *game_id; /* "SLUS_202.12" */
    const char *mod_dir; /* the mod's folder, UTF-8, with a separator at the end */

    void (*log)(const char *text); /* any thread */

    /* The PS2's memory, ram_size bytes: 32 MB, or more after game_memory. read and write check the address and return 0 if it is wrong. */
    uint8_t *ram;
    uint32_t ram_size;
    int (*read)(uint32_t address, void *to, uint32_t size);
    int (*write)(uint32_t address, const void *from, uint32_t size);

    /* Everything called on_... and hook_... works only inside br3_mod_init. Returns 1 if it worked. */
    int (*on_frame)(br3_frame_fn fn, void *user); /* once for every picture of the game */

    /* Several mods can hook the same function. The first SKIP wins, and hook_after is not run then. */
    int (*hook_before)(uint32_t address, br3_before_fn fn, void *user);
    int (*hook_after)(uint32_t address, br3_after_fn fn, void *user);
    uint64_t (*get_reg)(const br3_call *call, int reg);
    void (*set_reg)(br3_call *call, int reg, uint64_t value);
    float (*get_float)(const br3_call *call, int reg);
    void (*set_float)(br3_call *call, int reg, float value);
    uint64_t (*call_arg)(const br3_call *call, int index); /* value 0 to 7 as it was at the start, also in hook_after */
    uint32_t (*call_address)(const br3_call *call);

    /* Runs a function of the game at its next safe moment, with up to 8 values. done (may be 0) gets the result.
     * Game thread only. Do not call functions that wait for a file or the next picture. */
    int (*call_game)(uint32_t address, const uint64_t *args, int count, br3_done_fn done, void *user);

    /* on_draw: for every picture of the window. on_menu: while the mod is open in F2, Mods. */
    int (*on_draw)(br3_draw_fn fn, void *user);
    int (*on_menu)(br3_draw_fn fn, void *user);
    /* Only in on_draw and on_menu. Places are pixels of the window from the top left. */
    void (*screen_size)(float *width, float *height);
    void (*draw_rect)(float x, float y, float width, float height, uint32_t color, float thickness); /* 0 fills it */
    void (*draw_line)(float x1, float y1, float x2, float y2, uint32_t color, float thickness);
    void (*draw_text)(float x, float y, uint32_t color, float size, const char *text); /* size 0 is the normal one */
    /* Only in on_menu. */
    void (*ui_text)(const char *text);
    int (*ui_button)(const char *label);               /* 1 when it was clicked */
    int (*ui_checkbox)(const char *label, int *value); /* 1 when it was changed */
    int (*ui_slider_int)(const char *label, int *value, int min, int max);
    int (*ui_slider_float)(const char *label, float *value, float min, float max);
    void (*ui_same_line)(void);

    /* ---- Version 2: fights ----
     * Pass sizeof of your struct as size. get_match and get_fighter give 0 when there is no fight.
     * From on_draw and on_menu, fighter_set and match_set are done at the next picture of the game. */
    int (*get_screen)(br3_screen *screen, uint32_t size);
    int (*get_match)(br3_match *match, uint32_t size);
    int (*get_fighter)(int player, br3_fighter *fighter, uint32_t size);
    int (*fighter_set)(int player, int value, int number); /* BR3_VALUE_* */
    int (*match_set)(int value, int number);               /* BR3_MATCH_TIME_LEFT, BR3_MATCH_ROUNDS_TO_WIN */
    int (*on_screen)(br3_screen_fn fn, void *user);
    int (*on_match)(br3_match_fn fn, void *user);   /* when state, round, replay or match_winner changes */
    int (*on_hit)(br3_hit_fn fn, void *user);       /* a punch, kick or weapon hits or is guarded. Not for throws */
    int (*on_damage)(br3_damage_fn fn, void *user); /* somebody is about to lose life: hits, throws and everything else */

    /* ---- Version 3: files ----
     * Everything in IMAGE00.DAT can be replaced, and new files can be added. Not music and movies.
     * It counts from the next time the game loads the file; for most files that is the next fight.
     * replace_... only on the game's thread or in br3_mod_init. They give 0 if it did not work. */
    int (*replace_file)(const char *game_name, const char *file); /* a file of the mod's folder. 0 takes it back */
    int (*replace_file_data)(const char *game_name, const void *data, uint32_t size); /* a copy is kept. 0 takes it back */
    /* The game's own file, as it is on the disc. Gives its size, 0 if there is none. to = 0 only asks for the size. Any thread */
    uint32_t (*read_file)(const char *game_name, void *to, uint32_t size);
    int (*on_file)(br3_file_fn fn, void *user); /* the game has just loaded a file */

    /* ---- Version 4: camera, sound, effects, controllers, HUD ----
     * What starts or changes something works on both threads, but not in br3_mod_init. hud_... works everywhere. */
    int (*get_camera)(br3_camera *camera, uint32_t size); /* as it is on the screen now. 0 without a fight */
    /* For every picture of a fight, with what the game wants. Change it, and you see that instead. The game itself does not notice */
    int (*on_camera)(br3_camera_fn fn, void *user);
    int (*camera_shake)(int strength); /* a normal hit has 10 to 40 */

    int (*play_sound)(int number); /* place * 0x100 + number in the set, see documentation/game/sound.md */
    int (*stop_sound)(int number); /* -1 stops all */
    int (*play_music)(int number);
    int (*stop_music)(int slowly);
    int (*hold_music)(int hold);   /* 0 goes on */
    int (*on_sound)(br3_sound_fn fn, void *user); /* the game or a mod wants a sound or music */

    int (*play_effect)(const br3_effect *effect, uint32_t size); /* only in a fight */
    int (*stop_effects)(void);

    int (*get_pad)(int player, br3_pad *pad, uint32_t size);
    /* The controllers were read. Change held and the sticks, and the game takes that; pressed and released follow by themselves */
    int (*on_pad)(br3_pad_fn fn, void *user);

    /* player 0, 1, or -1 for both. Several mods add up. When a mod stops, its changes are gone. */
    int (*hud_show)(int part, int player, int show);
    int (*hud_move)(int part, int player, float x, float y); /* from its normal place. The picture has 640 x 448 */

    /* ---- Version 5: motions of your own. Both threads, but not in br3_mod_init. Only in a fight ----
     * file: a .mot file in the mod's folder, number: one of its motions. blend: seconds from the pose before, 0 as the motion says.
     * loop 0: when it is over, the fighter goes on with what he did before. It also ends when he does something else.
     * Gives 0 if the file does not have it or there is no fight. */
    int (*play_motion)(int player, const char *file, int number, float blend, int loop);
    int (*stop_motion)(int player); /* only what play_motion has started */

    /* ---- Version 6: more for windows ---- */
    int (*ui_text_box)(const char *label, char *text, uint32_t size); /* in on_menu and ui_panel. 1 when changed */
    /* Only in on_draw: a small window with that title, first at x, y. fill runs at once, and all ui_... functions work in it */
    int (*ui_panel)(const char *title, float x, float y, br3_draw_fn fill, void *user);

    /* ---- Version 7: drawing inside the game. Game thread only ----
     * This becomes a part of the game's own picture: it has the game's points and is on pictures of the game too. */
    int (*on_picture)(br3_draw_fn fn, void *user); /* for every picture of the game. Only in here picture_... work */
    int (*picture_triangles)(const br3_corner *corners, int count, int image); /* three corners each. image 0: only colors */
    /* With the game's own letters. size: how high a line is. align: x is 0 the left end, 1 the middle, 2 the right end. Gives the width */
    float (*picture_text)(float x, float y, const char *text, uint32_t color, float size, int align);
    float (*picture_text_width)(const char *text, float size);
    /* A .png of the mod's folder. Bigger than 256 x 256 is made smaller. 0: that did not work, the log says why. Also in br3_mod_init */
    int (*load_image)(const char *file);
    /* An .obj of the mod's folder, with its .mtl and .png pictures. 1 unit is a meter, up is Y, the front looks to Z.
     * player 0 or 1: hangs on that bone. player -1: stands in the stage. Until the fight is left. Gives its number, 0 did not work */
    int (*model_add)(int player, int bone, const char *file);
    int (*model_set)(int model, const br3_model_place *place, uint32_t size);
    int (*model_remove)(int model);

    /* One more line in the pause menus of fights and practice, behind the game's own. At most 6 of all mods. fn runs on the game's
     * thread when it is chosen; the menu stays open until resume. Only in br3_mod_init */
    int (*pause_item)(const char *name, br3_draw_fn fn, void *user);
    int (*resume)(void); /* closes the pause menu */

    /* Names of files that begin with "to" are taken from the ones that begin with "from", unless a mod has a file for them. So a copy of
     * a whole folder needs only what is different: copy_files("stg/006/", "stg/010/"). Also in br3_mod_init */
    int (*copy_files)(const char *from, const char *to);

    /* New ones, as copies of one of the game's: stage 1 to 9, costume 0 to 2, fighter 1 to 14. Then replace the files that are different.
     * They give the number: stages from 10 on ("stg/010/..."), costumes 3 to 9 ("chr/yug/0300.ttm" is 3, "0310" his beast), fighters from
     * 15 on ("chr/015/..."). Everybody finds them on the select screens with R2. 0: it did not work. Only in br3_mod_init */
    int (*add_stage)(const char *name, int copy_of);
    int (*add_costume)(const char *name, int fighter, int copy_of);
    int (*add_fighter)(const char *name, int copy_of);
    /* In a fight an added fighter has the number of the one he is a copy of. This gives his own, 0 if he is none */
    int (*added_fighter)(int player);

    /* More for on_menu and ui_panel, on the window's thread. */
    int (*ui_dropdown)(const char *label, const char *const *names, int count, int *value); /* 1 when changed */
    int (*ui_tabs)(const char *id, const char *const *names, int count, int *value);                        /* value is the one that is open */
    void (*ui_copy)(const char *text);                                                      /* puts it into the clipboard */
    /* The mouse beside all windows, also in on_draw: how far it went since the last picture, the wheel, and the buttons 1 left, 2 right,
     * 4 middle, 8 it is over the picture. 0 while it is over a window */
    int (*mouse)(float *right, float *down, float *wheel);

    /* A line in a list that R2 opens on the title screen's menus. fn runs on the game's thread. Only in br3_mod_init */
    int (*main_item)(const char *name, br3_draw_fn fn, void *user);

    /* A line on the page MOD OPTIONS, in the game's options. value(user, 0, 0) gives what it is now, value(user, 1, to) sets it to one from
     * least to most. names has a word for each of them, or is NULL for numbers. least == most: only something to press. Only in br3_mod_init */
    int (*option_item)(const char *name, int least, int most, const char *const *names, int (*value)(void *user, int set, int to), void *user);

    /* Sounds of your own: .wav, .ogg, .mp3 or .flac in the mod's folder. 0: it did not work, the log says why. Also in br3_mod_init */
    int (*load_sound)(const char *file);
    /* volume 1 is as it is, together with the volume of effects in the options. The same one can play up to 4 times at once */
    int (*play_own_sound)(int sound, float volume, int loop);
    int (*stop_own_sound)(int sound);

    /* ---- Version 8 ----
     * How much memory the PS2 has, in MB: 32 in the real one, 256 at most. The biggest wish of all mods counts. Only in br3_mod_init;
     * 0 only asks, everywhere. Gives how much it is. */
    int (*game_memory)(int megabytes);
    int (*free_memory)(int *biggest); /* bytes that are free now, and the biggest piece (may be NULL) */

    /* The screen where fighters are chosen. Its grid has no room for new ones: the frame and the small portraits are painted together. Added
     * fighters are in the list that R2 opens.
     * A slot: one of the game's fighters, 1 to 14, under another name, with a costume (-1: any) and with fighter_health for its number. It is on
     * no list; a mod makes a fight with its number, as for an added fighter. Gives the number, 0: it did not work. Only in br3_mod_init */
    int (*slot_add)(const char *name, int fighter, int costume);
    int (*fighter_lock)(int fighter, int how); /* 1 to 14. how: 0 as in the save, 1 can be chosen, 2 cannot. From the next select screen on, the save stays as it is */
    int (*fighter_health)(int fighter, int percent); /* 1 to 1000 percent of what everybody has, added fighters too. From the next fight on */
    int (*get_cursor)(int player); /* the fighter the player is looking at, 1 to 14. 0: he is not choosing */

    /* Menus. Menus and lines have numbers; new ones only in br3_mod_init, everything else at any time on the game's thread.
     * The game's lines on the title screen are finished pictures: they cannot be moved. */
    int (*menu_add)(const char *title);                                               /* a page of your own, item_opens opens it */
    int (*item_add)(int menu, const char *name, br3_item_fn fn, void *user);          /* fn may be NULL. Pause menu 6 of all mods, main menu 14, others 60 */
    int (*item_value)(int menu, const char *name, int least, int most, const char *const *names, int (*value)(void *user, int set, int to), void *user); /* as option_item, on pages */
    int (*item_find)(int menu, const char *name);                                     /* by the name it had first, the game's and those of other mods */
    int (*item_name)(int item, const char *name);
    int (*item_hide)(int item, int hidden);
    int (*item_opens)(int item, int menu);                                            /* 0: nothing */
    int (*item_before)(int item, int other);                                          /* 0: to the end */
    int (*on_item)(int item, br3_item_fn fn, void *user);                             /* before the game does something. Only in br3_mod_init */

    /* Triangles in the stage, for this picture only: call it again in on_frame for every picture. Three corners each, seen from both sides, without
     * the light of the stage; fighters and walls in front of them hide them. image as in picture_triangles, 0 for none. glow 1: what is behind them
     * gets brighter, as for fire and light. At most 30000 corners of all mods */
    int (*scene_triangles)(const br3_scene_corner *corners, int count, int image, int glow);
} br3_mod_api;

/* Exported by the mod. Return 1 if it wants to run. The table stays until the game closes. */
typedef int (*br3_mod_init_fn)(const br3_mod_api *api);
/* Optional, void br3_mod_shutdown(void): when the game is closed normally. */
typedef void (*br3_mod_shutdown_fn)(void);

#ifdef __cplusplus
}
#endif
#endif
