// A whole mod in C++. Everything in the game is an object: read it, or set it.
#include "br3.h"

static bool showHealth = true;
static int damagePercent = 100;
static int longestCombo = 0;

void start()
{
    print("easy mod is here");

    events.roundStart([] {
        print("round ", match.round, ": ", match.players[0].name, " against ", match.players[1].name);
        longestCombo = 0;
    });

    // Select fills up player 1.
    events.buttonPressed([](Player &player, Button button) {
        if (player.id == 1 && button == Button::Select)
        {
            player.health = player.maxHealth;
            player.beast = player.maxBeast;
            effects.beastFull(player);
        }
    });

    // Whatever takes health goes through here first.
    events.damage([](Player &victim, int &damage) { damage = damage * damagePercent / 100; });

    events.hit([](Hit &hit) { longestCombo = std::max(longestCombo, hit.combo); });

    events.matchEnd([] { print(match.player(match.winner).name, " wins, the longest combo had ", longestCombo, " hits"); });

    // Over the game, for every picture of the window.
    events.draw([] {
        if (!showHealth || !match.running)
            return;
        for (Player &player : match.players)
        {
            const float x = player.id == 1 ? 20 : draw.width - 220;
            draw.box(x, draw.height * 0.2f, 200, 24, colors.shade);
            draw.text(x + 6, draw.height * 0.2f + 4, player.name + ": " + std::to_string(player.health), player.isBeast ? colors.yellow : colors.white);
        }
    });

    // F2 > Mods > Easy mod
    events.settings([] {
        ui.checkbox("Show the health", showHealth);
        ui.slider("Damage, %", damagePercent, 0, 300);
        float distance = camera.distance;
        if (ui.slider("Camera", distance, 0.5f, 3.0f))
            camera.distance = distance;
        if (ui.button("Win the round"))
            match.players[1].knockOut();
    });
}
