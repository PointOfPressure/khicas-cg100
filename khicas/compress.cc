#include <stdlib.h>
#include "miniz.h"

// bigendian int at
unsigned intat(const unsigned char * s){
  unsigned res=s[0];
  ++s; res *= 0x100; res += *s;
  ++s; res *= 0x100; res += *s;
  ++s; res *= 0x100; res += *s;
  return res;
}

int main(int argc,char ** argv){
  if (argc<2){
    printf("Syntax %s filename\n",argv[0]);
    return -1;
  }
  int bufsize=4*1024*1024;
  unsigned char * source=(unsigned char *)malloc(bufsize); // mimic Casio upper ram at 0x8c400000
  memset(source,0xff,bufsize);
  unsigned char * target=(unsigned char *)malloc(bufsize); // mimic Casio upper ram at 0x8c400000
  memset(target,0xff,bufsize);
  // compress or decompress argv[1]
  const char * fname=argv[1];
  int l=strlen(fname);
  FILE * f=fopen(fname,"rb");
  if (!f){
    printf("Unable to open %s\n",fname);
    return -2;
  }
  int taille=0;
  for (;;++taille){
    if (taille==bufsize){
      fclose(f);
      printf("File too large %s\n",fname);
      return -3;
    }
    unsigned char c=fgetc(f);
    if (feof(f)){
      fclose(f);
      break;
    }
    source[taille]=c;
  }
  mz_ulong targetsize=bufsize; int res;
  bool inflate=l>3 && strcmp(fname+l-3,".mz")==0;
  if (inflate){
    unsigned taille2=intat(source);
    taille -= 4;
    printf("taille=%i taille2=%i\n",taille,taille2);
    // beware big endian/little endian on Casio
    // inflate source into target
    res=mz_uncompress(target,&targetsize,source+4,taille2);
    printf("targetsize=%i\n",targetsize);
    unsigned char * ptr = target + targetsize-4;
    unsigned val=(((unsigned)ptr[0])<<24)|(((unsigned)ptr[1])<<16)|(((unsigned) ptr[2])<<8)|ptr[3];
    printf("4 derniers octets 0x%x\n",val);
  }
  else {
    res=mz_compress(target+4,&targetsize,source,taille);
    // store size in big endian
    target[0]=(targetsize&0xff000000)>>24;
    target[1]=(targetsize&0xff0000)>>16;
    target[2]=(targetsize&0xff00)>>8;
    target[3]=targetsize&0xff;
    targetsize += 4;
    targetsize = ((targetsize+3)/4)*4;
  }
  if (res!=MZ_OK){
    printf("Compress/uncompress error %s\n",fname);
    return -4;
  }
  char wfname[64]; strcpy(wfname,fname);
  if (inflate)
    wfname[l-3]=0;
  else
    strcat(wfname,".mz");
  f=fopen(wfname,"wb");
  if (!f){
    printf("Unable to write %s\n",wfname);
    return -4;
  }
  for (int i=0;i<targetsize;++i){
    fputc(target[i],f);
  }
  fclose(f);
  return 0;
}
