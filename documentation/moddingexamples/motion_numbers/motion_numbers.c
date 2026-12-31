/* Shows which motion each fighter plays: the .MOT file and the number. For changing motions in Blender. */
#include "br3_mod_api.h"
#include <stdio.h>
#include <string.h>

#define KEPT 5

/* Places in the game's memory, see documentation/game/models.md, "Playing a motion" */
#define FIGHTER_PLAYER 0x40u /* what plays motions on his body */
#define PLAYER_TIME 0x10u
#define PLAYER_MOTION 0x20u
#define PLAYER_NUMBER 0x24u
#define PLAYER_FILES 0x3Cu /* first his own file, then the common one */

static const br3_mod_api *api;
static char lines[2][KEPT][48]; /* the newest first */
static uint32_t last[2];

static uint32_t word(uint32_t address)
{
    uint32_t value = 0;
    api->read(address, &value, 4);
    return value;
}

/* Game thread, once for every picture. */
static void every_picture(uint64_t frame, void *user)
{
    int player;
    (void)frame;
    (void)user;
    for (player = 0; player < 2; player++)
    {
        br3_fighter fighter;
        uint32_t plays, motion, number, own;
        float time = 0, length = 0;
        if (!api->get_fighter(player, &fighter, sizeof fighter))
        {
            last[player] = 0;
            continue;
        }
        plays = word(fighter.address + FIGHTER_PLAYER);
        motion = word(plays + PLAYER_MOTION);
        number = word(plays + PLAYER_NUMBER);
        if (!motion)
            continue;
        if (motion != last[player])
        {
            memmove(lines[player][1], lines[player][0], sizeof lines[player] - sizeof lines[player][0]);
            last[player] = motion;
        }
        /* a file: +4 its first number (2 bytes), +8 where the list of motions is */
        own = word(word(plays + PLAYER_FILES));
        own = word(word(own + 8) + 4 * (number - (word(own + 4) & 0xFFFF))) == motion;
        api->read(plays + PLAYER_TIME, &time, 4);
        api->read(motion + 0xC, &length, 4);
        snprintf(lines[player][0], sizeof lines[player][0], "%s %u  (%d of %d)", own ? "own file" : "chr/cmn", (unsigned)number,
                 (int)(time * 60 + 0.5f), (int)(length * 60 + 0.5f));
    }
}

/* Window's thread. */
static void draw(void *user)
{
    int player, i;
    (void)user;
    for (player = 0; player < 2; player++)
        for (i = 0; last[player] && i < KEPT; i++)
            api->draw_text(player ? 430.0f : 30.0f, 100.0f + 16 * i, i ? BR3_RGBA(200, 200, 200, 255) : BR3_RGBA(255, 255, 80, 255), 0, lines[player][i]);
}

BR3_MOD_EXPORT int br3_mod_init(const br3_mod_api *table)
{
    api = table;
    if (api->version < 2)
        return 0;
    api->on_frame(every_picture, 0);
    api->on_draw(draw, 0);
    return 1;
}
