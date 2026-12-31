/* The smallest useful mod: a text over the game, a hook, and settings in F2, Mods. */
#include "br3_mod_api.h"
#include <stdio.h>

static const br3_mod_api *api;
static volatile long pictures, sounds;
static int show = 1;

/* Game thread, once for every picture of the game. */
static void every_picture(uint64_t frame, void *user)
{
    (void)user;
    pictures = (long)frame + 1;
}

/* Game thread, each time the game asks for a sound. Its first value is what to do, 0x300 is "play an effect". */
static int before_sound(br3_call *call, void *user)
{
    (void)user;
    if (api->get_reg(call, BR3_REG_A0) == 0x300)
        sounds++;
    return BR3_HOOK_CONTINUE;
}

/* Window thread. */
static void draw(void *user)
{
    char line[96];
    int32_t screen = 0;
    (void)user;
    if (!show)
        return;
    api->read(0x1F4218, &screen, 1); /* which screen the game is on */
    snprintf(line, sizeof line, "Hello! screen %d, picture %ld, sounds %ld", screen, pictures, sounds);
    api->draw_rect(8, 8, 330, 24, BR3_RGBA(0, 0, 0, 160), 0);
    api->draw_text(14, 12, BR3_RGBA(255, 255, 255, 255), 0, line);
}

static void settings(void *user)
{
    (void)user;
    api->ui_checkbox("Show the text", &show);
}

BR3_MOD_EXPORT int br3_mod_init(const br3_mod_api *table)
{
    api = table;
    if (api->version < 1)
        return 0;
    api->on_frame(every_picture, 0);
    api->on_draw(draw, 0);
    api->on_menu(settings, 0);
    api->hook_before(0x1C5128, before_sound, 0); /* every sound goes through this function */
    api->log("hello");
    return 1;
}

/* Optional: when the game is closed normally. */
BR3_MOD_EXPORT void br3_mod_shutdown(void)
{
    api->log("bye");
}
