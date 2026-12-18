/* giac_cg.h: giac's CAS core for CG100+ (C interface). The implementation (giac_cg.cc) and giac
   are GPL-3.0-or-later: a CG100+ built with them is distributed under GPL-3.0-or-later. */
#pragma once

enum { GIAC_CG_OK, GIAC_CG_SYNTAX, GIAC_CG_MATH, GIAC_CG_MEMORY, GIAC_CG_BREAK, GIAC_CG_LONG };
/* flags for giac_cg_eval */
#define GIAC_CG_DEGREES 1   /* angles in degrees (default radians) */
#define GIAC_CG_DECIMAL 2   /* the answer as a decimal (evalf) */

int giac_cg_init(void);
int giac_cg_eval(char const *in, char *out, int size, unsigned flags);
void giac_cg_digits(int n);
/* the most each giac_cg_eval() may take from now on, in ms (0: no limit; AC always breaks):
   past it, giac is stopped as by AC and giac_cg_eval() returns GIAC_CG_BREAK */
void giac_cg_limit_ms(unsigned ms);
