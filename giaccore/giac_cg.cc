// giac_cg.cc: giac's CAS core behind a small C interface, for CG100+ (giac_cg.h).
// Copyright 2026 the khicas-cg100 port. GPL-3.0-or-later, like giac.
#include "giacPCH.h"
#include "giac.h"
extern "C" {
#include "giac_cg.h"
void giac_cg_os_limit(unsigned ms);     // giac_cg_os.c: the time limit from now (0: none)
extern int esc_flag;                    // giac_cg_os.c: set by giac's break check with ctrl_c
}
#ifdef BF2GMP
extern "C" {
#include "libbf.h"
}
#endif
using namespace giac;

static context *cg_ctx;
static unsigned cg_limit_ms;

extern "C" void giac_cg_limit_ms(unsigned ms) { cg_limit_ms = ms; }

#ifdef BF2GMP
// libbf's context (giac's big integers through bf2gmp.h), set up as KhiCAS's main() does
static void *cg_bf_realloc(void *opaque, void *ptr, size_t size)
{
    (void)opaque;
    return realloc(ptr, size);
}
#endif

extern "C" int giac_cg_init(void)
{
#ifdef BF2GMP
    if (!bf_ctx_ptr) {
        bf_context_t *bf = (bf_context_t *)malloc(sizeof(bf_context_t));
        if (!bf)
            return 0;
        bf_context_init(bf, cg_bf_realloc, NULL);
        bf_ctx_ptr = bf;
    }
#endif
    if (!cg_ctx)
        cg_ctx = new context;
    return cg_ctx != 0;
}

// in: giac syntax. out: the answer as giac prints it (linear text). Returns GIAC_CG_OK, or an
// error code with out holding giac's message (or empty).
extern "C" int giac_cg_eval(char const *in, char *out, int size, unsigned flags)
{
    if (size > 0)
        out[0] = 0;
    if (!giac_cg_init())
        return GIAC_CG_MEMORY;
    ctrl_c = interrupted = false;
    angle_radian(!(flags & GIAC_CG_DEGREES), cg_ctx);
    gen g(in, cg_ctx);
    if (g.type == _STRNG && g.subtype == -1)
        return GIAC_CG_SYNTAX;
    // the break check (AC, or the time limit) every 100 ms while giac works, as KhiCAS's do_run()
    // execution_in_progress: giac's 100 ms check acts only then (KhiCAS's do_run sets it the same way)
    esc_flag = 0;
    kbd_interrupted = false;
    giac_cg_os_limit(cg_limit_ms);
    execution_in_progress = 1;
    set_abort();
    gen r = protecteval(g, 1, cg_ctx);
    clear_abort();
    execution_in_progress = 0;
    giac_cg_os_limit(0);
    if (flags & GIAC_CG_DECIMAL)
        r = evalf(r, 1, cg_ctx);
    int code = GIAC_CG_OK;
    if (ctrl_c || interrupted || esc_flag)
        code = GIAC_CG_BREAK;
    else if (r.type == _STRNG && r.subtype == -1)
        code = GIAC_CG_MATH;
    else if (is_undef(r))
        code = GIAC_CG_MATH;
    ctrl_c = interrupted = false;
    esc_flag = 0;
    kbd_interrupted = false;
    string s = (r.type == _STRNG) ? *r._STRNGptr : r.print(cg_ctx);
    if ((int)s.size() >= size)
        return code == GIAC_CG_OK ? GIAC_CG_LONG : code;
    strcpy(out, s.c_str());
    return code;
}

extern "C" void giac_cg_digits(int n)
{
    if (giac_cg_init())
        decimal_digits(n, cg_ctx);
}
