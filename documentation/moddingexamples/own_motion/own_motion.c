/* A motion that the game does not have. It is in motions.mot in this folder, made with the Blender plugin ("As a new motion").
 * Needs version 5 of the API. */
#include "br3_mod_api.h"

#define WAVE 0 /* its number in the file */

#define BUSY (BR3_DOING_ATTACK | BR3_DOING_THROW | BR3_DOING_AIR | BR3_DOING_IS_HIT | BR3_DOING_IS_THROWN | BR3_DOING_LIES | BR3_DOING_CHANGES_FORM)

static const br3_mod_api *api;

/* Game thread, once for every picture. */
static void every_picture(uint64_t frame, void *user)
{
    int player;
    (void)frame;
    (void)user;
    for (player = 0; player < 2; player++)
    {
        br3_pad pad;
        br3_fighter fighter;
        if (!api->get_pad(player, &pad, sizeof pad) || !(pad.pressed & BR3_PAD_L3))
            continue;
        /* Only when he stands: not in an attack, in the air, on the floor or while he is being hit */
        if (api->get_fighter(player, &fighter, sizeof fighter) && !(fighter.doing & BUSY))
            api->play_motion(player, "motions.mot", WAVE, 0.15f, 0);
    }
}

BR3_MOD_EXPORT int br3_mod_init(const br3_mod_api *table)
{
    api = table;
    if (api->version < 5)
        return 0;
    api->on_frame(every_picture, 0);
    return 1;
}
