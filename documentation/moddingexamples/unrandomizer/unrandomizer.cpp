/* The game counts on from a start number to get its random numbers, and takes that number from a clock. Here the numbers come from this mod, with the
 * game's own formula, but the start is always the same one and is set again at every round. So the computer decides the same way again, and the same buttons at the same time give the same fight.
 * Not finished: README.md says what is missing. */
#include "br3.h"

static std::atomic<bool> on{true}, sameRounds{false};
static std::atomic<int> number{1};

static void save() { std::ofstream(detail::ownFile("unrandomizer.txt")) << on << ' ' << number << ' ' << sameRounds << '\n'; }

static uint32_t last = 1000; /* the game's thread */
static void begin(int more) { last = static_cast<uint32_t>(number * 1000 + more); }

void start()
{
    int a = 1, b = 1, c = 0;
    if (std::ifstream file(detail::ownFile("unrandomizer.txt")); file >> a >> b >> c)
        on = a != 0, number = std::clamp(b, 1, 999), sameRounds = c != 0;

    hooks.before(0x1EBC38, [](Call &call) {
        if (!on)
            return;
        last = last * 0x41C64E6D + 0x3039;
        call.result = static_cast<int>(last & 0x7FFFFFFF);
        call.skip();
    });
    /* A new part of the game begins: here the clock comes in. */
    hooks.before(0x11F9C0, [] { begin(0); });
    /* The order of the opponents in arcade and survival. */
    hooks.before(0x12A2CC, [] { begin(1); });
    /* A fighter gets ready for a round. The computer takes its own start number from here. */
    hooks.before(0x136C78, [](Call &call) { begin((sameRounds ? 10 : 10 + match.round) + 100 * memory.read<int16_t>(static_cast<uint32_t>(call.arg1) + 4)); });

    events.settings([] {
        bool now = on, same = sameRounds;
        int which = number;
        if (ui.checkbox("No chance", now))
            on = now, save();
        if (ui.slider("Number", which, 1, 999))
            number = which, save();
        ui.text("Another number is another course of things, and each one is always the same again.");
        if (ui.checkbox("Every round of a match the same", same))
            sameRounds = same, save();
        ui.text("It counts from the next round on.");
    });
}
