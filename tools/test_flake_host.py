#!/usr/bin/env python3
"""Exercise the actual deterministic geometry and packed stereo masks."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
code=r'''
#include <assert.h>
#include <stdio.h>
#include <time.h>
#include "slflake_math.h"
static size_t coverage(const uint8_t*p){size_t n=0;for(size_t i=0;i<FL_BYTES*FL_LEVELS;i++){assert(p[i]==0||p[i]==15||p[i]==240||p[i]==255);n+=(p[i]&15)!=0;n+=(p[i]>>4)!=0;}return n;}
int main(void){
 (void)fl_gradient;(void)fl_evolve;(void)fl_drift;(void)fl_fresh;
 FlGraph *g=malloc(sizeof *g),*h=malloc(sizeof *h);float*delays=malloc(FL_MAX*sizeof *delays);size_t bytes=FL_BYTES*FL_LEVELS;uint8_t*a=malloc(bytes),*b=malloc(bytes);assert(g&&h&&delays&&a&&b);
 for(int spacing=6;spacing<=14;spacing++){
  fl_build(g,1,spacing,90,15);fl_build(h,1,spacing,90,15);assert(g->count>0&&g->count<=FL_MAX&&!memcmp(g,h,sizeof *g));
  int levels[7]={0};for(int k=0;k<g->count;k++){const FlNode*n=&g->n[k];assert(n->depth<7&&n->distance!=65535);levels[n->depth]++;if(n->parent>=0){assert(n->parent<g->count&&abs(n->depth-g->n[n->parent].depth)<=1&&n->distance==g->n[n->parent].distance+1);bool adjacent=false;for(int d=0;d<6;d++)adjacent|=fl_neighbor(g,k,d)==n->parent;assert(adjacent);}else assert(n->distance==0&&n->depth==3);}assert(levels[3]>levels[0]+levels[6]);
 }
 fl_build(g,9,6,90,15);fl_build(h,10,6,90,15);assert(memcmp(g,h,sizeof *g));
 for(int mode=0;mode<FL_MODES;mode++){
  fl_raster(g,a,.4f,mode,.26f,.24f,true,1);size_t thin=coverage(a);assert(thin>0);
  fl_raster(g,a,.4f,mode,.26f,.24f,true,3);size_t mid=coverage(a);assert(mid>thin);
  fl_raster(g,a,.4f,mode,.26f,.24f,true,5);assert(coverage(a)>mid);
  fl_raster(g,a,.25f,mode,.26f,.24f,true,3);fl_raster(g,b,1.25f,mode,.26f,.24f,true,3);assert(!memcmp(a,b,bytes));
  fl_delays(g,delays,mode,123,true);fl_rasterContinuous(h,g,delays,a,.4,mode,.26f,.24f,3);assert(coverage(a)>0);fl_rasterContinuous(h,g,delays,b,.4,mode,.26f,.24f,3);assert(!memcmp(a,b,bytes));
 }
 /* Transfer must no longer inject a directional ramp into the mask. */
 for(int mode=0;mode<FL_MODES;mode++){
  for(int k=0;k<g->count;k+=17){fl_transfer=false;float a0=fl_regionDelay(&g->n[k],mode,123,true);fl_transfer=true;assert(a0==fl_regionDelay(&g->n[k],mode,123,true));assert(a0>=0&&a0<=.98f);}
 }
 fl_transfer=false;
 /* Seeded organic delays vary in both directions, unlike Signal Scan. */
 FlNode n={0};n.x=100;n.y=40;float y0=fl_regionDelay(&n,3,123,false);n.y=180;assert(fabsf(y0-fl_regionDelay(&n,3,123,false))>.001f);n.y=40;assert(y0==fl_regionDelay(&n,3,123,false));
 fl_evolvingDelays(g,delays,3,123,true,0);float oldDelay=delays[0];fl_evolvingDelays(g,delays,3,123,true,1);assert(fabsf(oldDelay-delays[0])>.00001f);fl_connected=true;fl_transfer=true;fl_raster(g,a,.4f,1,.26f,.24f,true,3);assert(fl_linkCount>0);for(int i=0;i<fl_linkCount;i++){assert(fabsf(fl_links[i].z-fl_links[i].ez)<=1.001f);assert(fl_links[i].z>=0&&fl_links[i].ez<=6);}
 fl_buildMixed(g,42,100,0,9,90,15);fl_buildMixed(h,42,200,0,9,90,15);assert(!memcmp(g,h,sizeof *g));fl_buildMixed(h,42,200,100,9,90,15);assert(memcmp(g,h,sizeof *g));fl_connected=false;fl_transfer=false;
 /* Continuous field construction must preserve geometry and rendered masks. */
 fl_buildMixed(g,42,200,60,9,90,15);fl_buildMixedFields(h,42,200,60,9,90,15,false);
 for(int mode=0;mode<FL_MODES;mode++){
  fl_delays(g,delays,mode,123,true);fl_rasterContinuous(g,g,delays,a,.4,mode,.26f,.24f,3);
  fl_delays(h,delays,mode,123,true);fl_rasterContinuous(h,h,delays,b,.4,mode,.26f,.24f,3);assert(!memcmp(a,b,bytes));
 }
 for(int k=0;k<g->count;k++){h->n[k].noise=g->n[k].noise;h->n[k].pixel=g->n[k].pixel;}assert(!memcmp(g,h,sizeof *g));
 assert(fl_epochSeed(123,-1)!=fl_epochSeed(123,0)&&fl_epochSeed(123,0)!=fl_epochSeed(123,1));
 /* Verify optimized stamp matches the old implementation at interior and edges. */
 for(int r=0;r<=2;r++)for(int y=-2;y<FL_H+2;y+=7)for(int x=-2;x<FL_W+2;x+=9){memset(a,0,FL_BYTES);memset(b,0,FL_BYTES);fl_dot(a,x,y,r);for(int dy=-r;dy<=r;dy++)for(int dx=-r;dx<=r;dx++)if(dx*dx+dy*dy<=r*r+(r?1:0))fl_pixel(b,x+dx,y+dy);assert(!memcmp(a,b,FL_BYTES));}
 memset(a,0,bytes);fl_dot(a,4,5,0);assert(coverage(a)==1);fl_dot(a,-50,-50,5);assert(coverage(a)==1);
 fl_build(g,12,9,90,15);fl_delays(g,delays,3,12,true);for(int w=1;w<=5;w+=2){fl_optimized=false;fl_rasterContinuous(g,g,delays,a,.52,3,.26f,.24f,w);fl_optimized=true;fl_rasterContinuous(g,g,delays,b,.52,3,.26f,.24f,w);assert(!memcmp(a,b,bytes));}
 for(int o=0;o<2;o++){fl_optimized=o!=0;clock_t start=clock();for(int i=0;i<100;i++)fl_rasterContinuous(g,g,delays,b,.1+i*.007,3,.26f,.24f,3);printf("%s raster benchmark: %.3f ms/update\n",o?"Optimized":"Original",1000.0*(clock()-start)/CLOCKS_PER_SEC/100);}
 free(g);free(h);free(delays);free(a);free(b);puts("PASS: all seven timing modes, deterministic seeds, bounded lattice, centered one-step depth, crisp line widths, loop and continuous masks");
}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'test.c';p.write_text(code);exe=Path(d)/'test';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-I',str(root/'source'),str(p),'-lm','-o',str(exe)],check=True);subprocess.run([str(exe)],check=True)
