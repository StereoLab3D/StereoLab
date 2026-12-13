#!/usr/bin/env python3
"""Compile the actual swirl renderer with desktop texture/input shims."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
code=r'''
#define SL_LEGACY_RENDER_TEST 1
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <assert.h>
#include <math.h>
typedef uint8_t u8;typedef uint32_t u32;typedef uint64_t u64;
#define linearAlloc malloc
#define linearFree free
#define GPU_RGBA8 0
#define GPU_A4 1
#define GPU_NEAREST 0
#define GPU_LINEAR 1
#define KEY_B 1
#define KEY_A 2
#define KEY_DUP 4
#define KEY_DDOWN 8
#define KEY_DLEFT 16
#define KEY_DRIGHT 32
#define KEY_X 64
typedef struct{unsigned char*data;size_t n;} C3D_Tex;
typedef struct{unsigned short w,h;float l,t,r,b;}Tex3DS_SubTexture;
typedef struct{C3D_Tex*tex;const Tex3DS_SubTexture*sub;} C2D_Image;
static bool C3D_TexInit(C3D_Tex*t,int w,int h,int fmt){t->n=fmt==GPU_A4?w*h/2:w*h*4;t->data=malloc(t->n);return t->data!=NULL;}
static void C3D_TexDelete(C3D_Tex*t){free(t->data);t->data=NULL;}
static void C3D_TexUpload(C3D_Tex*t,void*p){memcpy(t->data,p,t->n);}
#define C3D_TexSetFilter(...) ((void)0)
static u64 now=100;static bool sliceClock=false;static u64 osGetTime(void){return sliceClock?now++:now;}
static float slider=0;static float osGet3DSliderState(void){return slider;}
static bool slpng_showFrame=false,slpng_offscreenClip=true;static float slsocial_frameZoom=1,slsocial_frameAlpha=1;
static bool slbm_auto=true,slbm_transitions=true;static float slbm_cycleSeconds=90,slbm_transitionSeconds=20,slsocial_flatten=1,slpng_depthStrength=1,slpng_logoDepth=3;
#define slbm_save() ((void)0)
#define slpng_saveClip() ((void)0)
#define C2D_Color32(r,g,b,a) ((u32)(r)|((u32)(g)<<8)|((u32)(b)<<16)|((u32)(a)<<24))
#define C2D_DrawRectSolid(...) ((void)0)
#define printTextZ(...) ((void)0)
typedef struct{u32 color;float blend;} C2D_ImageTint;
static void C2D_PlainImageTint(C2D_ImageTint*t,u32 color,float blend){t->color=color;t->blend=blend;}
static float drawX[3];static int drawCount;
static void C2D_DrawImageAt(C2D_Image im,float x,float y,float z,void*p,float sx,float sy){assert(im.tex&&im.sub&&sx>0&&sx==sy);if(drawCount<3)drawX[drawCount]=x;drawCount++;}
#define C2D_DrawLine(...) ((void)0)
#define C3D_TexFlush(...) ((void)0)
typedef int Result;typedef struct{short x,y,z;} accelVector,angularRate;
#define R_SUCCEEDED(r) ((r)>=0)
static Result HIDUSER_EnableAccelerometer(void){return 0;}static Result HIDUSER_EnableGyroscope(void){return 0;}
static void HIDUSER_DisableAccelerometer(void){}static void HIDUSER_DisableGyroscope(void){}
static void hidAccelRead(accelVector*a){*a=(accelVector){10,20,0};}static void hidGyroRead(angularRate*a){*a=(angularRate){0,0,0};}
#include "slswirl.h"
/* GPU calls are shims: validate the actual mesh construction, draw ranges,
 * and per-eye vertex buffers, not hardware rendering. */
typedef struct{float x,y,z,w,u,v,r,g,b,a;}SLHVertex;
static bool slh_programReady=true;static int slh_program,slh_proj,topTarget,topRightTarget;
typedef int C3D_Mtx;typedef int C3D_AttrInfo;typedef int C3D_BufInfo;typedef int C3D_TexEnv;
static int meshCalls=0;
#define C2D_Flush(...) ((void)0)
#define C3D_BindProgram(...) ((void)0)
#define Mtx_OrthoTilt(...) ((void)0)
#define C3D_FVUnifMtx4x4(...) ((void)0)
#define C3D_GetAttrInfo() ((C3D_AttrInfo*)0)
#define AttrInfo_Init(...) ((void)0)
#define AttrInfo_AddLoader(...) ((void)0)
#define C3D_GetBufInfo() ((C3D_BufInfo*)0)
#define BufInfo_Init(...) ((void)0)
#define BufInfo_Add(...) ((void)0)
#define GSPGPU_FlushDataCache(...) ((void)0)
#define C3D_GetTexEnv(...) ((C3D_TexEnv*)0)
#define C3D_TexEnvInit(...) ((void)0)
#define C3D_TexEnvSrc(...) ((void)0)
#define C3D_TexEnvFunc(...) ((void)0)
#define C3D_DepthTest(...) ((void)0)
#define C3D_AlphaTest(...) ((void)0)
#define C3D_CullFace(...) ((void)0)
#define C3D_AlphaBlend(...) ((void)0)
#define C3D_SetScissor(...) ((void)0)
#define C3D_TexBind(...) ((void)0)
#define C3D_DrawArrays(mode,first,count) do{assert((first)==(meshCalls%3)*(count));assert((count)==12*8*6);meshCalls++;}while(0)
#define C2D_Prepare(...) ((void)0)
#define C2D_SceneBegin(...) ((void)0)
#include "slswirl_mesh.h"
int main(void){wp_unlockMask=7;sw_load();assert(sw_capField==0);sw_capField=0;sw_enabled=true;sw_mode=0;sw_render();assert(sw_ready&&!sw_publishedStereo);slider=1;sw_dirty=true;sw_render();assert(sw_publishedStereo&&memcmp(sw_tex[0].data,sw_tex[1].data,sw_tex[0].n)!=0);sw_draw(false);sw_draw(true);
/* Force multiple UI frames and check both published textures stay intact. */
 unsigned char* saved=malloc(sw_tex[0].n);memcpy(saved,sw_tex[0].data,sw_tex[0].n);
 sw_time+=1;sw_dirty=true;sliceClock=true;sw_render();assert(sw_job&&sw_fieldRow<SW_CH);assert(memcmp(saved,sw_tex[0].data,sw_tex[0].n)==0);
 int frames=1;while(sw_job&&frames<100){sw_render();frames++;}assert(!sw_job&&frames>1&&memcmp(saved,sw_tex[0].data,sw_tex[0].n)!=0);free(saved);sliceClock=false;
 /* Compare all visible pixels to the original renderer at zero depth, at
  * identical field time and weights. The full-res mode samples the same
  * lattice at twice the raster density. */
 slider=0;sw_time=7;sw_variation=false;sw_dirty=true;sw_render();
 u32 reference[SW_H][SW_W];
 for(int y=0;y<SW_H;y++)for(int x=0;x<SW_W;x++){
   unsigned off=(((y/8)*(SW_TW/8)+x/8)*64)+sw_morton[y&7][x&7];
   reference[y][x]=((u32*)sw_tex[0].data)[off];
 }
 for(int mode=1;mode<=2;mode++){
   sw_mode=mode;sw_render();assert(sw_published&&sw_texCount==3);
   assert(sw_layerMask(0)==0&&sw_layerMask(1)==1&&sw_layerMask(2)==2&&sw_layerMask(3)==7);
   for(int y=0;y<SW_H;y++)for(int x=0;x<SW_W;x++){
    int px=(x+SW_PAD)*sw_factor,py=y*sw_factor;
    unsigned off=(((py/8)*(sw_tw/8)+px/8)*64)+sw_morton[py&7][px&7];
    u32 color=sw_drawBase;unsigned mask=0;
    for(int i=0;i<3;i++){u32 v=((u32*)sw_tex[i].data)[off];if(v&255){mask|=1u<<i;color=v;}}
    assert(color==reference[y][x]);assert(mask==0||mask==1||mask==2||mask==7);
   }
   drawCount=0;sw_draw(false);assert(drawCount==3&&drawX[0]==drawX[1]&&drawX[1]==drawX[2]);
   slider=1;sw_render();drawCount=0;sw_draw(false);float left[3];memcpy(left,drawX,sizeof left);
   assert(left[0]<left[1]&&left[1]<left[2]);drawCount=0;sw_draw(true);assert(drawX[0]>drawX[1]&&drawX[1]>drawX[2]);
   for(int i=0;i<3;i++)assert(fabsf(left[i]+drawX[i]+4*SW_PAD)<.001f);
   slider=0;sw_render();
 }
 /* A4 uploads match the RGBA renderer for all visible samples, including
  * low/high nibble packing and the original overlapping black mask. */
 for(int mode=3;mode<=4;mode++){
  sw_mode=mode;sw_render();assert(sw_published&&sw_bytes==(size_t)sw_tw*sw_th/2);
  for(int y=0;y<SW_H;y++)for(int x=0;x<SW_W;x++){
   int px=(x+SW_PAD)*sw_factor,py=y*sw_factor;
   unsigned off=(((py/8)*(sw_tw/8)+px/8)*64)+sw_morton[py&7][px&7];
   u32 color=sw_drawBase;unsigned mask=0;
   for(int i=0;i<3;i++){
    unsigned alpha=(sw_tex[i].data[off/2]>>((off&1)*4))&15;
    assert(alpha==0||alpha==15);if(alpha){mask|=1u<<i;color=sw_drawColors[i];}
   }
   assert(color==reference[y][x]);assert(mask==0||mask==1||mask==2||mask==7);
  }
  drawCount=0;sw_draw(false);assert(drawCount==3);
 }
 assert(sw_interval()==0);sw_mode=5;sw_render();assert(sw_published&&sw_interval()>.1f);
 slider=1;sw_render();assert(sw_drawMesh(false)&&sw_drawMesh(true)&&meshCalls==6);
 assert(sw_meshVerts[0]&&sw_meshVerts[1]&&sw_meshVerts[0]!=sw_meshVerts[1]);
 for(int i=0;i<3*SW_MV;i++){SLHVertex a=sw_meshVerts[0][i],b=sw_meshVerts[1][i];assert(isfinite(a.x)&&isfinite(a.y)&&a.u==b.u&&a.v==b.v&&a.y==b.y);assert(fabsf(a.x-b.x-sw_liveDepth*.5f*(i/SW_MV-1))<.001f);}
 sw_meshClose();assert(!sw_meshVerts[0]&&!sw_meshVerts[1]);slider=0;
 sw_mode=6;sw_render();assert(sw_published&&sw_gridStep()==2&&sw_interval()==0);
 for(int y=0;y<SW_CH;y++)for(int x=0;x<SW_CW;x++)assert(isfinite(sw_grid[y][x])&&sw_grid[y][x]>=0&&sw_grid[y][x]<=1);
 /* Compare Turbo to the same A4 FAST field, including the user's 1.5/1.5
  * settings. Keep the reference modes for direct on-device A/B tests. */
 sw_scale=sw_detail=1.5f;sw_variation=false;slider=0;
 for(int t=0;t<5;t++){
  sw_time=7.f+t*.137f;sw_mode=6;sw_render();
  float refGrid[SW_CH][SW_CW];memcpy(refGrid,sw_grid,sizeof refGrid);
  u8 refMasks[3][SW_TW*SW_TH/2];for(int i=0;i<3;i++)memcpy(refMasks[i],sw_tex[i].data,sw_bytes);
  sw_mode=SW_TURBO;sw_render();assert(sw_published&&!sw_job&&sw_gridStep()==2);
  assert(memcmp(refGrid,sw_grid,sizeof refGrid)==0);
  for(int i=0;i<3;i++)assert(memcmp(refMasks[i],sw_tex[i].data,sw_bytes)==0);
  sw_mode=SW_SMOOTH;sw_render();assert(sw_published&&!sw_job);
  int partial=0,solid=0;
  for(int i=0;i<3;i++)for(size_t b=0;b<sw_bytes;b++)for(int n=0;n<2;n++){
   unsigned a=(sw_tex[i].data[b]>>(n*4))&15;partial+=a>0&&a<15;solid+=a==15;
  }
  assert(partial>0&&solid>0);
 }
 /* Under the same simulated work clock, Turbo schedules fewer slices.
  * A slice must still leave the published texture untouched until complete. */
 int slices[2];
 for(int i=0;i<2;i++){
  sw_mode=i?SW_TURBO:6;sw_render();
  sw_time+=.1f;sliceClock=true;sw_render();int frames=1;
  while(sw_job&&frames<100){sw_render();frames++;}
  assert(!sw_job&&sw_published);slices[i]=frames;sliceClock=false;
 }
 assert(slices[1]<slices[0]);
 /* An undersampled narrow band still receives fractional coverage. */
 sw_bandCount=4;sw_sum=100;sw_cuts[0]=40;sw_cuts[1]=41;sw_cuts[2]=70;
 for(int i=0;i<4;i++)sw_bands[i]=i;
 sw_prepareFastCuts();unsigned cov=sw_coverage(sw_rawCuts[0]-.01f,sw_rawCuts[1]+.01f,sw_rawCuts[0]-.005f);
 assert((cov&15)>0&&(cov&15)<15);
 /* Weight edge cases, including no foreground, and all one foreground. */
 for(int band=-1;band<4;band++){
  for(int i=0;i<4;i++)sw_weights[i]=i==band?100:0;
  for(int mode=SW_TURBO;mode<=SW_SMOOTH;mode++){
   sw_mode=mode;sw_dirty=true;sw_render();
   unsigned m=sw_layerMask(band);for(int i=0;i<3;i++)assert((sw_tex[i].data[0]&15)==((m&(1u<<i))?15:0));
  }
 }
 sw_weights[0]=42;sw_weights[1]=18;sw_weights[2]=28;sw_weights[3]=12;sw_scale=sw_detail=1;
 /* Native full raster retains the fast lattice; adaptive refinement changes
  * only intermediate samples, with a bounded count and binary masks. */
 sw_quality=0;sw_scale=2;sw_detail=1.5f;sw_time=7;sw_mode=SW_TURBO;sw_render();
 float coarse[SW_CH][SW_CW];memcpy(coarse,sw_grid,sizeof coarse);
 sw_mode=SW_TURBO_FULL;sw_render();assert(sw_factor==2&&sw_tw==512&&sw_th==256&&sw_lastRefined==0);
 assert(!memcmp(coarse,sw_grid,sizeof coarse));
 sw_mode=SW_ADAPTIVE;sw_render();assert(sw_lastRefined>0&&sw_lastRefined<=SW_CH*SW_REFINE_ROW_LIMIT);
 assert(memcmp(coarse,sw_grid,sizeof coarse));
 for(int y=0;y<SW_CH;y+=2)for(int x=0;x<SW_CW;x+=2)assert(coarse[y][x]==sw_grid[y][x]);
 sw_quality=1;sw_protect=3;sw_bridge=true;sw_render();assert(sw_lastRefined<=SW_CH*SW_REFINE_ROW_LIMIT*2);
 for(int i=0;i<3;i++)for(size_t b=0;b<sw_bytes;b++)assert(sw_tex[i].data[b]==0||sw_tex[i].data[b]==15||sw_tex[i].data[b]==240||sw_tex[i].data[b]==255);
 sw_quality=2;sw_render();assert(sw_gridStep()==1&&sw_lastRefined==0);
 float fullGrid[SW_CH][SW_CW];memcpy(fullGrid,sw_grid,sizeof fullGrid);sw_mode=SW_ADAPTIVE_HALF;sw_render();assert(sw_factor==1&&sw_gridStep()==1&&sw_bytes==SW_TW*SW_TH/2&&!memcmp(fullGrid,sw_grid,sizeof fullGrid));
 wpu_qualityTier=2;sw_dirty=true;sw_render();assert(sw_quality==2&&sw_jobQuality==1&&sw_gridStep()==2);wpu_qualityTier=0;sw_dirty=true;sw_render();assert(sw_quality==2&&sw_jobQuality==2&&sw_gridStep()==1);
 sw_quality=0;sw_protect=0;sw_bridge=false;sw_scale=sw_detail=1;
 float phase=sw_time;sw_last=now;sw_boost=-2;now+=16;sw_tick(-2);assert(sw_time<phase);sw_boost=1;sw_age=0;
 /* All eleven modes collapse the same frozen pattern without opacity fades.
  * At zero disparity each foreground band is a subset of its previous area. */
 for(int mode=0;mode<SW_MODE_COUNT;mode++){
  sw_mode=mode;sw_socialPhase=0;sw_time=7;sw_dirty=true;sw_render();assert(sw_published&&sw_snapshotReady);
  float steps[]={.10f,.35f,.60f,.85f,.99f};int last[4]={0,SW_W*SW_H,SW_W*SW_H,SW_W*SW_H};
  for(int k=0;k<5;k++){
   sw_socialPhase=steps[k];sw_render();int count[4]={0};
   for(int y=0;y<SW_H;y++)for(int x=0;x<SW_W;x++){
    int px=mode?(x+SW_PAD)*sw_factor:x,py=y*sw_factor;
    unsigned off=(((py/8)*(sw_tw/8)+px/8)*64)+sw_morton[py&7][px&7];
    int band=0;
    if(!mode){u32 v=((u32*)sw_tex[0].data)[off];for(int i=0;i<4;i++)if(v==sw_rgba[i])band=i;}
    else for(int i=0;i<3;i++){unsigned a=mode>=3?((sw_tex[i].data[off/2]>>((off&1)*4))&15):(((u32*)sw_tex[i].data)[off]&255);if(a)band=i+1;}
    count[band]++;
   }
   for(int i=1;i<4;i++){assert(count[i]<=last[i]);last[i]=count[i];}
  }
  sw_socialPhase=1;sw_render();drawCount=0;sw_draw(false);assert(drawCount==0&&!sw_drawMesh(false));
  assert(sw_lastCollapse==1&&sw_drawBase==sw_snapshotRGBA[0]);assert(sw_baseColor()==0xff000000u&&sw_blackFade()==1.f);
  sw_close();sw_socialPhase=.4f;sw_render();assert(sw_published&&sw_collapsing&&sw_lastCollapse<1);
  sw_socialPhase=0;sw_render();assert(!sw_collapsing&&sw_shrink==0&&sw_published);
 }
 /* Cropped Turbo retains all visible texels including a stereo margin;
  * full masks are restored on transition and disabling the border crop. */
 for(int mode=SW_TURBO_FULL;mode<=SW_ADAPTIVE_HALF;mode++){
  sw_mode=mode;sw_quality=2;sw_time=7;sw_socialPhase=0;slpng_showFrame=false;sw_dirty=true;sw_render();assert(!sw_cropPublished);
  u8 *full=malloc(sw_bytes*3);for(int i=0;i<3;i++)memcpy(full+i*sw_bytes,sw_tex[i].data,sw_bytes);
  slpng_showFrame=true;sw_render();assert(sw_cropPublished);
  for(int i=0;i<3;i++)for(int y=0;y<SW_H*sw_factor;y++)for(int x=0;x<SW_FW*sw_factor;x++){
   unsigned off=((y/8)*(sw_tw/8)+x/8)*64+sw_morton[y&7][x&7];unsigned shift=(off&1)*4;
   unsigned actual=(sw_tex[i].data[off/2]>>shift)&15,expected=(full[i*sw_bytes+off/2]>>shift)&15;
   assert(actual==(x>=sw_cropX0()&&x<sw_cropX1()&&y>=sw_cropY0()&&y<sw_cropY1()?expected:0));}
  slpng_showFrame=false;sw_render();assert(!sw_cropPublished);for(int i=0;i<3;i++)assert(!memcmp(full+i*sw_bytes,sw_tex[i].data,sw_bytes));free(full);
  slpng_showFrame=true;sw_render();sw_socialPhase=.2f;sw_render();assert(!sw_cropPublished&&!sw_cropJob);slpng_showFrame=false;sw_socialPhase=0;sw_render();
 }
 /* Zero weights: every selected band must reconstruct correctly. */
 sw_mode=2;sw_render();
 for(int band=0;band<4;band++){
   for(int i=0;i<4;i++)sw_weights[i]=i==band?100:0;
   sw_dirty=true;sw_render();assert(sw_published);
   unsigned off=sw_morton[0][0];unsigned mask=0;for(int i=0;i<3;i++)if(((u32*)sw_tex[i].data)[off]&255)mask|=1u<<i;
   assert(mask==sw_layerMask(band));
 }
 /* Palette variation: stable shared roll, unchanged other bands, both endpoints. */
 for(int pal=0;pal<7;pal++)for(unsigned roll=0;roll<100;roll++){
  assert(sw_contrast[pal]==((const unsigned[]){0xe3c238,0x54b48a,0x609b68,0x527eb5,0x8054be,0x8054be,0x85878a})[pal]);
  sw_contrastChance=0;assert(sw_paletteRGB(pal,3,roll)==0x423b31u);
  sw_contrastChance=100;assert(sw_paletteRGB(pal,3,roll)==sw_contrast[pal]);
  sw_contrastChance=20;assert(sw_paletteRGB(pal,3,roll)==(roll<20?sw_contrast[pal]:0x423b31u));
  for(int band=0;band<3;band++)assert(sw_paletteRGB(pal,band,roll)==sw_colors[pal][band]);
 }
 sw_mode=SW_SMOOTH;sw_contrastChance=35;sw_save();sw_contrastChance=0;sw_load();assert(sw_contrastChance==35&&sw_mode==SW_SMOOTH);
 int expectedPalette=sw_next;unsigned nextRoll=sw_nextRoll;sw_age=89.99f;sw_last=now;now+=16;sw_tick(1);assert(sw_palette==expectedPalette&&sw_next==(expectedPalette+1)%7&&sw_currentRoll==nextRoll);
 unsigned roll=sw_currentRoll;sw_tick(1);assert(sw_currentRoll==roll);
 sw_menu=2;sw_row=16;sw_menuInput(KEY_DRIGHT);assert(sw_contrastChance==40);sw_menu=2;sw_row=0;sw_menuInput(KEY_A);assert(sw_variation);sw_menuDraw();sw_row=15;sw_menuInput(KEY_A);assert(!sw_showFps);sw_menu=1;sw_row=1;sw_menuInput(KEY_DDOWN);assert(sw_row==2);sw_menuInput(KEY_A);assert(sw_static&&!sw_enabled&&sw_menu==4);sw_static=false;sw_enabled=true;sw_load();assert(sw_static&&!sw_enabled);sw_menu=1;sw_row=2;sw_menuInput(KEY_DDOWN);assert(sw_row==3);sw_menuInput(KEY_A);assert(sw_flake&&!sw_static&&!sw_enabled&&sw_menu==3);/* Snowflake runtime, persistent settings, bounded textures, reverse and continuity. */
 sw_row=16;sw_menuInput(KEY_DRIGHT);assert(fl_width==5);sw_row=17;sw_menuInput(KEY_A);assert(fl_colorStyle==1&&fl_foreground(0)==fl_foreground(6));sw_menuInput(KEY_A);assert(fl_background()==0xffffffu&&fl_foreground(3)==0);sw_menuDraw();
 sw_row=11;sw_menuInput(KEY_DRIGHT);assert(fl_seed==2);sw_row=15;sw_menuInput(KEY_A);assert(!fl_continuous);sw_menuInput(KEY_B);fl_width=1;fl_colorStyle=0;fl_seed=1;fl_continuous=true;sw_load();assert(fl_width==5&&fl_colorStyle==2&&fl_seed==2&&!fl_continuous);
 fl_width=3;fl_colorStyle=0;fl_continuous=true;fl_dirty=true;fl_time=.4;now+=100;fl_render(true);assert(fl_ready&&fl_texCount==7&&fl_built&&fl_previous&&fl_delay);uint8_t *flakeCopy=malloc(FL_BYTES*FL_LEVELS);memcpy(flakeCopy,fl_masks,FL_BYTES*FL_LEVELS);
 fl_compact=false;drawCount=0;slider=1;fl_draw(false);assert(drawCount==7);drawCount=0;fl_draw(true);assert(drawCount==7&&!memcmp(flakeCopy,fl_masks,FL_BYTES*FL_LEVELS));fl_time=1.2;now+=100;fl_render(true);assert(fl_epoch==1&&memcmp(flakeCopy,fl_masks,FL_BYTES*FL_LEVELS));fl_time=.4;now+=100;fl_render(true);assert(fl_epoch==0&&!memcmp(flakeCopy,fl_masks,FL_BYTES*FL_LEVELS));free(flakeCopy);fl_close();assert(!fl_ready&&!fl_previous&&!fl_graph&&!fl_delay);
 /* Actual field publication cap; UI/render calls continue at shorter intervals. */
 sw_close();sw_mode=SW_ADAPTIVE_HALF;sw_capField=20;sw_socialPhase=0;now+=100;sw_render();assert(sw_published);u64 pub=sw_lastPublish;now+=10;sw_time+=1;sw_dirty=true;sw_render();assert(sw_lastPublish==pub);now+=40;sw_render();assert(sw_lastPublish>=pub+50);sw_capField=0;
 sw_menu=1;sw_row=3;sw_menuInput(KEY_DDOWN);assert(sw_row==4);sw_menuInput(KEY_A);assert(sw_bubbles&&sw_menu==5);sw_row=9;sw_menuInput(KEY_A);assert(bl_motion);now+=100;bl_tick();assert(bl_ready&&bl_sensor);bl_overlap=2;bl_jump=1.5f;bl_sizeDepth=.8f;for(int i=0;i<120;i++){now+=33;bl_tick();}drawCount=0;bl_draw(false);assert(drawCount>0);bl_shapeMode=2;bl_heartChance=100;bl_tick();assert(bl_heartReady);for(int i=0;i<bl_count;i++)assert(bl_p[i].heart);bl_heartChance=0;bl_tick();for(int i=0;i<bl_count;i++)assert(!bl_p[i].heart);bl_shapeMode=0;bl_close();assert(!bl_ready&&!bl_sensor);sw_menuInput(KEY_B);sw_bubbles=false;sw_load();assert(sw_bubbles&&bl_motion&&bl_overlap==2&&fabsf(bl_jump-1.5f)<.001f&&fabsf(bl_sizeDepth-.8f)<.001f);sw_menu=1;sw_row=4;sw_menuInput(KEY_DDOWN);assert(sw_row==5);sw_menuInput(KEY_A);assert(sw_datamosh&&sw_menu==6&&!sw_bubbles);sw_row=1;sw_menuInput(KEY_DRIGHT);assert(dm_bands==8);sw_menuInput(KEY_B);dm_bands=7;sw_load();assert(sw_datamosh&&dm_bands==8);sw_menu=1;sw_row=5;sw_menuInput(KEY_DDOWN);assert(sw_row==6);sw_menuInput(KEY_A);assert(sw_lattice&&sw_menu==7&&!sw_datamosh);sw_row=0;sw_menuInput(KEY_DRIGHT);assert(lf_mode==3);sw_menuInput(KEY_B);sw_load();assert(sw_lattice&&lf_mode==3);sw_menu=7;sw_row=0;for(int i=0;i<9;i++)sw_menuInput(KEY_DRIGHT);assert(lf_mode==12);sw_menuInput(KEY_DRIGHT);assert(lf_mode==0);sw_row=10;sw_menuInput(KEY_A);sw_row=11;sw_menuInput(KEY_A);sw_row=12;sw_menuInput(KEY_A);sw_row=13;sw_menuInput(KEY_A);sw_row=14;sw_menuInput(KEY_A);sw_menuDraw();sw_menuInput(KEY_B);lf_morph=lf_clip=lf_ortho=false;lf_topology=0;lf_morphSeconds=30;sw_load();assert(lf_morph&&lf_clip&&lf_ortho&&lf_topology==1&&lf_morphSeconds==35);sw_menu=3;sw_row=27;sw_menuInput(KEY_A);sw_row=28;sw_menuInput(KEY_A);sw_menuInput(KEY_B);fl_optimized=true;fl_fieldCap=0;sw_load();assert(!fl_optimized&&fl_fieldCap==5);sw_menu=1;sw_row=6;sw_menuInput(KEY_DDOWN);assert(sw_row==7);sw_menuInput(KEY_A);assert(sw_fireworks&&sw_menu==9&&!sw_observatory);sw_row=1;sw_menuInput(KEY_DRIGHT);assert(fw_frequency==4);sw_menuInput(KEY_B);sw_load();assert(sw_fireworks&&fw_frequency==4);sw_menu=1;sw_row=7;sw_menuInput(KEY_DDOWN);assert(sw_row==0);sw_menuInput(KEY_A);assert(!sw_static&&!sw_enabled&&!sw_flake);sw_menu=6;sw_row=8;sw_menuInput(KEY_DRIGHT);assert(fabsf(dm_speed-.30f)<.001f);sw_row=9;sw_menuInput(KEY_DRIGHT);assert(dm_motion==2);sw_row=10;sw_menuInput(KEY_DLEFT);assert(dm_blockSize==2);sw_row=11;sw_menuInput(KEY_DRIGHT);assert(dm_corrupt==40);sw_row=12;sw_menuInput(KEY_A);assert(!dm_advect);sw_row=13;sw_menuInput(KEY_DRIGHT);assert(dm_blockStretch==3);sw_menuDraw();sw_menuInput(KEY_B);dm_speed=.25f;dm_motion=1;dm_blockSize=4;dm_corrupt=35;dm_advect=true;dm_blockStretch=2;sw_load();assert(fabsf(dm_speed-.30f)<.001f&&dm_motion==2&&dm_blockSize==2&&dm_corrupt==40&&!dm_advect&&dm_blockStretch==3);sw_menu=4;sw_row=6;sw_menuInput(KEY_DRIGHT);assert(sw_signalStrength==55);sw_menuDraw();sw_menuInput(KEY_B);sw_menu=8;sw_row=9;sw_menuInput(KEY_A);sw_row=10;sw_menuInput(KEY_A);sw_row=11;sw_menuInput(KEY_A);sw_menuDraw();sw_menuInput(KEY_B);ob_pixel=true;ob_pixelSize=64;ob_dither=false;sw_signalStrength=50;sw_load();assert(!ob_pixel&&ob_pixelSize==80&&ob_dither&&sw_signalStrength==55);sw_menu=6;sw_row=15;sw_menuInput(KEY_DRIGHT);sw_row=16;sw_menuInput(KEY_A);sw_row=19;sw_menuInput(KEY_A);sw_row=22;sw_menuInput(KEY_DRIGHT);sw_menuDraw();sw_menuInput(KEY_B);dm_thresholdColors=3;dm_transitionStyle=0;dm_trailMode=0;dm_returnSeconds=2;sw_load();assert(dm_thresholdColors==5&&dm_transitionStyle==1&&dm_trailMode==1&&dm_returnSeconds==7);sw_menu=4;sw_row=7;sw_menuInput(KEY_DRIGHT);sw_row=8;sw_menuInput(KEY_DRIGHT);sw_row=9;sw_menuInput(KEY_DRIGHT);sw_row=10;sw_menuInput(KEY_A);assert(sw_signalForce);sw_menuDraw();sw_menuInput(KEY_B);sw_signalFade=0;sw_signalDuration=5;sw_signalChance=0;sw_load();assert(sw_signalFade==7&&sw_signalDuration==35&&sw_signalChance==65);sw_menu=5;sw_row=16;sw_menuInput(KEY_DRIGHT);sw_row=17;sw_menuInput(KEY_DRIGHT);sw_row=18;sw_menuInput(KEY_DLEFT);sw_menuDraw();sw_menuInput(KEY_B);bl_blur=0;bl_blurPasses=1;bl_brightness=25;sw_load();assert(bl_blur==3&&bl_blurPasses==3&&bl_brightness==95);sw_menu=8;sw_row=12;sw_menuInput(KEY_DRIGHT);sw_row=14;sw_menuInput(KEY_DRIGHT);sw_row=16;sw_menuInput(KEY_DRIGHT);sw_row=18;sw_menuInput(KEY_A);sw_menuDraw();sw_menuInput(KEY_B);ob_sky=0;ob_travel=2;ob_visible=1;ob_foreground=true;sw_load();assert(ob_sky==1&&ob_travel==0&&ob_visible==4&&!ob_foreground);sw_menu=9;sw_row=15;sw_menuInput(KEY_DRIGHT);sw_row=16;sw_menuInput(KEY_DRIGHT);sw_row=17;sw_menuInput(KEY_DRIGHT);sw_menuDraw();sw_menuInput(KEY_B);sw_menu=4;sw_row=13;sw_menuInput(KEY_DLEFT);sw_menuDraw();sw_menuInput(KEY_B);sw_menu=7;sw_row=15;sw_menuInput(KEY_DRIGHT);sw_row=16;sw_menuInput(KEY_DRIGHT);sw_menuDraw();sw_menuInput(KEY_B);fw_sparkSize=fw_glowSize=1;fw_sparkVariation=0;sw_signalMinDensity=60;lf_fieldCap=0;sw_load();assert(fw_sparkSize==1.25f&&fabsf(fw_sparkVariation-.1f)<.001f&&fw_glowSize==1.25f&&sw_signalMinDensity==55&&lf_fieldCap==5);sw_close();assert(!sw_ready);puts("PASS: stereo buffer equality at zero depth, opposite-eye difference at full depth, layer composition, exact zero-depth reconstruction, full-res raster, A4 parity and packing, fast lattice, exact Turbo masks, fractional AA, cadence, disparity, cycle and toggle");}
'''
with tempfile.TemporaryDirectory() as d:
 (Path(d)/'sdmc:/3ds/StereoLab/data/settings').mkdir(parents=True);p=Path(d)/'test.c';p.write_text(code);exe=Path(d)/'test';subprocess.run(['cc','-std=c11','-O2','-Werror=implicit-function-declaration','-I',str(root/'source'),str(p),'-lm','-o',str(exe)],check=True);subprocess.run([str(exe)],cwd=d,check=True)
