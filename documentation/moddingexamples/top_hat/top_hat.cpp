/* Both fighters wear a hat, and there is a text in the game's own letters.
 * hat.obj is a model like Blender saves it: 1 is a meter, up is Y, the front looks to Z.
 * Build: drop this folder onto BuildMod.cmd. */
#include "br3.h"

static Attached hats[2];
static int red = 60, green = 60, blue = 70;
static bool text = true;

static void paint()
{
    for (Attached &hat : hats)
        hat.color({red, green, blue});
}

void start()
{
    events.matchStart([] {
        for (int i = 0; i < 2; ++i)
            hats[i] = match.players[i].looks.attachModel("hat.obj", 6).move(0, 0.14f, -0.02f).turn(-8, 0, 0).onBeast(false);
        paint();
    });
    events.drawInPicture([] {
        if (text && match.fighting)
            picture.text(320, 90, "HATS ON!", {255, 255, 255}, 16, true, Align::Middle);
    });
    events.settings([] {
        ui.checkbox("Text under the timer", text);
        if (ui.slider("Red", red, 0, 255) | ui.slider("Green", green, 0, 255) | ui.slider("Blue", blue, 0, 255))
            paint();
    });
}
