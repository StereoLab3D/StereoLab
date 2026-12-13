/* StereoLab QR encoder: version 3, error correction L, byte mode, mask 0.
   Supports up to 53 ASCII/UTF-8 bytes. 29x29 modules. */
#ifndef STEREOLAB_QR_SHARE_H
#define STEREOLAB_QR_SHARE_H
#include <stdint.h>
#include <string.h>
static uint8_t slqr_modules[29][29],slqr_fixed[29][29];
static void slqr_mark(int x,int y,int black){if(x>=0&&x<29&&y>=0&&y<29){slqr_modules[y][x]=(uint8_t)black;slqr_fixed[y][x]=1;}}
static void slqr_finder(int cx,int cy){for(int y=-4;y<=4;y++)for(int x=-4;x<=4;x++){int a=x<0?-x:x,b=y<0?-y:y;slqr_mark(cx+x,cy+y,a<=3&&b<=3&&(a==3||b==3||(a<=1&&b<=1)));}}
static uint8_t slqr_mul(uint8_t a,uint8_t b){uint8_t c=0;for(int i=0;i<8;i++){if(b&1)c^=a;b>>=1;uint8_t carry=a&128;a<<=1;if(carry)a^=0x1d;}return c;}
static void slqr_encode(const char *s){
  memset(slqr_modules,0,sizeof(slqr_modules));memset(slqr_fixed,0,sizeof(slqr_fixed));
  uint8_t data[55]={0},ecc[15]={0},gen[16]={0};int n=(int)strlen(s);if(n>53)n=53;
  int bit=0;
  #define SLQR_BIT(v) do{if((v))data[bit>>3]|=(uint8_t)(128>>(bit&7));bit++;}while(0)
  for(int i=3;i>=0;i--)SLQR_BIT((4>>i)&1);
  for(int i=7;i>=0;i--)SLQR_BIT((n>>i)&1);
  for(int k=0;k<n;k++)for(int i=7;i>=0;i--)SLQR_BIT((((uint8_t)s[k])>>i)&1);
  for(int i=0;i<4&&bit<440;i++)SLQR_BIT(0);
  while(bit&7)SLQR_BIT(0);
  for(int i=bit/8;i<55;i++)data[i]=(i-(bit/8))%2?0x11:0xec;
  #undef SLQR_BIT
  gen[0]=1;int degree=0;uint8_t root=1;
  for(int i=0;i<15;i++){for(int j=degree+1;j>0;j--)gen[j]=gen[j-1]^slqr_mul(gen[j],root);gen[0]=slqr_mul(gen[0],root);degree++;root=slqr_mul(root,2);}
  for(int i=0;i<55;i++){uint8_t factor=data[i]^ecc[0];memmove(ecc,ecc+1,14);ecc[14]=0;for(int j=0;j<15;j++)ecc[j]^=slqr_mul(gen[14-j],factor);}
  slqr_finder(3,3);slqr_finder(25,3);slqr_finder(3,25);
  for(int i=8;i<21;i++){slqr_mark(i,6,(i&1)==0);slqr_mark(6,i,(i&1)==0);}
  for(int y=-2;y<=2;y++)for(int x=-2;x<=2;x++){int a=x<0?-x:x,b=y<0?-y:y;slqr_mark(22+x,22+y,a==2||b==2||(!a&&!b));}
  slqr_mark(8,21,1);
  /* Reserve format information locations. */
  for(int i=0;i<9;i++){if(i!=6){slqr_mark(8,i,0);slqr_mark(i,8,0);}}
  for(int i=0;i<8;i++){slqr_mark(28-i,8,0);slqr_mark(8,28-i,0);}
  uint8_t all[70];memcpy(all,data,55);memcpy(all+55,ecc,15);int pos=0;
  for(int right=28;right>=1;right-=2){if(right==6)right=5;int up=((right+1)&2)==0;
    for(int v=0;v<29;v++){int y=up?28-v:v;for(int dx=0;dx<2;dx++){int x=right-dx;if(slqr_fixed[y][x])continue;
      int b=pos<560?((all[pos>>3]>>(7-(pos&7)))&1):0;pos++;
      slqr_modules[y][x]=(uint8_t)(b^(((x+y)&1)==0));
    }}
  }
  /* EC level L, mask 0: format bits 0x77C4, least significant bit first. */
  int fmt=0x77c4;
  for(int i=0;i<=5;i++)slqr_mark(8,i,(fmt>>i)&1);
  slqr_mark(8,7,(fmt>>6)&1);slqr_mark(8,8,(fmt>>7)&1);slqr_mark(7,8,(fmt>>8)&1);
  for(int i=9;i<15;i++)slqr_mark(14-i,8,(fmt>>i)&1);
  for(int i=0;i<8;i++)slqr_mark(28-i,8,(fmt>>i)&1);
  for(int i=8;i<15;i++)slqr_mark(8,28-14+i,(fmt>>i)&1);
  slqr_mark(8,21,1);
}
#endif
