#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef FXCG
#include <fxcg/display.h>
#include <fxcg/keyboard.h>
#include <fxcg/file.h>
#endif

#ifdef HPG1
#include "k_csdk.h"
#endif

/* ====================================================
 * 1. DÉFINITIONS ET DÉCLARATIONS DE LA PLATEFORME 
 * ====================================================*/
#ifdef HPG1 
#define COLOR_BG        0x002200 // Vert foncé (Plateau)
#define COLOR_GRID      0x000000 // Noir (Lignes de la grille)
#define COLOR_BLUE888   0x0000FF // Bleu pur (Pions Noirs)
#define COLOR_WHITE888  0xFFFFFF // Pion Blanc
#define COLOR_PANEL     0x333333 // Couleur du panneau latéral
#define COLOR_SELECT    0xFF0000 // Rouge (Pièce sélectionnée)
#define COLOR_FORCED    0xAAAA00 // Jaune/Orange (Prise obligatoire)
#define COLOR_CURSOR    0x0055AA // Bleu clair (Case survolée par le curseur clavier)
#define CELL_SIZE       26
#define BOARD_OFFSET_X  10
#define BOARD_OFFSET_Y  16
#define BOARD_SIZE      8
#define INF             1000000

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

#define COLOR_BG  0x0100 // Vert foncé (cases sombres)
#define COLOR_GRID         0x0000 // Noir (grille)
#define COLOR_BLUE888 0xFFFF   // Blanc (Pièces Joueur / Blancs)
#define COLOR_WHITE888 0x001F // Bleu (Pièces IA / Noirs)
#define COLOR_HINT888  0x07E0 // Vert vif RGB565 (ou 0x7BEF pour du gris)
#define COLOR_SELECT       0xF800 // Rouge (Sélection de départ)
#define COLOR_PANEL        0x3186 // Gris foncé (Panneau latéral)
#define COLOR_FORCED    0xAD00 // Jaune/Orange (Prise obligatoire)
#define COLOR_CURSOR    0x02B5 // Bleu clair (Case survolée par le curseur clavier)
#define CELL_SIZE       25
#define BOARD_OFFSET_X  10
#define BOARD_OFFSET_Y  0
#define BOARD_SIZE      8
#define INF             1000000

static double OSSleep(int ms){
  double n=ms*(300),j=0.0;
  for (double i=0;i<n;++i){
    j+=i;
  }
  return j;
}

static int prime_mousex=0,prime_mousey=0;
void os_fill_rect(int x,int y,int w,int h,int c);
static void besta_fill_rect(int x, int y, int w, int h, int color) {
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

static void rgbSetColor(unsigned color){
  g_fgcolor=c_rgb888to565(color);
}

static void rgbSetBkColor(unsigned color){
  g_bgcolor=c_rgb888to565(color);
}

int ck_getkey(int * keyptr);
static int getkey(int i){
  int key;
  ck_getkey(&key);
  return key;
}

static void sdk_init(){
  EnableStatusArea(3);
  os_fill_rect(0,0,LCD_WIDTH_PX,LCD_HEIGHT_PX,0);
}

static void sdk_end(){
  EnableStatusArea(0);
}

static void sync_screen();

#define LINE_HEIGHT 12 // Hauteur en pixels d'une ligne


// Fonction basique pour afficher directement aux coordonnées choisies
static void PrintfXY(int x, int y, const char *format, ...) {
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
static void Printf(const char *format, ...) {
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


/* ============================================================================
 * 2. STRUCTURES ET VARIABLES DU MOTEUR DE DAMES
 * ============================================================================ */

typedef enum {
  EMPTY = 0,
  BLACK_PAWN = 1,
  BLACK_KING = 2,
  WHITE_PAWN = 3,
  WHITE_KING = 4
} Piece;

typedef enum {
  BLACK_PLAYER = 1,
  WHITE_PLAYER = 2
} BoardColor;

typedef enum {
  GAME_CONTINUES = 0,
  GAME_OVER
} GameState;

typedef enum {
  MODE_CHECKERS = 0, // Règles anglaises : pas de prise arrière, arrêt sur promotion
  MODE_FRENCH   = 1  // Règles françaises : prise arrière + rafle continue après promotion
} RuleMode;

typedef struct {
  int from_x, from_y;
  int to_x, to_y;
  int jump_x, jump_y;
} Move;

static Piece board[BOARD_SIZE][BOARD_SIZE];
static BoardColor current_player = BLACK_PLAYER;
static RuleMode rule_mode = MODE_FRENCH;

static int ai_level = 1;
static int selected_x = -1;
static int selected_y = -1;
static int chain_x = -1;
static int chain_y = -1;

/* Curseur clavier : position couramment survolée, indépendante de la sélection */
static int cursor_x = 0;
static int cursor_y = 5;   /* démarre côté Noir, qui joue en premier */
static char player_move[8]={0};
static char ai_move[8]={0};

typedef struct {
  char magic[4];   /* "DAM1" */
  Piece board[BOARD_SIZE][BOARD_SIZE];
  BoardColor current_player;
  RuleMode rule_mode;
  int ai_level;
} SaveState;

SaveState dames_state={0};
static void undo_save_game(void) {
  memcpy(dames_state.magic, "DAM1", 4);
  memcpy(dames_state.board, board, sizeof board);
  dames_state.current_player = current_player;
  dames_state.rule_mode = rule_mode;
  dames_state.ai_level=ai_level;
}

static int undo_load_game(void) {
  if (memcmp(dames_state.magic, "DAM1", 4))
    return 0;
  memcpy(board, dames_state.board, sizeof board);
  current_player = dames_state.current_player;
  rule_mode = dames_state.rule_mode;
  ai_level=dames_state.ai_level;
  selected_x = -1;
  selected_y = -1;
  chain_x = -1;
  chain_y = -1;
  player_move[0]=0;
  ai_move[0]=0;
  return 1;
}

#ifdef HPG1
void save_game(void) {
  SaveState s;
  memcpy(s.magic, "DAM1", 4);
  memcpy(s.board, board, sizeof board);
  s.current_player = current_player;
  s.rule_mode = rule_mode;
  s.ai_level=ai_level;
  FILE *f = _afopen("c:\\apps\\dames.dat", "wb+");
  if (f) { _fwrite(&s, sizeof s, 1, f); _fclose(f); }
}

int load_game(void) {
  SaveState s;
  FILE *f = _afopen("c:\\apps\\dames.dat", "rb");
  if (!f) return 0;
  int ok = _fread(&s, sizeof s, 1, f) == 1 && !memcmp(s.magic, "DAM1", 4);
  _fclose(f);
  if (!ok) return 0;
  memcpy(board, s.board, sizeof board);
  current_player = s.current_player;
  rule_mode = s.rule_mode;
  ai_level=s.ai_level;
  selected_x = -1;
  selected_y = -1;
  chain_x = -1;
  chain_y = -1;
  player_move[0]=0;
  ai_move[0]=0;
  return 1;
}
#elif FXCG
static int save_game(void) {
  SaveState s;
  memcpy(s.magic, "DAM1", 4);
  memcpy(s.board, board, sizeof board);
  s.current_player = current_player;
  s.rule_mode = rule_mode;
  int size=1024;
  char filename[256]="\\\\fls0\\dames.dat";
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

static int load_game(void) {
  SaveState s;
  char filename[256]="\\\\fls0\\dames.dat";
  unsigned short pFile[256];
  Bfile_StrToName_ncpy(pFile, (const unsigned char *)filename, strlen(filename)+1);
  int hFile = Bfile_OpenFile_OS(pFile, READWRITE); // Get handle
  if (hFile < 0)
    return 0;
  if (Bfile_ReadFile_OS(hFile,&s,sizeof(s),-1)!=sizeof(s)  || memcmp(s.magic, "DAM1", 4) ){
    Bfile_CloseFile_OS(hFile);
    return 0;
  }
  Bfile_CloseFile_OS(hFile);
  memcpy(board, s.board, sizeof board);
  current_player = s.current_player;
  rule_mode = s.rule_mode;
  player_move[0]=0;
  ai_move[0]=0;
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

/* Pré-déclarations */
static int get_legal_moves(Piece state[BOARD_SIZE][BOARD_SIZE], BoardColor player, Move moves[64], int force_x, int force_y);
static int is_forced_piece(int x, int y);
static int get_jumps_for_piece(Piece state[BOARD_SIZE][BOARD_SIZE], BoardColor player, int x, int y, Move moves[16]);
static int max_chain_length(Piece state[BOARD_SIZE][BOARD_SIZE], BoardColor player, int x, int y);
static int apply_move(Piece state[BOARD_SIZE][BOARD_SIZE], Move m);

/* Matrice de valeur de position pour inciter l'IA à garder les bords et le centre */
static const int PAWN_POSITION_BONUS[BOARD_SIZE][BOARD_SIZE] = {
  { 0,  5,  0,  5,  0,  5,  0,  5 },
  { 4,  0,  2,  0,  2,  0,  4,  0 },
  { 0,  3,  0,  3,  0,  3,  0,  0 },
  { 2,  0,  4,  0,  4,  0,  2,  0 },
  { 0,  2,  0,  4,  0,  4,  0,  2 },
  { 0,  0,  3,  0,  3,  0,  3,  0 },
  { 0,  4,  0,  2,  0,  2,  0,  4 },
  { 5,  0,  5,  0,  5,  0,  5,  0 }
};

/* ============================================================================
 * 3. COUCHE RENDER / GRAPHISME
 * ============================================================================ */

static void draw_pion(int cx, int cy, int radius, int color, int is_king) {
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

  if (is_king) {
    int king_color = (color == COLOR_BLUE888) ? COLOR_WHITE888 : COLOR_BLUE888;
    int inner_r = radius / 2;
    for (int dy_pos = -inner_r; dy_pos <= inner_r; dy_pos++) {
      int dx_len = 0;
      int r2 = inner_r * inner_r;
      int y2 = dy_pos * dy_pos;
      if (r2 >= y2) {
	while ((dx_len + 1) * (dx_len + 1) <= (r2 - y2)) {
	  dx_len++;
	}
	besta_fill_rect(cx - dx_len, cy + dy_pos, dx_len * 2 + 1, 1, king_color);
      }
    }
  }
}

static void draw_cell(int x, int y) {
  int px = BOARD_OFFSET_X + x * CELL_SIZE;
  int py = BOARD_OFFSET_Y + y * CELL_SIZE;

  int bg_color = ((x + y) % 2 == 1) ? COLOR_BG : 0x004400;

  /* Ordre de priorité (du moins prioritaire au plus prioritaire) :
   * prise obligatoire < curseur clavier < case sélectionnée */
  if (is_forced_piece(x, y)) {
    bg_color = COLOR_FORCED;
  }
  if (x == cursor_x && y == cursor_y) {
    bg_color = COLOR_CURSOR;
  }
  if (x == selected_x && y == selected_y) {
    bg_color = COLOR_SELECT;
  }

  besta_fill_rect(px + 1, py + 1, CELL_SIZE - 2, CELL_SIZE - 2, bg_color);

  Piece p = board[x][y];
  if (p == EMPTY) return;

  int center_x = px + CELL_SIZE / 2;
  int center_y = py + CELL_SIZE / 2;
  int radius = (CELL_SIZE / 2) - 3;

  if (p == BLACK_PAWN)      draw_pion(center_x, center_y, radius, COLOR_BLUE888, 0);
  else if (p == BLACK_KING) draw_pion(center_x, center_y, radius, COLOR_BLUE888, 1);
  else if (p == WHITE_PAWN) draw_pion(center_x, center_y, radius, COLOR_WHITE888, 0);
  else if (p == WHITE_KING) draw_pion(center_x, center_y, radius, COLOR_WHITE888, 1);
}

static void draw_board_grid(void) {
  int board_pixel_size = BOARD_SIZE * CELL_SIZE;
  besta_fill_rect(BOARD_OFFSET_X, BOARD_OFFSET_Y, board_pixel_size, board_pixel_size, COLOR_GRID);
  
  for (int i = 0; i < BOARD_SIZE; i++) {
    rgbSetColor(0xFFFFFF);
    rgbSetBkColor(0);
#ifdef FXCG
    PrintfXY(0,BOARD_OFFSET_Y+i*CELL_SIZE,"%i",8-i);
#else
    PrintfXY(0,BOARD_OFFSET_Y+i*CELL_SIZE+5,"%i",8-i);
#endif
    for (int j = 0; j < BOARD_SIZE; j++) {
      draw_cell(i, j);
    }
  }
  rgbSetColor(0xFFFFFF);
  rgbSetBkColor(0);
  for (int x = 0; x < BOARD_SIZE; x++) {
    PrintfXY(BOARD_OFFSET_X+x*CELL_SIZE+9, BOARD_OFFSET_Y+BOARD_SIZE* CELL_SIZE,"%c",'a'+x);
  }
}

static void draw_ui_scores(int end) {
  int black_score = 0, white_score = 0;
  for (int i = 0; i < BOARD_SIZE; i++) {
    for (int j = 0; j < BOARD_SIZE; j++) {
      Piece p = board[i][j];
      if (p == BLACK_PAWN || p == BLACK_KING) black_score++;
      if (p == WHITE_PAWN || p == WHITE_KING) white_score++;
    }
  }

  int panel_x = BOARD_OFFSET_X + (BOARD_SIZE * CELL_SIZE) + 10;
  besta_fill_rect(panel_x, BOARD_OFFSET_Y, LCD_WIDTH_PX-panel_x, 224, COLOR_PANEL);

  draw_pion(panel_x + 20, 30, 8, COLOR_BLUE888, 0);
  besta_fill_rect(panel_x + 35, 25, black_score * 5, 10, COLOR_BLUE888);

  draw_pion(panel_x + 20, 60, 8, COLOR_WHITE888, 0);
  besta_fill_rect(panel_x + 35, 55, white_score * 5, 10, COLOR_WHITE888);

  int turn_y = (current_player == BLACK_PLAYER) ? 30 : 60;
  besta_fill_rect(panel_x + 5, turn_y - 2, 4, 4, COLOR_WHITE888);
  rgbSetColor(0xffffff); rgbSetBkColor(0);
  PrintfXY(panel_x+10,82,"%s",player_move);
  rgbSetColor(0xff); PrintfXY(panel_x+60,82,"%s",ai_move);
  if (end) {
    if (black_score >= white_score)
      Printf("\fBlack=%i White=%i, congrats!       ", black_score, white_score);
    else
      Printf("\fBlack=%i White=%i, game over!    ", black_score, white_score);
  } else {
#ifdef HPG1
    const char* mode_str = (rule_mode == MODE_FRENCH) ? "Dames (FR)" : "Check. (US)";
#else
    const char* mode_str = (rule_mode == MODE_FRENCH) ? "D" : "C";
#endif
    Printf("\f[%s] B=%i W=%i          ", mode_str, black_score, white_score);
  }
  rgbSetColor(0xffffff); 
#ifdef HPG1
  rgbSetBkColor(COLOR_PANEL);
#endif
#ifdef FXCG
  g_bgcolor=COLOR_PANEL;
#endif  
  PrintfXY(panel_x,100,"AI level %i",ai_level);
  PrintfXY(panel_x,116,"Key 1 to 7",ai_level);
  PrintfXY(panel_x,132,"change level",ai_level);
  PrintfXY(panel_x,148,"SIN: save",ai_level);
  PrintfXY(panel_x,164,"COS: load",ai_level);
  PrintfXY(panel_x,180,"Del: undo",ai_level);
  PrintfXY(panel_x,196,"D dame, C checkers",ai_level);
}

static void refresh_board_highlights(void) {
  for (int i = 0; i < BOARD_SIZE; i++) {
    for (int j = 0; j < BOARD_SIZE; j++) {
      draw_cell(i, j);
    }
  }
}

/* ============================================================================
 * 4. LOGIQUE DU MOTEUR DE JEU DE DAMES & MINIMAX
 * ============================================================================ */

static int is_own_piece(Piece p, BoardColor player) {
  if (player == BLACK_PLAYER) return (p == BLACK_PAWN || p == BLACK_KING);
  if (player == WHITE_PLAYER) return (p == WHITE_PAWN || p == WHITE_KING);
  return 0;
}

static int is_opponent_piece(Piece p, BoardColor player) {
  if (p == EMPTY) return 0;
  return !is_own_piece(p, player);
}

static int is_forced_piece(int x, int y) {
  if (!is_own_piece(board[x][y], current_player)) return 0;

  Move moves[64];
  int count = get_legal_moves(board, current_player, moves, chain_x, chain_y);
  if (count == 0) return 0;

  if (moves[0].jump_x != -1) {
    for (int i = 0; i < count; i++) {
      if (moves[i].from_x == x && moves[i].from_y == y) return 1;
    }
  }
  return 0;
}

/* Retourne uniquement les sauts (prises) possibles pour UNE pièce donnée,
 * sans les déplacements simples. Utilisé pour construire les rafles complètes. */
static int get_jumps_for_piece(Piece state[BOARD_SIZE][BOARD_SIZE], BoardColor player, int x, int y, Move moves[16]) {
  int count = 0;
  Piece p = state[x][y];
  if (!is_own_piece(p, player)) return 0;

  int is_king = (p == BLACK_KING || p == WHITE_KING);

  if (is_king) {
    if (rule_mode == MODE_FRENCH) {
      // Dame volante (règles françaises/internationales) : glisse et capture à distance
      for (int dx = -1; dx <= 1; dx += 2) {
	for (int dy = -1; dy <= 1; dy += 2) {
	  int step = 1;
	  int enemy_x = -1, enemy_y = -1;

	  while (1) {
	    int tx = x + step * dx;
	    int ty = y + step * dy;

	    if (tx < 0 || tx >= BOARD_SIZE || ty < 0 || ty >= BOARD_SIZE) break;

	    Piece tp = state[tx][ty];

	    if (tp == EMPTY) {
	      if (enemy_x != -1) {
		moves[count].from_x = x;       moves[count].from_y = y;
		moves[count].to_x = tx;        moves[count].to_y = ty;
		moves[count].jump_x = enemy_x; moves[count].jump_y = enemy_y;
		count++;
	      }
	    } else if (is_opponent_piece(tp, player)) {
	      if (enemy_x == -1) {
		enemy_x = tx;
		enemy_y = ty;
	      } else {
		break;
	      }
	    } else {
	      break;
	    }
	    step++;
	  }
	}
      }
    } else {
      // Dame courte (règles anglaises/américaines) : capture d'une seule case, comme un pion mais dans les 4 directions
      for (int dx = -1; dx <= 1; dx += 2) {
	for (int dy = -1; dy <= 1; dy += 2) {
	  int mid_x = x + dx, mid_y = y + dy;
	  int land_x = x + 2 * dx, land_y = y + 2 * dy;

	  if (land_x >= 0 && land_x < BOARD_SIZE && land_y >= 0 && land_y < BOARD_SIZE) {
	    if (is_opponent_piece(state[mid_x][mid_y], player) && state[land_x][land_y] == EMPTY) {
	      moves[count].from_x = x;      moves[count].from_y = y;
	      moves[count].to_x = land_x;   moves[count].to_y = land_y;
	      moves[count].jump_x = mid_x;  moves[count].jump_y = mid_y;
	      count++;
	    }
	  }
	}
      }
    }
  } else {
    for (int dx = -1; dx <= 1; dx += 2) {
      if (rule_mode == MODE_FRENCH) {
	for (int dy = -1; dy <= 1; dy += 2) {
	  int mid_x = x + dx, mid_y = y + dy;
	  int land_x = x + 2 * dx, land_y = y + 2 * dy;

	  if (land_x >= 0 && land_x < BOARD_SIZE && land_y >= 0 && land_y < BOARD_SIZE) {
	    if (is_opponent_piece(state[mid_x][mid_y], player) && state[land_x][land_y] == EMPTY) {
	      moves[count].from_x = x;      moves[count].from_y = y;
	      moves[count].to_x = land_x;   moves[count].to_y = land_y;
	      moves[count].jump_x = mid_x;  moves[count].jump_y = mid_y;
	      count++;
	    }
	  }
	}
      } else {
	int dy = (p == WHITE_PAWN) ? 1 : -1;
	int mid_x = x + dx, mid_y = y + dy;
	int land_x = x + 2 * dx, land_y = y + 2 * dy;

	if (land_x >= 0 && land_x < BOARD_SIZE && land_y >= 0 && land_y < BOARD_SIZE) {
	  if (is_opponent_piece(state[mid_x][mid_y], player) && state[land_x][land_y] == EMPTY) {
	    moves[count].from_x = x;      moves[count].from_y = y;
	    moves[count].to_x = land_x;   moves[count].to_y = land_y;
	    moves[count].jump_x = mid_x;  moves[count].jump_y = mid_y;
	    count++;
	  }
	}
      }
    }
  }

  return count;
}

/* Calcule récursivement le nombre maximal de prises enchaînables
 * en partant de la pièce (x,y). Sert à appliquer la règle de la prise maximale. */
static int max_chain_length(Piece state[BOARD_SIZE][BOARD_SIZE], BoardColor player, int x, int y) {
  Move jumps[16];
  int n = get_jumps_for_piece(state, player, x, y, jumps);
  if (n == 0) return 0;

  int best = 0;
  for (int i = 0; i < n; i++) {
    Piece next_state[BOARD_SIZE][BOARD_SIZE];
    for (int r = 0; r < BOARD_SIZE; r++)
      for (int c = 0; c < BOARD_SIZE; c++)
	next_state[r][c] = state[r][c];

    int promoted = apply_move(next_state, jumps[i]);

    int sub = 0;
    if (!(promoted && rule_mode == MODE_CHECKERS)) {
      sub = max_chain_length(next_state, player, jumps[i].to_x, jumps[i].to_y);
    }

    int total = 1 + sub;
    if (total > best) best = total;
  }
  return best;
}

static int get_legal_moves(Piece state[BOARD_SIZE][BOARD_SIZE], BoardColor player, Move moves[64], int force_x, int force_y) {
  int count = 0;
  int has_jumps = 0;

  // 1. Prises obligatoires
  for (int x = 0; x < BOARD_SIZE; x++) {
    for (int y = 0; y < BOARD_SIZE; y++) {
      if (force_x != -1 && force_y != -1) {
	if (x != force_x || y != force_y) continue;
      }

      Piece p = state[x][y];
      if (!is_own_piece(p, player)) continue;

      Move piece_jumps[16];
      int n = get_jumps_for_piece(state, player, x, y, piece_jumps);
      for (int i = 0; i < n; i++) {
	moves[count++] = piece_jumps[i];
	has_jumps = 1;
      }
    }
  }

  if (has_jumps) {
    // Règle de la prise maximale (dames françaises) : parmi toutes les rafles
    // possibles, seules celles qui capturent le plus de pièces sont légales.
    if (rule_mode == MODE_FRENCH) {
      int global_max = 0;
      int chain_len[64];

      for (int i = 0; i < count; i++) {
	Piece next_state[BOARD_SIZE][BOARD_SIZE];
	for (int r = 0; r < BOARD_SIZE; r++)
	  for (int c = 0; c < BOARD_SIZE; c++)
	    next_state[r][c] = state[r][c];

	int promoted = apply_move(next_state, moves[i]);

	int sub = 0;
	if (!(promoted && rule_mode == MODE_CHECKERS)) {
	  sub = max_chain_length(next_state, player, moves[i].to_x, moves[i].to_y);
	}

	chain_len[i] = 1 + sub;
	if (chain_len[i] > global_max) global_max = chain_len[i];
      }

      int filtered_count = 0;
      Move filtered[64];
      for (int i = 0; i < count; i++) {
	if (chain_len[i] == global_max) {
	  filtered[filtered_count++] = moves[i];
	}
      }
      for (int i = 0; i < filtered_count; i++) moves[i] = filtered[i];
      count = filtered_count;
    }
    return count;
  }

  if (force_x != -1 && force_y != -1) return 0;

  // 2. Déplacements simples
  for (int x = 0; x < BOARD_SIZE; x++) {
    for (int y = 0; y < BOARD_SIZE; y++) {
      Piece p = state[x][y];
      if (!is_own_piece(p, player)) continue;

      int is_king = (p == BLACK_KING || p == WHITE_KING);

      if (is_king) {
	if (rule_mode == MODE_FRENCH) {
	  // Dame volante : déplacement libre le long de la diagonale
	  for (int dx = -1; dx <= 1; dx += 2) {
	    for (int dy = -1; dy <= 1; dy += 2) {
	      int step = 1;
	      while (1) {
		int tx = x + step * dx;
		int ty = y + step * dy;

		if (tx < 0 || tx >= BOARD_SIZE || ty < 0 || ty >= BOARD_SIZE) break;

		if (state[tx][ty] == EMPTY) {
		  moves[count].from_x = x;  moves[count].from_y = y;
		  moves[count].to_x = tx;   moves[count].to_y = ty;
		  moves[count].jump_x = -1; moves[count].jump_y = -1;
		  count++;
		} else {
		  break;
		}
		step++;
	      }
	    }
	  }
	} else {
	  // Dame courte (checkers) : une seule case dans les 4 diagonales
	  for (int dx = -1; dx <= 1; dx += 2) {
	    for (int dy = -1; dy <= 1; dy += 2) {
	      int tx = x + dx, ty = y + dy;
	      if (tx >= 0 && tx < BOARD_SIZE && ty >= 0 && ty < BOARD_SIZE) {
		if (state[tx][ty] == EMPTY) {
		  moves[count].from_x = x;  moves[count].from_y = y;
		  moves[count].to_x = tx;   moves[count].to_y = ty;
		  moves[count].jump_x = -1; moves[count].jump_y = -1;
		  count++;
		}
	      }
	    }
	  }
	}
      } else {
	for (int dx = -1; dx <= 1; dx += 2) {
	  int dy = (p == WHITE_PAWN) ? 1 : -1;
	  int land_x = x + dx, land_y = y + dy;
	  if (land_x >= 0 && land_x < BOARD_SIZE && land_y >= 0 && land_y < BOARD_SIZE) {
	    if (state[land_x][land_y] == EMPTY) {
	      moves[count].from_x = x;  moves[count].from_y = y;
	      moves[count].to_x = land_x; moves[count].to_y = land_y;
	      moves[count].jump_x = -1; moves[count].jump_y = -1;
	      count++;
	    }
	  }
	}
      }
    }
  }

  return count;
}

static int apply_move(Piece state[BOARD_SIZE][BOARD_SIZE], Move m) {
  Piece p = state[m.from_x][m.from_y];
  state[m.from_x][m.from_y] = EMPTY;

  if (m.jump_x != -1 && m.jump_y != -1) {
    state[m.jump_x][m.jump_y] = EMPTY;
  }

  int promoted = 0;
  if (p == BLACK_PAWN && m.to_y == 0) {
    p = BLACK_KING;
    promoted = 1;
  }
  if (p == WHITE_PAWN && m.to_y == 7) {
    p = WHITE_KING;
    promoted = 1;
  }

  state[m.to_x][m.to_y] = p;
  return promoted;
}

/* ÉVALUATION AMÉLIORÉE (Pion, Dame, Placement tactique et Protection) */
static int evaluate_checkers(Piece state[BOARD_SIZE][BOARD_SIZE], BoardColor ai_player) {
  int score = 0;

  for (int x = 0; x < BOARD_SIZE; x++) {
    for (int y = 0; y < BOARD_SIZE; y++) {
      Piece p = state[x][y];
      if (p == EMPTY) continue;

      int val = 0;

      if (p == BLACK_PAWN) {
	val = 100 + (7 - y) * 5 + PAWN_POSITION_BONUS[x][y];
	if (y == 7) val += 15; // Bonus ligne de fond (protection contre Dame adverse)
      } else if (p == WHITE_PAWN) {
	val = 100 + y * 5 + PAWN_POSITION_BONUS[x][y];
	if (y == 0) val += 15; // Bonus ligne de fond
      } else if (p == BLACK_KING || p == WHITE_KING) {
	val = 350 + PAWN_POSITION_BONUS[x][y];
      }

      if ((ai_player == BLACK_PLAYER && (p == BLACK_PAWN || p == BLACK_KING)) ||
	  (ai_player == WHITE_PLAYER && (p == WHITE_PAWN || p == WHITE_KING))) {
	score += val;
      } else {
	score -= val;
      }
    }
  }
  return score;
}

/* RECHERCHE DE QUIÉTUDE (Résout l'effet d'horizon sur les prises, gère les rafles) */
static int quiescence_search(Piece state[BOARD_SIZE][BOARD_SIZE], int alpha, int beta,
			     int is_max, BoardColor ai_player, int qdepth,
			     int force_x, int force_y) {
  int stand_pat = evaluate_checkers(state, ai_player);

  if (qdepth <= 0) return stand_pat;

  if (is_max) {
    if (stand_pat >= beta) return beta;
    if (stand_pat > alpha) alpha = stand_pat;
  } else {
    if (stand_pat <= alpha) return alpha;
    if (stand_pat < beta) beta = stand_pat;
  }

  BoardColor current_turn = is_max ? ai_player : ((ai_player == BLACK_PLAYER) ? WHITE_PLAYER : BLACK_PLAYER);
  Move moves[64];
  int num_moves = get_legal_moves(state, current_turn, moves, force_x, force_y);

  // S'il n'y a plus de prises forcées, la position est considérée comme stable
  if (num_moves == 0 || moves[0].jump_x == -1) {
    return stand_pat;
  }

  for (int i = 0; i < num_moves; i++) {
    Piece next_state[BOARD_SIZE][BOARD_SIZE];
    for (int r = 0; r < BOARD_SIZE; r++)
      for (int c = 0; c < BOARD_SIZE; c++)
	next_state[r][c] = state[r][c];

    int promoted = apply_move(next_state, moves[i]);

    int chain_active = 0;
    if (!(promoted && rule_mode == MODE_CHECKERS)) {
      Move next_jumps[64];
      int n = get_legal_moves(next_state, current_turn, next_jumps, moves[i].to_x, moves[i].to_y);
      if (n > 0 && next_jumps[0].jump_x != -1) chain_active = 1;
    }

    int eval;
    if (chain_active) {
      eval = quiescence_search(next_state, alpha, beta, is_max, ai_player, qdepth,
			       moves[i].to_x, moves[i].to_y);
    } else {
      eval = quiescence_search(next_state, alpha, beta, !is_max, ai_player, qdepth - 1, -1, -1);
    }

    if (is_max) {
      if (eval > alpha) alpha = eval;
      if (beta <= alpha) break;
    } else {
      if (eval < beta) beta = eval;
      if (beta <= alpha) break;
    }
  }

  return is_max ? alpha : beta;
}

static int minimax_checkers(Piece state[BOARD_SIZE][BOARD_SIZE], int depth, int alpha, int beta,
			    int is_max, BoardColor ai_player, int force_x, int force_y) {

  BoardColor current_turn = is_max ? ai_player : ((ai_player == BLACK_PLAYER) ? WHITE_PLAYER : BLACK_PLAYER);
  Move moves[64];
  int num_moves = get_legal_moves(state, current_turn, moves, force_x, force_y);

  if (num_moves == 0) return is_max ? -INF : INF;

  // On ne coupe sur la profondeur que si on n'est pas au milieu d'une rafle forcée
  if (depth <= 0 && force_x == -1) {
    return quiescence_search(state, alpha, beta, is_max, ai_player, 4, -1, -1);
  }

  int best = is_max ? -INF : INF;

  for (int i = 0; i < num_moves; i++) {
    Piece next_state[BOARD_SIZE][BOARD_SIZE];
    for (int r = 0; r < BOARD_SIZE; r++)
      for (int c = 0; c < BOARD_SIZE; c++)
	next_state[r][c] = state[r][c];

    int is_jump = (moves[i].jump_x != -1);
    int promoted = apply_move(next_state, moves[i]);

    int chain_active = 0;
    if (is_jump && !(promoted && rule_mode == MODE_CHECKERS)) {
      Move next_jumps[64];
      int n = get_legal_moves(next_state, current_turn, next_jumps, moves[i].to_x, moves[i].to_y);
      if (n > 0 && next_jumps[0].jump_x != -1) chain_active = 1;
    }

    int eval;
    if (chain_active) {
      // La rafle continue : même joueur, on ne change pas is_max,
      // et on ne décrémente pas depth pour ne pas gaspiller la profondeur
      // sur une séquence de prises obligatoires.
      eval = minimax_checkers(next_state, depth, alpha, beta, is_max, ai_player,
			      moves[i].to_x, moves[i].to_y);
    } else {
      eval = minimax_checkers(next_state, depth - 1, alpha, beta, !is_max, ai_player, -1, -1);
    }

    if (is_max) {
      if (eval > best) best = eval;
      if (eval > alpha) alpha = eval;
    } else {
      if (eval < best) best = eval;
      if (eval < beta) beta = eval;
    }

    if (beta <= alpha) break;
  }

  return best;
}

/* ============================================================================
 * 5. INITIALISATION ET CONTRÔLE DU JEU
 * ============================================================================ */

void dames_init(void) {
  for (int i = 0; i < BOARD_SIZE; i++) {
    for (int j = 0; j < BOARD_SIZE; j++) {
      board[i][j] = EMPTY;
    }
  }

  for (int y = 0; y < 3; y++) {
    for (int x = 0; x < BOARD_SIZE; x++) {
      if ((x + y) % 2 == 1) board[x][y] = WHITE_PAWN;
    }
  }

  for (int y = 5; y < 8; y++) {
    for (int x = 0; x < BOARD_SIZE; x++) {
      if ((x + y) % 2 == 1) board[x][y] = BLACK_PAWN;
    }
  }

  current_player = BLACK_PLAYER;
  selected_x = -1;
  selected_y = -1;
  chain_x = -1;
  chain_y = -1;
  cursor_x = 0;
  cursor_y = 5;

  draw_board_grid();
  draw_ui_scores(0);
}

int dames_play_move(int from_x, int from_y, int to_x, int to_y) {
  ai_move[0]='a'+from_x;
  ai_move[1]='1'+7-from_y;
  ai_move[2]='a'+to_x;
  ai_move[3]='1'+7-to_y;
  
  Move moves[64];
  int num_moves = get_legal_moves(board, current_player, moves, chain_x, chain_y);

  for (int i = 0; i < num_moves; i++) {
    if (moves[i].from_x == from_x && moves[i].from_y == from_y &&
	moves[i].to_x == to_x && moves[i].to_y == to_y) {

      int is_jump = (moves[i].jump_x != -1);
      int promoted = apply_move(board, moves[i]);

      selected_x = -1;
      selected_y = -1;

      if (promoted && rule_mode == MODE_CHECKERS) {
	chain_x = -1;
	chain_y = -1;
	current_player = (current_player == BLACK_PLAYER) ? WHITE_PLAYER : BLACK_PLAYER;
	refresh_board_highlights();
	draw_ui_scores(0);
	return 1;
      }

      if (is_jump) {
	Move next_moves[64];
	int next_jumps = get_legal_moves(board, current_player, next_moves, to_x, to_y);
	if (next_jumps > 0 && next_moves[0].jump_x != -1) {
	  chain_x = to_x;
	  chain_y = to_y;
	  selected_x = to_x;
	  selected_y = to_y;
	  refresh_board_highlights();
	  draw_ui_scores(0);
	  return 2;
	}
      }

      chain_x = -1;
      chain_y = -1;
      current_player = (current_player == BLACK_PLAYER) ? WHITE_PLAYER : BLACK_PLAYER;
      refresh_board_highlights();
      draw_ui_scores(0);
      return 1;
    }
  }
  return 0;
}

int dames_ai_play(int depth) {
  Move moves[64];
  int num_moves = get_legal_moves(board, current_player, moves, chain_x, chain_y);
  if (num_moves == 0) return 0;

  int best_score = -INF;
  int best_idx = -1;
  int alpha = -INF;
  int beta = INF;

  for (int i = 0; i < num_moves; i++) {
    Piece next_state[BOARD_SIZE][BOARD_SIZE];
    for (int r = 0; r < BOARD_SIZE; r++)
      for (int c = 0; c < BOARD_SIZE; c++)
	next_state[r][c] = board[r][c];

    int is_jump = (moves[i].jump_x != -1);
    int promoted = apply_move(next_state, moves[i]);

    int chain_active = 0;
    if (is_jump && !(promoted && rule_mode == MODE_CHECKERS)) {
      Move next_jumps[64];
      int n = get_legal_moves(next_state, current_player, next_jumps, moves[i].to_x, moves[i].to_y);
      if (n > 0 && next_jumps[0].jump_x != -1) chain_active = 1;
    }

    int score;
    if (chain_active) {
      // Toujours le tour de l'IA (current_player), la rafle continue
      score = minimax_checkers(next_state, depth, alpha, beta, 1, current_player,
			       moves[i].to_x, moves[i].to_y);
    } else {
      score = minimax_checkers(next_state, depth - 1, alpha, beta, 0, current_player, -1, -1);
    }

    if (score > best_score) {
      best_score = score;
      best_idx = i;
    }
    if (score > alpha) alpha = score;
  }

  if (best_idx != -1) {
    return dames_play_move(moves[best_idx].from_x, moves[best_idx].from_y,
			   moves[best_idx].to_x, moves[best_idx].to_y);
  }
  return 0;
}

GameState dames_check_game_over(void) {
  Move moves[64];
  if (get_legal_moves(board, current_player, moves, chain_x, chain_y) == 0) {
    return GAME_OVER;
  }
  return GAME_CONTINUES;
}

/* ============================================================================
 * 6. POINT D'ENTRÉE ET BOUCLE D'ÉVÉNEMENTS TACTILES / CLAVIER
 * ============================================================================ */
static void redraw_board(){
  for (int i = 0; i < 8; i++) {
    for (int j = 0; j < 8; j++) {
      draw_cell(i, j);
    }
  }
}

/* Traite une sélection/un coup sur la case (board_x, board_y), qu'elle
 * vienne du tactile ou du clavier (curseur + EXE). Factorise la logique
 * qui était auparavant dupliquée uniquement dans le handler tactile.
 * Retourne 1 si la partie est terminée (même sémantique que le `break;`
 * d'origine dans main()), 0 sinon. */
static int handle_cell_selection(int board_x, int board_y) {
  if (board_x < 0 || board_x >= BOARD_SIZE || board_y < 0 || board_y >= BOARD_SIZE)
    return 0;
  if (current_player != BLACK_PLAYER)
    return 0;

  if (selected_x == -1 && selected_y == -1) {
    if (is_own_piece(board[board_x][board_y], BLACK_PLAYER)) {
      selected_x = board_x;
      selected_y = board_y;
      draw_cell(selected_x, selected_y);
    }
    return 0;
  }

  int prev_x = selected_x;
  int prev_y = selected_y;

  if (board_x == prev_x && board_y == prev_y && chain_x == -1) {
    selected_x = -1;
    selected_y = -1;
    draw_cell(prev_x, prev_y);
    return 0;
  }

  undo_save_game();
  player_move[0]='a'+prev_x;
  player_move[1]='1'+7-prev_y;
  player_move[2]='a'+board_x;
  player_move[3]='1'+7-board_y;
  int move_res = dames_play_move(prev_x, prev_y, board_x, board_y);

  if (move_res == 1) {
    if (dames_check_game_over() == GAME_OVER) return 1;

    // Tour de l'IA (Blanc)
    while (current_player == WHITE_PLAYER) {
      OSSleep(500);
      int ai_res = dames_ai_play(ai_level);
      if (ai_res == 0 || dames_check_game_over() == GAME_OVER) break;
    }
  } else if (move_res == 0 && chain_x == -1) {
    if (is_own_piece(board[board_x][board_y], BLACK_PLAYER)) {
      selected_x = board_x;
      selected_y = board_y;
      refresh_board_highlights();
    } else {
      selected_x = -1;
      selected_y = -1;
      refresh_board_highlights();
    }
  }
  return 0;
}

int dames() {
  sdk_init();
  dames_init();
#ifdef HPG1
  Printf("\fTouch piece. C=Checkers D=Dames    ");
#endif
#ifdef FXCG
  Printf("\fSelect piece.          ");
#endif

  while (1) {
#ifdef FXCG
    EnableStatusArea(3);
#endif
    int key = getkey(1);
    if (key == KEY_CTRL_EXIT)
      break;
    if (key == KEY_CTRL_DEL){
      undo_load_game();
      rgbSetColor(0xffffff); rgbSetBkColor(0);
      Printf("\fUndo one move              ");
      redraw_board();
      continue;
    }
    if (key==KEY_CHAR_SIN){
      save_game();
      rgbSetColor(0xffffff); rgbSetBkColor(0);
      Printf("\fGame saved!                        ");
      continue;
    }
    if (key==KEY_CHAR_COS){
      load_game();
      redraw_board();
      rgbSetColor(0xffffff); rgbSetBkColor(0);
      Printf("\fGame loaded!                        ");
      continue;
    }
    
    if (key >= '1' && key <= '8') {
      ai_level = key - '0';
      rgbSetColor(0xffffff); rgbSetBkColor(0);
      Printf("\fSetting AI level to %i              ", ai_level);
      draw_ui_scores(0);
      continue;
    }

    if (key == KEY_EQW_TEMPLATE || key == 'c' || key == 'C') {
      rule_mode = MODE_CHECKERS;
      refresh_board_highlights();
      draw_ui_scores(0);
      rgbSetColor(0xffffff); rgbSetBkColor(0);
      Printf("\fSwitched to Checkers (No back jump)");
      continue;
    }

    if (key == 'x' || key == 'X' || key == 'd' || key == 'D') {
      rule_mode = MODE_FRENCH;
      refresh_board_highlights();
      draw_ui_scores(0);
      rgbSetColor(0xffffff); rgbSetBkColor(0);
      Printf("\fSwitched to Dames FR (Back jump ON)");
      continue;
    }

    /* --- Déplacement du curseur clavier --- */
    switch (key) {
      case KEY_CTRL_LEFT:
	if (cursor_x > 0) {
	  int ox = cursor_x, oy = cursor_y;
	  cursor_x--;
	  draw_cell(ox, oy);
	  draw_cell(cursor_x, cursor_y);
	}
	continue;
      case KEY_CTRL_RIGHT:
	if (cursor_x < 7) {
	  int ox = cursor_x, oy = cursor_y;
	  cursor_x++;
	  draw_cell(ox, oy);
	  draw_cell(cursor_x, cursor_y);
	}
	continue;
      case KEY_CTRL_UP:
	if (cursor_y > 0) {
	  int ox = cursor_x, oy = cursor_y;
	  cursor_y--;
	  draw_cell(ox, oy);
	  draw_cell(cursor_x, cursor_y);
	}
	continue;
      case KEY_CTRL_DOWN:
	if (cursor_y < 7) {
	  int ox = cursor_x, oy = cursor_y;
	  cursor_y++;
	  draw_cell(ox, oy);
	  draw_cell(cursor_x, cursor_y);
	}
	continue;
    }

    /* --- Validation au clavier : EXE sélectionne, puis joue le coup --- */
    if (key == KEY_CTRL_EXE) {
      if (handle_cell_selection(cursor_x, cursor_y))
	break;   /* même sémantique de fin de partie que le tactile */
      continue;
    }
#ifdef HPG1
    if (key==KEY_MOUSE_MOVE && selected_x==-1)
      key=KEY_MOUSE_PUSH;

    /* --- Sélection/coup au tactile --- */
    if (key == KEY_MOUSE_PUSH) {
      int touch_x = prime_mousex;
      int touch_y = prime_mousey;

      int board_x = (touch_x - BOARD_OFFSET_X) / CELL_SIZE;
      int board_y = (touch_y - BOARD_OFFSET_Y) / CELL_SIZE;

      if (board_x >= 0 && board_x < BOARD_SIZE && board_y >= 0 && board_y < BOARD_SIZE) {
	/* Le tactile resynchronise le curseur clavier sur la case touchée */
	int old_cx = cursor_x, old_cy = cursor_y;
	cursor_x = board_x; cursor_y = board_y;
	draw_cell(old_cx, old_cy);
	if (handle_cell_selection(board_x, board_y))
	  break;
      }
    }
#endif
  }

  draw_ui_scores(1);
#ifdef HPG1
  while (1) {
    int k = getkey(1);
    if (k != KEY_MOUSE_MOVE && k != KEY_MOUSE_PUSH)
      break;
  }
#endif
#ifdef FXCG
  getkey(1);
#endif
  sdk_end();
  return 0;
}

#ifndef FXCG
int main(){
  return dames();
}
#endif
