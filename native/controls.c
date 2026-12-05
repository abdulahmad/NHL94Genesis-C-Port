/* The Controls window's settings that every build reads (controls.h): the mouse's buttons. The window itself is controls_win.c */
#include <string.h>
#include "controls.h"

void controls_mouse(const controls_cfg *c, int mouse_btn[3])
{
    static const char *const key[3] = { "mouse.left", "mouse.right", "mouse.middle" }, *const def[3] = { "b", "c", "a" };
    for (int m = 0; m < 3; m++) {
        const char *v = c->get(key[m], def[m]);
        mouse_btn[m] = 0;
        for (int i = 4; v && *v && i < c->n; i++)
            if (!strcmp(c->b[i].name, v)) { mouse_btn[m] = i + 1; break; }
    }
}

#ifndef _WIN32
int controls_open(const controls_cfg *c, void *parent) { (void)c; (void)parent; return 0; }
#endif
