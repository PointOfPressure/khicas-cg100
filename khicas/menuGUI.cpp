#include <fxcg/display.h>
#include <fxcg/file.h>
#include <fxcg/keyboard.h>
#include <fxcg/system.h>
#include <fxcg/misc.h>
#include <fxcg/app.h>
#include <fxcg/serial.h>
#include <fxcg/rtc.h>
#include <fxcg/heap.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <ctype.h>

#include "menuGUI.hpp"
#include "graphicsProvider.hpp"
extern "C" int ck_getkey(int * keyptr);

typedef scrollbar TScrollbar;

// a TEXT_COLOR_* as a color of the screen (rgb 565)
static int menu_text_color(int c){
  switch (c){
  case TEXT_COLOR_BLUE: return COLOR_BLUE;
  case TEXT_COLOR_GREEN: return COLOR_GREEN;
  case TEXT_COLOR_CYAN: return COLOR_CYAN;
  case TEXT_COLOR_RED: return COLOR_RED;
  case TEXT_COLOR_PURPLE: return COLOR_PURPLE;
  case TEXT_COLOR_YELLOW: return COLOR_YELLOW;
  case TEXT_COLOR_WHITE: return COLOR_WHITE;
  }
  return COLOR_BLACK;
}

int doMenu(Menu* menu, MenuItemIcon* icontable) { // returns code telling what user did. selection is on menu->selection. menu->selection starts at 1!
  int itemsStartY=menu->startY; // char Y where to start drawing the menu items. Having a title increases this by one
  int itemsHeight=menu->height;
  int showtitle = menu->title != NULL;
  // the medium font (PrintMini, rows of 18 px in place of 24): longer items and more of them in
  // the same area (24*height px from row startY); not for the file browser (its icons)
  const bool med=menu->type!=MENUTYPE_MULTISELECT;
  const int mtop=24*menu->startY,mrh=18; // (medium: the menu's top on the screen, a row's height)
  if (med){
    int px=24*menu->height;
    if (px>LCD_HEIGHT_PX-mtop) px=LCD_HEIGHT_PX-mtop;
    itemsHeight=px/mrh;
  }
  if (showtitle) {
    itemsStartY++;
    itemsHeight--;
  }
  char keyword[5];
  keyword[0]=0;
  if(menu->selection > menu->scroll+(menu->numitems>itemsHeight ? itemsHeight : menu->numitems))
    menu->scroll = menu->selection -(menu->numitems>itemsHeight ? itemsHeight : menu->numitems);
  if(menu->selection-1 < menu->scroll)
    menu->scroll = menu->selection -1;
  
  while(1) {
    if (menu->selection <=1)
      menu->selection=1;
    if (menu->selection > menu->scroll+(menu->numitems>itemsHeight ? itemsHeight : menu->numitems))
      menu->scroll = menu->selection -(menu->numitems>itemsHeight ? itemsHeight : menu->numitems);
    if (menu->selection-1 < menu->scroll)
      menu->scroll = menu->selection -1;
    if(menu->statusText != NULL) DefineStatusMessage(menu->statusText, 1, 0, 0);
    if (med){
      int x0=18*(menu->startX-1),w=18*menu->width;
      const bool narrow=menu->startX==1 && menu->width==21; // a full width menu: in the middle of
      if (narrow){ // the screen, 284 px wide (the medium font), framed, what is below seen beside it
        x0=50;
        w=284;
      }
      const int xr=x0+w-((menu->scrollbar && menu->numitems>itemsHeight)?8:2); // (xr: the text's right end, the scrollbar beside)
      const int itop=mtop+(showtitle?mrh:0); // the first item's row
      const int wtot=w+((menu->scrollbar && menu->scrollout)?6:0);
      int htot=(itemsHeight+(showtitle?1:0))*mrh;
      // a menu with its F keys' bar below (the catalog's commands): down to the bar, the menu
      // below it not seen in between
      if (menu->type==MENUTYPE_FKEYS && mtop+htot<LCD_HEIGHT_PX-23)
        htot=LCD_HEIGHT_PX-23-mtop;
      if(0 == menu->pBaRtR) drawRectangle(x0,mtop,wtot,htot,COLOR_WHITE);
      if (narrow && 0==menu->pBaRtR){ // the frame: left, right, bottom (the top: the status area)
        drawRectangle(x0-2,mtop,2,htot,COLOR_BLACK);
        drawRectangle(x0+wtot,mtop,2,htot,COLOR_BLACK);
        if (menu->type!=MENUTYPE_FKEYS && mtop+htot+2<=LCD_HEIGHT_PX) // (F keys: the bar below)
          drawRectangle(x0-2,mtop+htot,wtot+4,2,COLOR_BLACK);
      }
      if (menu->numitems>0) {
        for (int curitem=menu->scroll; curitem < menu->numitems && curitem<menu->scroll+itemsHeight; curitem++) {
          char menuitem[80] = "";
          if (menu->numitems>=100) strcpy(menuitem, "  ");
          else if (menu->type!=MENUTYPE_NO_NUMBER){
            const int cur=curitem+1;
            if (menu->numitems<10){
              menuitem[0]='0'+cur;
              menuitem[1]=' ';
              menuitem[2]=0;
            }
            else {
              menuitem[0]=cur>=10?('0'+(cur/10)):' ';
              menuitem[1]='0'+(cur%10);
              menuitem[2]=' ';
              menuitem[3]=0;
            }
          }
          strncat(menuitem, menu->items[curitem].text, 76);
          const int y=itop+(curitem-menu->scroll)*mrh;
          const bool sel=menu->selection == curitem+1;
          const int c=menu_text_color(menu->items[curitem].color);
          if (sel) drawRectangle(x0,y,xr-x0,mrh,c);
          if (menu->items[curitem].type == MENUITEM_SEPARATOR){
            drawRectangle(x0+4,y+mrh/2,xr-x0-8,1,COLOR_GRAY);
            continue;
          }
          int tx=x0+2,ty=y-24; // (PrintMini: y below the status area)
          int lim=xr-(menu->items[curitem].type == MENUITEM_CHECKBOX?28:0);
          PrintMini(&tx,&ty,(unsigned char *)menuitem,0,lim,0,0,sel?COLOR_WHITE:c,sel?c:COLOR_WHITE,1,0);
          if (menu->items[curitem].type == MENUITEM_CHECKBOX){
            tx=lim+2; ty=y-24;
            PrintMini(&tx,&ty,(unsigned char *)(menu->items[curitem].value == MENUITEM_VALUE_CHECKED?"[x]":"[ ]"),0,0xFFFFFFFF,0,0,sel?COLOR_WHITE:c,sel?c:COLOR_WHITE,1,0);
          }
        }
        if (menu->scrollbar) {
          TScrollbar sb;
          sb.I1 = 0;
          sb.I5 = 0;
          sb.indicatormaximum = menu->numitems;
          sb.indicatorheight = itemsHeight;
          sb.indicatorpos = menu->scroll;
          sb.barheight = itemsHeight*mrh;
          sb.bartop = itop-24;
          sb.barleft = x0+w - (menu->scrollout ? 0 : 5);
          sb.barwidth = 6;
          Scrollbar(&sb);
        }
      } else {
        printCentered(menu->nodatamsg, itop+(itemsHeight*mrh)/2-12, COLOR_BLACK, COLOR_WHITE);
      }
      if (showtitle){
        int tx=x0+2,ty=mtop-24;
        PrintMini(&tx,&ty,(unsigned char *)menu->title,0,x0+w-60,0,0,menu_text_color(menu->titleColor),COLOR_WHITE,1,0);
        if(menu->subtitle != NULL) {
          tx+=10;
          ty=mtop-24;
          PrintMini(&tx,&ty,(unsigned char *)menu->subtitle,0,x0+w-60,0,0,COLOR_BLACK,COLOR_WHITE,1,0);
        }
        if (keyword[0]){ // the letters typed (the search)
          tx=x0+w-56; ty=mtop-24;
          PrintMini(&tx,&ty,(unsigned char *)keyword,0,0xFFFFFFFF,0,0,COLOR_BLACK,COLOR_WHITE,1,0);
        }
      }
    }
    else {
      // Clear the area of the screen we are going to draw on
      if(0 == menu->pBaRtR) drawRectangle(18*(menu->startX-1), 24*(menu->miniMiniTitle ? itemsStartY:menu->startY), 18*menu->width+((menu->scrollbar && menu->scrollout)?6:0), 24*menu->height-(menu->miniMiniTitle ? 24:0), COLOR_WHITE);
      if (menu->numitems>0) {
        for (int curitem=0; curitem < menu->numitems; curitem++) {
          // print the menu item only when appropriate
          if (menu->scroll < curitem+1 && menu->scroll > curitem-itemsHeight) {
            char menuitem[70] = "";
            if (menu->numitems>=100 || menu->type == MENUTYPE_MULTISELECT) strcpy(menuitem, "  "); //allow for the folder and selection icons on MULTISELECT menus (e.g. file browser)
	  else if (menu->type==MENUTYPE_NO_NUMBER)
	    strcpy(menuitem,"");
	  else {
	    int cur=curitem+1;
	    if (menu->numitems<10){
	      menuitem[0]='0'+cur;
	      menuitem[1]=' ';
	      menuitem[2]=0;
	    }
	    else {
	      menuitem[0]=cur>=10?('0'+(cur/10)):' ';
	      menuitem[1]='0'+(cur%10);
	      menuitem[2]=' ';
	      menuitem[3]=0;
	    }
	  }
            strncat(menuitem, menu->items[curitem].text, 68);
            if(menu->items[curitem].type != MENUITEM_SEPARATOR) {
              //make sure we have a string big enough to have background when item is selected:          
              // MB_ElementCount is used instead of strlen because multibyte chars count as two with strlen, while graphically they are just one char, making fillerRequired become wrong
              int fillerRequired = menu->width - MB_ElementCount(menu->items[curitem].text) - (menu->type == MENUTYPE_MULTISELECT ? 2 : 3);
              for(int i = 0; i < fillerRequired; i++) strcat(menuitem, " ");
              mPrintXY(menu->startX,curitem+itemsStartY-menu->scroll,(char*)menuitem, (menu->selection == curitem+1 ? TEXT_MODE_INVERT : TEXT_MODE_TRANSPARENT_BACKGROUND), menu->items[curitem].color);
            } else {
              /*int textX = (menu->startX-1) * 18;
              int textY = curitem*24+itemsStartY*24-menu->scroll*24-24+6;
              clearLine(menu->startX, curitem+itemsStartY-menu->scroll, (menu->selection == curitem+1 ? textColorToFullColor(menu->items[curitem].color) : COLOR_WHITE));
              drawLine(textX, textY+24-4, LCD_WIDTH_PX-2, textY+24-4, COLOR_GRAY);
              PrintMini(&textX, &textY, (unsigned char*)menuitem, 0, 0xFFFFFFFF, 0, 0, (menu->selection == curitem+1 ? COLOR_WHITE : textColorToFullColor(menu->items[curitem].color)), (menu->selection == curitem+1 ? textColorToFullColor(menu->items[curitem].color) : COLOR_WHITE), 1, 0);*/
            }
            // deal with menu items of type MENUITEM_CHECKBOX
            if(menu->items[curitem].type == MENUITEM_CHECKBOX) {
              mPrintXY(menu->startX+menu->width-1,curitem+itemsStartY-menu->scroll,
                (menu->items[curitem].value == MENUITEM_VALUE_CHECKED ? (char*)"\xe6\xa9" : (char*)"\xe6\xa5"),
                (menu->selection == curitem+1 ? TEXT_MODE_INVERT : (menu->pBaRtR == 1? TEXT_MODE_TRANSPARENT_BACKGROUND : TEXT_MODE_NORMAL)), menu->items[curitem].color);
            }
#ifdef FILEICON
            // deal with multiselect menus
            if(menu->type == MENUTYPE_MULTISELECT) {
              if((curitem+itemsStartY-menu->scroll)>=itemsStartY &&
                (curitem+itemsStartY-menu->scroll)<=(itemsStartY+itemsHeight) &&
                icontable != NULL
              ) {
                if (menu->items[curitem].isfolder == 1) {
                  // assumes first icon in icontable is the folder icon
                  CopySpriteMasked(icontable[0].data, (menu->startX)*18, (curitem+itemsStartY-menu->scroll)*24, 0x12, 0x18, 0xf81f  );
                } else {
                  if(menu->items[curitem].icon >= 0) CopySpriteMasked(icontable[menu->items[curitem].icon].data, (menu->startX)*18, (curitem+itemsStartY-menu->scroll)*24, 0x12, 0x18, 0xf81f  );
                }
              }
              if (menu->items[curitem].isselected) {
                if (menu->selection == curitem+1) {
                  mPrintXY(menu->startX,curitem+itemsStartY-menu->scroll,(char*)"\xe6\x9b", TEXT_MODE_TRANSPARENT_BACKGROUND, (menu->items[curitem].color ==  TEXT_COLOR_GREEN ? TEXT_COLOR_BLUE : TEXT_COLOR_GREEN));
                } else {
                  mPrintXY(menu->startX,curitem+itemsStartY-menu->scroll,(char*)"\xe6\x9b", TEXT_MODE_NORMAL, TEXT_COLOR_PURPLE);
                }
              }
            }
#endif
          }
        }
        if (menu->scrollbar) {
          TScrollbar sb;
          sb.I1 = 0;
          sb.I5 = 0;
          sb.indicatormaximum = menu->numitems;
          sb.indicatorheight = itemsHeight;
          sb.indicatorpos = menu->scroll;
          sb.barheight = itemsHeight*24;
          sb.bartop = (itemsStartY-1)*24;
          sb.barleft = menu->startX*18+menu->width*18 - 18 - (menu->scrollout ? 0 : 5);
          sb.barwidth = 6;
          Scrollbar(&sb);
        }
        //if(menu->type==MENUTYPE_MULTISELECT && menu->fkeypage == 0) drawFkeyLabels(0x0037); // SELECT (white)
      } else {
        printCentered(menu->nodatamsg, (itemsStartY*24)+(itemsHeight*24)/2-12, COLOR_BLACK, COLOR_WHITE);
      }
      if(showtitle) {
        if(menu->miniMiniTitle) {
          int textX = 0, textY=(menu->startY-1)*24;
          PrintMiniMini( &textX, &textY, menu->title, 16, menu->titleColor, 0 );
        } else mPrintXY(menu->startX, menu->startY, menu->title, TEXT_MODE_TRANSPARENT_BACKGROUND, menu->titleColor);
        if(menu->subtitle != NULL) {
          int textX=(MB_ElementCount(menu->title)+menu->startX-1)*18+10, textY=6;
          PrintMini(&textX, &textY, menu->subtitle, 0, 0xFFFFFFFF, 0, 0, COLOR_BLACK, COLOR_WHITE, 1, 0);
        }
        mPrintXY(18, 1, "____", 0, TEXT_COLOR_BLACK);
        mPrintXY(18, 1, keyword, 0, TEXT_COLOR_BLACK);
      }
      /*if(menu->darken) {
        DrawFrame(COLOR_BLACK);
        VRAMInvertArea(menu->startX*18-18, menu->startY*24, menu->width*18-(menu->scrollout || !menu->scrollbar ? 0 : 5), menu->height*24);
      }*/
    }
    if(menu->type == MENUTYPE_NO_KEY_HANDLING) return MENU_RETURN_INSTANT; // we don't want to handle keys
    int key;
    ck_getkey(&key);
    if (isalpha(key)){
      key=tolower(key);
      int pos=strlen(keyword);
      if (pos>=4)
	pos=0;
      keyword[pos]=key;
      keyword[pos+1]=0;
      int cur=0;
      for (;cur<menu->numitems;++cur){
#if 1
	if (strcmp(menu->items[cur].text,keyword)>=0)
	  break;
#else
	char c=menu->items[cur].text[0];
	if (key<=c)
	  break;
#endif
      }
      if (cur<menu->numitems){
	menu->selection=cur+1;
	if(menu->selection > menu->scroll+(menu->numitems>itemsHeight ? itemsHeight : menu->numitems))
	  menu->scroll = menu->selection -(menu->numitems>itemsHeight ? itemsHeight : menu->numitems);
	if(menu->selection-1 < menu->scroll)
	  menu->scroll = menu->selection -1;
      }
      continue;
    }
    switch(key) {
    case KEY_CTRL_PAGEDOWN:
      menu->selection+=6;
      if (menu->selection >= menu->numitems)
	menu->selection=menu->numitems;
      if(menu->selection > menu->scroll+(menu->numitems>itemsHeight ? itemsHeight : menu->numitems))
	menu->scroll = menu->selection -(menu->numitems>itemsHeight ? itemsHeight : menu->numitems);
      break;
    case KEY_CTRL_DOWN:
      if(menu->selection == menu->numitems)
	{
          if(menu->returnOnInfiniteScrolling) {
            return MENU_RETURN_SCROLLING;
          } else {
            menu->selection = 1;
            menu->scroll = 0;
          }
        }
      else
        {
	  menu->selection++;
          if(menu->selection > menu->scroll+(menu->numitems>itemsHeight ? itemsHeight : menu->numitems))
            menu->scroll = menu->selection -(menu->numitems>itemsHeight ? itemsHeight : menu->numitems);
        }
      if(menu->pBaRtR==1) return MENU_RETURN_INSTANT;
      break;
    case KEY_CTRL_PAGEUP:
      menu->selection-=6;
      if (menu->selection <=1)
	menu->selection=1;
      if(menu->selection-1 < menu->scroll)
	menu->scroll = menu->selection -1;
      break;
    case KEY_CTRL_UP:
      if(menu->selection == 1)
	{
	  if(menu->returnOnInfiniteScrolling) {
	    return MENU_RETURN_SCROLLING;
	  } else {
	    menu->selection = menu->numitems;
	    menu->scroll = menu->selection-(menu->numitems>itemsHeight ? itemsHeight : menu->numitems);
	  }
	}
      else
	{
	  menu->selection--;
	  if(menu->selection-1 < menu->scroll)
	    menu->scroll = menu->selection -1;
	}
      if(menu->pBaRtR==1) return MENU_RETURN_INSTANT;
      break;
    case KEY_CTRL_F1:
      if(menu->type==MENUTYPE_MULTISELECT && menu->fkeypage == 0 && menu->numitems > 0) {
          /*if(menu->items[menu->selection-1].isselected) {
            menu->items[menu->selection-1].isselected=0;
            menu->numselitems = menu->numselitems-1;
	    } else {
            menu->items[menu->selection-1].isselected=1;
            menu->numselitems = menu->numselitems+1;
	    }
	    return key; //return on F1 too so that parent subroutines have a chance to e.g. redraw fkeys*/
      } else if (menu->type == MENUTYPE_FKEYS || menu->type==MENUTYPE_NO_NUMBER) {
	return key;
      }
      break;
    case KEY_CTRL_F2:
    case KEY_CTRL_F3:
    case KEY_CTRL_F4:
    case KEY_CTRL_F5:
    case KEY_CTRL_F6: 
      if (menu->type == MENUTYPE_FKEYS || menu->type==MENUTYPE_MULTISELECT || menu->type==MENUTYPE_NO_NUMBER) return key; // MULTISELECT also returns on Fkeys
      break;
    case KEY_CTRL_PASTE:
      if (menu->type==MENUTYPE_MULTISELECT) return key; // MULTISELECT also returns on paste
    case KEY_CTRL_OPTN:
      if (menu->type==MENUTYPE_FKEYS || menu->type==MENUTYPE_MULTISELECT) return key;
      break;
    case KEY_CTRL_FORMAT:
      if (menu->type==MENUTYPE_FKEYS) return key; // return on the Format key so that event lists can prompt to change event category
      break;
    case KEY_CTRL_RIGHT:
      if(menu->type != MENUTYPE_MULTISELECT) break;
      // else fallthrough
    case KEY_CTRL_EXE:
      if(menu->numitems>0) return MENU_RETURN_SELECTION;
      break;
    case KEY_CTRL_LEFT:
      if(menu->type != MENUTYPE_MULTISELECT) break;
      // else fallthrough
    case KEY_CTRL_DEL: case KEY_CTRL_UNDO:
      if (strlen(keyword))
	keyword[strlen(keyword)-1]=0;
      else {
	if (strncmp(menu->title,"Variables",9)==0)
	  return key;
      }
      break;
    case KEY_CTRL_AC:
      if (strlen(keyword)){
	keyword[0]=0;
	SetSetupSetting( (unsigned int)0x14, 0x88);	
	DisplayStatusArea();
	break;
      }
    case KEY_CHAR_ANS:
      return KEY_CHAR_ANS;
    case KEY_CTRL_EXIT: 
      return MENU_RETURN_EXIT;
      break;
    case KEY_CHAR_1:
    case KEY_CHAR_2:
    case KEY_CHAR_3:
    case KEY_CHAR_4:
    case KEY_CHAR_5:
    case KEY_CHAR_6:
    case KEY_CHAR_7:
    case KEY_CHAR_8:
    case KEY_CHAR_9:
      if (menu->type==MENUTYPE_NO_NUMBER)
	return key;
      if(menu->numitems>=(key-0x30)) {
	menu->selection = (key-0x30);
	if (menu->type != MENUTYPE_FKEYS) return MENU_RETURN_SELECTION;
      }
      break;
    case KEY_CHAR_0:
      if (menu->type==MENUTYPE_NO_NUMBER)
	return key;
      if(menu->numitems>=10) {
	menu->selection = 10;
	if (menu->type != MENUTYPE_FKEYS)  return MENU_RETURN_SELECTION;
      }
      break;
    case KEY_CTRL_XTT:
      if(menu->numitems>=11) {
	menu->selection = 11;
	if (menu->type != MENUTYPE_FKEYS)  return MENU_RETURN_SELECTION;
      }
      break;
    case KEY_CHAR_LOG:
      if(menu->numitems>=12) {
	menu->selection = 12;
	if (menu->type != MENUTYPE_FKEYS)  return MENU_RETURN_SELECTION;
      }
      break;
    case KEY_CHAR_LN:
      if(menu->numitems>=13) {
	menu->selection = 13;
	if (menu->type != MENUTYPE_FKEYS)  return MENU_RETURN_SELECTION;
      }
      break;
    case KEY_CHAR_SIN:
    case KEY_CHAR_COS:
    case KEY_CHAR_TAN:
      if(menu->numitems>=(key-115)) {
	menu->selection = (key-115);
	if (menu->type != MENUTYPE_FKEYS)  return MENU_RETURN_SELECTION;
      }
      break;
    case KEY_CHAR_FRAC:
      if(menu->numitems>=17) {
	menu->selection = 17;
	if (menu->type != MENUTYPE_FKEYS)  return MENU_RETURN_SELECTION;
      }
      break;
    case KEY_CTRL_SD:
      if(menu->numitems>=18) {
	menu->selection = 18;
	if (menu->type != MENUTYPE_FKEYS)  return MENU_RETURN_SELECTION;
      }
      break;
    case KEY_CHAR_LPAR:
    case KEY_CHAR_RPAR:
      if(menu->numitems>=(key-21)) {
	menu->selection = (key-21);
	if (menu->type != MENUTYPE_FKEYS)  return MENU_RETURN_SELECTION;
      }
      break;
    case KEY_CHAR_COMMA:
      if(menu->numitems>=21) {
	menu->selection = 21;
	if (menu->type != MENUTYPE_FKEYS)  return MENU_RETURN_SELECTION;
      }
      break;
    case KEY_CHAR_STORE:
      if(menu->numitems>=22) {
	menu->selection = 22;
	if (menu->type != MENUTYPE_FKEYS)  return MENU_RETURN_SELECTION;
      }
      break;
    case KEY_CHAR_MULT:
      if(menu->numitems>=23) {
	menu->selection = 23;
	if (menu->type != MENUTYPE_FKEYS)  return MENU_RETURN_SELECTION;
      }
      break;
    case KEY_CHAR_DIV:
      if(menu->numitems>=24) {
	menu->selection = 24;
	if (menu->type != MENUTYPE_FKEYS)  return MENU_RETURN_SELECTION;
      }
      break;
    }
  }
  return MENU_RETURN_EXIT;
}
