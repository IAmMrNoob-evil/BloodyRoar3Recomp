/* How to read and change a fight. Everything here needs version 2 of the API. */
#include "br3_mod_api.h"
#include <stdio.h>

static const br3_mod_api *api;
static int show = 1, stop_time;
static int damage_percent[2] = {100, 100}; /* what each player takes */
static volatile int last_damage[2];        /* written on the game's thread, shown on the window's */
static int time_left;

/* Game thread: somebody is about to lose life, by a hit, a throw or anything else. */
static void on_damage(br3_damage *damage, void *user)
{
    (void)user;
    damage->damage = damage->damage * damage_percent[damage->player] / 100;
    last_damage[damage->player] = damage->damage;
}

/* Game thread: the state of the match has changed. */
static void on_match(const br3_match *now, const br3_match *before, void *user)
{
    char line[96];
    (void)user;
    if (now->state == BR3_MATCH_ROUND_OVER && before->state != BR3_MATCH_ROUND_OVER)
    {
        snprintf(line, sizeof line, "round %d is over, winner: player %d (0 is nobody)", now->round, now->winner + 1);
        api->log(line);
    }
    time_left = now->time_left;
}

/* Game thread, once for every picture. */
static void on_frame(uint64_t frame, void *user)
{
    br3_match match;
    (void)frame;
    (void)user;
    if (!api->get_match(&match, sizeof match) || match.state != BR3_MATCH_FIGHTING)
        return;
    if (stop_time && time_left > 0)
        api->match_set(BR3_MATCH_TIME_LEFT, time_left);
    else
        time_left = match.time_left;
}

/* Window thread. */
static void draw(void *user)
{
    float width, height;
    int player;
    (void)user;
    if (!show)
        return;
    api->screen_size(&width, &height);
    for (player = 0; player < 2; player++)
    {
        br3_fighter fighter;
        char life[64], more[64];
        const float x = player ? width - 210 : 10, y = height * 0.2f;
        if (!api->get_fighter(player, &fighter, sizeof fighter))
            return; /* there is no fight */
        snprintf(life, sizeof life, "life %d of %d", fighter.life, fighter.life_max);
        snprintf(more, sizeof more, "gauge %d%%, last hit %d", fighter.gauge * 100 / BR3_GAUGE_BAR, last_damage[player]);
        api->draw_rect(x, y, 200, 42, BR3_RGBA(0, 0, 0, 160), 0);
        api->draw_text(x + 6, y + 4, BR3_RGBA(255, 255, 255, 255), 0, life);
        api->draw_text(x + 6, y + 22, BR3_RGBA(255, 255, 255, 255), 0, more);
    }
}

/* Window thread, while the mod is open in F2, Mods. The changes are done at the game's next picture. */
static void menu(void *user)
{
    (void)user;
    api->ui_checkbox("Show the numbers", &show);
    api->ui_checkbox("Stop the time", &stop_time);
    api->ui_slider_int("P1 takes, %", &damage_percent[0], 0, 300);
    api->ui_slider_int("P2 takes, %", &damage_percent[1], 0, 300);
    if (api->ui_button("Fill up both"))
    {
        int player;
        for (player = 0; player < 2; player++)
        {
            api->fighter_set(player, BR3_VALUE_LIFE, 100000); /* more than he can have is all of it */
            api->fighter_set(player, BR3_VALUE_GAUGE, BR3_GAUGE_MAX);
        }
    }
}

BR3_MOD_EXPORT int br3_mod_init(const br3_mod_api *table)
{
    api = table;
    if (api->version < 2)
        return 0;
    api->on_damage(on_damage, 0);
    api->on_match(on_match, 0);
    api->on_frame(on_frame, 0);
    api->on_draw(draw, 0);
    api->on_menu(menu, 0);
    return 1;
}
