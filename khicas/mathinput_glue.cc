// Device side of the MathPrint-style input (mathinput.cc) on the Casio Prizm (fx-CG 50 / Graph 90+E):
// draws a layout with the OS fonts, PrintMini (big, proportional) and PrintMiniMini (small:
// exponents, bounds), in the style of the results (zdisplay.cc).
// Screen coordinates are absolute (drawRectangle, draw_line): the status area is the first
// STATUS_AREA_PX rows; os_draw_string's y is the top of the PrintMini cell.
#include "giacPCH.h"
#include <fxcg/display.h>
#include <string.h>
#include "kdisplay.h"
#include "graphicsProvider.hpp"
#include "console.h"
#include "main.h"
#include <ctype.h>
#include "mathinput.h"

// giac's draw_line (misc.h): its set_pixel clears the whole screen (Bdisp_AllClr_VRAM) the first
// time after a computation (giac::freeze false: a program's drawing starts on a blank screen), what
// was drawn before a 2D line's first stroke was lost (the first command's name in the history,
// the top of the steps); giac::freeze set for the stroke, then restored ("Ecran fige" otherwise)
void mi_draw_line(int xa,int ya,int xb,int yb,int c){
  const bool f=giac::freeze;
  giac::freeze=true;
  giac::draw_line(xa,ya,xb,yb,c);
  giac::freeze=f;
}
#define draw_line mi_draw_line

// PrintMini: a cell 18 px high, the baseline MI_BIG_BASE px below its top; PrintMiniMini: 10 px,
// baseline MI_SMALL_BASE px below the top. To be checked on the calculator.
static const int MI_BIG_BASE=13,MI_SMALL_BASE=8;
static const int MI_INK=COLOR_BLACK;

// width of s[0,n) in font sm, measured by the OS (a fake print); pi, infinity and the arrow are
// drawn here (fixed widths)
static int mi_os_width(const char * s,int n,int sm){
  char buf[64];
  if (n>63)
    n=63;
  memcpy(buf,s,n);
  buf[n]=0;
  if (sm){
    int x=0,y=0;
    PrintMiniMini(&x,&y,(unsigned char *)buf,(1<<6),0,1);
    return x;
  }
  return os_draw_string(0,0,COLOR_BLACK,COLOR_WHITE,buf,true);
}
// a Greek letter's name (theta, alpha, Omega...; not pi, drawn here): its glyph in the Casio's
// character set (2 bytes, 0xE6 lowercase, 0xE5 uppercase), 0 if s[0,n) is not one
static const char * mi_greek(const char * s,int n){
  static const char * const G[]={
    "alpha","\xe6\x40","beta","\xe6\x41","gamma","\xe6\x42","delta","\xe6\x43","epsilon","\xe6\x44",
    "zeta","\xe6\x45","eta","\xe6\x46","theta","\xe6\x47","iota","\xe6\x48","kappa","\xe6\x49",
    "lambda","\xe6\x4a","mu","\xe6\x4b","nu","\xe6\x4c","xi","\xe6\x4d","rho","\xe6\x50",
    "sigma","\xe6\x51","tau","\xe6\x53","upsilon","\xe6\x54","phi","\xe6\x55","chi","\xe6\x56",
    "psi","\xe6\x57","omega","\xe6\x58","Gamma","\xe5\x42","Delta","\xe5\x43","Theta","\xe5\x47",
    "Lambda","\xe5\x4a","Xi","\xe5\x4d","Pi","\xe5\x4f","Sigma","\xe5\x51","Phi","\xe5\x55",
    "Psi","\xe5\x57","Omega","\xe5\x58",0};
  if (n<2 || n>7 || !((s[0]>='a' && s[0]<='z') || (s[0]>='A' && s[0]<='Z')))
    return 0;
  for (int i=0;G[i];i+=2)
    if (!strncmp(G[i],s,n) && !G[i][n])
      return G[i+1];
  return 0;
}
// the widths of the ASCII glyphs, measured once (faster than a fake print each time)
static unsigned char mi_wtab[2][96];
static int mi_casio_width(const char * s,int n,int sm,int st){
  static bool filled=false;
  if (!filled){
    // the widths of all the ASCII glyphs measured at once, the first time (test: a text drawn
    // right after its glyphs were measured the first time was missing: the first command's
    // name in the history, showsteps after 23 and 44, until drawn again)
    filled=true;
    for (int f=0;f<2;++f){
      for (int c=33;c<127;++c){
        unsigned char & t=mi_wtab[f][c-32];
        if (t) continue;
        char g[2]={(char)c,0};
        const int gw=mi_os_width(g,1,f);
        if (gw>0) t=gw+1;
      }
    }
  }
  if (const char * g=mi_greek(s,n)) // (a name drawn as its Greek letter)
    return mi_os_width(g,2,sm);
  if (st==MI_SYM && n==2 && ((s[0]=='p' && s[1]=='i') || (s[0]=='o' && s[1]=='o')))
    return sm?7:11;
  if (n==1 && s[0]==0x1e)
    return sm?7:10;
  int w=0;
  for (int i=0;i<n;++i){
    const unsigned char c=s[i];
    if (c<32 || c>127) // a multibyte char: measured with what follows
      return w+mi_os_width(s+i,n-i,sm);
    unsigned char & t=mi_wtab[sm?1:0][c-32];
    if (!t){
      char g[2]={(char)c,0};
      const int gw=mi_os_width(g,1,sm);
      if (gw<=0 && c!=' '){ // (a width 0: measured wrong, not kept: measured again next time)
        w+=sm?5:9;
        continue;
      }
      t=gw+1; // +1: 0 means not measured
    }
    w+=t-1;
  }
  return w;
}

// big {nominal width, ascent, descent}, small {...}; opgap 3; proportional widths
extern const mi_metrics mi_device_metrics={{10,13,4},{7,8,2},3,mi_casio_width,0,0,0,0,0}; // extern: a const is internal otherwise

// line clipped to the box [x0,x1) x [y0,y1) (the input area): horizontal and vertical lines
// to their visible part, the others drawn whole or not at all
static void mi_line(int xa,int ya,int xb,int yb,int x0,int y0,int x1,int y1,int c){
  if (ya==yb){ // horizontal (fraction bars, overbars): its visible part
    if (ya<y0 || ya>=y1)
      return;
    if (xa>xb){ const int t=xa; xa=xb; xb=t; }
    if (xa<x0) xa=x0;
    if (xb>=x1) xb=x1-1;
    if (xa<=xb)
      draw_line(xa,ya,xb,yb,c);
    return;
  }
  if (xa==xb){ // vertical: its visible part
    if (xa<x0 || xa>=x1)
      return;
    if (ya>yb){ const int t=ya; ya=yb; yb=t; }
    if (ya<y0) ya=y0;
    if (yb>=y1) yb=y1-1;
    if (ya<=yb)
      draw_line(xa,ya,xb,yb,c);
    return;
  }
  // other directions: drawn whole or not at all
  if (xa<x0 || xb<x0 || xa>=x1 || xb>=x1 || ya<y0 || yb<y0 || ya>=y1 || yb>=y1)
    return;
  draw_line(xa,ya,xb,yb,c);
}
static void mi_pixel(int x,int y,int c){
  drawRectangle(x,y,1,1,c);
}

// draws layout L of buffer s with its baseline at screen y=by and its left edge at x=bx,
// inside the box [x0,x1) x [y0,y1); caret: draw the caret too; selbg >= 0: the selection's box
// (L.sx..sh) on a background of that color
void mi_draw(const mi_layout & L,const char * s,int bx,int by,int x0,int y0,int x1,int y1,bool caret,int selbg){
  const mi_metrics & m=mi_device_metrics;
  int sx0=0,sy0=0,sx1=0,sy1=0;
  if (selbg>=0 && L.sw>0){ // 1 px around the box, clipped to the area
    sx0=bx+L.sx-1; sy0=by+L.sy-1; sx1=bx+L.sx+L.sw+1; sy1=by+L.sy+L.sh+1;
    if (sx0<x0) sx0=x0;
    if (sy0<y0) sy0=y0;
    if (sx1>x1) sx1=x1;
    if (sy1>y1) sy1=y1;
    // filled at the end: PrintMini sometimes paints its glyph cells white over what is drawn
    // before them, so the white pixels of the box are recolored once everything is drawn
  }
  for (size_t k=0;k<L.ops.size();++k){
    const mi_op & o=L.ops[k];
    const int x=bx+o.x,y=by+o.y,w=o.w,h=o.h;
    switch (o.code){
    case MI_TEXT: {
      const mi_font & f=o.small?m.small:m.big;
      char buf[64];
      const char * t=o.lit;
      if (!t){
        const int n=o.len<int(sizeof(buf))-1?o.len:int(sizeof(buf))-1;
        memcpy(buf,s+o.pos,n);
        buf[n]=0;
        t=buf;
      }
      if (x<x0 || x+o.w>x1 || y-f.asc<y0 || y+f.desc>y1)
        break; // text is drawn whole or not at all
#ifdef WITH_STEPS
      if (!o.lit && o.len==2 && ((unsigned char)s[o.pos]==0xc2 || (unsigned char)s[o.pos]==0xc3)){ // ± × · (showsteps): drawn, the fonts have none
        const unsigned char c1=s[o.pos+1];
        const int a=f.adv,sm=o.small,cx=x+a/2,mm=y-(sm?3:5),r=sm?2:3;
        if (c1==0xb1){ // ±: a + above a -
          const int l=x+1,rr=x+a-2,yp=y-(sm?5:6),hv=sm?2:3;
          drawRectangle(l,yp,rr-l+1,1,MI_INK);
          drawRectangle((l+rr)/2,yp-hv,1,2*hv+1,MI_INK);
          drawRectangle(l,y-(sm?1:0),rr-l+1,1,MI_INK);
          break;
        }
        if (c1==0x97){ // ×
          for (int k=-r;k<=r;++k){ drawRectangle(cx+k,mm+k,1,1,MI_INK); drawRectangle(cx+k,mm-k,1,1,MI_INK); }
          break;
        }
        if (c1==0xb7){ // ·
          drawRectangle(cx-1,mm-1,2,2,MI_INK);
          break;
        }
      }
#endif
      if (o.lit && (!strcmp(o.lit,"pi") || !strcmp(o.lit,"oo"))){
        if (o.lit[0]=='p'){ // pi: a bar on two legs, digit height
          const int a=w,s2=o.small?1:2,top=y-(o.small?6:9);
          drawRectangle(x,top,a-1,s2,MI_INK);
          drawRectangle(x+1,top,s2,y-top,MI_INK);
          drawRectangle(x+a-1-s2-(o.small?0:1),top,s2,y-top,MI_INK);
        }
        else { // infinity: two loops crossing in the middle, on the math axis
          static const char * const big[5]={".##...##.","#..#.#..#","#...#...#","#..#.#..#",".##...##."};
          static const char * const sml[3]={"##.##","#.#.#","##.##"};
          const char * const * pat=o.small?sml:big;
          const int nr=o.small?3:5,ym=y-(o.small?3:5);
          for (int r=0;r<nr;++r){
            for (int c=0;pat[r][c];++c){
              if (pat[r][c]=='#')
                mi_pixel(x+c,ym-nr/2+r,MI_INK);
            }
          }
        }
        break;
      }
      if (t[0]==0x1e && !t[1]){ // the arrow (lim, series), on the math axis
        const int ym=y-(o.small?3:5),aw=w-1;
        mi_line(x,ym,x+aw,ym,x0,y0,x1,y1,MI_INK);
        mi_line(x+aw-3,ym-3,x+aw,ym,x0,y0,x1,y1,MI_INK);
        mi_line(x+aw-3,ym+3,x+aw,ym,x0,y0,x1,y1,MI_INK);
        break;
      }
      if (const char * g=mi_greek(t,strlen(t))) // theta, alpha...: the letter
        t=g;
      if (o.small){ // transparent background (bit 7), absolute coordinates (bit 6)
        int X=x,Y=y-MI_SMALL_BASE;
        PrintMiniMini(&X,&Y,(unsigned char *)t,(1<<6)|(1<<7),TEXT_COLOR_BLACK,0);
      }
      else
        os_draw_string(x,y-MI_BIG_BASE,MI_INK,COLOR_WHITE,t,false);
      break;
    }
    case MI_DOT:
      if (x>=x0 && x+w<=x1 && y>=y0 && y+h<=y1)
        drawRectangle(x+w/2-1,y+h/2-1,2,2,MI_INK);
      break;
    case MI_HLINE: // fraction bar, 2 px like the results'
      mi_line(x,y,x+w-1,y,x0,y0,x1,y1,MI_INK);
      mi_line(x,y+1,x+w-1,y+1,x0,y0,x1,y1,MI_INK);
      break;
    case MI_SQRT: { // radical sign (6 px) and overbar, doubled like the results'
      const int ym=y+(2*h)/3;
      for (int d=0;d<2;++d){
        mi_line(x,ym+d,x+2,y+h-1,x0,y0,x1,y1,MI_INK);
        mi_line(x+2,y+h-1,x+5,y+d,x0,y0,x1,y1,MI_INK);
        mi_line(x+5,y+d,x+w-1,y+d,x0,y0,x1,y1,MI_INK);
      }
      break;
    }
    case MI_INTEGRAL: { // a tall S: stem, hooks at both ends, 3 px beyond the box each way
      const int ya=y-3>=y0?y-3:y0,yz=y+h+2<y1?y+h+2:y1-1;
      mi_line(x+3,ya+2,x+3,yz-2,x0,y0,x1,y1,MI_INK);
      mi_line(x+4,ya+2,x+4,yz-2,x0,y0,x1,y1,MI_INK);
      mi_line(x+4,ya+1,x+5,ya,x0,y0,x1,y1,MI_INK);
      mi_line(x+5,ya,x+7,ya,x0,y0,x1,y1,MI_INK);
      mi_line(x+2,yz-1,x+3,yz-1,x0,y0,x1,y1,MI_INK);
      mi_line(x,yz,x+2,yz,x0,y0,x1,y1,MI_INK);
      break;
    }
    case MI_SIGMA:
      mi_line(x,y,x+w-1,y,x0,y0,x1,y1,MI_INK);
      mi_line(x,y+h-1,x+w-1,y+h-1,x0,y0,x1,y1,MI_INK);
      mi_line(x,y,x+w/2,y+h/2,x0,y0,x1,y1,MI_INK);
      mi_line(x+w/2,y+h/2,x,y+h-1,x0,y0,x1,y1,MI_INK);
      break;
    case MI_LPAREN: case MI_RPAREN: { // curved: 3 segments, 2 px apart at the middle
      const bool l=o.code==MI_LPAREN;
      const int xo=l?x+w-2:x+1,xi=l?x+1:x+w-2,q=h/4;
      mi_line(xo,y,xi,y+q,x0,y0,x1,y1,MI_INK);
      mi_line(xi,y+q,xi,y+h-1-q,x0,y0,x1,y1,MI_INK);
      mi_line(xi,y+h-1-q,xo,y+h-1,x0,y0,x1,y1,MI_INK);
      break;
    }
    case MI_LBRACKET: case MI_RBRACKET: {
      const bool l=o.code==MI_LBRACKET;
      const int xs=l?x+1:x+w-2,xe=l?x+w-1:x;
      mi_line(xs,y,xs,y+h-1,x0,y0,x1,y1,MI_INK);
      mi_line(xs,y,xe,y,x0,y0,x1,y1,MI_INK);
      mi_line(xs,y+h-1,xe,y+h-1,x0,y0,x1,y1,MI_INK);
      break;
    }
    case MI_LBRACE: case MI_RBRACE: {
      const bool l=o.code==MI_LBRACE;
      const int xo=l?x+w-1:x,xm=x+w/2,xi=l?x:x+w-1,ym=y+h/2;
      mi_line(xo,y,xm,y+1,x0,y0,x1,y1,MI_INK);
      mi_line(xm,y+1,xm,ym-1,x0,y0,x1,y1,MI_INK);
      mi_line(xm,ym-1,xi,ym,x0,y0,x1,y1,MI_INK);
      mi_line(xi,ym,xm,ym+1,x0,y0,x1,y1,MI_INK);
      mi_line(xm,ym+1,xm,y+h-2,x0,y0,x1,y1,MI_INK);
      mi_line(xm,y+h-2,xo,y+h-1,x0,y0,x1,y1,MI_INK);
      break;
    }
    case MI_BAR:
      mi_line(x+w/2,y,x+w/2,y+h-1,x0,y0,x1,y1,MI_INK);
      break;
    case MI_BOX: // an empty slot: a light frame, like an online calculator's placeholder
      mi_line(x,y,x+w-1,y,x0,y0,x1,y1,COLOR_BLUE);
      mi_line(x,y+h-1,x+w-1,y+h-1,x0,y0,x1,y1,COLOR_BLUE);
      mi_line(x,y,x,y+h-1,x0,y0,x1,y1,COLOR_BLUE);
      mi_line(x+w-1,y,x+w-1,y+h-1,x0,y0,x1,y1,COLOR_BLUE);
      break;
    case MI_HINT: { // an argument's name in its empty box, small, grey
      if (x<x0 || x+w>x1 || y-m.small.asc<y0 || y+m.small.desc>y1)
        break;
      char buf[32];
      const int n=o.len<int(sizeof(buf))-1?o.len:int(sizeof(buf))-1;
      memcpy(buf,o.lit,n);
      buf[n]=0;
      int X=x,Y=y-MI_SMALL_BASE;
      PrintMiniMini(&X,&Y,(unsigned char *)buf,(1<<6)|(1<<7),TEXT_COLOR_BLUE,0);
      break;
    }
    }
  }
  if (sx1>sx0 && sy1>sy0){ // the selection's background: its white pixels
    unsigned short * V=(unsigned short *)GetVRAMAddress();
    const unsigned short bg=selbg;
    for (int yy=sy0;yy<sy1;++yy){
      unsigned short * r=V+yy*LCD_WIDTH_PX;
      for (int xx=sx0;xx<sx1;++xx){
        if (r[xx]==COLOR_WHITE)
          r[xx]=bg;
      }
    }
  }
  if (caret){
    const int cx=bx+L.cx,cy=by+L.cy;
    if (cx>=x0 && cx+2<=x1 && cy>=y0 && cy+L.ch<=y1)
      drawRectangle(cx,cy,2,L.ch,MI_INK);
  }
}

// ---------------------------------------------------------------- graph thumbnails
// A graph in the history is a line: 0x80, the format 0x01 (1 bit per pixel), the width and the
// height on 3 digits each ("160105"), the text to copy (the command) ended by 0xFF, then the
// pixels (row by row, no 0 byte): 0x80..0xff: 7 pixels (bit 6 first, 1: black); 0x07..0x7f:
// v-7 white pixels then a black one; 0x01..0x06: v*128 white pixels; the last white ones omitted.
// A 3D graph: the middle of the screen, a pixel for a pixel (mi_thumb_capture);
// a 2D graph is drawn again at the thumbnail's size (zdisplay.cc, graph_thumb), read a pixel for a
// pixel.
static const int MI_TH_Y0=STATUS_AREA_PX;
// the size of the thumbnail of a 2D graph: 2/3 of the width, 5 rows of the history (18 px), about
// half the height
int mi_thumb_w(){ return LCD_WIDTH_PX*2/3; }
int mi_thumb_h(){ return 5*18; }
// a pixel of the screen (rgb 565) drawn black in a thumbnail: not white nor light grey
static inline bool mi_th_dark(unsigned short c){
  return (c>>11)<24 || ((c>>5)&0x3f)<48 || (c&0x1f)<24;
}
// the thumbnail being read: its width, sc x sc screen pixels for one of its pixels, its top left
// corner on the screen, 3D: the pixels read as a 3D graph (mi_th_3d)
static int mi_th_w,mi_th_s,mi_th_x0=0,mi_th_y0=MI_TH_Y0;
static bool mi_th_3d=false;
// a 3D graph (zdisplay.cc, glsurface): a black background, the surface white with black stripes
// (its relief), blue below, the box's edges and the axes in other colors. Drawn black in the
// thumbnail: the stripes and the surface's outline (in each column, its first and last row), the
// blue side half (a checkerboard), the edges and the axes; white: the surface and the background
static short mi_th_cmin[LCD_WIDTH_PX],mi_th_cmax[LCD_WIDTH_PX]; // a column's surface rows
static inline bool mi_th_white(unsigned short c){
  return (c>>11)>=24 && ((c>>5)&0x3f)>=48 && (c&0x1f)>=24;
}
static inline bool mi_th_blue(unsigned short c){
  return (c>>11)<10 && ((c>>5)&0x3f)<20 && (c&0x1f)>=15;
}
static bool mi_th_ink3d(const unsigned short * r){
  const unsigned short c=*r;
  const int off=r-(const unsigned short *)GetVRAMAddress(),y=off/LCD_WIDTH_PX,x=off-y*LCD_WIDTH_PX;
  const bool w=mi_th_white(c),b=mi_th_blue(c);
  if (c && !w && !b) // an edge, an axis
    return true;
  if (y<mi_th_cmin[x] || y>mi_th_cmax[x]) // the background
    return false;
  if (y==mi_th_cmin[x] || y==mi_th_cmax[x] || !c) // the outline, a stripe
    return true;
  return b && ((x+y)&1);
}
static inline bool mi_th_ink(const unsigned short * r){
  return mi_th_3d?mi_th_ink3d(r):mi_th_dark(*r);
}
// pixel p of the thumbnail dark; the row (y: screen row of row ry) moves with p, no division
struct mi_th_scan {
  const unsigned short * y;
  int ry;
};
static bool mi_th_px(mi_th_scan & S,int p){
  while (p>=S.ry+mi_th_w){
    S.ry+=mi_th_w;
    S.y+=mi_th_s*LCD_WIDTH_PX;
  }
  while (p<S.ry){
    S.ry-=mi_th_w;
    S.y-=mi_th_s*LCD_WIDTH_PX;
  }
  const unsigned short * r=S.y+mi_th_s*(p-S.ry);
  if (mi_th_s==1)
    return mi_th_ink(r);
  return mi_th_ink(r) || mi_th_ink(r+1) || mi_th_ink(r+LCD_WIDTH_PX) || mi_th_ink(r+LCD_WIDTH_PX+1);
}
// size of the thumbnail s; false if s is not a thumbnail
bool mi_thumb_size(const char * s,int * w,int * h){
  const unsigned char * u=(const unsigned char *)s;
  if (!u || u[0]!=0x80 || u[1]!=1)
    return false;
  for (int i=2;i<8;++i){
    if (u[i]<'0' || u[i]>'9')
      return false;
  }
  *w=(u[2]-'0')*100+(u[3]-'0')*10+(u[4]-'0');
  *h=(u[5]-'0')*100+(u[6]-'0')*10+(u[7]-'0');
  return *w>0 && *h>0;
}
// the text of the thumbnail s (its command): its start, its length in *len; 0 if not a thumbnail
const char * mi_thumb_text(const char * s,int * len){
  int w,h;
  if (!mi_thumb_size(s,&w,&h))
    return 0;
  const char * t=s+8,* e=t;
  while (*e && (unsigned char)*e!=0xff)
    ++e;
  *len=e-t;
  return t;
}
// the graph on the screen as a thumbnail with no text (malloc'ed, 0 ended); 0 if no memory:
// mi_thumb_capture the whole screen reduced 2x2 (3D), mi_thumb_capture_rect its w x h top left
// corner, a pixel for a pixel (a 2D graph drawn that size)
static char * mi_thumb_read(int tw,int th);
// a 3D graph: the middle of the screen a pixel for a pixel, 4/5 of the width, 7 rows of the history
// (126 px), centered on the surface (on what is drawn if there is no surface); too large for the
// history line (EDIT_LINE_ALLOC, console.h, with the command): reduced 2x2
char * mi_thumb_capture(){
  const unsigned short * V=(const unsigned short *)GetVRAMAddress();
  const int W=(LCD_WIDTH_PX*4/5)&~1,H=7*18,x0=(LCD_WIDTH_PX-W)/2;
  int ys=LCD_HEIGHT_PX,ye=-1,ds=LCD_HEIGHT_PX,de=-1; // the surface's rows, what is drawn's
  for (int x=0;x<LCD_WIDTH_PX;++x){
    short a=LCD_HEIGHT_PX,b=-1;
    for (int y=STATUS_AREA_PX;y<LCD_HEIGHT_PX;++y){
      const unsigned short c=V[y*LCD_WIDTH_PX+x];
      if (mi_th_white(c) || mi_th_blue(c)){
        if (y<a) a=y;
        b=y;
      }
      if (c && x>=x0 && x<x0+W){
        if (y<ds) ds=y;
        if (y>de) de=y;
      }
    }
    mi_th_cmin[x]=a;
    mi_th_cmax[x]=b;
    if (x>=x0 && x<x0+W && b>=0){
      if (a<ys) ys=a;
      if (b>ye) ye=b;
    }
  }
  if (ye<0){
    ys=ds;
    ye=de;
  }
  int y0=ye<0?STATUS_AREA_PX:(ys+ye+1)/2-H/2;
  if (y0>LCD_HEIGHT_PX-H) y0=LCD_HEIGHT_PX-H;
  if (y0<STATUS_AREA_PX) y0=STATUS_AREA_PX;
  mi_th_3d=true;
  mi_th_x0=x0;
  mi_th_y0=y0;
  mi_th_s=1;
  char * r=mi_thumb_read(W,H);
  if (r && strlen(r)+300>=EDIT_LINE_ALLOC){ // (300: the command)
    free(r);
    mi_th_s=2;
    r=mi_thumb_read(W/2,H/2);
  }
  mi_th_3d=false;
  mi_th_x0=0;
  mi_th_y0=MI_TH_Y0;
  return r;
}
char * mi_thumb_capture_rect(int w,int h){
  mi_th_s=1;
  return mi_thumb_read(w>LCD_WIDTH_PX?LCD_WIDTH_PX:w,h>LCD_HEIGHT_PX-STATUS_AREA_PX?LCD_HEIGHT_PX-STATUS_AREA_PX:h);
}
static char * mi_thumb_read(int tw,int th){
  mi_th_w=tw;
  const int n=tw*th;
  unsigned char * o=(unsigned char *)malloc(n/7+14); // the worst case: 7 pixels per byte
  if (!o)
    return 0;
  o[0]=0x80;
  o[1]=1;
  o[2]='0'+tw/100; o[3]='0'+tw/10%10; o[4]='0'+tw%10;
  o[5]='0'+th/100; o[6]='0'+th/10%10; o[7]='0'+th%10;
  o[8]=0xff; // no text yet (console_output_thumb)
  int k=9;
  // pixel p dark: one of its screen pixels
  mi_th_scan scr={(const unsigned short *)GetVRAMAddress()+mi_th_y0*LCD_WIDTH_PX+mi_th_x0,0};
  for (int p=0;p<n;){
    int w=0;
    while (p+w<n && !mi_th_px(scr,p+w))
      ++w;
    if (p+w>=n) // the last white pixels
      break;
    if (w>=128){
      const int c=w/128>6?6:w/128;
      o[k++]=c;
      p+=c*128;
      continue;
    }
    if (w>=6 && w<=120){
      o[k++]=7+w;
      p+=w+1;
      continue;
    }
    int v=0x80;
    for (int j=0;j<7;++j){
      if (p+j<n && mi_th_px(scr,p+j))
        v|=0x40>>j;
    }
    o[k++]=v;
    p+=7;
  }
  if (is_wchar(o[k-1])) // the console's length count steps over 2 bytes there: not past the end
    o[k++]=0x80;
  o[k]=0;
  unsigned char * r=(unsigned char *)realloc(o,k+1); // the heap back
  return (char *)(r?r:o);
}
// draws the thumbnail s with its top left corner at (x0,y0), its rows outside [ymin,ymax) not
void mi_thumb_draw(const char * s,int x0,int y0,int ymin,int ymax){
  int w,h,len;
  if (!mi_thumb_size(s,&w,&h) || !mi_thumb_text(s,&len))
    return;
  const unsigned char * u=(const unsigned char *)s+8+len;
  if (*u!=0xff)
    return;
  ++u;
  // written in the screen memory (8 bits per pixel), the position followed without division
  unsigned short * const scr=(unsigned short *)GetVRAMAddress();
  const unsigned short ink=COLOR_BLACK;
  int x=0,y=0; // the current pixel
  for (;*u && y<h;++u){
    int v=*u,k; // k: white pixels before a black one (-1: none)
    if (v>=0x80){ // 7 pixels
      for (int j=0;j<7;++j){
        if (v&(0x40>>j)){
          const int Y=y0+y,X=x0+x;
          if (y<h && Y>=ymin && Y<ymax && X>=0 && X<LCD_WIDTH_PX)
            scr[Y*LCD_WIDTH_PX+X]=ink;
        }
        if (++x==w){
          x=0;
          ++y;
        }
      }
      continue;
    }
    k=v>=7?v-7:v*128;
    for (x+=k;x>=w;x-=w)
      ++y;
    if (v>=7){ // the black pixel
      const int Y=y0+y,X=x0+x;
      if (y<h && Y>=ymin && Y<ymax && X>=0 && X<LCD_WIDTH_PX)
        scr[Y*LCD_WIDTH_PX+X]=ink;
      if (++x==w){
        x=0;
        ++y;
      }
    }
  }
}

// ---------------------------------------------------------------- the console history in 2D
// (console.cc): an input or a result of k rows is its line (the giac text, for copy, recall and
// the saved session) followed by k-1 LINE_TYPE_CONT lines. Results: implicit products drawn as
// such (2*x: 2x), the user's groups around a numerator or a denominator not drawn.
bool mi_python_mode(); // mathinput_eval.cc
bool mi_hist2d=true; // the history drawn in 2D (Config menu, console.cc); 1D: more lines visible
static void mi_hist_metrics(mi_metrics & m,bool output){
  m=mi_device_metrics;
  if (output)
    m.flags|=MI_F_IMPLDOT|MI_F_TIDY;
}
// the layout of history line s: a result too wide in the normal font is laid out in the small
// one (MI_F_SMALL); still too wide, it is scrolled with the arrows (mi_hist_hscroll)
static const int MI_HSTEP=16; // pixels per arrow press
// a large result costs up to 4 layouts (the static pool overflows: again in the big one; too
// wide: again in the small font), at each redraw: what the last such results needed is
// remembered (by a hash of the text), they are laid out once
struct mi_hist_memo { unsigned long h; int n; int flags, ad; }; // ad: asc+desc
static mi_hist_memo mi_memo[4];
static int mi_memo_next;
static unsigned long mi_hash(const char * s,int n){
  unsigned long h=2166136261UL;
  for (int i=0;i<n;++i)
    h=((h^(unsigned char)s[i])*16777619UL)&0xffffffffUL;
  return h;
}
static void mi_hist_layout(const char * s,int n,bool output,mi_metrics & m,mi_layout & L){
  mi_hist_metrics(m,output);
  if (!output){
    mi_build(s,n,-1,m,L);
    return;
  }
  const unsigned long h=mi_hash(s,n);
  for (int i=0;i<4;++i){
    if (mi_memo[i].n==n && mi_memo[i].h==h){
      m.flags|=mi_memo[i].flags;
      mi_build(s,n,-1,m,L);
      return;
    }
  }
  mi_build(s,n,-1,m,L);
  if (L.width>LCD_WIDTH_PX-6){
    m.flags|=MI_F_SMALL;
    mi_build(s,n,-1,m,L);
  }
  const int f=(m.flags & MI_F_SMALL)|(mi_build_big?MI_F_BIG:0);
  if (f){
    mi_memo[mi_memo_next].h=h;
    mi_memo[mi_memo_next].n=n;
    mi_memo[mi_memo_next].flags=f;
    mi_memo[mi_memo_next].ad=L.asc+L.desc;
    mi_memo_next=(mi_memo_next+1)%4;
  }
}
// rows of rowh pixels that line s takes in 2D (at most maxrows), 0: drawn as text (Python,
// programs, strings, too wide or too tall)
// a plain text (a message, a print output: "Session saved") and not a result: two words separated
// by blanks, outside the strings; giac's results have blanks only around a few operators
static bool mi_hist_words(const char * s,int n){
  static const char * const kw[]={"and","or","xor","not","mod","div","union","intersect","minus",0};
  bool inq=false;
  for (int i=0;i<n;++i){
    if (s[i]=='"')
      inq=!inq;
    if (inq || s[i]!=' ' || i==0)
      continue;
    int a=i,b=i;
    while (a>0 && (isalnum((unsigned char)s[a-1]) || s[a-1]=='_'))
      --a;
    while (b<n && s[b]==' ')
      ++b;
    int e=b;
    while (e<n && (isalnum((unsigned char)s[e]) || s[e]=='_'))
      ++e;
    if (a==i || e==b || isdigit((unsigned char)s[a]) || isdigit((unsigned char)s[b]))
      continue; // not two words (a blank near an operator, a number)
    bool op=false;
    for (int k=0;kw[k];++k){
      const int l=strlen(kw[k]);
      if ((i-a==l && !strncmp(s+a,kw[k],l)) || (e-b==l && !strncmp(s+b,kw[k],l)))
        op=true;
    }
    if (!op)
      return true;
  }
  return false;
}
static int mi_hist_k(const char * s,bool output,int rowh,int maxrows){
  if (!s || !s[0] || !mi_hist2d || mi_python_mode())
    return 0;
  const int n=strlen(s);
  if (n>1024)
    return 0;
  for (int i=0;i<n;++i){
    if (s[i]==1 || s[i]==char(0x9c) || (s[i]=='\n' && !(output && s[0]=='['))) // programs: as text (giac prints a
      return 0;                                    // matrix result with a newline after each row)
    if (s[i]=='"' && (!output || i==0)) // an input with a string, a string result: as text; strings
      return 0;                         // inside a result (tabvar's cells): drawn, without quotes
  }
  int b0=0; // the first non blank
  while (b0<n && (s[b0]==' ' || s[b0]=='\t'))
    ++b0;
  if ((s[b0]=='/' && s[b0+1]=='/') || mi_hist_words(s,n) || (output && s[b0]=='\'')) // a comment
    return 0; // (// Success, also loaded as an input from a session), a message, a Python string: as text
  mi_metrics m;
  mi_layout L;
  mi_hist_layout(s,n,output,m,L);
  if (!output && L.width>LCD_WIDTH_PX-6)
    return 0; // an input too wide: the text, scrolled with the arrows (a result: scrolled in 2D)
  int k=(L.asc+L.desc+1+rowh-1)/rowh; // 1 px margin: a plain line takes one row
  if (k<1)
    k=1;
  if (k<2 && output && L.width>LCD_WIDTH_PX-6)
    k=2; // a result wider than the screen: a 2D block (console.cc draws a one row line as text),
         // so that it is drawn small and scrolled with the arrows (mi_hist_draw)
  return k>maxrows?0:k;
}
// rows of rowh pixels that history line s takes in 2D, at most maxrows; 1: drawn as text
int mi_hist_rows(const char * s,bool output,int rowh,int maxrows){
  if (!s || !s[0] || !mi_hist2d)
    return 1;
  int tw,th;
  if (mi_thumb_size(s,&tw,&th)) // a graph thumbnail
    return (th+rowh-1)/rowh<=maxrows?(th+rowh-1)/rowh:1;
  const int k=mi_hist_k(s,output,rowh,maxrows);
  return k?k:1;
}
// result s is drawn in 2D in the history (check_do_graph: the 2D editor need not show it)
bool mi_hist_shows(const char * s,int rowh,int maxrows){
  return mi_hist_k(s,true,rowh,maxrows)>0;
}
// draws history line s in 2D in the block [top,top+height) (an input left-aligned, a result
// right-aligned), nothing outside [ymin,ymax); false if it does not fit (drawn as text then)
// 2D line s drawn on height px reaches its first or last row (where the selection's frame is)
bool mi_hist_tight(const char * s,bool output,int height){
  int tw,th;
  if (mi_thumb_size(s,&tw,&th))
    return true;
  const int n=strlen(s);
  if (output){ // a large result: known without laying it out
    const unsigned long h=mi_hash(s,n);
    for (int i=0;i<4;++i){
      if (mi_memo[i].n==n && mi_memo[i].h==h)
        return mi_memo[i].ad+1>=height;
    }
  }
  mi_metrics m;
  mi_layout L;
  mi_hist_layout(s,n,output,m,L);
  return L.asc+L.desc+1>=height;
}
// arrow presses that scroll result s, drawn in 2D, to its right end (0: it fits the screen)
int mi_hist_hscroll(const char * s,bool output){
  int tw,th;
  if (!s || !s[0] || !output || mi_thumb_size(s,&tw,&th))
    return 0;
  mi_metrics m;
  mi_layout L;
  mi_hist_layout(s,strlen(s),output,m,L);
  const int over=L.width-(LCD_WIDTH_PX-16);
  return over>0?(over+MI_HSTEP-1)/MI_HSTEP:0;
}
// scroll: arrow presses to the right (a result wider than the screen; clamped)
bool mi_hist_draw(const char * s,bool output,int top,int height,int ymin,int ymax,int scroll){
  int tw,th;
  if (mi_thumb_size(s,&tw,&th)){
    if (th>height || tw>LCD_WIDTH_PX)
      return false;
    mi_thumb_draw(s,LCD_WIDTH_PX-4-tw,top+(height-th)/2,ymin,ymax); // right-aligned as the results
    return true;
  }
  mi_metrics m;
  mi_layout L;
  mi_hist_layout(s,strlen(s),output,m,L);
  if (L.asc+L.desc+1>height || (!output && L.width>LCD_WIDTH_PX-4))
    return false;
  const int by=top+(height-(L.asc+L.desc))/2+L.asc;
  if (L.width<=LCD_WIDTH_PX-6){
    const int bx=output?LCD_WIDTH_PX-4-L.width:2;
    mi_draw(L,s,bx,by,0,ymin,LCD_WIDTH_PX,ymax,false,-1);
    return true;
  }
  // wider than the screen: left-aligned, shifted by the scroll, clipped inside the frame; a
  // chevron at each side where there is more
  const int maxoff=L.width-(LCD_WIDTH_PX-16);
  int off=scroll*MI_HSTEP;
  if (off>maxoff)
    off=maxoff;
  if (off<0)
    off=0;
  mi_draw(L,s,8-off,by,7,ymin,LCD_WIDTH_PX-7,ymax,false,-1); // the chevrons outside
  const int ym=top+height/2;
  if (ym-3>=ymin && ym+3<ymax){
    if (off>0){
      mi_line(4,ym-3,1,ym,0,ymin,LCD_WIDTH_PX,ymax,COLOR_BLUE);
      mi_line(1,ym,4,ym+3,0,ymin,LCD_WIDTH_PX,ymax,COLOR_BLUE);
    }
    if (off<maxoff){
      mi_line(LCD_WIDTH_PX-5,ym-3,LCD_WIDTH_PX-2,ym,0,ymin,LCD_WIDTH_PX,ymax,COLOR_BLUE);
      mi_line(LCD_WIDTH_PX-2,ym,LCD_WIDTH_PX-5,ym+3,0,ymin,LCD_WIDTH_PX,ymax,COLOR_BLUE);
    }
  }
  return true;
}

#ifdef WITH_STEPS
#include <string>
#include <vector>
// ---------------------------------------------------------------- showsteps' screen
// The steps of a calculation (showsteps.cc) down the screen: the problem, each step (its number
// and title in blue, the rule's formula in the small font, its math in 2D), the answer in a box.
// The step being read has a blue bar on its left: up/down (left/right) go to the step before /
// after, a line wider than the screen is scrolled with left/right first. EXIT, EXE, OK: back.
struct mi_sv_line { std::string s; int kind,indent,asc,desc,w; }; // kind 0: a title, 1: 2D, 2: 2D small
struct mi_sv_block { std::vector<mi_sv_line> l; int top,h,w; bool box; };
static const int MI_SV_TH=18; // a title's row (Casio: the medium font, PrintMini; the small one, os_draw_string_small, was followed by hangs of the session's save)
static void mi_sv_build(const mi_sv_line & l,mi_metrics & m,mi_layout & L){
  mi_hist_metrics(m,true);
  if (l.kind==2)
    m.flags|=MI_F_SMALL;
  mi_build(l.s.c_str(),l.s.size(),-1,m,L);
}
// s split at its top-level = (kept at the start of a piece) and , (kept at the end)
static void mi_sv_pieces(const std::string & s,std::vector<std::string> & p){
  int d=0,a=0;
  bool q=false;
  const int n=s.size();
  for (int i=0;i<n;++i){
    const char c=s[i];
    if (c=='"')
      q=!q;
    if (q)
      continue;
    if (c=='(' || c=='[' || c=='{')
      ++d;
    else if (c==')' || c==']' || c=='}')
      --d;
    else if (d==0 && c=='=' && i>a && !strchr("<>!:=",s[i-1]) && (i+1>=n || s[i+1]!='=')){
      p.push_back(s.substr(a,i-a));
      a=i;
    }
    else if (d==0 && c==',' && i+1<n){
      p.push_back(s.substr(a,i+1-a));
      a=i+1;
    }
  }
  p.push_back(s.substr(a,s.size()-a)); // (uSTL on the eZ80: substr(o) with o>0 wraps)
}
// the lines of math s at indent x0: in the big font if it fits, else in the small one, else
// cut at its = and , (as many pieces on a line as fit); small: the small font only
static void mi_sv_math(mi_sv_block & b,const std::string & s,int x0,bool small){
  const int W=LCD_WIDTH_PX-6-x0;
  mi_metrics m;
  mi_layout L;
  mi_sv_line l;
  l.indent=x0;
  for (int k=small?2:1;k<=2;++k){
    l.s=s;
    l.kind=k;
    mi_sv_build(l,m,L);
    if (L.width<=W || k==2)
      break;
  }
  if (L.width<=W){
    l.asc=L.asc; l.desc=L.desc; l.w=L.width;
    b.l.push_back(l);
    return;
  }
  std::vector<std::string> p;
  mi_sv_pieces(s,p);
  for (size_t i=0;i<p.size();){ // the longest run of pieces that fits (one at least)
    size_t j=i+1;
    std::string t=p[i];
    l.s=t;
    mi_sv_build(l,m,L);
    int asc=L.asc,desc=L.desc,w=L.width;
    for (;j<p.size();++j){
      l.s=t+p[j];
      mi_sv_build(l,m,L);
      if (L.width>W)
        break;
      t=l.s;
      asc=L.asc; desc=L.desc; w=L.width;
    }
    l.s=t; l.asc=asc; l.desc=desc; l.w=w;
    l.indent=i?x0+8:x0; // the next lines of the same math a bit to the right
    b.l.push_back(l);
    i=j;
  }
}
// n written in s (decimal, at most 11 chars and the 0): the Casio's sprintf of %d is wrong
static void mi_itoa(char * s,int n){
  char t[12];
  int k=0;
  unsigned u=n<0?-(unsigned)n:n;
  do { t[k++]='0'+u%10; u/=10; } while (u && k<11);
  if (n<0) *s++='-';
  while (k) *s++=t[--k];
  *s=0;
}
static void mi_sv_title(mi_sv_block & b,const char * t,int x0){ // (on lines: cut between words)
  const int W=LCD_WIDTH_PX-4-x0;
  std::string s(t),cur;
  for (size_t i=0;i<=s.size();){
    size_t j=s.find_first_of(" \n",i);
    if (j==std::string::npos) j=s.size();
    const std::string w=s.substr(i,j-i);
    const std::string c=cur.empty()?w:cur+" "+w;
    if (!cur.empty() && os_draw_string(0,0,COLOR_BLACK,COLOR_WHITE,c.c_str(),true)>W){
      mi_sv_line l;
      l.s=cur; l.kind=0; l.indent=x0; l.asc=MI_SV_TH; l.desc=0; l.w=0;
      b.l.push_back(l);
      cur=w;
    }
    else cur=c;
    if (j<s.size() && s[j]=='\n'){
      mi_sv_line l;
      l.s=cur; l.kind=0; l.indent=x0; l.asc=MI_SV_TH; l.desc=0; l.w=0;
      b.l.push_back(l);
      cur.clear();
    }
    i=j+1;
  }
  if (!cur.empty() || b.l.empty()){
    mi_sv_line l;
    l.s=cur; l.kind=0; l.indent=x0; l.asc=MI_SV_TH; l.desc=0; l.w=0;
    b.l.push_back(l);
  }
}
bool mi_steps_view(const char * problem,const char * const * title,const char * const * formula,const char * const * math,const int * depth,int n,const char * answer,bool fr){
  // called during the evaluation (showsteps): its abort timer reads the keyboard and draws the
  // hourglass every 100 ms (giac's check_execution_abort): off while the steps are read (EXIT
  // had to be typed twice, the screen frozen after the steps)
  const int eip=giac::execution_in_progress;
  giac::execution_in_progress=0;
  const bool frz=giac::freeze; // (giac's draw_line, used here, sets it: "Ecran fige" after the steps)
  std::vector<mi_sv_block> B(n+2);
  int num=0;
  for (int i=0;i<n+2;++i){
    mi_sv_block & b=B[i];
    b.box=i==n+1;
    if (i==0){
      mi_sv_title(b,fr?"Probleme":"Problem",6);
      mi_sv_math(b,problem,10,false);
    }
    else if (i<=n){
      const int x0=8+10*depth[i-1];
      if (title[i-1] && *title[i-1]){
        char buf[160];
        mi_itoa(buf,++num); // (the Casio libc: no snprintf, its sprintf of %d wrong, it overflowed buf)
        strcat(buf,". ");
        strncat(buf,title[i-1],sizeof(buf)-strlen(buf)-1);
        mi_sv_title(b,buf,x0);
        if (formula[i-1] && *formula[i-1])
          mi_sv_math(b,formula[i-1],x0+18,true); // well to the right: its integral sign not under the math's
      }
      if (math[i-1] && *math[i-1]) // (a step of giac's text only: no math)
        mi_sv_math(b,math[i-1],x0+2,false);
    }
    else {
      mi_sv_title(b,fr?"Resultat":"Answer",6);
      mi_sv_math(b,answer,14,false);
    }
    int h=b.box?6:2,w=0;
    for (size_t k=0;k<b.l.size();++k){
      h+=b.l[k].asc+b.l[k].desc+(b.l[k].kind?6:0); // 2D: 3 px above and below (an integral sign's ends)
      if (b.l[k].indent+b.l[k].w>w)
        w=b.l[k].indent+b.l[k].w;
    }
    b.h=h;
    b.w=w;
    b.top=i?B[i-1].top+B[i-1].h+4:2;
  }
  const int H=LCD_HEIGHT_PX-STATUS_AREA_PX,Y0=STATUS_AREA_PX; // (Casio: absolute coordinates, the status area is the first STATUS_AREA_PX rows)
  int cur=0,scroll=0,hs=0; // the step being read, the screen's first row, its horizontal scroll
  for (;;){
    const mi_sv_block & c=B[cur];
    if (c.h+4>H){ // taller than the screen: scrolled inside it (up/down)
      if (scroll<c.top-2)
        scroll=c.top-2;
      if (scroll>c.top+c.h+2-H)
        scroll=c.top+c.h+2-H;
    }
    else if (c.top-2<scroll)
      scroll=c.top-2;
    else if (c.top+c.h+2>scroll+H)
      scroll=c.top+c.h+2-H;
    const int over=c.w-(LCD_WIDTH_PX-4); // the current step wider than the screen: hs px scrolled
    if (hs>over)
      hs=over>0?over:0;
    static char msg[64]; // (static: the OS may keep the status message's address)
    if (cur>0 && cur<=n)
      { // (no sprintf of %d: by hand)
        char a[12];
        strcpy(msg,fr?"Etape ":"Step ");
        mi_itoa(a,cur); strcat(msg,a);
        strcat(msg,"/");
        mi_itoa(a,n); strcat(msg,a);
        strcat(msg,fr?", EXIT: quitter":", EXIT: quit");
      }
    else
      strcpy(msg,fr?"haut/bas: etapes, EXIT: quitter":"up/down: steps, EXIT: quit");
    for (size_t k=strlen(msg);k<34;++k) // blanks: no end of a longer message left
      msg[k]=' ';
    msg[34]=0;
    statuslinemsg(msg);
    drawRectangle(0,Y0,LCD_WIDTH_PX,H,COLOR_WHITE);
    for (int i=0;i<n+2;++i){
      const mi_sv_block & b=B[i];
      const int y0=b.top-scroll,dx=i==cur?-hs:0;
      if (y0+b.h<=0 || y0>=H)
        continue;
      if (i==cur){
        const int a=y0<0?0:y0,z=y0+b.h>H?H:y0+b.h;
        drawRectangle(0,Y0+a,3,z-a,COLOR_BLUE);
      }
      int y=y0+(b.box?3:1);
      for (size_t k=0;k<b.l.size();++k){
        const mi_sv_line & l=b.l[k];
        if (l.kind==0){
          if (y>=0 && y+MI_SV_TH<=H)
            os_draw_string(l.indent,Y0+y,COLOR_BLUE,COLOR_WHITE,l.s.c_str(),false); // (Casio: absolute coordinates, the status area included)
          y+=MI_SV_TH;
          continue;
        }
        mi_metrics m;
        mi_layout L;
        mi_sv_build(l,m,L);
        y+=3;
        if (y+l.asc+l.desc>0 && y<H)
          mi_draw(L,l.s.c_str(),l.indent+dx,Y0+y+l.asc,4,Y0,LCD_WIDTH_PX,LCD_HEIGHT_PX,false,-1);
        y+=l.asc+l.desc+3;
      }
      if (b.box){ // the answer framed
        int x1=b.w+4+dx;
        if (x1>LCD_WIDTH_PX-1)
          x1=LCD_WIDTH_PX-1;
        const int ya=y0+MI_SV_TH+1,yb=y0+b.h-1;
        if (ya>=0 && yb<H){
          draw_line(10,Y0+ya,x1,Y0+ya,COLOR_BLACK);
          draw_line(10,Y0+yb,x1,Y0+yb,COLOR_BLACK);
          draw_line(10,Y0+ya,10,Y0+yb,COLOR_BLACK);
          draw_line(x1,Y0+ya,x1,Y0+yb,COLOR_BLACK);
        }
      }
    }
    int key;
    menu_as_exit=true; // MENU: back to the console (as EXIT), where MENU saves the session (here its save hung)
    ck_getkey(&key); // (not the OS's GetKey: MENU went to the OS, MENU MENU crashed)
    menu_as_exit=false;
    if (key==KEY_SHUTDOWN || key==KEY_CTRL_EXIT || key==KEY_CTRL_EXE || key==KEY_CTRL_OK || key==KEY_CTRL_AC)
      break;
    if (key==KEY_CTRL_RIGHT && over>0 && hs<over){
      hs+=32;
      continue;
    }
    if (key==KEY_CTRL_LEFT && hs>0){
      hs-=32;
      if (hs<0)
        hs=0;
      continue;
    }
    if (key==KEY_CTRL_DOWN && c.h+4>H && scroll<c.top+c.h+2-H){
      scroll+=H/2;
      continue;
    }
    if (key==KEY_CTRL_UP && c.h+4>H && scroll>c.top-2){
      scroll-=H/2;
      continue;
    }
    if ((key==KEY_CTRL_DOWN || key==KEY_CTRL_RIGHT) && cur<n+1){
      ++cur;
      hs=0;
    }
    if ((key==KEY_CTRL_UP || key==KEY_CTRL_LEFT) && cur>0){
      --cur;
      hs=0;
    }
  }
  set_xcas_status(); // the console's status line back
  giac::execution_in_progress=eip;
  giac::freeze=frz;
  return true;
}
#endif // WITH_STEPS
