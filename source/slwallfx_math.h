#ifndef SLWALLFX_MATH_H
#define SLWALLFX_MATH_H
#include <stdint.h>
#include <stdbool.h>
#include <math.h>
#include <string.h>
#define DM_W 160
#define DM_H 96
#define DM_B 8
#define DM_N (DM_W*DM_H*3)
#define DM_BLOCKS (DM_W/DM_B*DM_H/DM_B)
static uint32_t wfx_hash(uint32_t v){v^=v>>16;v*=0x7feb352du;v^=v>>15;v*=0x846ca68bu;return v^(v>>16);}
static float wfx_clamp(float x,float lo,float hi){return x<lo?lo:x>hi?hi:x;}
static int wfx_ic(int x,int hi){return x<0?0:x>hi?hi:x;}
static float wfx_smooth(float x){x=wfx_clamp(x,0,1);return x*x*(3-2*x);}
/* Quantize block luminance over the observed range, shared by both eyes. */
static void dm_analyze(const uint8_t*rgb,uint8_t*bands,int count){int lo=255,hi=0;for(int by=0;by<DM_H/DM_B;by++)for(int bx=0;bx<DM_W/DM_B;bx++){unsigned sum=0;for(int y=0;y<DM_B;y++)for(int x=0;x<DM_B;x++){const uint8_t*p=rgb+3*((by*DM_B+y)*DM_W+bx*DM_B+x);sum+=(77*p[0]+150*p[1]+29*p[2])>>8;}int b=sum/(DM_B*DM_B);bands[by*(DM_W/DM_B)+bx]=b;if(b<lo)lo=b;if(b>hi)hi=b;}for(int i=0;i<DM_BLOCKS;i++)bands[i]=(uint8_t)(hi==lo?count/2:((bands[i]-lo)*(count-1)+(hi-lo)/2)/(hi-lo));}
/* Small RGB palette clustering on 8x8 averages; original pixels stay intact.
 * Deterministic farthest-first centers avoid a random flickering mask. */
static int dm_rgbDistance(const int*a,const int*b){int r=a[0]-b[0],g=a[1]-b[1],z=a[2]-b[2];return r*r+g*g+z*z;}
static int dm_colorGroups(const uint8_t*rgb,uint8_t*labels,int count,unsigned seed){
 int samples[DM_BLOCKS][3],centers[5][3],pop[5]={0};count=wfx_ic(count,5);if(count<3)count=3;
 for(int i=0;i<DM_BLOCKS;i++){int x=i%(DM_W/DM_B)*DM_B,y=i/(DM_W/DM_B)*DM_B;for(int c=0;c<3;c++){int sum=0;for(int dy=0;dy<DM_B;dy++)for(int dx=0;dx<DM_B;dx++)sum+=rgb[3*((y+dy)*DM_W+x+dx)+c];samples[i][c]=sum/(DM_B*DM_B);}}
 memcpy(centers[0],samples[seed%DM_BLOCKS],sizeof centers[0]);
 for(int k=1;k<count;k++){int best=-1,index=0;for(int i=0;i<DM_BLOCKS;i++){int dist=200000;for(int j=0;j<k;j++){int d=dm_rgbDistance(samples[i],centers[j]);if(d<dist)dist=d;}if(dist>best){best=dist;index=i;}}memcpy(centers[k],samples[index],sizeof centers[k]);}
 for(int iter=0;iter<5;iter++){int sums[5][3]={{0}};memset(pop,0,sizeof pop);for(int i=0;i<DM_BLOCKS;i++){int best=200000,k=0;for(int j=0;j<count;j++){int d=dm_rgbDistance(samples[i],centers[j]);if(d<best){best=d;k=j;}}labels[i]=(uint8_t)k;pop[k]++;for(int c=0;c<3;c++)sums[k][c]+=samples[i][c];}if(iter<4)for(int k=0;k<count;k++)if(pop[k])for(int c=0;c<3;c++)centers[k][c]=sums[k][c]/pop[k];}
 int k=(int)(wfx_hash(seed)%count);if(pop[k]<DM_BLOCKS/12){k=0;for(int i=1;i<count;i++)if(pop[i]>pop[k])k=i;}return k;
}
/* Sliding window, edge replicated. O(W*H) independent of radius. */
static void dm_boxPassRange(const uint8_t*src,uint8_t*dst,int radius,bool vertical,int first,int count){int lines=vertical?DM_W:DM_H,n=vertical?DM_H:DM_W,stride=vertical?DM_W:1,baseStride=vertical?1:DM_W,den=2*radius+1;unsigned recip=(65536u+den-1)/den;for(int l=first;l<lines&&l<first+count;l++)for(int c=0;c<3;c++){const uint8_t*p=src+3*l*baseStride+c;uint8_t*q=dst+3*l*baseStride+c;int sum=0;for(int k=-radius;k<=radius;k++)sum+=p[3*wfx_ic(k,n-1)*stride];for(int i=0;i<n;i++){unsigned num=(unsigned)(sum+den/2),v=(num*recip)>>16;if(v*(unsigned)den>num)--v;q[3*i*stride]=(uint8_t)v;sum+=p[3*wfx_ic(i+radius+1,n-1)*stride]-p[3*wfx_ic(i-radius,n-1)*stride];}}}
static void dm_boxPass(const uint8_t*src,uint8_t*dst,int radius,bool vertical){dm_boxPassRange(src,dst,radius,vertical,0,vertical?DM_W:DM_H);}
/* Shared block motion, coherent reveal and occasional RGB slips. RGB history
 * is separate for each eye. No compressed bytes or original files are modified. */
typedef struct {int dx,dy,shift;unsigned seed;bool next,ghost,tear;float reveal,feedback;} DmBlock;
/* Simulated P-frame feedback: coherent neighboring vectors persist for many
 * updates. Newly refreshed blocks are clean, while the old frame melts. */
#ifdef SLWALLFX_LEGACY_TEST
static void dm_plan(DmBlock*p,const uint8_t*bands,int count,uint32_t tick,float blend,int mode,float smear,float noise,float channel){
 for(int i=0;i<DM_BLOCKS;i++){
  int bx=i%(DM_W/DM_B),by=i/(DM_W/DM_B);unsigned stable=wfx_hash((uint32_t)i*1973u+0x45398u),region=wfx_hash((uint32_t)(bx/4+17*(by/3))*193u+71u);
  float z=(float)bands[i]/(count-1),r=(stable&65535)/65535.f,t=tick*.035f;
  float phase=(region&255)*.02454f, pulse=.5f+.5f*sinf(t*.6f+phase);
  float env=blend>0&&blend<1?1.f+1.4f*sinf(blend*3.14159265f):1.f;
  float strength=smear*env*(.45f+.65f*z),dir=(region&256)?1.f:-1.f;
  bool active=(region%100)<78&&pulse>.15f;
  float dx=active?dir*strength*(.7f+2.3f*pulse):0,dy=active?strength*.8f*sinf(t*.4f+phase):0;
  if(mode==3)dx*=.4f+z;
  if(mode==4)dy=0;
  if(mode==1){dx*=.55f;dy=0;}
  p[i].dx=(int)lroundf(dx);p[i].dy=(int)lroundf(dy);p[i].tear=false;
  unsigned event=wfx_hash(stable+tick/18);bool glitch=event%100<5;
  p[i].shift=glitch?(int)lroundf(dir*channel*(mode==2?4:1.5f)):0;
  /* Reveal coherent clusters, with a few individual refreshed blocks. */
  float threshold=.78f*((region>>12)&255)/255.f+.22f*r;
  p[i].reveal=blend>=1?1:blend<=0?0:wfx_smooth((blend-threshold+.08f)/.16f);
  p[i].next=p[i].reveal>=.999f;p[i].ghost=smear>0&&!p[i].next;p[i].feedback=smear>0?wfx_clamp(.90f+.035f*strength,0,.985f):0;
  p[i].seed=wfx_hash(stable+tick);(void)noise;
 }
}
static void dm_render(const uint8_t*a,const uint8_t*b,const uint8_t*history,uint8_t*out,const DmBlock*plan,float noise){
 for(int y=0;y<DM_H;y++)for(int x=0;x<DM_W;x++){
  const DmBlock*m=&plan[(y/DM_B)*(DM_W/DM_B)+x/DM_B];int sy=wfx_ic(y+m->dy,DM_H-1),sx=wfx_ic(x+m->dx,DM_W-1);size_t o=3*(y*DM_W+x),q=3*(sy*DM_W+sx);
  unsigned h=noise>0?wfx_hash(m->seed+(uint32_t)x*353u+(uint32_t)y*1193u):0;bool speck=(h&4095)<(unsigned)(noise*12);
  for(int c=0;c<3;c++){
   size_t src=q+c;if(c!=1&&m->shift)src=3*(sy*DM_W+wfx_ic(sx+(c==0?m->shift:-m->shift),DM_W-1))+c;
   /* Feedback advects the previous image; a small residual gently anchors
    * it to the source, not a new random block on every update. */
   float v=m->ghost?(history?history[src]*m->feedback+a[o+c]*(1-m->feedback):a[src]):a[o+c];
   if(b&&m->reveal>0)v=v+(b[o+c]-v)*m->reveal;
   if(noise>0&&m->reveal<.999f)v+=((int)((h>>8)&7)-3)*noise*1.5f;
   if(speck&&m->reveal<.999f)v=v*.65f+((h>>(c*8))&255)*.35f;
   out[o+c]=(uint8_t)wfx_clamp(v+.5f,0,255);
  }
 }
}
#endif
/* Motion uses a slowly changing camera vector; the still part of the
 * envelope is deliberate. Subpixel feedback avoids whole-pixel jumps. */
static float dm_motionEnvelope(float t,int mode){
 if(mode==0)return 1;
 if(mode==2)return 0;
 float cycle=floorf(t/12.f),p=t-cycle*12.f;
 float start=2.f+(wfx_hash((uint32_t)(int)cycle+31u)%200)*.01f;
 return wfx_smooth((p-start)/2.f)*wfx_smooth((10.f-p)/2.f);
}
static int dm_mix8(int a,int b,int f){return (a*(256-f)+b*f+128)>>8;}
static int dm_sample8(const uint8_t *rgb,int x,int y,int dx,int dy,int c){
 int xx=x*256+dx,yy=y*256+dy;xx=wfx_ic(xx,(DM_W-1)*256);yy=wfx_ic(yy,(DM_H-1)*256);
 int ix=xx>>8,iy=yy>>8,fx=xx&255,fy=yy&255,jx=wfx_ic(ix+1,DM_W-1),jy=wfx_ic(iy+1,DM_H-1);
 return dm_mix8(dm_mix8(rgb[3*(iy*DM_W+ix)+c],rgb[3*(iy*DM_W+jx)+c],fx),dm_mix8(rgb[3*(jy*DM_W+ix)+c],rgb[3*(jy*DM_W+jx)+c],fx),fy);
}
/* Common no-channel-split case: share identical sample coordinates across RGB. */
static void dm_sampleRGB(const uint8_t *rgb,int x,int y,int dx,int dy,int quality,int out[3]){
 if(quality){int sx=wfx_ic(x+((dx+128)>>8),DM_W-1),sy=wfx_ic(y+((dy+128)>>8),DM_H-1);const uint8_t*p=rgb+3*(sy*DM_W+sx);for(int c=0;c<3;c++)out[c]=p[c];return;}
 int xx=wfx_ic(x*256+dx,(DM_W-1)*256),yy=wfx_ic(y*256+dy,(DM_H-1)*256);
 int ix=xx>>8,iy=yy>>8,fx=xx&255,fy=yy&255,jx=wfx_ic(ix+1,DM_W-1),jy=wfx_ic(iy+1,DM_H-1);
 const uint8_t*a=rgb+3*(iy*DM_W+ix),*b=rgb+3*(iy*DM_W+jx),*q=rgb+3*(jy*DM_W+ix),*r=rgb+3*(jy*DM_W+jx);
 for(int c=0;c<3;c++)out[c]=dm_mix8(dm_mix8(a[c],b[c],fx),dm_mix8(q[c],r[c],fx),fy);
}
typedef struct {int dx,dy,reveal,feedback,shift;unsigned seed;} DmMotion;
static void dm_motionFieldEx(DmMotion *field,const uint8_t *bands,int count,float time,float blend,int mode,float speed,int motion,int block,int corrupt,float smear,float channel,int stretch,bool advect,float travelX,float travelY){
 int step=block?block:4, width=block?step*stretch:step, nx=(DM_W+width-1)/width,ny=DM_H/step;
 float env=dm_motionEnvelope(time,motion),t=time*.12f;
 float angle=motion==1?(wfx_hash((unsigned)floorf(time/12.f)+345u)&65535)*.000095875f:t;
 float globalX=cosf(angle)*.8f,globalY=sinf(angle)*.42f;
 /* Cache the four column phases; even 2px blocks do not need four trig
  * evaluations per cell. The row phases are evaluated just once per row. */
 float cs[4][DM_W/2],sn[4][DM_W/2];const float freq[4]={7,-4,5,-3};
 for(int x=0;x<nx;x++){float u=(x*width+width/2)/(float)DM_W;for(int k=0;k<4;k++){cs[k][x]=cosf(u*freq[k]);sn[k][x]=sinf(u*freq[k]);}}
 for(int y=0;y<ny;y++){float v=(y*step+step/2)/(float)DM_H,rs[4],rc[4];const float phase[4]={4*v+t,5*v+t,4*v,8*v};for(int k=0;k<4;k++){rs[k]=sinf(phase[k]);rc[k]=cosf(phase[k]);}
 for(int x=0;x<nx;x++){
  int px=wfx_ic(x*width+width/2,DM_W-1),py=y*step+step/2;int gx=x,gy=y;if(advect&&block){gx=(int)floorf((px+travelX)/width);gy=(int)floorf((py+travelY)/step);}unsigned h=advect&&block?wfx_hash((unsigned)(gx/3)*1973u+(unsigned)(gy/2)*7919u+71u):wfx_hash((unsigned)(x+y*nx)*1973u+71u);
  float z=bands[(py/DM_B)*(DM_W/DM_B)+px/DM_B]/(float)(count-1);
  float influence=block?(h%100<(unsigned)corrupt?1.f:0.f):corrupt*.01f;
  float strength=speed*smear*env*(.4f+z*.9f)*influence;
  float dx=(globalX+(advect&&block?0:.45f*(sn[0][x]*rc[0]+cs[0][x]*rs[0])))*strength,dy=(globalY+(advect&&block?0:.25f*(cs[1][x]*rc[1]-sn[1][x]*rs[1])))*strength;
  if(mode==3)dx*=.4f+z;
  if(mode==1){dx*=.6f;dy=0;}
  if(mode==4)dy=0;
  float threshold=.5f+.25f*(sn[2][x]*rc[2]+cs[2][x]*rs[2])+.15f*(cs[3][x]*rc[3]-sn[3][x]*rs[3]);if(block)threshold+=((h>>8&255)/255.f-.5f)*.2f;
  int reveal=(int)lroundf(256*wfx_smooth((blend-threshold+.14f)/.28f));if(blend<=0)reveal=0;if(blend>=1)reveal=256;
  DmMotion*m=&field[y*nx+x];m->dx=(int)lroundf(dx*256);m->dy=(int)lroundf(dy*256);m->reveal=reveal;
  m->feedback=influence>0&&smear>0?250:0;m->seed=h;
  m->shift=(block&&speed>0&&influence>0&&env>.2f&&wfx_hash(h+(unsigned)(time*2))%100<3)?(int)(channel*(mode==2?3:1)*128):0;
 }}
}
static void dm_limitSmear(DmMotion*f,int block,int stretch,int budget,unsigned seed){int step=block?block:4,width=step*(block?stretch:1),count=((DM_W+width-1)/width)*(DM_H/step);int chosen[100],n=0,seen=0;if(budget>100)budget=100;if(budget<1)budget=1;for(int i=0;i<count;i++)if(f[i].feedback){++seen;if(n<budget)chosen[n++]=i;else {unsigned j=wfx_hash(seed+(unsigned)i*7919u)%(unsigned)seen;if(j<(unsigned)budget)chosen[j]=i;}}for(int i=0;i<n;i++){int j=i;while(j>0&&chosen[j-1]>chosen[j]){int v=chosen[j];chosen[j]=chosen[j-1];chosen[j-1]=v;--j;}}int k=0;for(int i=0;i<count;i++)if(k<n&&chosen[k]==i)++k;else f[i].feedback=0;}
static void dm_renderMotionQuality(const uint8_t*a,const uint8_t*b,const uint8_t*history,uint8_t*out,const DmMotion*field,int block,float noise,unsigned tick,int stretch,bool advect,float travelX,float travelY,int quality,bool permanent){
 int step=block?block:4,width=block?step*stretch:step,nx=(DM_W+width-1)/width,ny=DM_H/step;
 int shiftX=advect&&block?(int)floorf(fmodf(travelX,width)):0,shiftY=advect&&block?(int)floorf(fmodf(travelY,step)):0;
 int columns[DM_W],rows[DM_H];
 for(int x=0;x<DM_W;x++)columns[x]=advect&&block?wfx_ic((x+shiftX)/width,nx-1):x/width;
 for(int y=0;y<DM_H;y++)rows[y]=advect&&block?wfx_ic((y+shiftY)/step,ny-1):y/step;
 const uint8_t*base=permanent&&history?history:a;
 for(int y=0;y<DM_H;y++)for(int x=0;x<DM_W;x++){
  int ix=columns[x],iy=rows[y];const DmMotion*m=&field[iy*nx+ix];DmMotion v=*m;
  if(!block){int jx=wfx_ic(ix+1,nx-1),jy=wfx_ic(iy+1,ny-1),fx=(x%step)*256/step,fy=(y%step)*256/step;const DmMotion*n=&field[iy*nx+jx],*q=&field[jy*nx+ix],*r=&field[jy*nx+jx];
   v.dx=dm_mix8(dm_mix8(m->dx,n->dx,fx),dm_mix8(q->dx,r->dx,fx),fy);v.dy=dm_mix8(dm_mix8(m->dy,n->dy,fx),dm_mix8(q->dy,r->dy,fx),fy);v.reveal=dm_mix8(dm_mix8(m->reveal,n->reveal,fx),dm_mix8(q->reveal,r->reveal,fx),fy);
  }
  int o=3*(y*DM_W+x);
  bool feedback=v.feedback&&history&&(quality!=2||((x+y+(int)tick)&1)==0);
  if(!feedback&&(!b||!v.reveal)&&noise<=0){memcpy(out+o,base+o,3);continue;}
  unsigned h=noise>0?wfx_hash(v.seed+(unsigned)x*353u+(unsigned)y*1193u+tick*17u):0;
  int shared[3]={0};if(feedback&&!v.shift)dm_sampleRGB(history,x,y,v.dx,v.dy,quality,shared);
  for(int c=0;c<3;c++){int value=base[o+c];if(feedback){int dx=v.dx+(c==0?v.shift:c==2?-v.shift:0);int old;if(!v.shift)old=shared[c];else if(quality){int sx=wfx_ic(x+((dx+128)>>8),DM_W-1),sy=wfx_ic(y+((v.dy+128)>>8),DM_H-1);old=history[3*(sy*DM_W+sx)+c];}else old=dm_sample8(history,x,y,dx,v.dy,c);value=dm_mix8(value,old,v.feedback);}if(b&&v.reveal)value=dm_mix8(value,b[o+c],v.reveal);if(v.reveal<256&&noise>0){if((h&4095)<(unsigned)(noise*8))value=dm_mix8(value,(h>>(c*8))&255,64);else if(noise>.05f)value+=(int)((h>>8)&3)-1;}out[o+c]=(uint8_t)wfx_ic(value,255);}
 }
}
#ifdef SLWALLFX_LEGACY_TEST
static void dm_renderMotionEx(const uint8_t*a,const uint8_t*b,const uint8_t*h,uint8_t*out,const DmMotion*f,int block,float noise,unsigned tick,int stretch,bool advect,float travelX,float travelY){dm_renderMotionQuality(a,b,h,out,f,block,noise,tick,stretch,advect,travelX,travelY,0,false);}
static void dm_motionField(DmMotion*f,const uint8_t*b,int n,float t,float blend,int mode,float speed,int motion,int block,int corrupt,float smear,float channel){dm_motionFieldEx(f,b,n,t,blend,mode,speed,motion,block,corrupt,smear,channel,1,false,0,0);}
static void dm_renderMotion(const uint8_t*a,const uint8_t*b,const uint8_t*h,uint8_t*out,const DmMotion*f,int block,float noise,unsigned tick){dm_renderMotionEx(a,b,h,out,f,block,noise,tick,1,false,0,0);}
#endif
/* Color-biased clusters: chosen material is much more likely to corrupt.
 * Advected labels use the same sampling offset as the feedback vector. */
static void dm_biasField(DmMotion*f,const uint8_t*labels,int target,int block,int stretch,float tx,float ty,int percent){int step=block?block:4,width=block?step*stretch:step,nx=(DM_W+width-1)/width;for(int y=0;y<DM_H/step;y++)for(int x=0;x<nx;x++){DmMotion*m=&f[y*nx+x];int px=wfx_ic(x*width+width/2+(int)tx,DM_W-1),py=wfx_ic(y*step+step/2+(int)ty,DM_H-1);bool match=labels[(py/DM_B)*(DM_W/DM_B)+px/DM_B]==target;if(!match&&m->seed%100>=(unsigned)(percent/5)){m->feedback=0;m->dx=m->dy=m->shift=0;}}}
/* Directed return: blocks are anchored in the INCOMING palette region. They
 * carry old source pixels from a displaced starting position, then travel to
 * their destination. Shared seeds/timing for both eyes. */
static void dm_returnFrameEx(const uint8_t*a,const uint8_t*b,const uint8_t*history,uint8_t*out,const uint8_t*labels,int target,int block,int stretch,int amount,float progress,float dirX,float dirY,int arrival,int late,int fade,unsigned seed,uint8_t*mask,float spreadRatio){
 if(mask)memset(mask,0,DM_W*DM_H);
 int step=block?block:4,width=step*stretch;float base=wfx_smooth(progress*1.3f);if(progress>=1){memcpy(out,b,DM_N);return;}int mix=(int)(256*base*fade*.01f);for(int i=0;i<DM_N;i++)out[i]=(uint8_t)dm_mix8(a[i],b[i],mix);
 for(int by=0;by<DM_H;by+=step)for(int bx=0;bx<DM_W;bx+=width){int cx=wfx_ic(bx+width/2,DM_W-1),cy=wfx_ic(by+step/2,DM_H-1);if(labels[(cy/DM_B)*(DM_W/DM_B)+cx/DM_B]!=target)continue;unsigned h=wfx_hash(seed+(unsigned)(bx/width/3)*1973u+(unsigned)(by/step/2)*7919u);if(h%100>=(unsigned)amount)continue;
  float duration=.48f+.20f*((h>>8)&255)/255.f;bool delayed=(h>>16)%100<(unsigned)late;float arrive=duration*(1.f-spreadRatio);float resolve=delayed?arrive+(.25f+.74f*((h>>24)&255)/255.f)*(1-arrive):arrive+spreadRatio*((h>>24)&255)/255.f;duration=arrive;bool pass=arrival==1||(arrival==2&&(h&128));if(progress>=resolve)continue;float t=progress/duration;if(pass&&t>1){t=1+(t-1)*.65f;}else t=fminf(t,1);float k=pass?t:wfx_smooth(t);float dist=22+28*((h>>5)&255)/255.f;int ox=(int)lroundf(dirX*dist*(1-k)),oy=(int)lroundf(dirY*dist*(1-k));int sx0=(int)lroundf(dirX*dist),sy0=(int)lroundf(dirY*dist);
  for(int y=0;y<step&&by+y<DM_H;y++)for(int x=0;x<width&&bx+x<DM_W;x++){int dx=bx+x+ox,dy=by+y+oy;if(dx<0||dx>=DM_W||dy<0||dy>=DM_H)continue;int srcX=wfx_ic(bx+x+sx0,DM_W-1),srcY=wfx_ic(by+y+sy0,DM_H-1),o=3*(dy*DM_W+dx),q=3*(srcY*DM_W+srcX);if(mask)mask[dy*DM_W+dx]=1;for(int c=0;c<3;c++)out[o+c]=(uint8_t)(history?dm_mix8(a[q+c],history[o+c],48):a[q+c]);}
 }
}
#ifdef SLWALLFX_LEGACY_TEST
static void dm_returnFrame(const uint8_t*a,const uint8_t*b,const uint8_t*h,uint8_t*out,const uint8_t*labels,int target,int block,int stretch,int amount,float progress,float dx,float dy,int arrival,int late,int fade,unsigned seed,uint8_t*mask){dm_returnFrameEx(a,b,h,out,labels,target,block,stretch,amount,progress,dx,dy,arrival,late,fade,seed,mask,0);}
#endif
/* Desktop-like imprint: pixels that just lost a corrupted region retain
 * previous output. Onion mode blends it; print holds a harder residual. */
static void dm_motionMask(uint8_t*mask,const DmMotion*f,int block,int stretch,bool advect,float tx,float ty){int step=block?block:4,width=step*(block?stretch:1),nx=(DM_W+width-1)/width,ny=DM_H/step;int sx=advect&&block?(int)floorf(fmodf(tx,width)):0,sy=advect&&block?(int)floorf(fmodf(ty,step)):0;for(int y=0;y<DM_H;y++)for(int x=0;x<DM_W;x++)mask[y*DM_W+x]=f[wfx_ic((y+sy)/step,ny-1)*nx+wfx_ic((x+sx)/width,nx-1)].feedback>0;}
static void dm_applyTrail(uint8_t*out,const uint8_t*history,const uint8_t*mask,int mode,int strength,uint8_t*trail,bool update){if(!history||!mode||!strength)return;for(int i=0;i<DM_W*DM_H;i++){int a=trail[i],active=mask[i];if(update){if(active)a=255;else a=a>(mode==1?9:24)?a-(mode==1?9:24):0;trail[i]=(uint8_t)a;}if(!active&&a){int mix=a*strength/100;if(mode==1&&mix>20)mix=256;for(int c=0;c<3;c++)out[3*i+c]=(uint8_t)dm_mix8(out[3*i+c],history[3*i+c],mix);}}}
#define LF_MODES 13
#define LX_MAX 29
#define LY_MAX 21
#define LF_PI 3.14159265358979f
typedef struct {float x,y,z,shade;} LfVertex;
/* A real parametric tube for tunnel modes, deformed heightfields for others.
 * Projected coordinates are shared; each eye receives a continuous z offset. */
/* Noncentral, traveling heightfields. Each mode shares the bounded grid. */
static float lf_landscape(int mode,float U,float V,float t,float wave,float drift){
 float x=U+.15f*drift*sinf(t*.29f),y=V+.12f*drift*cosf(t*.21f),z=0;
 switch(mode){
 case 5: z=.46f*sinf(4*x+1.4f*cosf(2*y-t*.3f)+t*.65f)+.28f*cosf(5*y+2*x-t*.43f)+.13f*sinf(9*x-3*y+t*.32f);break;
 case 6: z=.52f*sinf(4*x+3*y+1.9f*sinf(y*3-t*.35f)+t*.6f)+.18f*cosf(8*x-2*y-t*.4f);break;
 case 7: {float a=x-.65f*sinf(t*.19f),b=y-.5f*cosf(t*.23f),c=x+.65f*cosf(t*.17f),d=y+.55f*sinf(t*.31f);z=.36f*cosf(9*sqrtf(a*a+b*b)-t*1.6f)+.36f*cosf(11*sqrtf(c*c+d*d)-t*1.2f);break;}
 case 8: z=.45f*(1-2*fabsf(sinf(5*x+2*y+t*.45f)))+.28f*(1-2*fabsf(sinf(5*y-3*x-t*.37f)));break;
 case 9: z=.46f*sinf(3.8f*x+2.2f*cosf(3*y+t*.27f)+t*.4f)+.25f*cosf(5*y-2*x-t*.33f);break;
 case 10: {float q=x*5.f,s=y*5.77f;int row=(int)floorf(s+.5f);int col=(int)floorf(q-(row&1)*.5f+.5f);float cx=col+(row&1)*.5f;z=.55f*sinf(cx*1.1f+row*.7f+t*.6f)+.18f*cosf(row*1.4f-cx*.6f-t*.41f);break;}
 case 11: z=.5f*sinf(3*x+2*y+t*.52f)+.23f*cosf(6*y+2*sinf(3*x-t*.3f));break;
 case 12: {float q=x*3.4f,s=y*3.4f;int ix=(int)floorf(q),iy=(int)floorf(s);float best=1e9f,next=1e9f;unsigned cell=0;for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++){unsigned h=wfx_hash((uint32_t)(ix+i)*1973u+(uint32_t)(iy+j)*7919u+47u);float px=ix+i+.2f+.6f*(h&255)/255.f+.13f*sinf(t*.3f+(h&31)),py=iy+j+.2f+.6f*((h>>8)&255)/255.f+.13f*cosf(t*.27f+((h>>16)&31));float dx=q-px,dy=s-py,ds=dx*dx+dy*dy;if(ds<best){next=best;best=ds;cell=h;}else if(ds<next)next=ds;}z=.44f*sinf((cell&255)*.04f+t*.4f)*wfx_smooth((next-best)*2.2f);break;}
 }return z*wave;
}
static void lf_grid(LfVertex*v,int nx,int ny,int mode,float t,float wave,float drift){for(int j=0;j<ny;j++)for(int i=0;i<nx;i++){float u=i/(float)(nx-1),w=j/(float)(ny-1);LfVertex*p=&v[j*nx+i];float x,y,z;if(mode==1){float a=u*2*LF_PI;float rr=30+170*powf(fabsf(2*w-1),1.7f);float cx=35+330*w+24*drift*sinf(t*.36f),cy=120+wave*38*sinf(w*LF_PI*2+t*.65f);float twist=a+.65f*wave*sinf(w*6+t);x=cx+rr*.38f*cosf(twist);y=cy+rr*.85f*sinf(twist);z=.8f*cosf(twist)*(rr/200)-.7f*(1-fabsf(2*w-1));}else if(mode==0||mode==4){float a=u*2*LF_PI+(mode==4?1.7f*w:0)+.35f*wave*sinf(t+w*5);float r=(18+226*w*w)*(1+.13f*wave*sinf(a*3+t+w*6));float cx=200+drift*24*sinf(t*.43f+w*3)+wave*(mode==1?75:35)*sinf(w*4.7f+t*.6f);float cy=120+drift*18*cosf(t*.37f+w*4)+wave*(mode==1?48:24)*cosf(w*4+t*.5f);x=cx+r*cosf(a);y=cy+r*.74f*sinf(a);z=-1.1f+1.9f*w+.16f*wave*sinf(a*2+t);}else{float U=2*u-1,V=2*w-1;float r2=(U-.22f*drift*sinf(t*.4f))*(U-.22f*drift*sinf(t*.4f))+(V-.18f*drift*cosf(t*.37f))*(V-.18f*drift*cosf(t*.37f));z=mode>=5?lf_landscape(mode,U,V,t,wave,drift):mode==2?-.95f*expf(-r2*5)+.16f*wave*sinf(U*5+V*4+t):.55f*wave*sinf(U*4+t+cosf(V*3-t*.6f))+.25f*wave*cosf(V*5-t);x=200+U*220*(1+.13f*z);y=120+V*140*(1+.13f*z)+z*35;}
*p=(LfVertex){x,y,z,0};}for(int j=0;j<ny;j++)for(int i=0;i<nx;i++){LfVertex*p=&v[j*nx+i];bool ring=mode<2||mode==4;const LfVertex*a=&v[j*nx+(i?i-1:ring?nx-2:i)],*b=&v[j*nx+(i+1<nx?i+1:ring?1:i)],*c=&v[(j?j-1:j)*nx+i],*d=&v[(j+1<ny?j+1:j)*nx+i];float ax=(b->x-a->x)/160,ay=(b->y-a->y)/160,az=b->z-a->z,bx=(d->x-c->x)/160,by=(d->y-c->y)/160,bz=d->z-c->z;float X=ay*bz-az*by,Y=az*bx-ax*bz,Z=ax*by-ay*bx;float mag=sqrtf(X*X+Y*Y+Z*Z);float edge=mag>1e-6f?1-fabsf(Z)/mag:0;p->shade=wfx_clamp(edge,0,1);}}
#endif
