#ifndef SLSWIRL_MATH_H
#define SLSWIRL_MATH_H
#define SLSWIRL_MATH_API 4
#include <math.h>
#include <stdint.h>
/* Original flat-color domain-warped value noise, adapted from the approved
 * browser prototype. Integer lattice hashing avoids expensive sine hashes. */
static inline float sw_clamp(float x,float lo,float hi){return x<lo?lo:x>hi?hi:x;}
static inline float sw_mix(float a,float b,float t){return a+(b-a)*t;}
static inline float sw_smooth(float t){t=sw_clamp(t,0,1);return t*t*(3-2*t);}
static inline float sw_hash(int x,int y){uint32_t h=(uint32_t)x*0x8da6b343u^(uint32_t)y*0xd8163841u;h^=h>>16;h*=0x7feb352du;h^=h>>15;h*=0x846ca68bu;h^=h>>16;return (h>>8)*(1.f/16777215.f);}
static inline int sw_floor(float x){int a=(int)x;return a-(x<(float)a);}
static inline float sw_noise(float x,float y){int a=sw_floor(x),b=sw_floor(y);float u=sw_smooth(x-a),v=sw_smooth(y-b);return sw_mix(sw_mix(sw_hash(a,b),sw_hash(a+1,b),u),sw_mix(sw_hash(a,b+1),sw_hash(a+1,b+1),u),v);}
static inline float sw_fb(float x,float y,float detail){float a=.60f*sw_noise(x,y),b=.27f*sw_noise(x*2.03f+9.1f,y*2.03f+9.1f),c=.13f*sw_noise(x*4.13f-5,y*4.13f-5);return (a+b+detail*c)/(.87f+.13f*detail);}
#define SW_SIN_N 1024
static float sw_sin_table[SW_SIN_N+1];
static int sw_sin_ready=0;
static inline void sw_sin_init(void){if(sw_sin_ready)return;for(int i=0;i<=SW_SIN_N;i++)sw_sin_table[i]=sinf(i*(6.283185307179586f/SW_SIN_N));sw_sin_ready=1;}
static inline float sw_fast_sin(float x){float phase=x*(SW_SIN_N/6.283185307179586f);int i=sw_floor(phase);unsigned a=(unsigned)i&(SW_SIN_N-1);return sw_mix(sw_sin_table[a],sw_sin_table[a+1],phase-i);}
static inline float sw_field(float x,float y,float t,float detail){sw_sin_init();for(int i=0;i<3;i++){float k=(float)i;float xx=x+.42f*sw_fast_sin(y*(2.7f+k*.8f)+t*.31f+k*2.2f);y+=.42f*sw_fast_sin(x*(2.5f+k*.75f)-t*.26f+k*1.7f+1.57079632679f);x=xx;}float xx=x+1.35f*sw_fb(x*1.2f+t*.09f,y*1.2f+4,detail);y+=1.35f*sw_fb(x*1.2f+7,y*1.2f-t*.07f,detail);return sw_fb(xx*1.5f,y*1.5f,detail);}
/* Each octave has its own last-cell cache. Adjacent field samples usually
 * share lattice corners. The hash and interpolation are unchanged. */
typedef struct { int x,y,valid; float a,b,c,d; } SwNoiseCell;
static inline float sw_noiseCell(float x,float y,SwNoiseCell *cell){
 int a=sw_floor(x),b=sw_floor(y);
 if(!cell->valid||cell->x!=a||cell->y!=b){
  int dx=a-cell->x,dy=b-cell->y;
  if(cell->valid&&dy==0&&dx==1){cell->a=cell->b;cell->c=cell->d;cell->b=sw_hash(a+1,b);cell->d=sw_hash(a+1,b+1);}
  else if(cell->valid&&dy==0&&dx==-1){cell->b=cell->a;cell->d=cell->c;cell->a=sw_hash(a,b);cell->c=sw_hash(a,b+1);}
  else if(cell->valid&&dx==0&&dy==1){cell->a=cell->c;cell->b=cell->d;cell->c=sw_hash(a,b+1);cell->d=sw_hash(a+1,b+1);}
  else if(cell->valid&&dx==0&&dy==-1){cell->c=cell->a;cell->d=cell->b;cell->a=sw_hash(a,b);cell->b=sw_hash(a+1,b);}
  else {cell->a=sw_hash(a,b);cell->b=sw_hash(a+1,b);cell->c=sw_hash(a,b+1);cell->d=sw_hash(a+1,b+1);}
  cell->x=a;cell->y=b;cell->valid=1;
 }
 float u=x-a,v=y-b;u=u*u*(3-2*u);v=v*v*(3-2*v);
 return sw_mix(sw_mix(cell->a,cell->b,u),sw_mix(cell->c,cell->d,u),v);
}
static inline float sw_fbCell(float x,float y,float detail,SwNoiseCell *cell){
 float a=.60f*sw_noiseCell(x,y,cell),b=.27f*sw_noiseCell(x*2.03f+9.1f,y*2.03f+9.1f,cell+1),c=detail!=0?.13f*sw_noiseCell(x*4.13f-5,y*4.13f-5,cell+2):0;
 return (a+b+detail*c)/(.87f+.13f*detail);
}
/* Caller initializes the sine table once, outside the sampling loop. */
static inline float sw_fieldCached(float x,float y,float t,float detail,SwNoiseCell *cells){
 for(int i=0;i<3;i++){float k=(float)i;float xx=x+.42f*sw_fast_sin(y*(2.7f+k*.8f)+t*.31f+k*2.2f);y+=.42f*sw_fast_sin(x*(2.5f+k*.75f)-t*.26f+k*1.7f+1.57079632679f);x=xx;}
 float xx=x+1.35f*sw_fbCell(x*1.2f+t*.09f,y*1.2f+4,detail,cells);
 y+=1.35f*sw_fbCell(x*1.2f+7,y*1.2f-t*.07f,detail,cells+3);
 return sw_fbCell(xx*1.5f,y*1.5f,detail,cells+6);
}
static inline float sw_drift(float base,float t,int i,float lo,float hi){float d=1.f+.36f*(2.f*sw_noise(t*(.025f+i*.002f),i*5.37f+3.f)-1.f);return sw_clamp(base*d,lo,hi);}
static inline int sw_band(float v,const float w[4]){float sum=w[0]+w[1]+w[2]+w[3];if(sum<=0)return 0;v=sw_clamp((v-.23f)/.54f,0,1)*sum;float cut=0;for(int i=0;i<4;i++){cut+=w[i];if(w[i]>0&&(v<cut||(v>=sum&&cut>=sum)))return i;}return 0;}
/* Edge-anchored continuous warp; no eye-specific noise or color changes. */
static inline void sw_meshOffset(float u,float v,float t,float *dx,float *dy){
 sw_sin_init();float edge=16*u*(1-u)*v*(1-v);
 *dx=edge*8.f*sw_fast_sin(v*8.f+u*5.f+t*1.8f);
 *dy=edge*6.f*sw_fast_sin(u*9.f-v*3.f-t*1.5f);
}
#endif
