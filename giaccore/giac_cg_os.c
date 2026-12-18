/* giac_cg_os.c: what giac's CAS core asks of the calculator's OS, for CG100+ (giac_cg.h).
   giac runs here without its own interface: nothing is drawn, no file is opened and no key
   is read, except AC, which breaks a long computation (giac polls it every 100 ms from a
   timer, while giac_cg_eval() runs). A time limit set by giac_cg_eval() breaks it the same way.
   Copyright 2026 the khicas-cg100 port. GPL-3.0-or-later, like giac. */
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <gint/timer.h>
#include <fxcg/display.h>
#include <fxcg/file.h>
#include <fxcg/keyboard.h>
#include <fxcg/system.h>
#include <fxcg/rtc.h>
#include "cg.h"

volatile char ctrl_c, interrupted;
volatile int ctrl_c_py;
int esc_flag;
int inexammode;                 /* CG100+ refuses to start in Exam Mode (cg_init) */
int pythonjs_stack_size, pythonjs_heap_size;
char *pythonjs_static_heap;

/* the time limit of the computation running now (cg_ms: gint-cu's free-running clock, which the
   break check reads from its timer's interrupt), 0: none */
static volatile uint32_t g_deadline;
void giac_cg_os_limit(unsigned ms) { g_deadline = ms ? (cg_ms() + ms) | 1 : 0; }

/*--- break: AC, or the time limit --------------------------------------------------------*/
static bool ac_down(void)
{
    volatile uint16_t *ksc = (volatile uint16_t *)0xa44b0000;
    return (ksc[0] & 0x01) != 0;        /* row 0, column 0 = K_AC */
}
static bool stop_now(void)
{
    return ac_down() || (g_deadline && (int32_t)(cg_ms() - g_deadline) >= 0);
}
void PRGM_GetKey_OS(unsigned char *p)
{
    memset(p, 0, 12);
    if(stop_now()) { p[1] = KEY_PRGM_ACON / 10; p[2] = (KEY_PRGM_ACON % 10) << 4; }
}
int PRGM_GetKey(void) { return stop_now() ? KEY_PRGM_ACON : 0; }

/*--- timers (giac's 100 ms break check) ----------------------------------------------------*/
#define NTIMERS 2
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

/*--- the interface giac is built with: nothing drawn, no key read ------------------------*/
unsigned int GetVRAMAddress(void) { return 0xac000000; }   /* the OS's VRAM: never shown by CG100+ */
void Bdisp_AllClr_VRAM(void) {}
void Bdisp_PutDisp_DD(void) {}
void HourGlass(void) {}
void PrintMini(int *x, int *y, unsigned char *s, int mode, unsigned xlimit, int p6, int p7,
    int color, int back, int writeflag, int p11)
{ (void)x; (void)y; (void)s; (void)mode; (void)xlimit; (void)p6; (void)p7; (void)color; (void)back;
  (void)writeflag; (void)p11; }
void PrintMiniMini(int *x, int *y, unsigned char *s, int mode, char color, int simulate)
{ (void)x; (void)y; (void)s; (void)mode; (void)color; (void)simulate; }
int ck_getkey(int *key) { if(key) *key = KEY_CTRL_EXIT; return 0; }

/*--- files: giac's CAS core opens none for CG100+ -----------------------------------------*/
int Bfile_OpenFile_OS(unsigned short const *name, int mode) { (void)name; (void)mode; return -1; }
int Bfile_CloseFile_OS(int h) { (void)h; return -1; }
int Bfile_GetFileSize_OS(int h) { (void)h; return -1; }
int Bfile_ReadFile_OS(int h, void *buf, int size, int pos) { (void)h; (void)buf; (void)size; (void)pos; return -1; }
void Bfile_StrToName_ncpy(unsigned short *dest, unsigned char const *src, int n)
{
    int i = 0;
    for(; i < n && src[i]; i++) dest[i] = src[i];
    if(i < n) dest[i] = 0;
}

/*--- console output (giac's print() and warnings): kept for giac_cg_log() ----------------*/
#define LOGN 512
static char g_log[LOGN];
static int g_logn;
void dConsolePutChar(char c)
{
    if(g_logn < LOGN - 1) { g_log[g_logn++] = c; g_log[g_logn] = 0; }
}
void dConsolePut(char const *s) { while(*s) dConsolePutChar(*s++); }
char const *giac_cg_log(void) { return g_log; }
void giac_cg_log_clear(void) { g_logn = 0; g_log[0] = 0; }

/*--- numbers as text (libfxcg's, as giac calls them) ---------------------------------------*/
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
