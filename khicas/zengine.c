int chess();

#ifdef CHESS

#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>

#ifdef FXCG
#include <fxcg/display.h>
#include <fxcg/keyboard.h>
#include <fxcg/file.h>
#endif

#ifdef HPG1
#include "k_csdk.h"
#endif

static int ai_level=1; // AI reflexion level
static char player_move[8]={0};
static char ai_move[8]={0};

#define W while
#if 1
/* Remplace l'ancien #define K(A,B) *(int*)(T+A+(B&8)+S*(B&7)) */
static inline int read_k(int A, int B, const char* T, int S) {
  int val;
  const char* ptr = T + A + (B & 8) + S * (B & 7);
  memcpy(&val, ptr, sizeof(int));
  return val;
}
#define K(A,B) read_k(A, B, T, S)
#else
#define K(A,B) *(int*)(T+A+(B&8)+S*(B&7))
#endif

#define J(A) K(y+A,b[y])-K(x+A,u)-K(H+A,t)

#ifdef FXCG
#define U (1<<16)
struct _ {
  int K,V;
  char X,Y,D;
};
struct _ * A = 0;
#else
#define U (1<<17)
struct _ {int K,V;char X,Y,D;} A[U+8]={0};           /* hash table, 16M+8 entries*/
#endif

int M=136,S=128,I=8e3,Q,O,K,N,R,J,Z,k=16,*p,c[9]; /* M=0x88                */

char L,
  w[]={0,2,2,7,-1,8,12,23},                      /* relative piece values    */
  o[]={-16,-15,-17,0,1,16,0,1,16,15,17,0,14,18,31,33,0, /* step-vector lists */
       7,-1,11,6,8,3,6,                          /* 1st dir. in o[] per piece*/
       6,3,5,7,4,5,3,6},                         /* initial piece setup      */
  b[129],                                        /* board: half of 16x8+dummy*/
  T[1035];                                       /* hash translation table   */

long Nmax = 1000000;   /* variable globale, au lieu de la constante 1e6 */

int D(q,l,e,E,z,n)          /* recursive minimax search, k=moving side, n=depth*/
     int q,l,e,E,z,n;        /* (q,l)=window, e=current eval. score, E=e.p. sqr.*/
{                       /* e=score, z=prev.dest; J,Z=hashkeys; return score*/
  int j,r,m,v,d,h,i,F,G,V,P,f=J,g=Z,C,s;
  char t,p,u,x,y,X,Y,H,B;
  struct _*a=A+(J+k*E&U-1);                     /* lookup pos. in hash table*/

  q--;                                          /* adj. window: delay bonus */
  k^=24;                                        /* change sides             */
  d=a->D;m=a->V;X=a->X;Y=a->Y;                  /* resume at stored depth   */
  if(a->K-Z|z|                                  /* miss: other pos. or empty*/
     !(m<=q|X&8&&m>=l|X&S))                       /*   or window incompatible */
    d=Y=0;                                       /* start iter. from scratch */
  X&=~M;                                        /* start at best-move hint  */

  W(d++<n||d<3||                                /* iterative deepening loop */
    z&K==I&&(N<Nmax&d<98||                       /* root: deepen upto time   */
	     (K=X,L=Y&~M,d=3)))                          /* time's up: go do best    */
    {x=B=X;                                       /* start scan at prev. best */
      h=Y&S;                                       /* request try noncastl. 1st*/
      P=d<3?I:D(-l,1-l,-e,S,0,d-3);                /* Search null move         */
      m=-P<l|R>35?d>2?-I:e:-P;                     /* Prune or stand-pat       */
      N++;                                         /* node count (for timing)  */
      do{u=b[x];                                   /* scan board looking for   */
	if(u&k)                                     /*  own piece (inefficient!)*/
	  {r=p=u&7;                                   /* p = piece type (set r>0) */
	    j=o[p+16];                                 /* first step vector f.piece*/
	    W(r=p>2&r<0?-r:-o[++j])                    /* loop over directions o[] */
	      {A:                                        /* resume normal after best */
		y=x;F=G=S;                                /* (x,y)=move, (F,G)=castl.R*/
		do{                                       /* y traverses ray, or:     */
		  H=y=h?Y^h:y+r;                           /* sneak in prev. best move */
		  if(y&M)break;                            /* board edge hit           */
		  m=E-S&b[E]&&y-E<2&E-y<2?I:m;             /* bad castling             */
		  if(p<3&y==E)H^=16;                       /* shift capt.sqr. H if e.p.*/
		  t=b[H];if(t&k|p<3&!(y-x&7)-!t)break;     /* capt. own, bad pawn mode */
		  i=37*w[t&7]+(t&192);                     /* value of capt. piece t   */
		  m=i<0?I:m;                               /* K capture                */
		  if(m>=l&d>1)goto C;                      /* abort on fail high       */

		  v=d-1?e:i-p;                             /* MVV/LVA scoring          */
		  if(d-!t>1)                               /* remaining depth          */
		    {v=p<6?b[x+8]-b[y+8]:0;                  /* center positional pts.   */
		      b[G]=b[H]=b[x]=0;b[y]=u|32;             /* do move, set non-virgin  */
		      if(!(G&M))b[F]=k+6,v+=50;               /* castling: put R & score  */
		      v-=p-4|R>29?0:20;                       /* penalize mid-game K move */
		      if(p<3)                                 /* pawns:                   */
			{v-=9*((x-2&M||b[x-2]-u)+               /* structure, undefended    */
			       (x+2&M||b[x+2]-u)-1              /*        squares plus bias */
			       +(b[x^16]==k+36))                 /* kling to non-virgin King */
			    -(R>>2);                          /* end-game Pawn-push bonus */
			  V=y+r+1&S?647-p:2*(u&y+16&32);         /* promotion or 6/7th bonus */
			  b[y]+=V;i+=V;                          /* change piece, add score  */
			}
		      v+=e+i;V=m>q?m:q;                       /* new eval and alpha       */
		      J+=J(0);Z+=J(8)+G-S;                    /* update hash key          */
		      C=d-1-(d>5&p>2&!t&!h);
		      C=R>29|d<3|P-I?C:d;                     /* extend 1 ply if in check */
		      do
			s=C>2|v>V?-D(-l,-V,-v,                 /* recursive eval. of reply */
				     F,0,C):v;        /* or fail low if futile    */
		      W(s>q&++C<d);v=s;
		      if(z&&K-I&&v+I&&x==K&y==L)              /* move pending & in root:  */
			{Q=-e-i;O=F;                            /*   exit if legal & found  */
			  a->D=99;a->V=0;                        /* lock game in hash as draw*/
			  R+=i>>7;return l;                      /* captured non-P material  */
			}
		      J=f;Z=g;                                /* restore hash key         */
		      b[G]=k+6;b[F]=b[y]=0;b[x]=u;b[H]=t;     /* undo move,G can be dummy */
		    }
		  if(v>m)                                  /* new best, update max,best*/
		    m=v,X=x,Y=y|S&F;                        /* mark double move with S  */
		  if(h){h=0;goto A;}                       /* redo after doing old best*/
		  if(x+r-y|u&32|                           /* not 1st step,moved before*/
		     p>2&(p-4|j-7||                        /* no P & no lateral K move,*/
			  b[G=x+3^r>>1&7]-k-6                   /* no virgin R in corner G, */
			  ||b[G^1]|b[G^2])                      /* no 2 empty sq. next to R */
		     )t+=p<5;                               /* fake capt. for nonsliding*/
		  else F=y;                                /* enable e.p.              */
		}W(!t);                                   /* if not capt. continue ray*/
	      }}}W((x=x+9&~M)-B);                          /* next sqr. of board, wrap */
    C:if(m>I-M|m<M-I)d=98;                         /* mate holds to any depth  */
      m=m+I|P==I?m:0;                              /* best loses K: (stale)mate*/
      if(a->D<99)                                  /* protect game history     */
	a->K=Z,a->V=m,a->D=d,                       /* always store in hash tab */
	  a->X=X|8*(m>q)|S*(m<l),a->Y=Y;              /* move, type (bound/exact),*/
      /*if(z)printf("%2d ply, %9d searched, score=%6d by %c%c%c%c\n",d-1,N-S,m,
	'a'+(X&7),'8'-(X>>4),'a'+(Y&7),'8'-(Y>>4&7)); /* uncomment for Kibitz */
    }                                             /*    encoded in X S,8 bits */
  k^=24;                                        /* change sides back        */
  return m+=m<e;                                /* delayed-loss bonus       */
}

static const int N_OFF[8] = {-33,-31,-18,-14,14,18,31,33};
static const int K_OFF[8] = {-17,-16,-15,-1,1,15,16,17};
static const int B_OFF[4] = {-17,-15,15,17};
static const int R_OFF[4] = {-16,-1,1,16};

/* la case 'sq' est-elle attaquée par une pièce de couleur 'by' (8 ou 16) ? */
static int square_attacked(int sq, int by) {
  int i, s, t;
  for (i = 0; i < 8; i++) { s = sq + N_OFF[i];
    if (!(s & M) && (b[s] & by) && (b[s] & 7) == 3) return 1; }     /* cavalier */
  for (i = 0; i < 8; i++) { s = sq + K_OFF[i];
    if (!(s & M) && (b[s] & by) && (b[s] & 7) == 4) return 1; }     /* roi */
  for (i = 0; i < 4; i++)
    for (s = sq + B_OFF[i]; !(s & M); s += B_OFF[i]) {
      if (b[s]) { t = b[s] & 7;
        if ((b[s] & by) && (t == 5 || t == 7)) return 1;            /* fou/dame */
        break; }
    }
  for (i = 0; i < 4; i++)
    for (s = sq + R_OFF[i]; !(s & M); s += R_OFF[i]) {
      if (b[s]) { t = b[s] & 7;
        if ((b[s] & by) && (t == 6 || t == 7)) return 1;            /* tour/dame */
        break; }
    }
  { int pd = (by == 8) ? 16 : -16;
    s = sq + pd - 1;
    if (!(s & M) && (b[s] & by) && (b[s] & 7) < 3) return 1;        /* pion (1 ou 2) */
    s = sq + pd + 1;
    if (!(s & M) && (b[s] & by) && (b[s] & 7) < 3) return 1;
  }
  return 0;
}

static int king_square(int side) {
  int i;
  for (i = 0; i < 128; i++)
    if (!(i & M) && (b[i] & (side|7)) == (side|4)) return i;   /* roi = code 4 */
  return -1;
}

/* from->to est-il légal pour le camp 'side' (8 ou 16), sans jamais appeler D() ? */
int is_legal_move(int from, int to, int side) {
  if (from & M || to & M || from == to) return 0;
  int u = b[from];
  if (!u || !(u & side)) return 0;
  int p = u & 7;
  int t = b[to];
  if (t & side) return 0;

  int ok = 0, ep_capture = 0, ep_victim = -1;
  int is_castle = 0, rook_from = -1, rook_to = -1;

  if (p < 3) {                               /* pion (blanc=1, noir=2) */
    int dir = (side == 8) ? -16 : 16;
    int start = (side == 8) ? 96 : 16;
    if (to == from + dir && !t) ok = 1;
    else if (to == from + 2*dir && from >= start && from < start+8
             && !t && !b[from+dir]) ok = 1;
    else if (to == from+dir-1 || to == from+dir+1) {
      if (t) ok = 1;
      else if (to == O) { ok = 1; ep_capture = 1; ep_victim = to - dir; }
    }
  } else if (p == 3) {                       /* cavalier */
    int i; for (i = 0; i < 8; i++) if (from + N_OFF[i] == to) ok = 1;
  } else if (p == 4) {                       /* roi (+ roque) */
    int i; for (i = 0; i < 8; i++) if (from + K_OFF[i] == to) ok = 1;
    if (!ok && !(u & 32) && (to == from+2 || to == from-2)) {
      int dc = (to > from) ? 1 : -1;
      int rsq = (dc == 1) ? (from | 7) : (from & ~7);
      int rk = b[rsq];
      if ((rk & 7) == 6 && (rk & side) && !(rk & 32)) {     /* tour = code 6 */
        int c1 = from+dc, c2 = from+2*dc;
        if (!b[c1] && !b[c2] &&
            !square_attacked(from, side^24) &&
            !square_attacked(c1, side^24) &&
            !square_attacked(c2, side^24)) {
          ok = 1; is_castle = 1; rook_from = rsq; rook_to = c1;
        }
      }
    }
  } else {                                   /* fou / tour / dame */
    const int *dirs; int nd, i;
    static const int Q_OFF[8]={-17,-16,-15,-1,1,15,16,17};
    if (p == 5) { dirs = B_OFF; nd = 4; }        /* fou  */
    else if (p == 6) { dirs = R_OFF; nd = 4; }   /* tour */
    else { dirs = Q_OFF; nd = 8; }               /* dame (p==7) */
    for (i = 0; i < nd && !ok; i++) {
      int s = from + dirs[i];
      while (!(s & M)) {
        if (s == to) { ok = 1; break; }
        if (b[s]) break;
        s += dirs[i];
      }
    }
  }
  if (!ok) return 0;

  { /* le coup ne doit pas laisser (ou mettre) son propre roi en échec */
    char save[129];
    memcpy(save, b, sizeof b);
    b[to] = u; b[from] = 0;
    if (ep_capture) b[ep_victim] = 0;
    if (is_castle) { b[rook_to] = b[rook_from]; b[rook_from] = 0; }
    int ksq = (p == 4) ? to : king_square(side);
    int bad = square_attacked(ksq, side ^ 24);
    memcpy(b, save, sizeof b);
    if (bad) return 0;
  }
  return 1;
}

typedef struct {
  char magic[4];   /* "CHK1" */
  char board[129];
  int side;        /* k */
  int ep;          /* O */
  int material;    /* R */
  int ai_level;
} SaveState;

SaveState chess_state={0};
void undo_save_game(void) {
  memcpy(chess_state.magic, "CHK1", 4);
  memcpy(chess_state.board, b, sizeof b);
  chess_state.side = k;
  chess_state.ep = O;
  chess_state.material = R;
  chess_state.ai_level = ai_level;
}

int undo_load_game(void) {
  if (memcmp(chess_state.magic, "CHK1", 4))
    return 0;
  memcpy(b, chess_state.board, sizeof b);
  k = chess_state.side;
  O = chess_state.ep;
  R = chess_state.material;
  ai_level = chess_state.ai_level;
  player_move[0]=ai_move[0]=0;
  return 1;
}

#ifdef HPG1
void save_game(void) {
  SaveState s;
  memcpy(s.magic, "CHK1", 4);
  memcpy(s.board, b, sizeof b);
  s.side = k;
  s.ep = O;
  s.material = R;
  s.ai_level = ai_level;
  FILE *f = _afopen("c:\\apps\\chess.dat", "wb+");
  if (f) { _fwrite(&s, sizeof s, 1, f); _fclose(f); }
}

int load_game(void) {
  SaveState s;
  FILE *f = _afopen("c:\\apps\\chess.dat", "rb");
  if (!f) return 0;
  int ok = _fread(&s, sizeof s, 1, f) == 1 && !memcmp(s.magic, "CHK1", 4);
  _fclose(f);
  if (!ok) return 0;
  memcpy(b, s.board, sizeof b);
  k = s.side;
  O = s.ep;
  R = s.material;
  ai_level = s.ai_level;
  player_move[0]=ai_move[0]=0;
  return 1;
}
#elif FXCG
int save_game(void) {
  SaveState s;
  memcpy(s.magic, "CHK1", 4);
  memcpy(s.board, b, sizeof b);
  s.side = k;
  s.ep = O;
  s.material = R;
  s.ai_level = ai_level;
  int size=1024;
  char filename[256]="\\\\fls0\\chess.dat";
  unsigned short pFile[256];
  Bfile_StrToName_ncpy(pFile, (const unsigned char *)filename, strlen(filename)+1);
  int hFile = Bfile_OpenFile_OS(pFile, READWRITE); // Get handle
  if (hFile < 0) {
    // could not open file. file might not exist yet, or the data folder might not exist at all.
    // try creating both and try opening again
    //create_data_folder();
    Bfile_CreateEntry_OS(pFile, CREATEMODE_FILE, &size); // Bfile_CreateFile(pFile, size);
    hFile = Bfile_OpenFile_OS(pFile, READWRITE); // Get handle
    if (hFile < 0) return -1; // if it still fails, there's nothing we can do
  }  
  Bfile_WriteFile_OS(hFile, &s, sizeof(SaveState));
  char BUF[2]={0,0};
  Bfile_WriteFile_OS(hFile, BUF, sizeof(BUF));
  Bfile_CloseFile_OS(hFile);
}

int load_game(void) {
  SaveState s;
  char filename[256]="\\\\fls0\\chess.dat";
  unsigned short pFile[256];
  Bfile_StrToName_ncpy(pFile, (const unsigned char *)filename, strlen(filename)+1);
  int hFile = Bfile_OpenFile_OS(pFile, READWRITE); // Get handle
  if (hFile < 0)
    return 0;
  if (Bfile_ReadFile_OS(hFile,&s,sizeof(s),-1)!=sizeof(s)  || memcmp(s.magic, "CHK1", 4) ){
    Bfile_CloseFile_OS(hFile);
    return 0;
  }
  Bfile_CloseFile_OS(hFile);
  memcpy(b, s.board, sizeof b);
  k = s.side;
  O = s.ep;
  R = s.material;
  ai_level = s.ai_level;
  player_move[0]=ai_move[0]=0;
  return 1;
}

#else
void save_game(){
  undo_save_game();
}

void load_game(){
  undo_load_game();
}
#endif

#ifdef HPG1
/* ========================================================
 * CONFIGURATION GRAPHIQUE HP PRIME / BESTA OS
 * ======================================================= */
#define COLOR_DARK_SQUARE  0x002200 // Vert foncé (cases sombres)
#define COLOR_LIGHT_SQUARE 0x005500 // Vert clair (cases claires)
#define COLOR_GRID         0x000000 // Noir (grille)
#define COLOR_WHITE_PIECE  0xFFFFFF // Blanc (Pièces Joueur / Blancs)
#define COLOR_BLACK_PIECE  0x0000FF // Bleu (Pièces IA / Noirs)
#define COLOR_SELECT       0xFF0000 // Rouge (Sélection de départ)
#define COLOR_PANEL        0x333333 // Gris foncé (Panneau latéral)
#define CELL_SIZE          26
#define BOARD_OFFSET_X     12
#define BOARD_OFFSET_Y     16
#define BOARD_SIZE         8
void besta_fill_rect(int x, int y, int w, int h, int color) {
  if (x < 0) { w += x; x = 0; }
  if (x + w >= LCD_WIDTH_PX) { w = LCD_WIDTH_PX - x; }
  if (y < 0) { h += y; y = 0; }
  if (y + h >= LCD_HEIGHT_PX) { h = LCD_HEIGHT_PX - y; }
  if (w > 0 && h > 0) {
    rgbSetColor(color);
    FillRect(x, y, x + w - 1, y + h - 1, 0);
  }
}

#elif defined FXCG

#define COLOR_DARK_SQUARE  0x0100 // Vert foncé (cases sombres)
#define COLOR_LIGHT_SQUARE 0x02A0 // Vert clair (cases claires)
#define COLOR_GRID         0x0000 // Noir (grille)
#define COLOR_WHITE_PIECE  0xFFFF // Blanc (Pièces Joueur / Blancs)
#define COLOR_BLACK_PIECE  0x001F // Bleu (Pièces IA / Noirs)
#define COLOR_SELECT       0xF800 // Rouge (Sélection de départ)
#define COLOR_PANEL        0x3186 // Gris foncé (Panneau latéral)
#define CELL_SIZE          25
#define BOARD_OFFSET_X     12
#define BOARD_OFFSET_Y     0
#define BOARD_SIZE         8
#define STATUS_AREA_PX 24
#define KEY_MOUSE_PUSH 31120
#define KEY_MOUSE_MOVE 31121

double OSSleep(int ms){
  double n=ms*(300),j=0.0;
  for (double i=0;i<n;++i){
    j+=i;
  }
  return j;
}

int prime_mousex=0,prime_mousey=0;
void os_fill_rect(int x,int y,int w,int h,int c);
void besta_fill_rect(int x, int y, int w, int h, int color) {
  if (x < 0) { w += x; x = 0; }
  if (x + w >= LCD_WIDTH_PX) { w = LCD_WIDTH_PX - x; }
  if (y < 0) { h += y; y = 0; }
  if (y + h >= LCD_HEIGHT_PX) { h = LCD_HEIGHT_PX - y; }
  if (w > 0 && h > 0) {
    // os_fill_rect(x, y-STATUS_AREA_PX, w, h, color);
    os_fill_rect(x, y, w, h, color);
  }
}

// Variables globales de couleur pour PrintMini (à adapter selon tes besoins)
static int g_bgcolor = 0x0; 
static int g_fgcolor = 0xffff; 

inline static int c_rgb888to565(int c){
  c &= 0xffffff;
  int r=(c>>19),g=((c>>8)&0xff)>>2,b=(c&0xff)>>3;
  return (r<<11)|(g<<5)|(b);
}

void rgbSetColor(unsigned color){
  g_fgcolor=c_rgb888to565(color);
}

void rgbSetBkColor(unsigned color){
  g_bgcolor=c_rgb888to565(color);
}

int ck_getkey(int * keyptr);

int getkey(int i){
  int key;
  ck_getkey(&key);
  return key;
}

void sdk_init(){
  EnableStatusArea(3);
  os_fill_rect(0,0,LCD_WIDTH_PX,LCD_HEIGHT_PX,0);
}

void sdk_end(){
  EnableStatusArea(0);
}

void sync_screen();

#define LINE_HEIGHT 12 // Hauteur en pixels d'une ligne

// Fonction basique pour afficher directement aux coordonnées choisies
void PrintfXY(int x, int y, const char *format, ...) {
  char buffer[128];
  va_list args;

  va_start(args, format);
  vsnprintf(buffer, sizeof(buffer), format, args);
  va_end(args);

  int cur_x = x;
  int cur_y = y;

  PrintMini(&cur_x, &cur_y, (unsigned char*)buffer, 0x40, 0xFFFFFFFF, 0, 0, g_fgcolor, g_bgcolor, 1, 0);
}

// Fonction Printf séquentielle (conserve xpos et ypos)
void Printf(const char *format, ...) {
  static int xpos = 0; // Position horizontale courante
  static int ypos = 0; // Position verticale courante

  char buffer[256];
  va_list args;

  va_start(args, format);
  vsnprintf(buffer, sizeof(buffer), format, args);
  va_end(args);

  char line_buffer[128];
  int line_idx = 0;

  for (int i = 0; buffer[i] != '\0'; i++) {
    char c = buffer[i];

    if (c == '\f') {
      // Affiche ce qui a été accumulé jusqu'ici avant le saut de page
      if (line_idx > 0) {
	line_buffer[line_idx] = '\0';
	PrintMini(&xpos, &ypos, (unsigned char*)line_buffer, 0x40, 0xFFFFFFFF, 0, 0, g_fgcolor, g_bgcolor, 1, 0);
	line_idx = 0;
      }
      // Reset affichage sans impacter le plateau
      xpos = BOARD_OFFSET_X+BOARD_SIZE*CELL_SIZE;
      ypos = 0;
    }
    else if (c == '\n') {
      // Affiche la fin du segment de texte sur la ligne actuelle
      if (line_idx > 0) {
	line_buffer[line_idx] = '\0';
	PrintMini(&xpos, &ypos, (unsigned char*)line_buffer, 0x40, 0xFFFFFFFF, 0, 0, g_fgcolor, g_bgcolor, 1, 0);
	line_idx = 0;
      }
      // Passage à la ligne suivante
      xpos = BOARD_OFFSET_X+BOARD_SIZE*CELL_SIZE;
      ypos += LINE_HEIGHT;
    }
    else {
      // Accumulation du caractère courant
      if (line_idx < (int)sizeof(line_buffer) - 1) {
	line_buffer[line_idx++] = c;
      }
    }
  }

  // Affiche le reste du morceau de texte s'il n'y a pas eu de '\n' à la fin
  if (line_idx > 0) {
    line_buffer[line_idx] = '\0';
    // PrintMini va afficher le morceau et mettre à jour xpos automatiquement !
    PrintMini(&xpos, &ypos, (unsigned char*)line_buffer, 0x40, 0xFFFFFFFF, 0, 0, g_fgcolor, g_bgcolor, 1, 0);
  }
}

#endif

#if defined HPG1 || defined FXCG
/* Variables d'état d'interaction UI */
static int selected_x = -1;
static int selected_y = -1;

/* Routine de base pour les formes circulaires (pions/pièces) */
static void draw_piece_circle(int cx, int cy, int radius, int color) {
  for (int dy_pos = -radius; dy_pos <= radius; dy_pos++) {
    int dx_len = 0;
    int r2 = radius * radius;
    int y2 = dy_pos * dy_pos;
    if (r2 >= y2) {
      while ((dx_len + 1) * (dx_len + 1) <= (r2 - y2)) {
	dx_len++;
      }
      besta_fill_rect(cx - dx_len, cy + dy_pos, dx_len * 2 + 1, 1, color);
    }
  }
}

/* Dessin de la pièce d'échecs selon sa valeur dans b[] */
#if 1
/* Dessin de la pièce d'échecs stylisée */
static void draw_chess_piece(int cx, int cy, int piece_val) {
  int is_white = (piece_val & 8);
  int raw_type = piece_val & 7; 
    
  int piece_type;
  if (is_white && raw_type == 1)
    piece_type = 1;
  else
    piece_type = raw_type - 1;

  int color = is_white ? COLOR_WHITE_PIECE : COLOR_BLACK_PIECE;
  int mark_color = is_white ? COLOR_BLACK_PIECE : COLOR_WHITE_PIECE;
  int border_color = mark_color; /* Pour donner du relief aux pièces */

  /* 1. Socle / Base commune à toutes les pièces sauf le pion */
  if (piece_type > 1) {
    /* Ligne de base */
    besta_fill_rect(cx - 7, cy + 6, 15, 3, color);
    /* Ombre/Contour du socle */
    besta_fill_rect(cx - 7, cy + 8, 15, 1, border_color);
  }

  /* 2. Dessin spécifique de la silhouette */
  switch (piece_type) {

  case 1: /* --- PION (P) --- */
    /* Petite base + tête ronde */
    besta_fill_rect(cx - 4, cy + 4, 9, 3, color);
    draw_piece_circle(cx, cy - 1, 4, color);
    /* Petit point de contraste au centre */
    besta_fill_rect(cx - 1, cy - 2, 3, 3, mark_color);
    break;

  case 2: /* --- CAVALIER (N) --- */
    /* Tête de cheval stylisée (orientée à gauche) */
    besta_fill_rect(cx - 5, cy - 5, 8, 11, color);  /* Cou/Tête */
    besta_fill_rect(cx - 7, cy - 3, 4, 5, color);   /* Museau */
    besta_fill_rect(cx - 3, cy - 7, 4, 3, color);   /* Oreilles */
    /* Œil */
    besta_fill_rect(cx - 4, cy - 3, 2, 2, mark_color);
    break;

  case 3: /* --- ROI (K) --- */
    /* Corps imposant + Croix au sommet */
    besta_fill_rect(cx - 6, cy - 1, 13, 7, color); /* Épaules */
    draw_piece_circle(cx, cy - 2, 4, color);      /* Tête */
    /* Croix royale au sommet */
    besta_fill_rect(cx - 1, cy - 9, 3, 9, mark_color);
    besta_fill_rect(cx - 4, cy - 7, 9, 3, mark_color);
    break;

  case 4: /* --- FOU (B) --- */
    /* Mitre pointue + pompon */
    draw_piece_circle(cx, cy - 1, 5, color);
    draw_piece_circle(cx, cy - 7, 1, color); /* Pompon sommet */
    /* Fente diagonale caractéristique du Fou */
    besta_fill_rect(cx - 1, cy - 3, 4, 2, mark_color);
    break;

  case 5: /* --- TOUR (R) --- */
    /* Corps rectangulaire + créneaux du château */
    besta_fill_rect(cx - 5, cy - 3, 11, 9, color);
    /* Créneaux au sommet */
    besta_fill_rect(cx - 5, cy - 7, 3, 4, color);
    besta_fill_rect(cx - 1, cy - 7, 3, 4, color);
    besta_fill_rect(cx + 3, cy - 7, 3, 4, color);
    /* Ligne de séparation sous les créneaux */
    besta_fill_rect(cx - 4, cy - 3, 9, 1, mark_color);
    break;

  case 6: /* --- DAME (Q) --- */
    /* Couronne à 3 pointes + corps trapu */
    besta_fill_rect(cx - 5, cy - 1, 11, 7, color);
    /* Les 3 joyaux de la couronne */
    draw_piece_circle(cx - 5, cy - 5, 2, color);
    draw_piece_circle(cx,     cy - 7, 2, color);
    draw_piece_circle(cx + 5, cy - 5, 2, color);
    /* Joyau central de contraste */
    besta_fill_rect(cx - 1, cy + 1, 3, 3, mark_color);
    break;

  }
}
#else // dessin non stylisé
static void draw_chess_piece(int cx, int cy, int piece_val) {
  int is_white = (piece_val & 8);           // Bit 3 = Couleur (8 = Blanc)
  /* Type de base dans les bits 0-2 */
  int raw_type = piece_val & 7; 
  /* Réalignement du type si la pièce est blanche (offset de +1 dans Micro-Max) */
  int piece_type;
  if (is_white && raw_type==1)
    piece_type=1;
  else
    piece_type=raw_type-1;
  int color = is_white ? COLOR_WHITE_PIECE : COLOR_BLACK_PIECE;
  int mark_color = is_white ? COLOR_BLACK_PIECE : COLOR_WHITE_PIECE;
    
  int radius = (CELL_SIZE / 2) - 3;

  // Corps principal de la pièce
  draw_piece_circle(cx, cy, radius, color);

  // Repères visuels au centre selon la pièce
  switch (piece_type) {
  case 1: /* Pion (P) */
    // Disque simple, pas de marquage central
    break;
  case 2: /* Cavalier (N) */
    // Un trait vertical / 'L' symbolique
    besta_fill_rect(cx - 1, cy - 4, 3, 9, mark_color);
    break;
  case 3: /* Fou (B) */
    // Une petite croix fine
    besta_fill_rect(cx - 3, cy - 1, 7, 3, mark_color);
    besta_fill_rect(cx - 1, cy - 3, 3, 7, mark_color);
    break;
  case 4: /* Tour (R) */
    // Un carré intérieur
    besta_fill_rect(cx - 3, cy - 3, 7, 7, mark_color);
    break;
  case 5: /* Dame (Q) */
    // Disque moyen
    draw_piece_circle(cx, cy, 4, mark_color);
    break;
  case 6: /* Roi (K) */
    // Grand disque intérieur
    draw_piece_circle(cx, cy, 6, mark_color);
    break;
  }
}
#endif

int check_side = 0;   /* 8/16 si ce roi est en échec, 0 sinon */
int mate_flag  = 0;   /* 0=rien, 1=échec et mat, 2=pat */
int mate_side  = 0;

int has_legal_moves(int side) {
  int from, to;
  for (from = 0; from < 128; from++) {
    if (from & M || !(b[from] & side)) continue;
    for (to = 0; to < 128; to++) {
      if (to & M) continue;
      if (is_legal_move(from, to, side)) return 1;   /* sort dès le 1er trouvé */
    }
  }
  return 0;
}

void update_game_status(void) {
  int side = k ^ 24;                       /* camp au trait */
  int ksq = king_square(side);
  int in_check = ksq != -1 && square_attacked(ksq, side ^ 24);
  int has_move = has_legal_moves(side);

  check_side = in_check ? side : 0;
  mate_side  = side;
  mate_flag  = has_move ? 0 : (in_check ? 1 : 2);
}

#define COLOR_CHECK 0xFFFF00 // Jaune (roi en échec)
#define COLOR_CHECKMATE 0xFF00FF // Magenta : échec et mat
#define COLOR_STALEMATE 0x888888 // Gris : pat
#define COLOR_CURSOR 0x00AAFF // ex. bleu clair pour la case survolée
int cursor_x = 4, cursor_y = 4;   /* position de départ du curseur clavier, ex. e4 */
static void draw_cell(int x, int y) {
  int px = BOARD_OFFSET_X + x * CELL_SIZE;
  int py = BOARD_OFFSET_Y + y * CELL_SIZE;

  int sq = 16 * y + x;
  int piece_val = b[sq];

  int bg_color = ((x + y) % 2 == 1) ? COLOR_DARK_SQUARE : COLOR_LIGHT_SQUARE;

  /* Roi en échec -> fond jaune, magenta[mat] ou gris pat */
  if ((piece_val & 7) == 4) {                     /* roi = code 4 */
    int side = piece_val & 24;
    if (mate_flag == 1 && side == mate_side)
      bg_color = COLOR_CHECKMATE;
    else if (mate_flag == 2 && side == mate_side)
      bg_color = COLOR_STALEMATE;
    else if (side == check_side)
      bg_color = COLOR_CHECK;
  }

  if (x == cursor_x && y == cursor_y)
    bg_color = COLOR_CURSOR;
  if (x == selected_x && y == selected_y)
    bg_color = COLOR_SELECT;               /* la sélection reste prioritaire */

  besta_fill_rect(px + 1, py + 1, CELL_SIZE - 2, CELL_SIZE - 2, bg_color);

  if ( (piece_val & 15)==0 || (piece_val & 15)==1 || (piece_val & 15)==8 || (piece_val & 15)==10) return;

  int center_x = px + CELL_SIZE / 2;
  int center_y = py + CELL_SIZE / 2;

  draw_chess_piece(center_x, center_y, piece_val);
}

static void draw_board(void) {
  int board_pixel_size = BOARD_SIZE * CELL_SIZE;
  besta_fill_rect(BOARD_OFFSET_X, BOARD_OFFSET_Y, board_pixel_size, board_pixel_size, COLOR_GRID);

  for (int y = 0; y < BOARD_SIZE; y++) {
    rgbSetColor(0xFFFFFF);
    rgbSetBkColor(0);
#ifdef FXCG
    PrintfXY(0,BOARD_OFFSET_Y+y*CELL_SIZE,"%i",8-y);
#else
    PrintfXY(0,BOARD_OFFSET_Y+y*CELL_SIZE+5,"%i",8-y);
#endif
    for (int x = 0; x < BOARD_SIZE; x++) {
      draw_cell(x, y);
    }
  }
  rgbSetColor(0xFFFFFF);
  rgbSetBkColor(0);
  for (int x = 0; x < BOARD_SIZE; x++) {
    PrintfXY(BOARD_OFFSET_X+x*CELL_SIZE+9, BOARD_OFFSET_Y+BOARD_SIZE* CELL_SIZE,"%c",'a'+x);
  }
}

static void draw_ui_scores(void) {
  int panel_x = BOARD_OFFSET_X + (BOARD_SIZE * CELL_SIZE);
#ifdef FXCG
  besta_fill_rect(panel_x, BOARD_OFFSET_Y+STATUS_AREA_PX+18, LCD_WIDTH_PX-panel_x, LCD_HEIGHT_PX-STATUS_AREA_PX-18, COLOR_PANEL);
#else
  besta_fill_rect(panel_x, BOARD_OFFSET_Y, LCD_WIDTH_PX-panel_x, LCD_HEIGHT_PX, COLOR_PANEL);
#endif
  panel_x += 8;
  rgbSetColor(0x0000ff); rgbSetBkColor(COLOR_PANEL);
  PrintfXY(panel_x+30,85,"%s",player_move);
  rgbSetColor(0xffffff); PrintfXY(panel_x+30,101,"%s",ai_move);
  PrintfXY(panel_x,125,"AI level %i",ai_level);
  PrintfXY(panel_x,141,"Key 1 to 7",ai_level);
  PrintfXY(panel_x,157,"change level",ai_level);
  PrintfXY(panel_x,173,"SIN: save",ai_level);
  PrintfXY(panel_x,189,"COS: load",ai_level);
  PrintfXY(panel_x,205,"Del: undo",ai_level);
}
#else // HPG1 || FXCG
void update_game_status(void) {
}
#endif // HPG1 || FXCG

int chess(){
#ifdef FXCG
  if (!A) A=malloc((U+8)*sizeof(struct _));
  if (!A) return -1;
  memset(A,0,(U+8)*sizeof(struct _));
#endif
  k=16;
  long budget[8] = {0, 3000, 8000, 20000, 60000, 150000, 400000, 1000000};
  memset(b, 0, sizeof(b));   /* <-- ajouté : efface tout résidu de partie précédente */
  O = 0; R = 0; Q = 0; J = 0; Z = 0;   /* <-- état de partie à réinitialiser aussi */
#if defined HPG1 || defined FXCG
  check_side = 0; mate_flag = 0; mate_side = 0;
  selected_x = selected_y = -1;
  cursor_x = cursor_y = 4;
#endif
  K=8;
  while(K--) {
    b[K]=(b[K+112]=o[K+24]+8)+8;b[K+16]=18;b[K+96]=9;  /* initial board setup*/
    L=8;
    while(L--) b[16*L+K+8]=(K-4)*(K-4)+(L-3.5)*(L-3.5); /* center-pts table   */
  }                                                   /*(in unused half b[])*/
  N=1035;
  while (N-->M)
    T[N]=rand()>>9;
#if defined HPG1 || defined FXCG
  sdk_init();
#endif
  int redraw=4;
  while (1) {
    /* play loop           */
#ifdef FXCG
    EnableStatusArea(3);
#endif    
#if defined HPG1 || defined FXCG
    if (redraw){
      os_fill_rect(0,18,LCD_WIDTH_PX,6,0); // Casio: clear status line
      rgbSetColor(0xFFFFFF);
      rgbSetBkColor(0);
      if (redraw==2){
	ai_move[0]='a'+(K&7);
	ai_move[1]='8'-(K>>4);
	ai_move[2]='a'+(L&7);
	ai_move[3]='8'-(L>>4);
	ai_move[4]=0;
	rgbSetColor(0xFFFFFF);
	rgbSetBkColor(0);
	Printf("\fAI: %s. Waiting your move      ", ai_move);
      }
      if (redraw==4 )
	Printf("\fmicro-Max engine, H.G. Muller");      
      if (redraw==5)
	Printf("\fIllegal move! Try again!          ");
      if (redraw==6)
	Printf("\fSaved!                                    ");
      if (redraw==7)
	Printf("\fNothing to load!                      ");
      if (redraw==8)
	Printf("\fLoaded!                                  ");
      draw_board();
      draw_ui_scores();
      sync_screen();
    }
    if (mate_flag) {
      rgbSetColor(0xFFFFFF); rgbSetBkColor(0);
      Printf(mate_flag==1 ? "\fCheckmate! Press any key     " : "\fStalemate (draw)! Press any key      ");
      getkey(1);
      break;   /* ignore tout coup/EXE tant que la partie est finie */
    }
    N=128;
    int key ;
    if (redraw==3)
      key=KEY_CTRL_PRGM;
    else
      key = getkey(1);
    redraw=1; // default for next iteration
    if (key==KEY_CTRL_DEL){
      undo_load_game();
      rgbSetColor(0xffffff); rgbSetBkColor(0);
      Printf("\fUndo last move!                    ");
      continue;
    }
    if (key>='1' && key<='7'){
      ai_level=key-'0';
      rgbSetColor(0xFFFFFF);
      rgbSetBkColor(0);
      Printf("\fAI level %i                 ",ai_level);
      sync_screen();
      redraw=0;
      continue;
    }
    switch (key){
    case KEY_CTRL_LEFT:  if (cursor_x > 0) cursor_x--; redraw=1; continue;
    case KEY_CTRL_RIGHT: if (cursor_x < 7) cursor_x++; redraw=1; continue;
    case KEY_CTRL_UP:    if (cursor_y > 0) cursor_y--; redraw=1; continue;
    case KEY_CTRL_DOWN:  if (cursor_y < 7) cursor_y++; redraw=1; continue;
      
    case KEY_CTRL_EXE:
      {
	if (selected_x == -1 && selected_y == -1) {
	  int sq = 16*cursor_y + cursor_x;
	  if ((b[sq] & (k^24)) && (b[sq] & 15) != 7) {
	    selected_x = cursor_x; selected_y = cursor_y;
	  }
	  redraw=1; continue;
	}
	/* deuxième EXE = case de destination, identique à ta logique tactile */
	int from_sq = 16*selected_y + selected_x;
	int to_sq   = 16*cursor_y + cursor_x;
	selected_x = selected_y = -1;
	
	if (from_sq == to_sq) { redraw=1; continue; }
	if (!is_legal_move(from_sq, to_sq, k^24)) { redraw=5; continue; }
	
	c[0]='a'+(from_sq&7); c[1]='8'-(from_sq>>4);
	c[2]='a'+(to_sq&7);   c[3]='8'-(to_sq>>4);
	c[4]=0; p=c; p+=4;
	for (int idx=0;idx<4;++idx) player_move[idx]=c[idx];
	/* Affichage de contrôle pour vérifier visuellement le coup saisi */
	rgbSetColor(0xFFFFFF);
	rgbSetBkColor(0);
	undo_save_game();
	Printf("\fMove: %s. Thinking...      ", player_move);
	sync_screen();
	redraw=3;
	goto exec;
      }
    } // end switch
    if (key==KEY_MOUSE_MOVE && selected_x==-1)
      key=KEY_MOUSE_PUSH;
    if (key==KEY_CTRL_EXIT)
      break;
    if (key==KEY_CHAR_SIN || key=='9'){
      save_game();
      redraw=6;
      continue;
    }
    if (key==KEY_CHAR_COS || key==KEY_CHAR_SQUARE){
      redraw=7+load_game();
      update_game_status();
      continue;
    }
    if (key == KEY_CTRL_PRGM) {
      /* Passer la main / Forcer le coup de l'IA */
      K = I;
      p=c;	
      c[0]=10; c[1]=0;
      rgbSetColor(0xFFFFFF);
      rgbSetBkColor(0);
      redraw=2;
      OSSleep(1000); // small delay
    }
    else if (key != KEY_MOUSE_PUSH) {
      redraw=0;
      continue;
    }
    else {
      // here key==KEY_MOUSE_PUSH
      int touch_x = prime_mousex;
      int touch_y = prime_mousey;
      
      int board_x = (touch_x - BOARD_OFFSET_X) / CELL_SIZE;
      int board_y = (touch_y - BOARD_OFFSET_Y) / CELL_SIZE;
      /* Vérification si le clic est sur l'échiquier */
      if (board_x<0 || board_x >= BOARD_SIZE || board_y < 0 || board_y >= BOARD_SIZE) {
	if (selected_x != -1) {
	  int old_x = selected_x;
	  int old_y = selected_y;
	  selected_x = -1;
	  selected_y = -1;
	  draw_cell(old_x, old_y);
	}
	redraw=0;
	continue;
      }      
      int last_cursor_x=cursor_x,last_cursor_y=cursor_y; 
      cursor_x=board_x; cursor_y=board_y; draw_cell(cursor_x,cursor_y); draw_cell(last_cursor_x,last_cursor_y);
      if (selected_x == -1 && selected_y == -1) {
	/* --- PREMIER CLIC : Sélection de la pièce --- */
	int sq = 16 * board_y + board_x;
	// On ne sélectionne que s'il y a une pièce sur la case
	if ((b[sq] & (k ^ 24)) && (b[sq] & 15) != 7) {   /* uniquement les pièces du camp au trait */
	  selected_x = board_x;
	  selected_y = board_y;
	  draw_cell(selected_x, selected_y);
	}
	redraw=0;
	continue; // Reboucle pour attendre le second clic
      } 
      /* --- SECOND CLIC : Case d'arrivée --- */
      int prev_x = selected_x;
      int prev_y = selected_y;
      
      // Réinitialiser la sélection
      selected_x = -1;
      selected_y = -1;
      draw_cell(prev_x, prev_y);
      
      // Clic sur la même case -> Annulation
      if (board_x == prev_x && board_y == prev_y) {
	redraw=0;
	continue;
      }
      
      int from_sq = 16*prev_y + prev_x;
      int to_sq   = 16*board_y + board_x;
      if (!is_legal_move(from_sq, to_sq, k^24)) {
        /* coup illégal : on ignore, rien n'est envoyé à D() */
        redraw=5;
        continue;
      }
      /* Construction de la chaîne c au format ASCII (ex: "e2e4\n") */
      c[0] = 'a' + prev_x;
      c[1] = '8' - prev_y;
      c[2] = 'a' + board_x;
      c[3] = '8' - board_y;
      c[4] = 0;   /* Fin de chaîne C */
      p=c; p+=4;
      for (int idx=0;idx<4;++idx) player_move[idx]=c[idx];
      /* Affichage de contrôle pour vérifier visuellement le coup saisi */
      rgbSetColor(0xFFFFFF);
      rgbSetBkColor(0);
      undo_save_game();
      Printf("\fMove: %s. Thinking...      ", player_move);
      sync_screen();
      redraw=3; // will simulate Enter on next redraw
    }
#else
    N = -1;
    while (++N < 121)
      printf("%c", N & 8 && (N += 7) ? 10 : ".?+nkbrq?*?NKBRQ"[b[N] & 15]); /* print board */
    p = c; while ((*p++ = getchar()) > 10) ;                         /* read input line    */
    // printf("%i %i %i %i N=%i\n",c[0],c[1],c[2],c[3],N);
    K = I;                                                /* invalid move       */
#endif
  exec:
    if (*c - 10) K = *c - 16 * c[1] + 799, L = c[2] - 16 * c[3] + 799;       /* parse entered move */
    /* Exécution du coup ou réflexion du moteur */
    Nmax=budget[ai_level];
    D(-I, I, Q, O, 1, 3);
    update_game_status();
  }
#if defined HPG1 || defined FXCG
  sdk_end();
#endif
#ifdef FXCG
  sdk_end();
  free(A); A=0;
#endif  
  return 0;
}

#else // CHESS

int chess(){
  return -1;
}
#endif //CHESS
