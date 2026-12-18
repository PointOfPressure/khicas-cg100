// -*- mode:C++ ; compile-command: "g++ -g sign.cc -lgiac -lgmp -Wall -o sign" -*-
#include <giac/config.h>
#include <giac/giac.h>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <iostream>
#include <fstream>
#include <string>
#include <string.h>
#include "rsa.h"
using namespace std;
using namespace giac;

const unsigned char rsa_n_tab[]=RSA_N_TAB;

gen tabunsignedchar2gen(const unsigned char tab[],int len){
  gen res=0;
  for (int i=0;i<len;++i){
    res=256*res;
    res+=tab[i];
  }
  return res;
}


int main(int argc,const char ** argv){
  if (argc<2)
    return 0;
  // gen rsa_n("30556983006074777238153119417050033796377803388439527860005340326999902386793820226251074714511561407075812479599501874865302578278319769475202313110451510448783794266461205935851713896070734772609406958034158877973097041361961511770051269836310307170258399115935233789006376756279696914861909994161265089406023979340582770078210602481999222884431385627202086122099546391904669923221616360112943964540439315592530076604901633280666259500385969154248745363924897530806256116825070881718288938659701112718863366914419207811508217802754887145264781681001930842410022363032920896943814827354941650810105635438172850387093",context0),N(pow(2,768)),pub(pubk),q;
  gen rsa_n(tabunsignedchar2gen(rsa_n_tab,sizeof(rsa_n_tab)));
  gen pub(pubk);
  gen pri(private_key,context0);
  // fast check that pri and pub are matching keys mod rsa_n
  gen b=powmod(2,pri,rsa_n);
  b=powmod(b,pub,rsa_n);
  if (b!=2){
    cout << "Keys do not match, pub key=" << pub << "\n";
    return -1;
  }
  for (int j=1;j<argc;++j){
    string text(256,'0');
    FILE * f=fopen(argv[j],"rb");
    if (!f){
      cout << "File not found " << argv[j] << "\n";
      return -2;
    }
    for (;;){
      unsigned char c=fgetc(f);
      if (feof(f))
	break;
      text += c;
    }
    fclose(f);
    unsigned char * ptr=(unsigned char *)text.c_str();
    BYTE buf[SHA256_BLOCK_SIZE];
    SHA256_CTX ctx;
    giac_sha256_init(&ctx);
    giac_sha256_update(&ctx, ptr+256, text.size()-256);
    giac_sha256_final(&ctx, buf);
    gen a(tabunsignedchar2gen(buf,sizeof(buf)));
    a.uncoerce();
    cout << argv[j] << " sha256: " << hexa_print_ZINT(*a._ZINTptr) << "\n";
    // now crypt
    a=powmod(a,pri,rsa_n);
    a.uncoerce();
    // output a in 256 first bytes of text
    for (int i=0;i<256;i++){
      int r=a.type==_INT_?(a.val%256):modulo(*a._ZINTptr,256);
      a=(a-r)/256;
      ptr[255-i]=r;
    }
    char fname[256]={0};
    strcat(fname,argv[j]);
    strcat(fname,"s");
    f=fopen(fname,"wb");
    if (!f){
      cout << "Unable to open " << fname << "\n";
      return -3;
    }
    size_t s=fwrite(ptr,1,text.size(),f);
    if (s!=text.size()){
      cout << "Error writing " << fname << "\n";
      return -4;
    }
    fclose(f);
  }
  return 0;
}
