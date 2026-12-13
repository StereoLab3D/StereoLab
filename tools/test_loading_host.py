#!/usr/bin/env python3
"""Compile the actual modal renderer with stubbed libctru/Citro2D calls.
Hardware output, capture orientation and GPU synchronization need console testing."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
code=r'''
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <math.h>
#include <assert.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;typedef uint64_t u64;
typedef int gfxScreen_t;typedef int gfx3dSide_t;
#define GFX_TOP 0
#define GFX_BOTTOM 1
#define GFX_LEFT 0
#define GFX_RIGHT 1
#define GPU_RGBA8 0
#define GPU_RGB565 1
#define GPU_NEAREST 0
#define GPU_LINEAR 1
#define GPU_SCISSOR_DISABLE 0
#define GPU_ALWAYS 0
#define GPU_WRITE_COLOR 0
#define GPU_CULL_NONE 0
#define C3D_FRAME_SYNCDRAW 0
#define C2D_WithColor 0
#define KEY_B 1
#define KEY_X 2
#define KEY_L 4
#define KEY_R 8
#define KEY_Y 16
#define KEY_A 32
#define KEY_DUP 64
#define KEY_DDOWN 128
#define KEY_SELECT 256
typedef struct{void *data;}C3D_Tex;typedef int C3D_RenderTarget;
typedef struct{u16 width,height;float left,top,right,bottom;}Tex3DS_SubTexture;
typedef struct{C3D_Tex*tex;const Tex3DS_SubTexture*sub;}C2D_Image;
static C3D_RenderTarget tt,rr,bb,*topTarget=&tt,*topRightTarget=&rr,*bottomTarget=&bb;
static int textObj,textBuf;
static u32 blue=0x00ff,white=0xffffffff,cream=0x00ff,navy=0;
static bool slload_active=false;
static void slload_end(void);
static bool C3D_TexInit(C3D_Tex*t,int w,int h,int f){t->data=calloc(w*h,f==GPU_RGB565?2:4);return t->data!=NULL;}
static void C3D_TexDelete(C3D_Tex*t){free(t->data);t->data=NULL;}
#define C3D_TexFlush(...) ((void)0)
#define C3D_TexSetFilter(...) ((void)0)
static int draws=0;static float firstDrawY;static void C2D_DrawImageAt(C2D_Image im,float x,float y,float z,void*t,float sx,float sy){assert(im.tex&&im.tex->data&&im.sub);assert(im.sub->width&&im.sub->height&&sx>0&&sy>0);assert(im.sub->left>=0&&im.sub->right<=1&&im.sub->bottom>=0&&im.sub->top<=1);if(!draws)firstDrawY=y;draws++;}
#define C2D_DrawRectSolid(...) ((void)0)
#define C2D_Color32(...) 0u
#define C2D_TextParse(...) ((void)0)
#define C2D_TextOptimize(...) ((void)0)
#define C2D_TextGetDimensions(o,x,y,w,h) (*(w)=90,*(h)=10)
#define C2D_DrawText(...) ((void)0)
#define printTextZ(...) ((void)0)
#define C2D_TextBufClear(...) ((void)0)
static bool mockSuspended=false;static int syncs=0,frames=0;
static bool C3D_FrameBegin(int flags){(void)flags;assert(!mockSuspended);frames++;return true;}
#define C3D_FrameEnd(...) ((void)0)
static void C3D_FrameSync(void){assert(!mockSuspended);syncs++;}
#define C3D_SetScissor(...) ((void)0)
#define C3D_DepthTest(...) ((void)0)
#define C3D_CullFace(...) ((void)0)
#define C3D_AlphaTest(...) ((void)0)
#define C2D_Prepare(...) ((void)0)
#define C2D_TargetClear(...) ((void)0)
#define C2D_SceneBegin(...) ((void)0)
#define GSPGPU_InvalidateDataCache(...) ((void)0)
static u8 fb[400*240*3];static u8*gfxGetFramebuffer(gfxScreen_t s,gfx3dSide_t e,u16*w,u16*h){*w=240;*h=s==GFX_TOP?400:320;return fb;}
static u64 now=0;static u64 osGetTime(void){return now;}
static float testSlider=1;static float osGet3DSliderState(void){return testSlider;}
typedef int aptHookCookie;typedef enum{APTHOOK_ONSUSPEND,APTHOOK_ONRESTORE}APT_HookType;
static void aptHook(aptHookCookie*c,void(*cb)(APT_HookType,void*),void*p){(void)c;(void)cb;(void)p;}
static void aptUnhook(aptHookCookie*c){(void)c;}
static bool mockClose=false;static int polls=0,closeAt=0;
static void (*mockHook)(APT_HookType,void*)=NULL;
static bool aptMainLoop(void){polls++;if(mockClose||(closeAt&&polls>=closeAt)){mockSuspended=true;if(mockHook)mockHook(APTHOOK_ONSUSPEND,NULL);return false;}return true;}
#include "sl_lifecycle.h"
static void gspWaitForVBlank(void){now+=17;}
#define hidScanInput(...) ((void)0)
#define hidKeysDown(...) KEY_B
static bool sw_enabled=false,sw_static=false,sw_flake=false,sw_bubbles=false,sw_published=false;static int sw_staticLayers=3,sw_staticScroll=1;static float sw_staticDepth=10;static int sw_drawPalette=6,sw_palette=6,slbm_fromPal=0;
static float slpng_logoDepth=3,slpng_logoX=65,slpng_logoY=32,slpng_logoScale=1;
#define slpng_drawOne(...) ((void)0)
typedef struct{char text[80];bool active;unsigned long long until;float shown;}SLNotice;
#define slr_layer(...) ((void)0)
static bool slpng_showLogo=true;static int wpu_qualityTier=0;
#include "slloading.h"
int main(void){
 int a,b;
 for(int t=0;t<2000;t++){slload_span(t,0,0,&a,&b);assert(a>=71&&b<=249&&b-a>=16);}
 slload_span(0,0,0,&a,&b);assert(a==71&&b==87);slload_span(500,0,0,&a,&b);assert(a==71&&b==249);slload_span(1000,0,0,&a,&b);assert(a==233&&b==249);slload_span(1500,0,0,&a,&b);assert(a==71&&b==249);
 for(int n=-3;n<=103;n++){slload_span(0,n,100,&a,&b);assert(a==71&&b>=a&&b<=249);}
 slload_span(0,100,100,&a,&b);assert(b==249);
 /* Native RGB565 snapshot swizzle and all authored artwork assets. */
 fb[(239)*3+2]=255;slload_capture(0,GFX_TOP,GFX_LEFT);assert(slload_snapReady[0]);assert(((u16*)slload_snap[0].data)[0]==0xf800);C3D_TexDelete(&slload_snap[0]);slload_snapReady[0]=false;
 for(int i=0;i<10;i++){slload_artFor(i);assert(slload_artReady&&slload_titleReady);slload_kind=i%6;if(i==0){draws=0;slload_popup("Test","",0,100,0);assert(firstDrawY==28.f&&SL_LOAD_Y_OFFSET==10);}for(int n=0;n<=100;n++)slload_popup("Test","123 media found",n,100,n*20);}
 assert(draws>1000);slload_active=true;slload_end();assert(!slload_artReady&&!slload_titleReady&&!slload_active);
 int row;float yy,jitter;slstatic_motion(0,0,&row,&yy,&jitter);assert(yy==-128);slstatic_scrollPhase=1;slstatic_motion(1000,0,&row,&yy,&jitter);assert(yy==-127&&fabsf(jitter)<=3);slstatic_scrollPhase=-1;slstatic_motion(1000,0,&row,&yy,&jitter);assert(yy==-1);slstatic_scrollPhase=0;
 slstatic_wanted=NULL;slstatic_drawNoise(false,1);assert(slstatic_source);u8 *noise=malloc(256*256*4);memcpy(noise,slstatic_art.data,256*256*4);now+=50;slstatic_drawNoise(true,1);assert(!memcmp(noise,slstatic_art.data,256*256*4));slstatic_drawNoise(false,1);assert(memcmp(noise,slstatic_art.data,256*256*4));free(noise);assert(!slstatic_wanted);sw_static=true;assert(slload_logoIndex()==6);sw_static=false;
 /* Every visible pixel must be assigned to exactly the original layer.
    Alpha-zero RGB is intentionally omitted; it never contributes to blending. */
 for(int count=4;count<=8;count+=2){assert(slstatic_depthAlloc(count));slstatic_partition(now,count);unsigned seed=slstatic_hash((unsigned)(now/45));for(int y=0;y<128;y++)for(int x=0;x<128;x++)for(int band=0;band<2;band++){
  unsigned h=slstatic_hash((seed+(unsigned)(x*73856093u))^(unsigned)(y*19349663u)^(unsigned)(band*83492791u));int split=count/2,level=band?split+h%(count-split):h%split;
  unsigned k=slload_tile(x+band*128,y+128);unsigned dest=((y>>3)*16+(x>>3))*64+(slload_tile(x&7,y&7)&63);
  u32 v=((u32*)slstatic_art.data)[k];if(v&255u)assert(((u32*)slstatic_depthTex[level].data)[dest]==v);
 }
 for(int i=0;i<count;i++)for(int j=0;j<128*128;j++){u32 v=((u32*)slstatic_depthTex[i].data)[j];if(v&255u){int yTile=j/64/16,xTile=j/64%16;int source=((yTile+16)*32+xTile+(i>=count/2?16:0))*64+j%64;assert(v==((u32*)slstatic_art.data)[source]);}}
 now+=45;}
 sw_staticLayers=9;testSlider=0;int beforeDraw=draws;slstatic_drawNoise(false,1);int flatDraws=draws-beforeDraw;assert(slstatic_depthCount==8&&slstatic_partitionMs==0);testSlider=1;beforeDraw=draws;slstatic_drawNoise(false,1);assert(draws-beforeDraw>flatDraws&&slstatic_depthCount==8);sw_staticLayers=3;
 slstatic_depthFree();
 slstatic_draw(false,"Empty");assert(slstatic_ready);slstatic_draw(true,"Empty");for(int i=0;i<20;i++){now+=17;slstatic_ribbon(false);}assert(slstatic_notice.shown==1);slstatic_wanted=NULL;for(int i=0;i<20;i++){now+=17;slstatic_ribbon(false);}assert(slstatic_notice.shown==0);slstatic_free();assert(!slstatic_ready&&!slstatic_source);
 slload_begin(0,true);assert(slload_active&&slload_snapReady[0]&&slload_snapReady[1]&&slload_snapReady[2]);slload_update("Scanning","2 / 5",2,5,true);slload_end();assert(!slload_snapReady[0]&&!slload_snapReady[1]&&!slload_snapReady[2]);
 /* Suspend then close: no VBlank or frame operations after close. */
 slload_begin(0,true);slstatic_drawNoise(false,1);assert(slstatic_ready);
 sl_app_event(APTHOOK_ONSUSPEND,NULL);mockClose=true;assert(!sl_app_poll());
 int beforeFrames=frames,beforeSync=syncs,beforePolls=polls;
 slload_update("After close",NULL,0,0,true);slload_end();slstatic_free();slload_frame(NULL,NULL,0,0,1);slload_begin(0,false);
 assert(frames==beforeFrames&&syncs==beforeSync&&polls==beforePolls);
 assert(!slload_active&&!slstatic_ready&&!slstatic_source);
 /* Restore is not close, so normal cleanup still fences the queue. */
 mockClose=mockSuspended=sl_app_closing=false;sl_app_event(APTHOOK_ONRESTORE,NULL);assert(sl_app_poll());
 slstatic_drawNoise(false,1);beforeFrames=frames;slstatic_free();assert(frames==beforeFrames+1);
 /* A close while the preparing entrance animation is running must unwind. */
 mockHook=sl_app_event;closeAt=polls+3;slload_begin(0,true);assert(sl_app_closing&&sl_app_suspended&&!slload_active&&!slload_snapReady[0]);
 puts("PASS: loading renderer compiles against host shims, native art, span geometry, snapshot packing, persistent ribbon and cleanup");return 0;}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d);(p/'romfs:').symlink_to(root/'romfs',target_is_directory=True);src=p/'test.c';src.write_text(code);exe=p/'test';subprocess.run(['cc','-std=c11','-O2','-Werror=implicit-function-declaration','-I',str(root/'source'),str(src),'-lm','-o',str(exe)],check=True);subprocess.run([str(exe)],cwd=p,check=True)
