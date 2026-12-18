// Interface: *GUI*, main.cpp, console.*, *Provider*
//#define DEBUG
#define WITH_SIGNATURE
// file are signed using sign
// look in rsa.h for sha256 fingerprint only (public key and private key==1 in rsa) or sha256+rsa (define SHARSA)
#include <stdio.h>
#include <fxcg/keyboard.h>
#include <fxcg/display.h>
#include <fxcg/file.h>
#include <fxcg/keyboard.h>
#include <fxcg/system.h>
#include <fxcg/misc.h>
#include <fxcg/app.h>
#include <fxcg/serial.h>
#include <fxcg/heap.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <alloca.h>
#include <ctype.h>
#include <launch.h>
#include "miniz.h"
#include <gint/kmalloc.h>
#include "sha256.h"
#include <tommath.h>
#include "rsa.h"

typedef void (*cxx_constructor)(void);

extern "C" unsigned char datald; // _data_section_start_flash;
extern "C" unsigned char sdata; // _data_section_start_ram;
extern "C" unsigned char edata; // _data_section_end_ram;
extern "C" unsigned char bbss; // bss__section_start_ram;
extern "C" unsigned char ebss; // _bss_section_end_ram;
extern "C" cxx_constructor init_array_start;
extern "C" cxx_constructor init_array_end;

typedef int (* main_t)();
kmalloc_arena_t static_ram = { 0 },ram3M={0};

const int bufsize=0x150000-0x8000;

void drawRectangle(int x, int y, int width, int height, unsigned short color){
  if (width<0 || height<0 || x>=LCD_WIDTH_PX || y>=LCD_HEIGHT_PX)
    return;
  if (x<0){ width+=x; x=0; }
  if (y<0){ height+=y; y=0; }
  if (width<=0 || height<=0)
    return;
  if (x+width>LCD_WIDTH_PX)
    width=LCD_WIDTH_PX-x;
  if (y+height>LCD_HEIGHT_PX)
    height=LCD_HEIGHT_PX-y;
  if (width<=0 || height<=0) return;
  unsigned short*VRAM = GetVRAMAddress();
  VRAM+=(y*384)+x;
  if (width==1){
    while(height--){
      *VRAM = color;
      VRAM+=384;
    }
  }
  else {
    while(height--){
      int i=width;
      while(i--){
	*VRAM++ = color;
      }
      VRAM+=384-width;
    }
  }
}

int print_msg12(const char * msg1,const char * msg2,int textY){
  drawRectangle(0, textY+10, LCD_WIDTH_PX, 60, COLOR_WHITE);
  drawRectangle(3,textY+10,380,3, COLOR_BLACK);
  drawRectangle(3,textY+10,3,60, COLOR_BLACK);
  drawRectangle(380,textY+10,3,60, COLOR_BLACK);
  drawRectangle(3,textY+70,380,3, COLOR_BLACK);
  int textX=30;
  if (msg1)
    PrintMini(&textX,&textY,(unsigned char*)msg1,0x02, 0xFFFFFFFF, 0, 0, COLOR_BLACK, COLOR_WHITE, 1, 0); 
  textX=10;
  textY+=25;
  if (msg2)
    PrintMini(&textX,&textY,(unsigned char*)msg2,0x02, 0xFFFFFFFF, 0, 0, COLOR_BLACK, COLOR_WHITE, 1, 0); 
  return textX;
}

int print_msg12(const char * msg1,const char * msg2){
  int r=print_msg12(msg1,msg2,40);
  int key; GetKey(&key);
  return r;
}

char printnibble(unsigned x){
  if (x>=0 && x<=9)
    return '0'+x;
  else if (x>=10 && x<=15)
    return 'A'+(x-10);
  else
    return '?';
}

void printx(char * buf,unsigned x){
  buf += strlen(buf);
  unsigned tab[8];
  for (int i=0;i<8;++i){
    tab[7-i]=x&0xf;
    x>>=4;
  }
  for (int i=0;i<8;++i)
    buf[i]=printnibble(tab[i]);
  buf[8]=0;
}

void horner(mp_int * zptr,const unsigned char * tab,int a,int size){
  mp_set_int(zptr,0);
  mp_int tmp; mp_init(&tmp);
  for (int i=0;i<size;++i){
    mp_mul_d(zptr,a,zptr);
    mp_set_int(&tmp,tab[i]);
    mp_add(zptr,&tmp,zptr);
  }
  mp_clear(&tmp);
}

const unsigned char rsa_n_tab[]=RSA_N_TAB;


// offset=256 for signature check, not tested
int load(unsigned char * buf,const char * filename,int offset=
#ifdef WITH_SIGNATURE
         256
#else
         0
#endif
         ){
  bool inexammode=false;
  unsigned pagesize=0x20000;
  unsigned exammodestart=0xa0b20000,exammodestep=0x40/sizeof(unsigned);
  unsigned * exammodeptr=(unsigned *) exammodestart;
  for (;(unsigned) exammodeptr<exammodestart+pagesize;exammodeptr+=exammodestep){
    if (*exammodeptr==0xffffffff)
      break;
  }
  if ((unsigned)exammodeptr>exammodestart){
    unsigned char ch=*(unsigned char *) ( ((unsigned) exammodeptr)-0x40+3 );
    inexammode = (ch & 0xf0);
  }
  unsigned short pFile[256];
  Bfile_StrToName_ncpy(pFile, (const unsigned char *)filename, strlen(filename)+1);
  int hFile = Bfile_OpenFile_OS(pFile, READWRITE); // Get handle
  if (hFile<0){
    print_msg12("File missing/Fichier manquant",filename);
    int key; GetKey(&key);
    return -1;
  }
  int size = Bfile_GetFileSize_OS(hFile)-offset; // skip signature at start
  if (//size<4 ||
      size>bufsize){
    Bfile_CloseFile_OS(hFile);
    return -2;
  }
  int rsize = Bfile_ReadFile_OS(hFile, buf, size, offset); // rsize should be == to size
  if (size!=rsize){
    Bfile_CloseFile_OS(hFile);
    return -3;
  }
  if (!inexammode){
    Bfile_CloseFile_OS(hFile);
    return 0;
  }
  if (offset==256){ // not tested
    unsigned char hash[SHA256_BLOCK_SIZE];
    SHA256_CTX ctx;
    sha256_init(&ctx);
    // compute sha fingerprint 
    sha256_update(&ctx,buf,size);
    sha256_final(&ctx,hash);
    // and compare to signature
    unsigned char sigtab[256]={0};
    rsize=Bfile_ReadFile_OS(hFile,sigtab,256,0);
    Bfile_CloseFile_OS(hFile);
    if (rsize!=256)
      return -3;
    mp_int sig_z,n; mp_init(&sig_z); mp_init(&n);
    horner(&n,rsa_n_tab,256/* eval at 256*/,sizeof(rsa_n_tab));
    horner(&sig_z,sigtab,256,sizeof(sigtab));
#ifdef DEBUG
    {
      int key;
      char ns[513]={0};
      mp_toradix(&n,ns,16);
      print_msg12("rsa n",ns); GetKey(&key);
      char sigzs[513]={0};
      mp_toradix(&sig_z,sigzs,16);
      print_msg12("crypted sig",sigzs); GetKey(&key);
    }
#endif
    mp_int pubkey;
    mp_init_set_int(&pubkey,pubk);
    mp_exptmod(&sig_z,&pubkey,&n,&sig_z);
#ifdef DEBUG
    {
      int key;
      char sigzs[513]={0};
      mp_toradix(&sig_z,sigzs,16);
      print_msg12("decrypted sig",sigzs); GetKey(&key);
      horner(&n,hash,256,sizeof(hash));
      char ns[513]={0};
      mp_toradix(&n,ns,16);
      print_msg12("sha256",ns); GetKey(&key);
    }
#endif
    mp_clear(&pubkey);
    for (int i=1;i<=SHA256_BLOCK_SIZE;++i){
      mp_digit D;
      mp_div_d(&sig_z,256,&sig_z,&D);
      if (D!=hash[SHA256_BLOCK_SIZE-i])
        return -4;
    }
    mp_clear(&sig_z); mp_clear(&n);
  }
  else
    Bfile_CloseFile_OS(hFile);
  // FIXME
  return 0;
}

int main(){
  // Bdisp_AllClr_VRAM(); Bdisp_PutDisp_DD();
  // code init, like in nw/khib/startup.c
  unsigned char * dest=&sdata,*end=&edata,*src=&datald;
  for (;dest<end;){
    *dest=*src;
    ++dest; ++src;
  }
  dest=&bbss; end=&ebss;
  for (;dest<end;++dest)
    *dest=0;
  // print_msg12("launch","0.5");
  bool is_emulator = *(volatile unsigned *)0xff000044 == 0x00000000;
  unsigned stack;
  __asm__("mov r15, %0" : "=r"(stack));
  bool prizmoremu=stack<0x8c000000;
#ifdef GINT_MALLOC
  kmalloc_init();
  //confirm("main","1");
#if 0
  static_ram.start = &sextra;
  static_ram.end = &eextra;
  kmalloc_init_arena(&static_ram, true);
  kmalloc_add_arena(&static_ram);
#endif
  if (prizmoremu) {
    /* Prizm ou émulateur Graph 90+E */
    ram3M.name="_3M";
    ram3M.is_default=1;
    ram3M.start=(void*)0x88200000;
    ram3M.end=(void*) ((unsigned)ram3M.start+bufsize+0x8000);
    kmalloc_init_arena(&ram3M, true);
    kmalloc_add_arena(&ram3M);
  }
  else {
    /* Graph 90+E & FXCG50(?) */
    ram3M.name="_3M";
    ram3M.is_default=1;
    ram3M.start=(void *) 0x8c200000;
    ram3M.end=(void*) ((unsigned)ram3M.start+bufsize+0x8000);
    kmalloc_init_arena(&ram3M, true);
    kmalloc_add_arena(&ram3M);
  }
#endif // GINT_MALLOC
  // print_msg12("launch","1");
  // uncompress from file mpcas.mz or mpcasen.mz in ram buffer
  unsigned char * source=(unsigned char *) malloc(bufsize);
  // load 1st compressed part from file mpcasfra at source
  if (int res=load(source,
#ifdef WITH_SIGNATURE
#ifdef MPM
                   "\\\\fls0\\mpcasa.mzs"
#else
                   "\\\\fls0\\cas90a.mzs"
#endif
#else
#ifdef MPM
                   "\\\\fls0\\mpcasa.mz"
#else
                   "\\\\fls0\\cas90a.mz"
#endif
#endif // WITH_SIGNATURE
                   )){
#ifdef DEBUG
    char buf[64]="load ";
    buf[5]='0'-res;
    print_msg12("mpcas90a.mzs",buf);
#endif
    return -1;
  }
  unsigned char * target=(unsigned char *) ram3M.end; // upper ram reserved for rom
  unsigned blocksize=0x1d0000;
  mz_ulong targetsize=blocksize; int res;
  unsigned taille2=*(unsigned *) source;
#ifdef DEBUG
  char buf[64]="taille2 ";
  printx(buf,taille2);
  print_msg12(buf,"");
#endif
  // beware big endian/little endian on Casio
  // inflate source into target
  res=mz_uncompress(target,&targetsize,source+4,taille2);
#ifdef DEBUG
  char buf1[64]="mz res ",buf2[64]="targetsize ";
  printx(buf1,res);
  printx(buf2,targetsize);
  print_msg12(buf1,buf2);
#endif
  if (res!=MZ_OK || targetsize>blocksize){
    print_msg12((res==MZ_OK?"part1 too large!":mz_error(res)),"Press any key");
    for (;;){
      int key;
      GetKey(&key);
      return -2;
    }
  }
  // load 2nd compressed part from file mpcasfrb at source
  if (int res=load(source,
#ifdef WITH_SIGNATURE
#ifdef MPM
                   "\\\\fls0\\mpcasb.mzs"
#else
                   "\\\\fls0\\cas90b.mzs"
#endif
#else
#ifdef MPM
                   "\\\\fls0\\mpcasb.mz"
#else
                   "\\\\fls0\\cas90b.mz"
#endif
#endif // WITH_SIGNATURE
                   )){
#ifdef DEBUG
    char buf[64]="load ";
    buf[5]='0'-res;
    print_msg12("mpcas90b.mzs",buf);
#endif    
    return -3;
  }
  target=(unsigned char *) 0x8c520000; // 0x8c350000+0x1d000000
  taille2= * (unsigned *) source;
#ifdef DEBUG
  buf[0]=0;
  printx(buf,taille2);
  print_msg12(buf,"");
#endif
  // beware big endian/little endian on Casio
  // inflate source into target
  res=mz_uncompress(target,&targetsize,source+4,taille2);
#ifdef DEBUG
  buf1[7]=0;buf2[12]=0;
  printx(buf1,res);
  printx(buf2,targetsize);
  print_msg12(buf1,buf2);
#endif
  if (res!=MZ_OK || targetsize>blocksize){
    print_msg12((res==MZ_OK?"part2 too large!":mz_error(res)),"Press any key");
    for (;;){
      int key;
      GetKey(&key);
      return -4;
    }
  }
#ifdef MPM
  unsigned char * ptr = target + targetsize-4;
#ifdef DEBUG
  unsigned val=(((unsigned)ptr[0])<<24)|(((unsigned)ptr[1])<<16)|(((unsigned) ptr[2])<<8)|ptr[3];
  char Buf[32]={0};
  printx(Buf,val);
  print_msg12("4 derniers octets",Buf);
#endif
  // should match the bytes added in Makefile.mp (printf command)
  if (ptr[0]!=0x31 || ptr[1]!=0x32 || ptr[2]!=0x33 || ptr[3]!= 0x34){
    print_msg12("KhiCAS update required!","Press any key");
    for (;;){
      int key;
      GetKey(&key);
      return -4;
    }
  }    
#endif
  // run addin
  target=(unsigned char *) 0x8c350000;
  unsigned addr=* (unsigned *) (target+0x50);
#ifdef DEBUG
  strcpy(buf,"entrypoint "); 
  printx(buf,addr);
  print_msg12(buf,"");
#endif
  free(source);
  main_t run_ram=(main_t) addr;
  run_ram();
  return 0;
}
