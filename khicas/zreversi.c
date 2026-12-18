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

static int cursor_x = 3;
static int cursor_y = 2;

#ifdef HPG1
/* ========================================================
 * 1. DÉFINITIONS ET DÉCLARATIONS DE LA PLATEFORME (BESTA OS / HP PRIME)
 * ========================================================*/

// Couleurs (adaptables selon votre palette/framebuffer)
#define COLOR_BG      0x002200 // Vert foncé (Fond du plateau)
#define COLOR_GRID    0x000000 // Noir (Lignes de la grille)
#define COLOR_BLACK888   0xFFFFFF  // Pion Noir
#define COLOR_WHITE888  0x0000FF // Pion Blanc
#define COLOR_HINT888  0x008800 // Vert clair / Gris pour l'indicateur de coup jouable
#define COLOR_PANEL   0x333333 // Couleur du panneau de score
#define COLOR_SELECT       0xFF0000 // Rouge (Sélection de départ)

// Dimensionnement graphique pour l'écran 320x240
#define CELL_SIZE     26
#define BOARD_OFFSET_X 10
#define BOARD_OFFSET_Y 16
#define BOARD_SIZE    8

// Symboles/Fonctions Besta OS fournis par votre SDK
void besta_fill_rect(int x, int y, int w, int h,int color){
  if (x<0){ w+=x; x=0;}
  if (x+w>=LCD_WIDTH_PX){w=LCD_WIDTH_PX-x;}
  if (y<0){ h+=y; y=0;}
  if (y+h>=LCD_HEIGHT_PX){h=LCD_HEIGHT_PX-y;}
  if (w>0 && h>0){
    rgbSetColor(color);
    FillRect(x,y,x+w-1,y+h-1,0);
  }
}

#elif defined FXCG

#define COLOR_BG  0x0100 // Vert foncé (cases sombres)
#define COLOR_GRID         0x0000 // Noir (grille)
#define COLOR_BLACK888 0xFFFF   // Blanc (Pièces Joueur / Blancs)
#define COLOR_WHITE888 0x001F // Bleu (Pièces IA / Noirs)
#define COLOR_HINT888  0x07E0 // Vert vif RGB565 (ou 0x7BEF pour du gris)
#define COLOR_SELECT       0xF800 // Rouge (Sélection de départ)
#define COLOR_PANEL        0x3186 // Gris foncé (Panneau latéral)
#define CELL_SIZE          25
#define BOARD_OFFSET_X     12
#define BOARD_OFFSET_Y     0
#define BOARD_SIZE         8
#define STATUS_AREA_PX 24
#define KEY_MOUSE_PUSH 31120
#define KEY_MOUSE_MOVE 31121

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
 * 2. STRUCTURES ET VARIABLES DU MOTEUR REVERSI
 * ============================================================================ */

#define INF 1000000

typedef enum {
  EMPTY = 0,
  BLACK = 1,
  WHITE = 2
} BoardColor;

typedef enum {
  GAME_CONTINUES = 0,
  GAME_PASS_BLACK,
  GAME_PASS_WHITE,
  GAME_OVER
} GameState;


static BoardColor board[BOARD_SIZE][BOARD_SIZE];
static BoardColor current_player = BLACK;

static const int dx[] = {-1, -1, -1,  0, 0,  1, 1, 1};
static const int dy[] = {-1,  0,  1, -1, 1, -1, 0, 1};

// Table d'évaluation positionnelle (PVS)
static const int position_weights[8][8] = {
  { 100, -20,  10,   5,   5,  10, -20, 100 },
  { -20, -50,  -2,  -2,  -2,  -2, -50, -20 },
  {  10,  -2,   1,   1,   1,   1,  -2,  10 },
  {   5,  -2,   1,   1,   1,   1,  -2,   5 },
  {   5,  -2,   1,   1,   1,   1,  -2,   5 },
  {  10,  -2,   1,   1,   1,   1,  -2,  10 },
  { -20, -50,  -2,  -2,  -2,  -2, -50, -20 },
  { 100, -20,  10,   5,   5,  10, -20, 100 }
};

static int ai_x=-1,ai_y=0,player_x=-1,player_y=0;
static int ai_level=1;

typedef struct {
  char magic[4];   /* "REV1" */
  int ai_level;
  BoardColor board[BOARD_SIZE][BOARD_SIZE];
  BoardColor current_player;
} SaveState;

SaveState reversi_state={0};
static void undo_save_game(void) {
  memcpy(reversi_state.magic, "REV1", 4);
  memcpy(reversi_state.board, board, sizeof board);
  reversi_state.current_player = current_player;
  reversi_state.ai_level = ai_level;
}

static int undo_load_game(void) {
  if (memcmp(reversi_state.magic, "REV1", 4))
    return 0;
  memcpy(board, reversi_state.board, sizeof board);
  current_player = reversi_state.current_player;
  ai_level = reversi_state.ai_level;
  player_x=ai_x=-1;
  return 1;
}

#ifdef HPG1
void save_game(void) {
  SaveState s;
  memcpy(s.magic, "REV1", 4);
  memcpy(s.board, board, sizeof board);
  s.current_player = current_player;
  s.ai_level = ai_level;
  FILE *f = _afopen("c:\\apps\\reversi.dat", "wb+");
  if (f) { _fwrite(&s, sizeof s, 1, f); _fclose(f); }
}

int load_game(void) {
  SaveState s;
  FILE *f = _afopen("c:\\apps\\reversi.dat", "rb");
  if (!f) return 0;
  int ok = _fread(&s, sizeof s, 1, f) == 1 && !memcmp(s.magic, "REV1", 4);
  _fclose(f);
  if (!ok) return 0;
  memcpy(board, s.board, sizeof board);
  current_player = s.current_player;
  ai_level = s.ai_level;
  player_x=ai_x=-1;
  return 1;
}
#elif FXCG
static int save_game(void) {
  SaveState s;
  memcpy(s.magic, "REV1", 4);
  memcpy(s.board, board, sizeof board);
  s.current_player = current_player;
  s.ai_level = ai_level;
  int size=1024;
  char filename[256]="\\\\fls0\\reversi.dat";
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
  char filename[256]="\\\\fls0\\reversi.dat";
  unsigned short pFile[256];
  Bfile_StrToName_ncpy(pFile, (const unsigned char *)filename, strlen(filename)+1);
  int hFile = Bfile_OpenFile_OS(pFile, READWRITE); // Get handle
  if (hFile < 0)
    return 0;
  if (Bfile_ReadFile_OS(hFile,&s,sizeof(s),-1)!=sizeof(s)  || memcmp(s.magic, "REV1", 4) ){
    Bfile_CloseFile_OS(hFile);
    return 0;
  }
  Bfile_CloseFile_OS(hFile);
  memcpy(board, s.board, sizeof board);
  current_player = s.current_player;
  ai_level = s.ai_level;
  player_x=ai_x=-1;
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


/* ============================================================================
 * 3. COUCHE RENDER / GRAPHISME (UTILISANT BESTA_FILL_RECT)
 * ============================================================================ */

// Dessine un disque/pion à l'aide de rectangles fins (remplace draw_circle)
static void draw_pion(int cx, int cy, int radius, int color) {
  for (int dy_pos = -radius; dy_pos <= radius; dy_pos++) {
    // Formule du cercle : x = sqrt(r^2 - y^2)
    int dx_len = 0;
    int r2 = radius * radius;
    int y2 = dy_pos * dy_pos;
    if (r2 >= y2) {
      // Approximation rapide sans math.h
      while ((dx_len + 1) * (dx_len + 1) <= (r2 - y2)) {
	dx_len++;
      }
      besta_fill_rect(cx - dx_len, cy + dy_pos, dx_len * 2 + 1, 1,color);
    }
  }
}

static int test_and_apply_move(BoardColor state[8][8], int x, int y, BoardColor player, int execute );

static void draw_cell(int x, int y, BoardColor color) {
  int px = BOARD_OFFSET_X + x * CELL_SIZE;
  int py = BOARD_OFFSET_Y + y * CELL_SIZE;

  // Fond de la case
  besta_fill_rect(px + 1, py + 1, CELL_SIZE - 2, CELL_SIZE - 2, COLOR_BG);

  // Pion
  int center_x = px + CELL_SIZE / 2;
  int center_y = py + CELL_SIZE / 2;
  int radius = (CELL_SIZE / 2) - 3;

  if (color == BLACK) {
    draw_pion(center_x, center_y, radius, COLOR_BLACK888);
  } else if (color == WHITE) {
    draw_pion(center_x, center_y, radius, COLOR_WHITE888);
  } else if (color == EMPTY && current_player == BLACK) {
    // Indication visuelle si le joueur humain (BLACK) peut jouer ici
    if (test_and_apply_move(board, x, y, current_player, 0) > 0) {
      int hint_size = 4; // Petit carré de 4x4 pixels au centre
      besta_fill_rect(center_x - hint_size / 2, center_y - hint_size / 2, hint_size, hint_size, COLOR_HINT888);
    }
  }

  if (x == cursor_x && y == cursor_y) {
    // Dessine une bordure de 2px autour de la case
    besta_fill_rect(px + 1, py + 1, CELL_SIZE - 2, 2, COLOR_SELECT);                   // Haut
    besta_fill_rect(px + 1, py + CELL_SIZE - 3, CELL_SIZE - 2, 2, COLOR_SELECT);       // Bas
    besta_fill_rect(px + 1, py + 1, 2, CELL_SIZE - 2, COLOR_SELECT);                   // Gauche
    besta_fill_rect(px + CELL_SIZE - 3, py + 1, 2, CELL_SIZE - 2, COLOR_SELECT);       // Droite
  }  
}

static void move_cursor(int dx_dir, int dy_dir) {
    int old_x = cursor_x;
    int old_y = cursor_y;

    cursor_x = (cursor_x + dx_dir + 8) % 8;
    cursor_y = (cursor_y + dy_dir + 8) % 8;

    // Redessine uniquement l'ancienne et la nouvelle case
    draw_cell(old_x, old_y, board[old_x][old_y]);
    draw_cell(cursor_x, cursor_y, board[cursor_x][cursor_y]);
}

static void draw_board_grid(void) {
  // Effacer l'arrière-plan du plateau
  int board_pixel_size = BOARD_SIZE * CELL_SIZE;
  besta_fill_rect(BOARD_OFFSET_X, BOARD_OFFSET_Y, board_pixel_size, board_pixel_size, COLOR_GRID);

  // Dessiner chaque case
  for (int i = 0; i < BOARD_SIZE; i++) {
    rgbSetColor(0xFFFFFF);
    rgbSetBkColor(0);
#ifdef FXCG
    PrintfXY(0,BOARD_OFFSET_Y+i*CELL_SIZE,"%i",8-i);
#else
    PrintfXY(0,BOARD_OFFSET_Y+i*CELL_SIZE+5,"%i",8-i);
#endif
    for (int j = 0; j < BOARD_SIZE; j++) {
      draw_cell(i, j, board[i][j]);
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
  for (int i = 0; i < 8; i++) {
    for (int j = 0; j < 8; j++) {
      if (board[i][j] == BLACK) black_score++;
      if (board[i][j] == WHITE) white_score++;
    }
  }

  // Zone d'affichage latérale (320 - 240 = ~80px de marge)
  int panel_x = BOARD_OFFSET_X + (BOARD_SIZE * CELL_SIZE) + 8;
  besta_fill_rect(panel_x, BOARD_OFFSET_Y, LCD_WIDTH_PX-panel_x, 224, COLOR_PANEL);

  // Indicateur du joueur actif et scores (représentation visuelle par blocs)
  draw_pion(panel_x + 20, 30, 8, COLOR_BLACK888);
  // (Affiche une barre proportionnelle pour le score Noir)
  besta_fill_rect(panel_x + 35, 25, black_score, 10, COLOR_BLACK888);

  draw_pion(panel_x + 20, 60, 8, COLOR_WHITE888);
  // (Affiche une barre proportionnelle pour le score Blanc)
  besta_fill_rect(panel_x + 35, 55, white_score, 10, COLOR_WHITE888);

  // Indicateur de tour sous forme de surbrillance
  int turn_y = (current_player == BLACK) ? 30 : 60;
  besta_fill_rect(panel_x + 5, turn_y - 2, 4, 4, COLOR_WHITE888);

  besta_fill_rect(panel_x+5,80,LCD_WIDTH_PX-panel_x-5,LCD_HEIGHT_PX-80,COLOR_PANEL);
  // Derniers mouvements
  rgbSetColor(0xffffff);
#ifdef HPG1
  rgbSetBkColor(COLOR_PANEL);
#endif
#ifdef FXCG
  g_bgcolor=COLOR_PANEL;
#endif  
  if (player_x>=0 && player_y>=0 && player_x<=7 && player_y<=7) PrintfXY(panel_x+15,82,"%c%c",'a'+player_x,'1'+7-player_y);
  rgbSetColor(0xff);
  if (ai_x>=0 && ai_y>=0 && ai_x<=7 && ai_y<=7) PrintfXY(panel_x+55,82,"%c%c",'a'+ai_x,'1'+7-ai_y);
  rgbSetColor(0xffffff);
  if (end){
    if (black_score>=white_score)
      Printf("\fWhite=%i Blue=%i, congrats!       ",black_score,white_score);
    else
      Printf("\fWhite=%i Blue=%i, game over!    ",black_score,white_score);
  }
  else
    Printf("\fWhite=%i Blue=%i, touch a cell    ",black_score,white_score);
  PrintfXY(panel_x,100,"AI level %i",ai_level);
  PrintfXY(panel_x,116,"Key 1 to 7");
  PrintfXY(panel_x,132,"change level");
  PrintfXY(panel_x,148,"SIN: save");
  PrintfXY(panel_x,164,"COS: load");
  PrintfXY(panel_x,180,"Del: undo");
  PrintfXY(panel_x,196, "TAN: hint");
}

/* ============================================================================
 * 4. LOGIQUE DU MOTEUR DE JEU & MINIMAX
 * ============================================================================ */

static int test_and_apply_move(BoardColor state[8][8], int x, int y, BoardColor player, int execute) {
  if (x < 0 || x >= 8 || y < 0 || y >= 8 || state[x][y] != EMPTY) return 0;

  BoardColor opponent = (player == BLACK) ? WHITE : BLACK;
  int total_flipped = 0;

  for (int d = 0; d < 8; d++) {
    int cx = x + dx[d];
    int cy = y + dy[d];
    int count = 0;

    while (cx >= 0 && cx < 8 && cy >= 0 && cy < 8 && state[cx][cy] == opponent) {
      cx += dx[d];
      cy += dy[d];
      count++;
    }

    if (count > 0 && cx >= 0 && cx < 8 && cy >= 0 && cy < 8 && state[cx][cy] == player) {
      total_flipped += count;
      if (execute) {
	int rx = x + dx[d];
	int ry = y + dy[d];
	while (rx != cx || ry != cy) {
	  state[rx][ry] = player;
	  rx += dx[d];
	  ry += dy[d];
	}
      }
    }
  }

  if (total_flipped > 0 && execute) {
    state[x][y] = player;
  }

  return total_flipped;
}

static int has_any_valid_move(BoardColor player) {
  for (int i = 0; i < 8; i++) {
    for (int j = 0; j < 8; j++) {
      if (test_and_apply_move(board, i, j, player, 0) > 0) return 1;
    }
  }
  return 0;
}

static int evaluate_board(BoardColor state[8][8], BoardColor ai_player) {
  int score = 0;
  BoardColor opponent = (ai_player == BLACK) ? WHITE : BLACK;

  for (int i = 0; i < 8; i++) {
    for (int j = 0; j < 8; j++) {
      if (state[i][j] == ai_player) score += position_weights[i][j];
      else if (state[i][j] == opponent) score -= position_weights[i][j];
    }
  }
  return score;
}

static int minimax(BoardColor state[8][8], int depth, int alpha, int beta, int is_maximizing, BoardColor ai_player) {
  if (depth == 0) return evaluate_board(state, ai_player);

  BoardColor current_turn = is_maximizing ? ai_player : ((ai_player == BLACK) ? WHITE : BLACK);
  int has_valid_move = 0;

  if (is_maximizing) {
    int max_eval = -INF;
    for (int i = 0; i < 8; i++) {
      for (int j = 0; j < 8; j++) {
	if (test_and_apply_move(state, i, j, current_turn, 0) > 0) {
	  has_valid_move = 1;
	  BoardColor next_state[8][8];
	  for (int r = 0; r < 8; r++)
	    for (int c = 0; c < 8; c++)
	      next_state[r][c] = state[r][c];

	  test_and_apply_move(next_state, i, j, current_turn, 1);
	  int eval = minimax(next_state, depth - 1, alpha, beta, 0, ai_player);
	  if (eval > max_eval) max_eval = eval;
	  if (eval > alpha) alpha = eval;
	  if (beta <= alpha) break;
	}
      }
    }
    return has_valid_move ? max_eval : minimax(state, depth - 1, alpha, beta, 0, ai_player);
  } else {
    int min_eval = INF;
    for (int i = 0; i < 8; i++) {
      for (int j = 0; j < 8; j++) {
	if (test_and_apply_move(state, i, j, current_turn, 0) > 0) {
	  has_valid_move = 1;
	  BoardColor next_state[8][8];
	  for (int r = 0; r < 8; r++)
	    for (int c = 0; c < 8; c++)
	      next_state[r][c] = state[r][c];

	  test_and_apply_move(next_state, i, j, current_turn, 1);
	  int eval = minimax(next_state, depth - 1, alpha, beta, 1, ai_player);
	  if (eval < min_eval) min_eval = eval;
	  if (eval < beta) beta = eval;
	  if (beta <= alpha) break;
	}
      }
    }
    return has_valid_move ? min_eval : minimax(state, depth - 1, alpha, beta, 1, ai_player);
  }
}

void reversi_init(void) {
  for (int i = 0; i < 8; i++)
    for (int j = 0; j < 8; j++)
      board[i][j] = EMPTY;

  board[3][3] = WHITE; board[4][4] = WHITE;
  board[3][4] = BLACK; board[4][3] = BLACK;
  current_player = BLACK;

  draw_board_grid();
  draw_ui_scores(0);
}

int reversi_play_move(int x, int y) {
    if (current_player == WHITE) {
        ai_x = x;
        ai_y = y;
    } else {
        player_x = x;
        player_y = y;
    }
    if (x < 0 || x >= 8 || y < 0 || y >= 8 || board[x][y] != EMPTY) return 0;

    if (test_and_apply_move(board, x, y, current_player, 1) > 0) {
        current_player = (current_player == BLACK) ? WHITE : BLACK;
        
        // Redessiner tout le plateau pour mettre à jour les pignons retournés 
        // ainsi que les nouveaux indicateurs de coups jouables
        redraw_board();
        draw_ui_scores(0);
        return 1;
    }
    return 0;
}


int reversi_ai_play(int depth) {
  int best_score = -INF;
  int best_x = -1, best_y = -1;

  for (int i = 0; i < 8; i++) {
    for (int j = 0; j < 8; j++) {
      if (test_and_apply_move(board, i, j, current_player, 0) > 0) {
	BoardColor next_state[8][8];
	for (int r = 0; r < 8; r++)
	  for (int c = 0; c < 8; c++)
	    next_state[r][c] = board[r][c];

	test_and_apply_move(next_state, i, j, current_player, 1);
	int score = minimax(next_state, depth - 1, -INF, INF, 0, current_player);
	if (score > best_score) {
	  best_score = score;
	  best_x = i;
	  best_y = j;
	}
      }
    }
  }

  if (best_x != -1 && best_y != -1) {
    return reversi_play_move(best_x, best_y);
  }
  return 0;
}

GameState reversi_check_turn_or_game_over(void) {
  if (has_any_valid_move(current_player)) {
    return GAME_CONTINUES;
  }

  BoardColor opponent = (current_player == BLACK) ? WHITE : BLACK;
  if (has_any_valid_move(opponent)) {
    BoardColor passed_player = current_player;
    current_player = opponent;
    draw_ui_scores(0);
    return (passed_player == BLACK) ? GAME_PASS_BLACK : GAME_PASS_WHITE;
  }

  return GAME_OVER;
}

void redraw_board(){
  for (int i = 0; i < 8; i++) {
    for (int j = 0; j < 8; j++) {
      draw_cell(i, j, board[i][j]);
    }
  }
}

/* ============================================================================
 * 5. POINT D'ENTRÉE ET BOUCLE D'ÉVÉNEMENT TACTILE
 * ============================================================================ */
int reversi() ;

static void get_hint(int level) {
  if (!has_any_valid_move(current_player)) return;

  int best_score = -INF;
  int hint_x = -1, hint_y = -1;

  // L'IA évalue le meilleur coup pour le joueur actuel
  for (int i = 0; i < 8; i++) {
    for (int j = 0; j < 8; j++) {
      if (test_and_apply_move(board, i, j, current_player, 0) > 0) {
	BoardColor next_state[8][8];
	for (int r = 0; r < 8; r++)
	  for (int c = 0; c < 8; c++)
	    next_state[r][c] = board[r][c];

	test_and_apply_move(next_state, i, j, current_player, 1);
	int score = minimax(next_state, level - 1, -INF, INF, 0, current_player);
	if (score > best_score) {
	  best_score = score;
	  hint_x = i;
	  hint_y = j;
	}
      }
    }
  }

  if (hint_x != -1 && hint_y != -1) {
    // Option 1 : Mettre en surbrillance visuelle la case recommandée (en jaune/rouge)
    int px = BOARD_OFFSET_X + hint_x * CELL_SIZE;
    int py = BOARD_OFFSET_Y + hint_y * CELL_SIZE;
    besta_fill_rect(px + 1, py + 1, CELL_SIZE - 2, CELL_SIZE - 2, COLOR_SELECT);

    // Option 2 : Afficher les coordonnées dans le panneau latéral
    rgbSetColor(0xFFFFFF);
    rgbSetBkColor(COLOR_PANEL);
    PrintfXY(BOARD_OFFSET_X + (BOARD_SIZE * CELL_SIZE) + 43, 85, "Hint:%c%c", 'a' + hint_x, '1' + 7 - hint_y);
  }
}

int reversi() {
  sdk_init();
  reversi_init();
#ifdef HPG1
  Printf("\fTouch a cell or Esc to quit       ");
#endif
#ifdef FXCG
  Printf("\fSelect a cell then EXE     ");
#endif    
  while (1) {
#ifdef FXCG
    EnableStatusArea(3);
#endif
    int key = getkey(1);
    if (key==KEY_CTRL_EXIT)
      break;
    if (key == KEY_CTRL_UP) {
      move_cursor(0, -1);
      continue;
    }
    if (key == KEY_CTRL_DOWN) {
      move_cursor(0, 1);
      continue;
    }
    if (key == KEY_CTRL_LEFT) {
      move_cursor(-1, 0);
      continue;
    }
    if (key == KEY_CTRL_RIGHT) {
      move_cursor(1, 0);
      continue;
    }
    if (key==KEY_CTRL_DEL){
      undo_load_game();
      redraw_board();
      draw_ui_scores(0);
      rgbSetColor(0xffffff); rgbSetBkColor(0);
      Printf("\fUndo last move!                    ");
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
      draw_ui_scores(0);
      rgbSetColor(0xffffff); rgbSetBkColor(0);
      Printf("\fGame loaded!                        ");
      continue;
    }
    if (key == KEY_CHAR_TAN) {
      if (current_player == BLACK) {
        rgbSetColor(0xffffff); rgbSetBkColor(0);
        Printf("\fAI calculating hint...           ");
        get_hint(ai_level);
      }
      continue;
    }
    if (key>='1' && key<='7'){
      ai_level = key-'0';
      rgbSetColor(0xffffff); rgbSetBkColor(0);
      Printf("\fSetting AI level to %i              ",ai_level);
      draw_ui_scores(0);
      continue;
    }
    if (key==KEY_CTRL_EXE && current_player==BLACK) {
      undo_save_game();
      if (reversi_play_move(cursor_x, cursor_y)) {	
	GameState status = reversi_check_turn_or_game_over();
	if (status == GAME_OVER) break;
	while (current_player == WHITE) {
	  OSSleep(1000);
	  reversi_ai_play(ai_level);	  
	  status = reversi_check_turn_or_game_over();
	  if (status == GAME_OVER) break;
	}
	if (status == GAME_OVER) break;
      }
      continue;
    }
#ifdef HPG1
    // Événement d'appui sur l'écran tactile
    if (key == KEY_MOUSE_PUSH) {
      int touch_x = prime_mousex;
      int touch_y = prime_mousey;
      // Conversion des coordonnées écran en indices de plateau (0 à 7)
      int board_x = cursor_x = (touch_x - BOARD_OFFSET_X) / CELL_SIZE;
      int board_y = cursor_y = (touch_y - BOARD_OFFSET_Y) / CELL_SIZE;
      // Tour du joueur humain (NOIR)
      if (current_player == BLACK) {
	undo_save_game();
	if (reversi_play_move(board_x, board_y)) {
	  GameState status = reversi_check_turn_or_game_over();
	  if (status == GAME_OVER) break;
	  // Tour de l'IA (BLANC)
	  while (current_player == WHITE) {
	    OSSleep(1000);
	    reversi_ai_play(ai_level);
	    status = reversi_check_turn_or_game_over();
	    if (status == GAME_OVER) break;
	  }
	  if (status == GAME_OVER) break;
	}
      }
    }
#endif
  }
  draw_ui_scores(1);
  while (1){
    int k=getkey(1);
    if (k!=KEY_MOUSE_MOVE && k!=KEY_MOUSE_PUSH)
      break;
  }
  sdk_end();
  return 0;
}

#ifndef FXCG
int main(){
  return reversi();
}
#endif
