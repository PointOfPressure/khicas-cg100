/* fx-CG100 port: included first in every KhiCAS file (-include). Bridges what Parisse's
   libfxcg libc gave and gint's fxlibc does differently. */
#ifndef CG100_COMPAT_H
#define CG100_COMPAT_H
#ifndef __BSD_VISIBLE
#define __BSD_VISIBLE 1          /* M_PI, M_LN2... in openlibm's math.h */
#endif
#include <sys/types.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>   /* before first.h's #define clock() 0 */
#include <ctype.h>
#undef tolower      /* fxlibc: macros; KhiCAS declares its own char tolower(char) */
#undef toupper
/* fxlibc's abs/labs/llabs are statement-expression macros: they break every C++
   overload named abs (giac has many). Use functions. */
#undef abs
#undef labs
#undef llabs
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#ifndef M_LN2
#define M_LN2 0.69314718055994530942
#endif
#ifndef M_E
#define M_E 2.7182818284590452354
#endif

/* The fx-CG50 emulator test KhiCAS makes (a CPU register at 0xFF000044 reading 0):
   never the case on the fx-CG100, and the register means something else there. */
#define KHICAS_IS_EMULATOR 0

/* KhiCAS's overclock.c names (gint has its own clock_set_speed): the shim's CG100 speeds */
#define clock_get_speed khicas_clock_get_speed
#define clock_set_speed khicas_clock_set_speed

/* What Parisse's libfxcg libc (stdlib.h) declared beyond the C library; shim/libc_extra.c */
#ifdef __cplusplus
extern "C" {
#endif
extern volatile char ctrl_c, interrupted;   /* set on AC/ON (break) or memory trouble */
int sprint_int(char *s, int r);
void sprint_double(char *s, double d);
void itoa(int value, unsigned char *result);
void *sys_malloc(int size);
void *sys_realloc(void *ptr, int newsize);
void sys_free(void *ptr);
#ifdef __cplusplus
}
#endif
#endif
