/* Reads files of the game and puts them in the place of others. No file of the game has to be in the mod for that.
 * The model (.ttm) and its pictures (.ti) belong together, so both change places or none of them. */
#include "br3_mod_api.h"
#include <stdio.h>
#include <stdlib.h>

static const br3_mod_api *api;
static const char *const fighters[] = {"ali", "bak", "bus", "gad", "jen", "lon", "mar", "ron", "shu", "stu", "uli", "yug", "mba", "ura"};
static const char *const parts[] = {"00", "10"}; /* the last two digits: human and beast */

/* Puts the file "from" in the place of "to". */
static int put(const char *to, const char *from)
{
    const uint32_t size = api->read_file(from, 0, 0); /* only asks for the size */
    void *data = size ? malloc(size) : 0;
    int good = 0;
    if (data && api->read_file(from, data, size) == size)
        good = api->replace_file_data(to, data, size); /* the game keeps a copy */
    free(data);
    return good;
}

static int is_there(const char *name) { return api->read_file(name, 0, 0) != 0; }

BR3_MOD_EXPORT int br3_mod_init(const br3_mod_api *table)
{
    int f, p, k, count = 0;
    char line[64];
    api = table;
    if (api->version < 3)
        return 0;
    for (f = 0; f < (int)(sizeof fighters / sizeof *fighters); f++)
        for (p = 0; p < 2; p++)
        {
            static const char *const endings[] = {"ttm", "ti"};
            char first[2][32], second[2][32];
            for (k = 0; k < 2; k++)
            {
                snprintf(first[k], sizeof first[k], "chr/%s/00%s.%s", fighters[f], parts[p], endings[k]);
                snprintf(second[k], sizeof second[k], "chr/%s/01%s.%s", fighters[f], parts[p], endings[k]);
            }
            if (!is_there(first[0]) || !is_there(first[1]) || !is_there(second[0]) || !is_there(second[1]))
                continue;
            for (k = 0; k < 2; k++)
                count += put(first[k], second[k]) + put(second[k], first[k]);
        }
    snprintf(line, sizeof line, "%d files changed places", count);
    api->log(line);
    return count > 0;
}
