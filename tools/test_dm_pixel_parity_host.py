#!/usr/bin/env python3
"""Compare optimized pixel loop against .35.89, using deterministic fixtures."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
code=r'''
#include <assert.h>
#include <stdio.h>
#include "slwallfx_math.h"
static void dm_reference(const uint8_t*a,const uint8_t*b,const uint8_t*history,uint8_t*out,const DmMotion*field,int block,float noise,unsigned tick,int stretch,bool advect,float travelX,float travelY,int quality,bool permanent){
 int step=block?block:4,width=block?step*stretch:step,nx=(DM_W+width-1)/width,ny=DM_H/step;
 int shiftX=advect&&block?(int)floorf(fmodf(travelX,width)):0,shiftY=advect&&block?(int)floorf(fmodf(travelY,step)):0;
 for(int y=0;y<DM_H;y++)for(int x=0;x<DM_W;x++){
  int ix=x/width,iy=y/step;if(advect&&block){ix=wfx_ic((x+shiftX)/width,nx-1);iy=wfx_ic((y+shiftY)/step,ny-1);}const DmMotion*m=&field[iy*nx+ix];DmMotion v=*m;
  if(!block){int jx=wfx_ic(ix+1,nx-1),jy=wfx_ic(iy+1,ny-1),fx=(x%step)*256/step,fy=(y%step)*256/step;const DmMotion*n=&field[iy*nx+jx],*q=&field[jy*nx+ix],*r=&field[jy*nx+jx];
   v.dx=dm_mix8(dm_mix8(m->dx,n->dx,fx),dm_mix8(q->dx,r->dx,fx),fy);v.dy=dm_mix8(dm_mix8(m->dy,n->dy,fx),dm_mix8(q->dy,r->dy,fx),fy);v.reveal=dm_mix8(dm_mix8(m->reveal,n->reveal,fx),dm_mix8(q->reveal,r->reveal,fx),fy);
  }
  int o=3*(y*DM_W+x);unsigned h=noise>0?wfx_hash(v.seed+(unsigned)x*353u+(unsigned)y*1193u+tick*17u):0;
  for(int c=0;c<3;c++){int value=permanent&&history?history[o+c]:a[o+c];if(v.feedback&&history&&(quality!=2||((x+y+(int)tick)&1)==0)){int dx=v.dx+(c==0?v.shift:c==2?-v.shift:0);int old;if(quality){int sx=wfx_ic(x+((dx+128)>>8),DM_W-1),sy=wfx_ic(y+((v.dy+128)>>8),DM_H-1);old=history[3*(sy*DM_W+sx)+c];}else old=dm_sample8(history,x,y,dx,v.dy,c);value=dm_mix8(value,old,v.feedback);}if(b&&v.reveal)value=dm_mix8(value,b[o+c],v.reveal);if(v.reveal<256&&noise>0){if((h&4095)<(unsigned)(noise*8))value=dm_mix8(value,(h>>(c*8))&255,64);else if(noise>.05f)value+=(int)((h>>8)&3)-1;}out[o+c]=(uint8_t)wfx_ic(value,255);}
 }
}
static uint8_t a[DM_N],b[DM_N],h[DM_N],out[DM_N],expected[DM_N];
static DmMotion field[DM_W*DM_H];
int main(void){
 for(int i=0;i<DM_N;i++){a[i]=wfx_hash(i+13);b[i]=wfx_hash(i+71);h[i]=wfx_hash(i+991);}
 int blocks[]={0,2,4,8,16},cases=0;
 for(int i=0;i<5;i++)for(int stretch=1;stretch<=4;stretch++)for(int adv=0;adv<2;adv++)for(int q=0;q<3;q++)for(int mode=0;mode<8;mode++){
  int block=blocks[i],step=block?block:4,width=block?step*stretch:step,nx=(DM_W+width-1)/width,ny=DM_H/step;
  for(int k=0;k<nx*ny;k++){unsigned r=wfx_hash(k+17u*mode);field[k]=(DmMotion){(int)(r%2048)-1024,(int)((r>>8)%2048)-1024,(mode&1)?(int)(r%257):0,(mode&2)?(int)((r>>5)%257):0,(mode&1)?(int)((r>>11)%256):0,r};}
  const uint8_t*next=(mode&1)?b:NULL;const uint8_t*hist=(mode&2)?h:NULL;float noise=(mode&4)?.5f:0;bool perm=(mode&4)!=0;
  dm_reference(a,next,hist,expected,field,block,noise,13,stretch,adv,-3.5f,5.7f,q,perm);
  dm_renderMotionQuality(a,next,hist,out,field,block,noise,13,stretch,adv,-3.5f,5.7f,q,perm);
  assert(!memcmp(out,expected,DM_N));cases++;
 }
 printf("PASS: %d pixel-exact Datamosh cases\n",cases);return 0;
}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'test.c';p.write_text(code);exe=Path(d)/'test';subprocess.run(['cc','-std=c11','-O2','-I',str(root/'source'),str(p),'-lm','-o',str(exe)],check=True);subprocess.run([str(exe)],check=True)
