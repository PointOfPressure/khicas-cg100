/* fxcg_gint.c: the libfxcg calls KhiCAS makes, for the fx-CG100 (OS 02.20) on gint.

   KhiCAS was written for libfxcg (PrizmSDK): every OS service through the fx-CG50's
   syscall table. OS 02.20 has no table, so each call is one of:
   - gint / the CG100+ base library (cg/): keys, timers, time, files (world switch),
     the CPU clock, the screen transfer;
   - the OS's own code at its 02.20 address (no table: direct calls, as gint-cu's
     CASIOWIN API 3 does): GetVRAMAddress, PrintMini, PrintMiniMini. These only read
     the OS's font data and write the OS's VRAM (0xAC000000), no hardware, so they
     run in gint's world. Each address is checked against the expected first bytes
     before the first call (os_fn_ok);
   - here: the rest (status bar, scrollbar, names, wildcards, setup settings).
   The OS's VRAM (384 x 216, stride 384, as on the fx-CG50) stays KhiCAS's VRAM, so
   its drawing code is unchanged; Bdisp_PutDisp_DD copies it into gint's 396 x 224
   VRAM at (6, 0), where OS 02.20 shows its own 384 x 216 area, and sends it.

   This file: GPL-3.0-or-later (it is linked into KhiCAS). sprint_int / sprint_double /
   itoa are from Parisse's libfxcg libc (MIT, shim/COPYING.libfxcg). */
#include "cg.h"
#include "clock.h"
#include "tlb/tlb.h"

#include <gint/display.h>
#include <gint/timer.h>
#include <gint/clock.h>
#include <gint/mpu/cpg.h>
#include <gint/gint.h>
#include <gint/bfile.h>
#include <gint/kmalloc.h>
#include <gint/usb.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>

#include <fxcg/display.h>
#include <fxcg/keyboard.h>
#include <fxcg/file.h>

#define OS_VRAM_W 384
#define OS_VRAM_H 216
#define PANEL_X   6      /* OS 02.20's own 384x216 area in the 396x224 panel */
#define PANEL_Y   0

volatile char ctrl_c, interrupted;

//--- OS 02.20 functions by address ------------------------------------------------

/* 02.00 address (Parisse's MPM libfxcg) + 0xEB4 = 02.20; first words checked */
#define OS_GETVRAM      0x80076552   /* syscall 0x01E6 on the fx-CG50 */
#define OS_PRINTMINI    0x80078040   /* 0x023C */
#define OS_PRINTMINIMINI 0x80077178  /* 0x021B */

static int os_fn_state;     /* 0 unchecked, 1 ok, -1 not the expected code */
static int os_fn_ok(void)
{
    if(os_fn_state) return os_fn_state > 0;
    static const struct { uint32_t addr; uint16_t w[3]; } expect[] = {
        { OS_GETVRAM,       { 0xd064, 0x000b, 0x0009 } },  /* mov.l @(..),r0; rts; nop */
        { OS_PRINTMINI,     { 0x2f96, 0x2fa6, 0x2fb6 } },  /* push r9, r10, r11 */
        { OS_PRINTMINIMINI, { 0x4f22, 0x7ffc, 0x2f62 } },  /* sts.l pr; add #-4,r15; ... */
    };
    char const *v = (char const *)0x80020020;
    os_fn_state = memcmp(v, "02.20.0000", 10) ? -1 : 1;
    for(unsigned i = 0; os_fn_state > 0 && i < sizeof expect / sizeof *expect; i++)
        for(int k = 0; k < 3; k++)
            if(((uint16_t const *)expect[i].addr)[k] != expect[i].w[k])
                os_fn_state = -1;
    return os_fn_state > 0;
}

unsigned int GetVRAMAddress(void)
{
    return 0xac000000;     /* what OS 02.20's GetVRAMAddress returns (literal at 0x800766e4) */
}

typedef void (*pm_t)(int *, int *, unsigned char *, int, unsigned int, int, int, int, int, int, int);
typedef void (*pmm_t)(int *, int *, unsigned char *, int, char, int);

void PrintMini(int *x, int *y, unsigned char *s, int mode_flags, unsigned int xlimit,
    int P6, int P7, int color, int back_color, int writeflag, int P11)
{
    if(!os_fn_ok()) return;
    ((pm_t)OS_PRINTMINI)(x, y, s, mode_flags, xlimit, P6, P7, color, back_color, writeflag, P11);
}

void PrintMiniMini(int *x, int *y, unsigned char *s, int mode1, char color, int mode2)
{
    if(!os_fn_ok()) return;
    ((pmm_t)OS_PRINTMINIMINI)(x, y, s, mode1, color, mode2);
}

static inline uint16_t *vram(void) { return (uint16_t *)0xac000000; }

/* Bdisp_MMPrint (0x0D09): the small font at (x, y + 24) in any two colours. OS 02.20's
   copy is not located yet: PrintMiniMini draws it black on white, then the box is
   recoloured. */
#define MM_H 12
void Bdisp_MMPrint(int x, int y, char const *s, int mode_flags, int xlimit, int P6, int P7,
    int color, int back_color, int writeflag, int P11)
{
    (void)mode_flags; (void)xlimit; (void)P6; (void)P7; (void)P11;
    if(!os_fn_ok() || !s) return;
    int x0 = x, x1 = x, y1 = y;
    PrintMiniMini(&x1, &y1, (unsigned char *)s, 0, TEXT_COLOR_BLACK, writeflag ? 0 : 1);
    int top = y + 24;
    if(x0 < 0) x0 = 0;
    if(x1 > OS_VRAM_W) x1 = OS_VRAM_W;
    uint16_t *v = vram();
    for(int r = top; r < top + MM_H && r < OS_VRAM_H; r++) {
        if(r < 0) continue;
        for(int c = x0; c < x1; c++) {
            uint16_t p = v[r * OS_VRAM_W + c];
            v[r * OS_VRAM_W + c] = (p == 0xffff) ? back_color : (p == 0x0000) ? color : p;
        }
    }
}

void PrintXY(int x, int y, char *s, int mode, int color)
{
    /* 24-pixel font: unused by the Math+ build (Parisse's MPM library has it empty) */
    (void)x; (void)y; (void)s; (void)mode; (void)color;
}
void PrintCXY(int x, int y, char const *s, int mode, int P5, int color, int back, int P8, int P9)
{
    (void)P5; (void)back; (void)P8; (void)P9;
    PrintXY(x, y, (char *)s, mode, color);
}

void Bdisp_AllClr_VRAM(void)
{
    uint32_t *v = (uint32_t *)vram();
    for(int i = 0; i < OS_VRAM_W * OS_VRAM_H / 2; i++) v[i] = 0xffffffff;
}

void Bdisp_EnableColor(int n) { (void)n; }

static bool g_panel_border;
void Bdisp_PutDisp_DD(void)
{
    if(!g_panel_border) {
        /* the strips of the panel outside the OS's area, once */
        dclear(C_WHITE);
        g_panel_border = true;
    }
    uint32_t const *src = (uint32_t const *)vram();
    for(int r = 0; r < OS_VRAM_H; r++) {
        uint32_t *dst = (uint32_t *)(gint_vram + (r + PANEL_Y) * DWIDTH + PANEL_X);
        memcpy(dst, src + r * (OS_VRAM_W / 2), OS_VRAM_W * 2);
    }
    dupdate();
}
void Bdisp_PutDisp_DD_stripe(int y1, int y2) { (void)y1; (void)y2; Bdisp_PutDisp_DD(); }

void Cursor_SetFlashOff(void) {}
void Cursor_SetFlashOn(unsigned char type) { (void)type; }
void HourGlass(void) {}

/* Scrollbar (0x1A0A): a track and a thumb at the given box */
void Scrollbar(struct scrollbar *sb)
{
    if(!sb || !sb->barheight || !sb->barwidth) return;
    uint16_t *v = vram();
    int x0 = sb->barleft, y0 = sb->bartop + 24, w = sb->barwidth, h = sb->barheight;
    int max = sb->indicatormaximum ? sb->indicatormaximum : 1;
    int th = (int)((long long)h * sb->indicatorheight / max), ty = (int)((long long)h * sb->indicatorpos / max);
    if(th < 4) th = 4;
    if(ty + th > h) ty = h - th;
    for(int r = 0; r < h; r++) {
        int y = y0 + r;
        if(y < 0 || y >= OS_VRAM_H) continue;
        for(int c = 0; c < w; c++) {
            int x = x0 + c;
            if(x < 0 || x >= OS_VRAM_W) continue;
            v[y * OS_VRAM_W + x] = (r >= ty && r < ty + th) ? 0x52aa : 0xdefb;
        }
    }
}

/* Status area (the fx-CG50 OS draws it; here: KhiCAS's message in the top 24 rows) */
static char g_status[128];
static int g_status_on = 1;
int DefineStatusAreaFlags(int mode, int flags, void *c1, void *c2)
{
    (void)mode; (void)flags; (void)c1; (void)c2;
    return 0;
}
void DefineStatusMessage(char *msg, short P2, char color, char P4)
{
    (void)P2; (void)color; (void)P4;
    strncpy(g_status, msg ? msg : "", sizeof g_status - 1);
    g_status[sizeof g_status - 1] = 0;
}
void EnableStatusArea(int opt) { g_status_on = (opt != 3); }
static unsigned char g_setup[256];
void DisplayStatusArea(void)
{
    if(!g_status_on) return;
    uint16_t *v = vram();
    /* PrintMiniMini draws at y + 24: draw in rows 24.., then move them up */
    static uint16_t save[MM_H * OS_VRAM_W];
    memcpy(save, v + 24 * OS_VRAM_W, sizeof save);
    for(int i = 0; i < MM_H * OS_VRAM_W; i++) v[24 * OS_VRAM_W + i] = 0xffff;
    int x = 2, y = 0;
    char mode[8] = "";
    int k = g_setup[0x14];
    if(k & 1) strcpy(mode, "[S] ");
    else if(k & 0x08) strcpy(mode, (k & 0x80) ? "[a+] " : "[a] ");
    else if(k & 0x04) strcpy(mode, (k & 0x80) ? "[A+] " : "[A] ");
    if(mode[0]) PrintMiniMini(&x, &y, (unsigned char *)mode, 0, TEXT_COLOR_BLUE, 0);
    PrintMiniMini(&x, &y, (unsigned char *)g_status, 0, TEXT_COLOR_BLACK, 0);
#ifdef KHICAS_CLOCKDBG
    {   char b[100];
        struct cpg_overclock_setting st; cpg_get_overclock_setting(&st);
        clock_frequency_t const *f = clock_freq();
        sprintf(b, " k%d I%d B%d P%d", cg_clock_known(),
            
            f->Iphi_f/1000, f->Bphi_f/1000, f->Pphi_f/1000); (void)st;
        PrintMiniMini(&x, &y, (unsigned char *)b, 0, TEXT_COLOR_RED, 0);
    }
#endif
    for(int i = 0; i < 24 * OS_VRAM_W; i++) v[i] = 0xffff;
    memcpy(v + 6 * OS_VRAM_W, v + 24 * OS_VRAM_W, sizeof save);
    for(int c = 0; c < OS_VRAM_W; c++) v[23 * OS_VRAM_W + c] = 0xad55;
    memcpy(v + 24 * OS_VRAM_W, save, sizeof save);
}

int LocalizeMessage1(int msgno, char *result) { (void)msgno; if(result) result[0] = 0; return 0; }
int MB_ElementCount(char const *buf) { return buf ? (int)strlen(buf) : 0; }
int SMEM_MapIconToExt(unsigned char *f, unsigned short *folder, unsigned int *msgno, unsigned short *icon)
{
    (void)f; (void)folder; (void)msgno; (void)icon;
    return -1;
}

//--- Setup settings, keyboard ------------------------------------------------------

unsigned char GetSetupSetting(unsigned int n) { return g_setup[n & 0xff]; }
void SetSetupSetting(unsigned int n, unsigned char val) { g_setup[n & 0xff] = val; }
void Bkey_SetAllFlags(short flags) { (void)flags; }
int Keyboard_PutKeycode(int x, int y, int keycode) { (void)x; (void)y; (void)keycode; return 0; }

/* A key of the CG100's matrix (cg.h: (row << 4) | (7 - column)) as the (column, row)
   Math+ OS 2.00's GetKeyWait_OS gives, which KhiCAS's MPM key table is indexed by
   (main.cc: code = (10 - row) * 6 + (7 - col); column 1 = AC/ON). */
static void key_to_colrow(int code, int *col, int *row)
{
    *row = (code >> 4) + 1;
    *col = 8 - (code & 15);
}

int GetKeyWait_OS(int *column, int *row, int type, int timeout, int menu, unsigned short *keycode)
{
    (void)menu;
    if(keycode) *keycode = 0;
    int code;
    if(type == KEYWAIT_HALTOFF_TIMEROFF) {
        keys_update();
        code = key_any_pressed();
        if(code < 0) return 0;
    }
    else {
        int ms = (type == KEYWAIT_HALTON_TIMERON && timeout > 0) ? timeout * 1000 : -1;
        code = (ms > 0) ? key_wait_timeout(ms) : key_wait();
        if(code < 0) return 2;
    }
    key_to_colrow(code, column, row);
    /* A key: work starts. In Fast mode the CG100+ base raises the clock only here (as
       CG100+ does); key_wait() and file calls bring it back down. */
    cg_clock_work();
    return 1;
}

int ck_getkey(int *keyptr);     /* KhiCAS (main.cc): its own SHIFT/ALPHA handling */
int GetKey(int *key) { return ck_getkey(key); }

/* AC held now (for the break check, also from a timer interrupt) */
static bool ac_down(void)
{
    volatile uint16_t *ksc = (volatile uint16_t *)0xa44b0000;
    return (ksc[0] & 0x01) != 0;        /* row 0, column 0 = K_AC (0x07) */
}
void PRGM_GetKey_OS(unsigned char *p)
{
    memset(p, 0, 12);
    if(ac_down()) { p[1] = KEY_PRGM_ACON / 10; p[2] = (KEY_PRGM_ACON % 10) << 4; }
}
int PRGM_GetKey(void) { return ac_down() ? KEY_PRGM_ACON : 0; }

//--- Timers, time --------------------------------------------------------------------

#define NTIMERS 4
static struct { int id; void (*fn)(void); } g_tm[NTIMERS];
static int tm_call(int slot)
{
    if(g_tm[slot].fn) g_tm[slot].fn();
    return TIMER_CONTINUE;
}
int Timer_Install(int internal, void (*handler)(void), int ms)
{
    (void)internal;
    for(int s = 0; s < NTIMERS; s++) {
        if(g_tm[s].fn) continue;
        int id = timer_configure(TIMER_ANY, (uint64_t)ms * 1000, GINT_CALL(tm_call, s));
        if(id < 0) return -1;
        g_tm[s].id = id;
        g_tm[s].fn = handler;
        return s + 1;
    }
    return -1;
}
int Timer_Start(int h) { if(h < 1 || h > NTIMERS || !g_tm[h-1].fn) return -1; timer_start(g_tm[h-1].id); return 0; }
int Timer_Stop(int h)  { if(h < 1 || h > NTIMERS || !g_tm[h-1].fn) return -1; timer_pause(g_tm[h-1].id); return 0; }
int Timer_Deinstall(int h)
{
    if(h < 1 || h > NTIMERS || !g_tm[h-1].fn) return -1;
    timer_stop(g_tm[h-1].id);
    g_tm[h-1].fn = NULL;
    return 0;
}

void OS_InnerWait_ms(int ms) { if(ms > 0) cg_sleep_ms(ms); }
int RTC_GetTicks(void) { return (int)((uint64_t)cg_ms() * 128 / 1000); }
void RTC_SetDateTime(unsigned char *t) { (void)t; }

static void (*g_quit)(void);
void SetQuitHandler(void (*callback)(void)) { g_quit = callback; }
void khicas_run_quit_handler(void)
{
    void (*q)(void) = g_quit;
    g_quit = NULL;
    if(q) q();
}

//--- CPU speed (KhiCAS's overclock.c on the fx-CG50) ----------------------------------

/* KhiCAS asks for speed 5 ("*10^x: overclock"); here that is CG100+'s Fast mode:
   235.9 MHz while it computes, the OS's clock while it waits for a key (cg/clock.h). */
int khicas_clock_get_speed(void) { return cg_clock_get_mode() == CG_CLOCK_FAST ? 5 : 1; }
void khicas_clock_set_speed(int level)
{
    cg_clock_mode(level >= 4 ? CG_CLOCK_FAST : CG_CLOCK_NORMAL);
    cg_clock_work();
}

//--- Files ---------------------------------------------------------------------------

/* Every OS file call: the OS's clock, the USB link closed, one world switch, the UTLB
   repaired (cg/files.c does the same). Paths and data in P1 memory (_ld1). */
static bool is_p1(void const *p)
{
    uintptr_t a = (uintptr_t)p;
    return a >= 0x80000000u && a < 0xa0000000u;
}
static void *p1_alloc(size_t n)
{
    void *p = kmalloc(n ? n : 4, "_ld1");
    if(p && !is_p1(p)) { kfree(p); return NULL; }
    return p;
}
static int os_call(gint_call_t c)
{
    cg_clock_os();
    bool usb = usb_is_open();
    if(usb) cg_remote_stop();
    int rc = gint_world_switch(c);
    if(!cg_flash_mode())        /* FLASH1: gint maps the pages */
        gtlb_repair();
    if(usb) cg_remote_start();
    return rc;
}

static int u16len(uint16_t const *s) { int n = 0; while(s && s[n]) n++; return n; }
static uint16_t *p1_path(uint16_t const *path)
{
    int n = u16len(path);
    uint16_t *p = p1_alloc((n + 1) * 2);
    if(p) memcpy(p, path, (n + 1) * 2);
    return p;
}

int Bfile_OpenFile_OS(unsigned short const *filename, int mode)
{
    uint16_t *p = p1_path(filename);
    if(!p) return -1;
    int rc = os_call(GINT_CALL(BFile_Open, p, mode));
    kfree(p);
    return rc;
}
int Bfile_CloseFile_OS(int h) { return os_call(GINT_CALL(BFile_Close, h)); }
int Bfile_GetFileSize_OS(int h) { return os_call(GINT_CALL(BFile_Size, h)); }
int Bfile_SeekFile_OS(int h, int pos) { return os_call(GINT_CALL(BFile_Seek, h, pos)); }
int Bfile_TellFile_OS(int h) { return os_call(GINT_CALL(BFile_GetPos, h)); }

int Bfile_ReadFile_OS(int h, void *buf, int size, int readpos)
{
    if(size <= 0) return 0;
    void *b = is_p1(buf) ? buf : p1_alloc(size);
    if(!b) return -1;
    int rc = os_call(GINT_CALL(BFile_Read, h, b, size, readpos));
    if(b != buf) { if(rc > 0) memcpy(buf, b, rc <= size ? rc : size); else if(rc == 0) memcpy(buf, b, size); kfree(b); }
    return rc;
}
int Bfile_WriteFile_OS(int h, void const *buf, int size)
{
    if(size <= 0) return 0;
    void *b = p1_alloc((size + 1) & ~1);
    if(!b) return -1;
    memcpy(b, buf, size);
    if(size & 1) ((uint8_t *)b)[size] = 0;
    int rc = os_call(GINT_CALL(BFile_Write, h, b, size));
    kfree(b);
    return rc;
}
int Bfile_CreateEntry_OS(unsigned short const *filename, int mode, int *size)
{
    uint16_t *p = p1_path(filename);
    int *s = p1_alloc(sizeof(int));
    if(!p || !s) { kfree(p); kfree(s); return -1; }
    if(size) *s = *size;
    int rc = os_call(GINT_CALL(BFile_Create, p, mode, size ? s : NULL));
    kfree(p); kfree(s);
    return rc;
}
int Bfile_DeleteEntry(unsigned short const *filename)
{
    uint16_t *p = p1_path(filename);
    if(!p) return -1;
    int rc = os_call(GINT_CALL(BFile_Remove, p));
    kfree(p);
    return rc;
}
int Bfile_RenameEntry(unsigned short const *o, unsigned short const *n)
{
    uint16_t *a = p1_path(o), *b = p1_path(n);
    if(!a || !b) { kfree(a); kfree(b); return -1; }
    int rc = os_call(GINT_CALL(BFile_Rename, a, b));
    kfree(a); kfree(b);
    return rc;
}

/* Find: the OS writes the found name (up to 0x10b uint16) and the info into P1 */
typedef struct { int h; uint16_t found[0x10c]; struct BFile_FileInfo info; } find_t;
static find_t *g_find;
static int find_first(void *fv, uint16_t *pat) { find_t *f = fv; return BFile_FindFirst(pat, &f->h, f->found, &f->info); }
static int find_next(void *fv) { find_t *f = fv; return BFile_FindNext(f->h, f->found, &f->info); }
static void find_out(unsigned short const *foundfile, void *fileinfo)
{
    if(foundfile) memcpy((void *)foundfile, g_find->found, (u16len(g_find->found) + 1) * 2);
    if(fileinfo) memcpy(fileinfo, &g_find->info, sizeof g_find->info);
}
int Bfile_FindFirst(unsigned short const *pathname, int *FindHandle, unsigned short const *foundfile, void *fileinfo)
{
    if(!g_find && !(g_find = p1_alloc(sizeof *g_find))) return -1;
    uint16_t *p = p1_path(pathname);
    if(!p) return -1;
    int rc = os_call(GINT_CALL(find_first, (void *)g_find, p));
    kfree(p);
    if(FindHandle) *FindHandle = g_find->h;
    if(rc == 0) find_out(foundfile, fileinfo);
    return rc;
}
int Bfile_FindNext(int FindHandle, unsigned short const *foundfile, void *fileinfo)
{
    if(!g_find) return -1;
    g_find->h = FindHandle;
    int rc = os_call(GINT_CALL(find_next, (void *)g_find));
    if(rc == 0) find_out(foundfile, fileinfo);
    return rc;
}
int Bfile_FindClose(int FindHandle) { return os_call(GINT_CALL(BFile_FindClose, FindHandle)); }
int Bfile_FindFirst_NON_SMEM(unsigned short const *p, int *h, unsigned short const *f, void *i) { return Bfile_FindFirst(p, h, f, i); }
int Bfile_FindNext_NON_SMEM(int h, unsigned short *f, void *i) { return Bfile_FindNext(h, f, i); }

int Bfile_GetMediaFree_OS(unsigned short *media, int *freespace)
{
    (void)media;
    if(freespace) *freespace = 1 << 20;     /* not read from the OS (no 02.20 address yet) */
    return 0;
}

void Bfile_StrToName_ncpy(unsigned short *dest, unsigned char const *src, int n)
{
    int i = 0;
    for(; i < n && src[i]; i++) dest[i] = src[i];
    if(i < n) dest[i] = 0;
}
void Bfile_NameToStr_ncpy(unsigned char *dest, unsigned short const *src, int n)
{
    int i = 0;
    for(; i < n && src[i]; i++) dest[i] = (unsigned char)src[i];
    if(i < n) dest[i] = 0;
}

/* '*' and '?' wildcards, case-insensitive (Fugue's names) */
static int lc(int c) { return (c >= 'A' && c <= 'Z') ? c + 32 : c; }
static int match(uint16_t const *m, uint16_t const *f)
{
    if(!*m) return !*f;
    if(*m == '*') { for(;; f++) { if(match(m + 1, f)) return 1; if(!*f) return 0; } }
    if(!*f) return 0;
    if(*m == '?' || lc(*m) == lc(*f)) return match(m + 1, f + 1);
    return 0;
}
int Bfile_Name_MatchMask(unsigned short *mask, unsigned short *filename) { return match(mask, filename); }

//--- C library extras of Parisse's libfxcg ---------------------------------------------

void *sys_malloc(int size) { return malloc(size); }
void *sys_realloc(void *p, int size) { return realloc(p, size); }
void sys_free(void *p) { free(p); }

int sprint_int(char *s, int r)
{
    char *ptr = s;
    if(r < 0) { *ptr++ = '-'; r = -r; }
    unsigned u = (unsigned)r;
    char buf[12]; int n = 0;
    do { buf[n++] = '0' + u % 10; u /= 10; } while(u);
    while(n) *ptr++ = buf[--n];
    *ptr = 0;
    return ptr - s;
}

void sprint_double(char *s, double d)
{
    char *buf = s;
    if(d == 0) { strcpy(buf, "0.0"); return; }
    if(d < 0) { *buf++ = '-'; d = -d; }
    int i = d;
    if(i == d && d < 1e9) { sprint_int(buf, i); return; }
    for(i = 0; i < 280 && d >= 1.0; i += 14) d = d * 1e-14;
    for(; i > -280 && d < 1.0; i -= 14) d = d * 1e14;
    for(; i < 310 && d >= 1.0; ++i) d = d * .1;
    if(i == 310) { strcpy(buf, "inf"); return; }
    for(; i > -310 && d < 1.0; --i) d = d * 10;
    if(i == -310) { strcpy(buf, "0.0"); return; }
    d = d / 10; ++i;
    *buf = '.';
    char *ptr = buf;
    ++buf;
    int r = (int)(d * 1e9 + .5);
    if(r >= 1e9) { r = r / 10; ++i; }
    buf += sprint_int(buf, r);
    if(i > 0 && i < 7) {
        for(int j = 0; j < i; ++j) { *ptr = *(ptr + 1); ++ptr; }
        *ptr = '.';
        i = 0;
    }
    for(;; --buf) { char ch = *(buf - 1); if(ch != '0') { *buf = 0; break; } }
    if(i != 0) { *buf++ = 'e'; sprint_int(buf, i); }
}

void itoa(int value, unsigned char *result) { sprint_int((char *)result, value); }
