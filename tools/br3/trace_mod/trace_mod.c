/* For research: which functions of the game run, in which order, and copies of its memory.
 * Needs funcs.txt in its folder: one address per line, hexadecimal. Writes there: index.txt (one line for each copy: number, picture,
 * screen, kind of game, what is going on, state and flags of the round), ram_N.bin, trace_N.bin (address, who called, stack, first two
 * values; 20 bytes for each call of that picture), counts.txt (function, situation, calls) and first.txt (picture, situation, state
 * of the round, function, first two values: the first calls of each function in each state). A situation is screen * 16 + what is
 * going on. events.txt: files that are loaded, scripts and tasks that are started, messages with the shared places. With a file ko.txt it knocks fighter 1 out a while after each round has begun, so that the end of a round comes. */
#include "br3_mod_api.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MOST 2400
#define CALLS 400000
#define COPIES 26

static const br3_mod_api *api;
static uint32_t address[MOST], counts[MOST][256], (*calls)[5];
static int functions, used, copies, wanted, since, perSituation[256], situation;
static uint64_t lastCopy;
static FILE *list, *first, *events;
static uint32_t round, seen[MOST][16];
static uint64_t now_;
static int state, ko, fighting;

static FILE *file(const char *name, const char *how)
{
    char path[600];
    snprintf(path, sizeof path, "%s%s", api->mod_dir, name);
    return fopen(path, how);
}

static void note(br3_call *call, uint32_t what)
{
    uint32_t a = (uint32_t)api->get_reg(call, 4), b = (uint32_t)api->get_reg(call, 5), ra = (uint32_t)api->get_reg(call, 31);
    const char *text = (const char *)api->ram + (a & 0x1FFFFFF);
    int i;
    if (what == 0x119BF0) fprintf(events, "%llu file %.60s to %x from %x\n", (unsigned long long)now_, text, b, ra);
    else if (what == 0x149CE0) fprintf(events, "%llu script %.60s row %x from %x\n", (unsigned long long)now_, text, b, ra);
    else if (what == 0x1248AC && b != 0x1AC640 && b != 0x14EECC) fprintf(events, "%llu task row %x function %x from %x\n", (unsigned long long)now_, a, b, ra);
    else if ((what == 0x124D2C || what == 0x124D98) && counts[0][255]++ < 60000)
    {
        fprintf(events, "%llu message %x from %x :", (unsigned long long)now_, a, ra);
        for (i = 0; i < 12; i++) fprintf(events, " %x", *(uint32_t *)(api->ram + 0x1F4070 + 4 * i));
        fprintf(events, " | %x\n", *(uint32_t *)(api->ram + 0x1F4228));
    }
}

static int before(br3_call *call, void *user)
{
    note(call, address[(intptr_t)user]);
    counts[(intptr_t)user][situation]++;
    if (address[(intptr_t)user] == 0x12FD00) round = (uint32_t)api->get_reg(call, BR3_REG_A0) & 0x1FFFFFF;
    if ((situation & 15) == 3 && seen[(intptr_t)user][state & 15]++ < 2)
        fprintf(first, "%llu %d %d %x %x %x\n", (unsigned long long)now_, situation, state, address[(intptr_t)user],
                (uint32_t)api->get_reg(call, 4), (uint32_t)api->get_reg(call, 5));
    if (wanted && used < CALLS)
    {
        calls[used][0] = address[(intptr_t)user];
        calls[used][1] = (uint32_t)api->get_reg(call, BR3_REG_RA);
        calls[used][2] = (uint32_t)api->get_reg(call, BR3_REG_SP);
        calls[used][3] = (uint32_t)api->get_reg(call, 4);
        calls[used++][4] = (uint32_t)api->get_reg(call, 5);
    }
    return BR3_HOOK_CONTINUE;
}

static void save(uint64_t frame)
{
    char name[40];
    FILE *f;
    snprintf(name, sizeof name, "ram_%d.bin", copies);
    if ((f = file(name, "wb"))) { fwrite(api->ram, 1, 0x2000000, f); fclose(f); }
    snprintf(name, sizeof name, "trace_%d.bin", copies);
    if ((f = file(name, "wb"))) { fwrite(calls, 20, used, f); fclose(f); }
    fprintf(list, "%d %llu %d %d %d calls %d state %d flags %x\n", copies, (unsigned long long)frame, situation >> 4, *(int16_t *)(api->ram + 0x1F5294), situation & 15, used, state, round ? *(uint32_t *)(api->ram + round) : 0);
    fflush(list);
    copies++;
}

static void picture(uint64_t frame, void *user)
{
    int newState = 0, now = ((api->ram[0x1F4218] & 15) << 4) | (*(int16_t *)(api->ram + 0x1F5292) & 15), most;
    (void)user;
    if (wanted) { save(frame); wanted--; used = 0; perSituation[situation]++; lastCopy = frame; }
    now_ = frame;
    if ((now & 15) != 3) round = 0;
    if (round) newState = *(int32_t *)(api->ram + round + 8);
    if (newState == 3 || newState == 4) fighting++; else fighting = 0;
    if (ko && fighting == 420)
    {
        uint32_t him = *(uint32_t *)(api->ram + 0x1F54FC) & 0x1FFFFFF;
        *(int32_t *)(api->ram + him + 0x244) = *(int32_t *)(api->ram + him + 0x254) + 1;
    }
    if (newState != state) { state = newState; since = 0; memset(perSituation, 0, sizeof perSituation); }
    if (now != situation) { situation = now; since = 0; wanted = 0; }
    since++;
    most = ko ? 1 : (now & 15) == 3 ? 12 : 2;
    /* two pictures in a row in a fight, to see what changes */
    if (!wanted && copies < COPIES && perSituation[now] < most && since > (ko ? 20 : 90) && (perSituation[now] == 0 || frame - lastCopy > 200))
    { wanted = (now & 15) == 3 && !ko ? 2 : 1; used = 0; }
    if (frame % 600 == 0)
    {
        fflush(first);
        fflush(events);
        FILE *f = file("counts.txt", "w");
        int i, k;
        if (!f) return;
        for (i = 0; i < functions; i++) for (k = 0; k < 256; k++) if (counts[i][k]) fprintf(f, "%x %d %u\n", address[i], k, counts[i][k]);
        fclose(f);
    }
}

BR3_MOD_EXPORT int br3_mod_init(const br3_mod_api *table)
{
    FILE *f;
    unsigned a;
    api = table;
    if (!(f = file("funcs.txt", "r")) || !(list = file("index.txt", "w")) || !(first = file("first.txt", "w")) || !(events = file("events.txt", "w")) || !(calls = malloc(CALLS * 20))) return 0;
    while (functions < MOST && fscanf(f, "%x", &a) == 1)
    {
        address[functions] = a;
        if (api->hook_before(a, before, (void *)(intptr_t)functions)) functions++;
    }
    fclose(f);
    if ((f = file("ko.txt", "r"))) { ko = 1; fclose(f); }
    return api->on_frame(picture, 0);
}
