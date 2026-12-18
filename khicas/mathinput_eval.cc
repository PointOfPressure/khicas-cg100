// mathinput_eval.cc - giac side of the 2D editor (mathinput_edit.cc), Casio Prizm version: a
// command run on the selection, its result printed back as giac text; the equation editor's
// entry points (eqws, eqw) on the 2D editor.
#include "giacPCH.h"
#include <string.h>
#include <stdlib.h>
#include "kdisplay.h"
#include "console.h"
#include "main.h"

using namespace giac;
bool islogo(const gen & g); // main.cc
bool ispnt(const gen & g);
bool mi_edit(char * s,int cap,bool sel=false); // mathinput_edit.cc
bool mi_edit_result(char * s,int cap);

// evaluates the giac text s and prints the result in res (capacity cap); false on a parse
// error, an error, undef or a result too long
bool mi_eval_text(const char * s,char * res,int cap){
  gen g,ge;
  do_run(s,g,ge);
  if (is_undef(g) || is_undef(ge) || (ge.type==_STRNG && ge.subtype==-1))
    return false;
  string r=ge.print(contextptr);
  if (int(r.size())>=cap)
    return false;
  strcpy(res,r.c_str());
  return true;
}

// the equation editor's entry point (eqws) with the 2D editor: edits s in place (at least
// GEN_PRINT_BUFSIZE bytes); eval: the value of s is edited (a graph is displayed instead). Text,
// strings, comments and programs go to the text editor. True if s was changed (EXE).
bool mi_eqws(char * s,bool eval){
  int ss=strlen(s);
  for (int i=0;i<ss;++i){
    if (s[i]==char(0x9c))
      s[i]='\n';
  }
  if (ss>=2 && (s[0]=='#' || s[0]=='"' || (s[0]=='/' && (s[1]=='/' || s[1]=='*'))))
    return textedit(s);
  if (eval && s[0]){
    gen g,ge;
    int dconsole_save=dconsole_mode;
    dconsole_mode=0;
    do_run(s,g,ge);
    dconsole_mode=dconsole_save;
    if (is_undef(ge))
      return textedit(s);
    if (islogo(ge)){
      displaylogo();
      return false;
    }
    if (ispnt(ge)){
      xcas::displaygraph(ge,g,contextptr);
      return false;
    }
    if (ge.is_symb_of_sommet(at_program))
      return textedit(s);
    string r=ge.print(contextptr);
    if (int(r.size())>=GEN_PRINT_BUFSIZE)
      return false;
    strcpy(s,r.c_str());
  }
  if (int(strlen(s))>=GEN_PRINT_BUFSIZE)
    return textedit(s);
  return mi_edit(s,GEN_PRINT_BUFSIZE,true); // selected, as the equation editor
}

// a matrix or a list edited in 2D (input_matrix in console.cc), or a result (check_do_graph in
// main.cc, sel: selected, as the equation editor showed it): ge printed, edited, parsed back;
// false if cancelled
static bool mi_eqw_(gen & ge,int mode){
  string r=ge.print(contextptr);
  if (int(r.size())>=GEN_PRINT_BUFSIZE)
    return false;
  char * buf=(char *)malloc(GEN_PRINT_BUFSIZE);
  if (!buf)
    return false;
  strcpy(buf,r.c_str());
  const bool ok=mode==2?mi_edit_result(buf,GEN_PRINT_BUFSIZE):mi_edit(buf,GEN_PRINT_BUFSIZE,mode!=0);
  if (ok)
    ge=gen(string(buf),contextptr);
  free(buf);
  return ok;
}
bool mi_eqw_matrix(gen & ge,bool sel){
  return mi_eqw_(ge,sel?1:0);
}
// a new matrix or list (input_matrix): text with empty cells ([[,],[,]], 0 when validated,
// mie_clean), the caret at caret; ge parsed; false if cancelled
bool mi_edit_at(char * s,int cap,int caret); // mathinput_edit.cc
bool mi_eqw_new(gen & ge,const char * text,int caret){
  if (int(strlen(text))>=GEN_PRINT_BUFSIZE)
    return false;
  char * buf=(char *)malloc(GEN_PRINT_BUFSIZE);
  if (!buf)
    return false;
  strcpy(buf,text);
  const bool ok=mi_edit_at(buf,GEN_PRINT_BUFSIZE,caret);
  if (ok)
    ge=gen(string(buf),contextptr);
  free(buf);
  return ok;
}
// a result in the 2D editor (check_do_graph): too large for the history, its first part selected
bool mi_eqw_result(gen & ge){
  return mi_eqw_(ge,2);
}

// the console runs MicroPython (or QuickJS): its lines are not drawn in 2D (mathinput_glue.cc);
// Xcas with the Python syntax (python_compat, the default on Casio) is drawn
extern int xcas_python_eval; // console.cc
bool mi_python_mode(){
  return xcas_python_eval!=0;
}
