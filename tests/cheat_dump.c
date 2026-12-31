/* SPDX-License-Identifier: GPL-3.0-only
 * What the cheat sheet lists, from the firmware's own tables (tools/cheatsheet.py, by app_host.py): each page and its four knobs, then the settings, as JSON */
#include <stdio.h>
unsigned int sim_room = 0x40000u;
int sim_erase(unsigned int o) { return 0; }
int sim_prog(unsigned int o, const unsigned char *p, unsigned int n) { return 0; }
int sim_read(unsigned int o, unsigned char *p, unsigned int n) { return 1; }
void sim_blit(unsigned int x, unsigned int y, unsigned int w, unsigned int h, const unsigned short *p) {}
static void pg_(int n, const char *t, const char *a, const char *b, const char *c, const char *d) { printf("%s[\"%s\", [\"%s\", \"%s\", \"%s\", \"%s\"]]", n ? ", " : "", t, a, b, c, d); }
#define ROWS_(n, name) do { printf("], \"settings\": ["); for (i = 0; i < (int)(n); i++) printf("%s\"%s\"", i ? ", " : "", name); printf("]}\n"); } while (0)
int main(void)
{
    int i, n = 0;
    printf("{\"pages\": [");
    for (rn_page = 0; rn_page < PAGES; rn_page++) {
        const char *k[4]; for (i = 0; i < 4; i++) k[i] = rn_page == PG_ABOUT ? "" : H_KNOB[page_knob((uint32_t)i)].name;
        pg_(n++, PAGE_NAME[rn_page], k[0], k[1], k[2], k[3]);
    }
    ROWS_(ST_ROWS, ST_ROW[i].name);
    return 0;
}
