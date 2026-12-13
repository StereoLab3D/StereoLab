#ifndef SLFLAKE_MATH_H
#define SLFLAKE_MATH_H
#include <stdint.h>
#include <stdbool.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>
/* Hexagonal-neighbor triangular lattice: vertical and +/-30 degree edges.
 * A multisource breadth-first forest models shortest edge paths to random
 * seed sites. Fixed seed + signed phase = deterministic playback/rewind. */
#define FL_W 432
#define FL_H 256
#define FL_PAD_Y 8
#define FL_PAD 16
#define FL_TW 512
#define FL_TH 256
#define FL_LEVELS 7
#define FL_MAX 5600
#define FL_BYTES (FL_TW*FL_TH/2)
#define FL_MODES 7
static float fl_zoom=1.f;
static bool fl_gradient=false,fl_connected=false,fl_transfer=false,fl_drift=false;
static int fl_pixelSize=3,fl_fresh=25;
static bool fl_evolve=true,fl_reverseDeath=true;
static int fl_middleSpread=0;
static float fl_evolution=0;
static const float *fl_delayNext=NULL;
typedef struct {float x,y,ex,ey,z,ez;int colorDepth;} FlLink;
static FlLink fl_links[FL_MAX];static int fl_linkCount;
static const char *const fl_names[FL_MODES]={"Cube snowflake","Alpha grid","Noiseflake","Pixel fractal","Signal scan","Bloom","Depth cascade"};
typedef struct {int16_t x,y,parent;uint16_t distance;uint8_t depth,keep;float cube,noise,pixel,random;} FlNode;
typedef struct {FlNode n[FL_MAX];int16_t queue[FL_MAX];int count,cols,rows,spacing,maxDistance;uint32_t seed;} FlGraph;
static uint32_t fl_hash(uint32_t v){v^=v>>16;v*=0x7feb352du;v^=v>>15;v*=0x846ca68bu;return v^(v>>16);}
static float fl_unit(uint32_t v){return (fl_hash(v)>>8)*(1.f/16777216.f);}
static float fl_clamp(float x,float a,float b){return x<a?a:x>b?b:x;}
static float fl_smooth(float x){x=fl_clamp(x,0,1);return x*x*(3-2*x);}
static float fl_mix(float a,float b,float t){return a+(b-a)*t;}
static float fl_noise(float x,float y,uint32_t seed){int ix=(int)floorf(x),iy=(int)floorf(y);float fx=fl_smooth(x-ix),fy=fl_smooth(y-iy);uint32_t a=(uint32_t)ix*0x85ebca6bu+(uint32_t)iy*0x9e3779b9u+seed;return fl_mix(fl_mix(fl_unit(a),fl_unit(a+0x85ebca6bu),fx),fl_mix(fl_unit(a+0x9e3779b9u),fl_unit(a+0x9e3779b9u+0x85ebca6bu),fx),fy);}
static float fl_fbm(float x,float y,uint32_t seed){return .60f*fl_noise(x,y,seed)+.28f*fl_noise(x*2.03f,y*2.03f,seed+41)+.12f*fl_noise(x*4.13f,y*4.13f,seed+71);}
/* AE-inspired phase field: high-contrast, domain-warped noise plus a
 * mosaic timing mask. Quantize the timing, NOT the branch geometry.
 * A smooth ridge component keeps long coherent veins of dense branches.
 * All evaluations occur during graph/delay construction, not each frame. */
static float fl_organicField(float x,float y,uint32_t seed){
 float u=x/64.f,v=y/64.f;
 float wx=fl_fbm(u*.68f,v*.68f,seed+121)-.5f;
 float wy=fl_fbm(u*.68f,v*.68f,seed+313)-.5f;
 return fl_fbm(u+1.8f*wx,v+1.8f*wy,seed+91);
}
static float fl_pixelField(float x,float y,uint32_t seed){
 float block=8.f*fl_pixelSize;
 float cx=(floorf(x/block)+.5f)*block,cy=(floorf(y/block)+.5f)*block;
 float coarse=fl_organicField(cx,cy,seed);
 float vein=1.f-fabsf(2.f*fl_organicField(x,y,seed+167)-1.f);
 /* Similar to contrast/levels on a grayscale timing map. Keep a little
  * continuous variation so dense paths cross mosaic boundaries. */
 return fl_clamp(.5f+(coarse-.5f)*1.85f+(vein-.65f)*.48f,0.f,1.f);
}
/* Isometric rhombus grid; three face values, as in the grayscale reference.
 * Coordinates are transformed into two +/-30 degree axes, then split. */
static float fl_cube(float x,float y){float u=(x*.57735027f+y)/48.f,v=(x*.57735027f-y)/48.f;int i=(int)floorf(u),j=(int)floorf(v);float a=u-i,b=v-j;int face=((i-j)%3+3)%3;if(a+b>1.f)face=(face+1)%3;return face*.5f;}
static int fl_neighbor(const FlGraph*g,int k,int d){int x=k%g->cols,y=k/g->cols;static const int dx[6]={0,1,1,0,-1,-1};int dy[6]={-1,(x&1)-1,x&1,1,x&1,(x&1)-1};x+=dx[d];y+=dy[d];return x<0||y<0||x>=g->cols||y>=g->rows?-1:y*g->cols+x;}
/* Strong pull to center; branching only moves one depth level at a time. */
static int fl_childDepth(int parent,unsigned roll,int chance){int toward=chance,away=chance;if(parent!=3){toward=chance+(parent<2||parent>4?25:10);away=chance/(parent<2||parent>4?5:2);}if(parent==3)return roll<(unsigned)chance?2:roll<(unsigned)(2*chance)?4:3;int dir=parent<3?1:-1;if(roll<(unsigned)toward)return parent+dir;if(roll<(unsigned)(toward+away)&&parent-dir>=0&&parent-dir<7)return parent-dir;return parent;}
static void fl_buildMixedFields(FlGraph*g,uint32_t seed,uint32_t freshSeed,int fresh,int spacing,int density,int chance,bool loopFields){
 memset(g,0,sizeof *g);g->seed=seed;g->spacing=spacing;float sx=spacing*.8660254f;g->cols=(int)ceilf((FL_W+spacing*2)/sx)+1;g->rows=(FL_H+spacing*2)/spacing+2;g->count=g->cols*g->rows;if(g->count>FL_MAX){g->count=0;return;}
 int head=0,tail=0;unsigned rootCut=7u; /* ~7% seeds, spread through a hashed lattice. */
 for(int k=0;k<g->count;k++){FlNode*n=&g->n[k];int x=k%g->cols,y=k/g->cols;n->x=(int)lroundf(x*sx)-spacing;n->y=y*spacing+(x&1)*spacing/2-spacing;n->parent=-1;n->distance=65535;n->depth=3;uint32_t h=fl_hash(seed+(uint32_t)k*0x9e3779b9u);n->random=fl_unit(h+1);n->keep=fl_hash(h+4)%100<(unsigned)density;n->cube=fl_cube(n->x,n->y);if(loopFields){n->noise=fl_organicField(n->x,n->y,seed);n->pixel=fl_pixelField(n->x,n->y,seed);}if(h%100<rootCut){n->distance=0;g->queue[tail++]=k;n->keep=1;}}
 if(!tail){g->n[0].distance=0;g->n[0].keep=1;g->queue[tail++]=0;}
 while(head<tail){int k=g->queue[head++];FlNode*n=&g->n[k];unsigned start=fl_hash(seed+(unsigned)k)%6;for(int d=0;d<6;d++){int j=fl_neighbor(g,k,(start+d)%6);if(j<0||g->n[j].distance!=65535)continue;g->n[j].distance=n->distance+1;g->queue[tail++]=j;}}
 /* Choose a shortest parent using locally coherent direction preference,
  * instead of BFS visitation order. This gives clusters of parallel ribs. */
 for(int i=0;i<tail;i++){int k=g->queue[i];FlNode*n=&g->n[k];if(!n->distance)continue;uint32_t choice=fl_hash(freshSeed+(uint32_t)k*41u)%100<(unsigned)fresh?freshSeed:seed;int preferred=(int)(fl_noise(n->x/35.f,n->y/35.f,choice+13)*6)%6;int best=-1;unsigned score=0;for(int d=0;d<6;d++){int j=fl_neighbor(g,k,d);if(j<0||g->n[j].distance+1!=n->distance)continue;unsigned s=fl_hash(choice+(uint32_t)k*31u+d)%100+(d==preferred?95:0);if(best<0||s>score){best=j;score=s;}}n->parent=best;if(best>=0)n->depth=fl_childDepth(g->n[best].depth,fl_hash(seed+(uint32_t)k*17u+44)%100,chance);if(n->distance>g->maxDistance)g->maxDistance=n->distance;}
}
static void fl_buildMixed(FlGraph*g,uint32_t seed,uint32_t freshSeed,int fresh,int spacing,int density,int chance){fl_buildMixedFields(g,seed,freshSeed,fresh,spacing,density,chance,true);}
static void fl_build(FlGraph*g,uint32_t seed,int spacing,int density,int chance){fl_buildMixed(g,seed,seed,0,spacing,density,chance);}
static float fl_phase(float phase){return phase-floorf(phase);}
/* Local phase offsets, shared by loop and continuous. No linear sweep
 * except the explicitly directional Signal Scan mode. */
static float fl_offset(const FlNode*n,int mode,float noise,float pixel,bool vary,float variation){
 float offset=0;
 switch(mode){case 0:offset=.82f*noise;break;case 1:offset=.68f*n->cube;break;case 2:offset=.92f*noise;break;case 3:offset=.92f*pixel;break;case 4:offset=.8f*fl_clamp(n->x/(float)FL_W,0,1);break;case 5:offset=.75f*noise;break;case 6:offset=.65f*noise;break;}
 if(vary&&mode!=4)offset+=.08f*(variation-.5f);
 return fl_clamp(offset,0,.98f);
}
static float fl_loopOffset(const FlNode*n,int mode,bool vary){return fl_offset(n,mode,n->noise,n->pixel,vary,n->random);}
static float fl_growthStart(const FlGraph*g,const FlNode*n,int mode){
 float arrival=.13f*n->distance/(g->maxDistance?g->maxDistance:1);
 if(mode==5)arrival*=1.9f;
 if(mode==6)arrival+=.035f*n->depth;
 /* Pixel mode retains full-grown ribs longer, contrasting with its
  * open dotted regions. Preserve the user growth/shrink settings. */
 if(mode==3)arrival*=.55f;
 return .08f+arrival;
}
static float fl_growthAmount(const FlGraph*g,const FlNode*n,float local,int mode,float grow,float shrink){
 float start=fl_growthStart(g,n,mode);
 return fl_clamp(fminf(fl_smooth((local-start)/grow),fl_smooth((.92f-local)/shrink)),0,1);
}
static unsigned fl_morton(int x,int y){static const unsigned spread[8]={0,1,4,5,16,17,20,21};return spread[x&7]|(spread[y&7]<<1);}
static void fl_pixel(uint8_t*p,int x,int y){if((unsigned)x>=FL_W||(unsigned)y>=FL_H)return;static const unsigned char xm[8]={0,1,4,5,16,17,20,21},ym[8]={0,2,8,10,32,34,40,42};unsigned off=((y>>3)*(FL_TW/8)+(x>>3))*64+xm[x&7]+ym[y&7];p[off>>1]|=(uint8_t)(15u<<((off&1)*4));}
static unsigned fl_xoff[FL_W],fl_yoff[FL_H];static bool fl_offsetsReady=false,fl_optimized=true;
static void fl_prepareOffsets(void){if(fl_offsetsReady)return;for(int x=0;x<FL_W;x++)fl_xoff[x]=(x>>3)*64+fl_morton(x&7,0);for(int y=0;y<FL_H;y++)fl_yoff[y]=(y>>3)*(FL_TW/8)*64+fl_morton(0,y&7);fl_offsetsReady=true;}
static void fl_dot(uint8_t*p,int x,int y,int r){
 if(!fl_optimized||r>2||r<0){for(int dy=-r;dy<=r;dy++)for(int dx=-r;dx<=r;dx++)if(dx*dx+dy*dy<=r*r+(r?1:0))fl_pixel(p,x+dx,y+dy);return;}
 fl_prepareOffsets();static const int span[3][5]={{0,0,0,0,0},{0,1,1,1,0},{1,2,2,2,1}};
 for(int dy=-r;dy<=r;dy++){int yy=y+dy;if((unsigned)yy>=FL_H)continue;int k=span[r][dy+2],lo=x-k,hi=x+k;if(lo<0)lo=0;if(hi>=FL_W)hi=FL_W-1;unsigned row=fl_yoff[yy];for(int xx=lo;xx<=hi;xx++){unsigned off=row+fl_xoff[xx];p[off>>1]|=(uint8_t)(15u<<((off&1)*4));}}
}
static void fl_line(uint8_t*p,int x,int y,int ex,int ey,int r){int dx=abs(ex-x),sx=x<ex?1:-1,dy=-abs(ey-y),sy=y<ey?1:-1,err=dx+dy;for(;;){fl_dot(p,x,y,r);if(x==ex&&y==ey)break;int e=2*err;if(e>=dy){err+=dy;x+=sx;}if(e<=dx){err+=dx;y+=sy;}}}
/* Transfer mode reveals from the parent, then retracts the tail toward the
 * child. No free-standing birth dot: fresh branches still have an edge. */
static int fl_displayDepth(const FlNode*n){if(n->depth!=3||!fl_middleSpread)return n->depth;unsigned h=fl_hash((uint32_t)n->x*1973u+(uint32_t)n->y*7919u+41u);return h%100<(unsigned)fl_middleSpread?3+((h&256)?1:-1)*(1+((h>>12)&1)):3;}
static void fl_rasterNode(const FlGraph*g,uint8_t*p,int k,float a,int width,float progress,bool dying){
 const FlNode*n=&g->n[k];if(!n->keep)return;if(fl_zoom>1.001f&&!fl_drift){const FlNode*q=n->parent>=0?&g->n[n->parent]:n;float hx=200/fl_zoom+42,hy=120/fl_zoom+42;if((n->x<FL_W*.5f-hx&&q->x<FL_W*.5f-hx)||(n->x>FL_W*.5f+hx&&q->x>FL_W*.5f+hx)||(n->y<FL_H*.5f-hy&&q->y<FL_H*.5f-hy)||(n->y>FL_H*.5f+hy&&q->y>FL_H*.5f+hy))return;}int radius=(width-1)/2;int nd=fl_displayDepth(n);bool moved=nd!=n->depth;uint8_t*layer=p+n->depth*FL_BYTES;
 if(!fl_transfer){if(a>.025f||n->random<.18f||n->distance==0){if(moved&&fl_linkCount<FL_MAX)fl_links[fl_linkCount++]=(FlLink){n->x,n->y,n->x,n->y,nd,nd,3};else fl_dot(layer,n->x,n->y,a>.1f?radius:0);}}
 if(n->parent<0){if(fl_transfer&&a>.05f){if(moved&&fl_linkCount<FL_MAX)fl_links[fl_linkCount++]=(FlLink){n->x,n->y,n->x,n->y,nd,nd,3};else fl_dot(layer,n->x,n->y,radius);}return;}
 if(a<=.015f)return;
 const FlNode*q=&g->n[n->parent];
 float start=fl_transfer?(progress>.5f?1-a:0):1-a,end=fl_transfer?(progress>.5f?1:a):1;
 /* Growth remains unchanged; retreat toward the lower screen endpoint. */
 if(fl_reverseDeath&&dying&&q->y!=n->y){if(q->y>n->y){start=0;end=a;}else{start=1-a;end=1;}}
 float x=q->x+(n->x-q->x)*start,y=q->y+(n->y-q->y)*start,ex=q->x+(n->x-q->x)*end,ey=q->y+(n->y-q->y)*end;
 int qd=fl_displayDepth(q);float z=fl_connected?qd+(nd-qd)*start:nd,ez=fl_connected?qd+(nd-qd)*end:nd;
 if((moved||(fl_connected&&qd!=nd))&&fl_linkCount<FL_MAX){fl_links[fl_linkCount++]=(FlLink){x,y,ex,ey,z,ez,moved?3:-1};return;}
 fl_line(layer,(int)lroundf(x),(int)lroundf(y),(int)lroundf(ex),(int)lroundf(ey),radius);
}
static void fl_raster(const FlGraph*g,uint8_t*p,float phase,int mode,float grow,float shrink,bool vary,int width){
 memset(p,0,FL_BYTES*FL_LEVELS);fl_linkCount=0;
 for(int k=0;k<g->count;k++){const FlNode*n=&g->n[k];if(!n->keep)continue;float local=fl_phase(phase-fl_loopOffset(n,mode,vary));fl_rasterNode(g,p,k,fl_growthAmount(g,n,local,mode,grow,shrink),width,local,local>=.92f-shrink&&(.92f-local)/shrink<=(local-fl_growthStart(g,n,mode))/grow);}
}
/* Each region has a stable, seed-dependent time offset. At its own quiet
 * point it switches to the next deterministic forest. Two forests suffice,
 * even in reverse; never allocate history or reset the whole screen. */
static uint32_t fl_epochSeed(uint32_t seed,int64_t epoch){uint64_t e=(uint64_t)epoch;return fl_hash(seed^fl_hash((uint32_t)e)^fl_hash((uint32_t)(e>>32)+0x8da6b343u));}
static float fl_regionDelay(const FlNode*n,int mode,uint32_t seed,bool vary){
 float noise=0,pixel=0;
 if(mode==0||mode==2||mode==5||mode==6)noise=fl_organicField(n->x,n->y,seed);
 if(mode==3)pixel=fl_pixelField(n->x,n->y,seed);
 return fl_offset(n,mode,noise,pixel,vary,vary?fl_noise(n->x/34.f,n->y/34.f,seed+22):.5f);
}
static void fl_delays(const FlGraph*g,float*delays,int mode,uint32_t seed,bool vary){for(int k=0;k<g->count;k++)delays[k]=fl_regionDelay(&g->n[k],mode,seed,vary);}
/* Smoothly morph between seeded timing fields over one and a half growth cycles.
 * No per-frame fractal evaluation; the two endpoint maps are cached. */
static void fl_evolvingDelays(const FlGraph*g,float*delays,int mode,uint32_t seed,bool vary,int64_t epoch){
 uint32_t key=fl_epochSeed(seed,epoch);for(int k=0;k<g->count;k++){float base=fl_regionDelay(&g->n[k],mode,seed,vary);delays[k]=mode==4?base:fl_mix(base,fl_regionDelay(&g->n[k],mode,key,vary),.75f);}}

static void fl_rasterContinuous(const FlGraph*previous,const FlGraph*current,const float*delays,uint8_t*p,double phase,int mode,float grow,float shrink,int width){
 memset(p,0,FL_BYTES*FL_LEVELS);fl_linkCount=0;float f=(float)(phase-floor(phase));
 for(int k=0;k<current->count;k++){float local=f-(fl_delayNext?fl_mix(delays[k],fl_delayNext[k],fl_evolution):delays[k]);const FlGraph*g=local<0?previous:current;if(local<0)local+=1;const FlNode*n=&g->n[k];
  if(!n->keep||local<=.025f||local>=.975f)continue;
  float a=fl_growthAmount(g,n,local,mode,grow,shrink);
  /* Hide even residual dots around a local turnover, so a depth/parent
   * change cannot visibly pop at that boundary. */
  fl_rasterNode(g,p,k,a,width,local,local>=.92f-shrink&&(.92f-local)/shrink<=(local-fl_growthStart(g,n,mode))/grow);
 }
}
#endif
