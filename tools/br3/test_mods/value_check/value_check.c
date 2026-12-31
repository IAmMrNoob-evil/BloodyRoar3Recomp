/* For research: changes values of the first fight, one after the other, and writes down what the game makes of it (values.txt).
 * Also notes in which animations each mark of a fighter is on (marks.txt). */
#include "br3_mod_api.h"
#include <stdio.h>
#include <string.h>

static const br3_mod_api *api;
static FILE *out;
static int t, started;
static uint8_t seen[6][32][0x400]; /* mark set in this animation? */
static uint32_t total[0x400];
static const uint32_t place[6] = {0x128, 0x12C, 0x130, 0x134, 0x138, 0x13C};

static uint32_t rd(uint32_t a) { uint32_t v = 0; api->read(a, &v, 4); return v; }
static void wr(uint32_t a, uint32_t v) { api->write(a, &v, 4); }
static void wr1(uint32_t a, uint8_t v) { api->write(a, &v, 1); }

static void frame(uint64_t number, void *user)
{
    uint32_t screen = rd(0x1F4218) & 0xFF, round = rd(0x1F54F4), f1 = rd(0x1F54F8), f2 = rd(0x1F54FC), state;
    int p, k, b;
    (void)number; (void)user;
    if (screen != 6 || !round || !f1 || !f2) return;
    state = rd(round + 8);
    if (state == 3 || state == 4)
        for (p = 0; p < 2; p++)
        {
            uint32_t f = p ? f2 : f1, animation = rd(f + 0x220) & 0x3FF;
            total[animation]++;
            for (k = 0; k < 6; k++)
            {
                uint32_t v = rd(f + place[k]);
                for (b = 0; b < 32; b++) if (v >> b & 1) seen[k][b][animation] = 1;
            }
        }
    if (state != 3 && !started) return;
    started = 1;
    t++;
    if (t == 1) { wr(0x1F4B7C, 10 | 8u << 16); wr(f2 + 0x820, 0x200); } /* prints: LIFE for 1, ACT for 2 */
    if (t == 120) wr(f2 + 0x258, 50); /* damage the way the game does it */
    if (t == 90) { wr(0x1F4B7C, 7 | 9u << 16); wr(0x1F4B80, 7 | 7u << 16); }
    /* tried in earlier runs: f2 +0x244 = 100 and +0x248 = 60 (+0x240 runs after +0x248), 0x1F405E = 60 (stands still), 0x1F4212 = 2 (half speed),
       f1 +0x264 = 0x3BFF (gauge full), f2 +0x2AC = 0x3000 (counts down by 256), round +0x10 = 60 (the time runs out) */
    if (t % 10 == 0 && t < 900)
    {
        fprintf(out, "t%d state %u roundflags %x time %d tv %u | f2 remain %d total %d rec %d stagger %d do %x anim %x speed %d | f1 beast %d speed %d do %x anim %x\n", t, state,
                rd(round), (int)rd(round + 0x10), rd(0x1F4204), (int)rd(f2 + 0x240), (int)rd(f2 + 0x244), (int)rd(f2 + 0x248), (int)rd(f2 + 0x2AC),
                rd(f2 + 0x128), rd(f2 + 0x220), (int)rd(f2 + 0x21C), (int)rd(f1 + 0x264), (int)rd(f1 + 0x21C), rd(f1 + 0x128), rd(f1 + 0x220));
        fflush(out);
    }
    if (t % 300 == 0)
    {
        char path[600];
        FILE *m;
        int a;
        snprintf(path, sizeof path, "%smarks.txt", api->mod_dir);
        m = fopen(path, "w");
        if (!m) return;
        for (k = 0; k < 6; k++)
            for (b = 0; b < 32; b++)
            {
                fprintf(m, "%x %x :", place[k], 1u << b);
                for (a = 0; a < 0x400; a++) if (seen[k][b][a]) fprintf(m, " %x", a);
                fprintf(m, "\n");
            }
        fprintf(m, "all :");
        for (a = 0; a < 0x400; a++) if (total[a]) fprintf(m, " %x", a);
        fprintf(m, "\n");
        fclose(m);
    }
}

BR3_MOD_EXPORT int br3_mod_init(const br3_mod_api *a)
{
    char path[600];
    api = a;
    snprintf(path, sizeof path, "%svalues.txt", api->mod_dir);
    out = fopen(path, "w");
    return out && api->on_frame(frame, 0) ? 1 : 0;
}
