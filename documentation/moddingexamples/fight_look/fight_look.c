/* Camera, bars, music and controllers of a fight. Everything here needs version 4 of the API. */
#include "br3_mod_api.h"

static const br3_mod_api *api;
static float distance = 1.0f, tilt = 0.0f, wider = 0.0f;
static int only_normal = 1, bars = 1, music = 0;

static void show_bars(int on)
{
    int part;
    bars = on;
    for (part = BR3_HUD_LIFE; part <= BR3_HUD_CALL; part++)
        api->hud_show(part, -1, on);
}

/* Game thread, for every picture of a fight. The next time the values are the game's own again, so nothing adds up. */
static void camera(br3_camera *c, void *user)
{
    (void)user;
    if (only_normal && c->kind != 3)
        return; /* a throw or a special move has its own camera */
    c->x = c->to_x + (c->x - c->to_x) * distance;
    c->y = c->to_y + (c->y - c->to_y) * distance;
    c->z = c->to_z + (c->z - c->to_z) * distance;
    c->angle += wider;
    c->tilt = tilt;
}

/* Game thread, once for every picture: "pressed" is only there for one. */
static void every_picture(uint64_t frame, void *user)
{
    const uint32_t both = BR3_PAD_L3 | BR3_PAD_R3;
    br3_pad pad;
    (void)frame;
    (void)user;
    if (api->get_pad(0, &pad, sizeof pad) && (pad.held & both) == both && (pad.pressed & both))
        show_bars(!bars);
}

static void menu(void *user)
{
    int on = bars;
    (void)user;
    api->ui_slider_float("Distance", &distance, 0.5f, 3.0f);
    api->ui_slider_float("Wider", &wider, -40.0f, 40.0f);
    api->ui_slider_float("Tilt", &tilt, -45.0f, 45.0f);
    api->ui_checkbox("Not in throws", &only_normal);
    if (api->ui_checkbox("Bars and texts", &on))
        show_bars(on);
    api->ui_slider_int("Music", &music, 0, 22);
    if (api->ui_button("Play it"))
        api->play_music(music);
    api->ui_same_line();
    if (api->ui_button("Stop slowly"))
        api->stop_music(1);
}

BR3_MOD_EXPORT int br3_mod_init(const br3_mod_api *table)
{
    api = table;
    if (api->version < 4)
        return 0;
    api->on_camera(camera, 0);
    api->on_frame(every_picture, 0);
    api->on_menu(menu, 0);
    return 1;
}
