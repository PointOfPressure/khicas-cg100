// giac_cg_glue.cc: the C++ pieces of KhiCAS's interface that giac's CAS core calls, for CG100+:
// none of them shows anything (giac runs behind CG100+'s own screens).
// Copyright 2026 the khicas-cg100 port. GPL-3.0-or-later, like giac.
#include "giacPCH.h"
#include "giac.h"
#include <iostream>      // khicas/iostream: stdostream
#include <fxcg/keyboard.h>

stdostream cout;

int confirm(const char *msg1, const char *msg2, bool acexit) { (void)msg1; (void)msg2; (void)acexit; return KEY_CTRL_F1; }
int inputline(const char *msg1, const char *msg2, ustl::string &s, bool numeric, int ypos)
{ (void)msg1; (void)msg2; (void)s; (void)numeric; (void)ypos; return 0; }
const char *gettext(const char *s) { return s; }

namespace xcas {
  int displaygraph(const giac::gen &ge, const giac::gen &gs, const giac::context *ctx)
  { (void)ge; (void)gs; (void)ctx; return 0; }
}
namespace giac {
  std::string localize(const std::string &s, int language) { (void)language; return s; }
  std::string unlocalize(const std::string &s) { return s; }
  bool has_static_help(const char *cmd_name, int lang, const char *&howto, const char *&syntax,
      const char *&related, const char *&examples)
  { (void)cmd_name; (void)lang; (void)howto; (void)syntax; (void)related; (void)examples; return false; }
  bool isalphan(char ch)
  {
    // as khelp.cc's (the lexer's letters)
    return (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
      (unsigned char)ch > 128 || ch == '_' || ch == '.' || ch == '~';
  }
}
