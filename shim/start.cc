// start.cc: KhiCAS's entry on the fx-CG100 (gint + the CG100+ base). GPL-3.0-or-later.
extern "C" {
#include "cg.h"
#include <gint/display.h>
void khicas_run_quit_handler(void);
char const *khicas_part2_load(void);   // shim/part2.c
extern void (*khicas_bctors[])(void), (*khicas_ectors[])(void);
}
#include <iostream>      // khicas/iostream: stdostream (Parisse's libfxcg defined cout)

stdostream cout;
int khicas_main();       // khicas/main.cc

int main()
{
    // Part 2 (all of KhiCAS's code) first, then the C++ constructors gint left to us.
    // FLASH=1 builds have no part 2: all the code is in the image, run from flash.
#ifdef KHICAS_FLASH
    char const *err = cg_flash_mode() ? NULL
        : "This build runs from flash: it needs cu-loader flash1.";
#else
    char const *err = khicas_part2_load();
#endif
    if (err) {
        if (!cg_init())
            return 1;
        dclear(C_WHITE);
        dtext(12, 12, C_BLACK, "KhiCAS cannot start:");
        dtext(12, 32, C_BLACK, err);
        dtext(12, 60, C_BLACK, "Press any key.");
        dupdate();
        key_wait();
        cg_quit();
        return 1;
    }
    for (void (**c)(void) = khicas_bctors; c < khicas_ectors; c++)
        (*c)();

    if (!cg_init())      // OS 02.20 check, Exam Mode refusal, code pages pinned for files
        return 1;
    int r = khicas_main();
    khicas_run_quit_handler();   // the session's save, if KhiCAS did not run it
    cg_quit();
    return r;
}
