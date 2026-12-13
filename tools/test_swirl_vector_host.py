#!/usr/bin/env python3
"""Compile the actual swirl renderer with desktop texture/input shims."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
code=r'''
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
static int vectorDraws=0;
#define C2D_DrawTriangle(...) (++vectorDraws)
#include "slswirl_vector.h"
int main(void){sw_vector=1;sw_socialPhase=0;sw_variation=false;sw_scale=1;sw_detail=1;sw_zoom=1;sw_time=2;sw_dirty=true;sw_weights[0]=sw_weights[1]=sw_weights[2]=sw_weights[3]=25;
 SwvPoint tri[3]={{0,0,0},{10,0,1},{0,10,1}},out[8];assert(swv_clip(tri,3,out,.5,true)==4);for(int i=0;i<4;i++)assert(out[i].v>=.5);
 for(int i=0;i<4;i++){now+=16;swv_render();}assert(swv_ready&&swv_count[swv_front]>0&&swv_count[swv_front]<=SWV_MAX);int front=swv_front;int n=swv_count[front];swv_render();assert(swv_front==front&&swv_count[front]==n);slider=1;assert(swv_draw(false));int left=vectorDraws;assert(left>0);assert(swv_draw(true));assert(vectorDraws==2*left);swv_close();assert(!swv_ready);puts("PASS: contour clipping, bounded mesh, atomic publication and shared stereo geometry");}
'''
with tempfile.TemporaryDirectory() as d:
 (Path(d)/'sdmc:/3ds/StereoLab/data/settings').mkdir(parents=True);p=Path(d)/'test.c';p.write_text(code);exe=Path(d)/'test';subprocess.run(['cc','-std=c11','-O2','-Werror=implicit-function-declaration','-I',str(root/'source'),str(p),'-lm','-o',str(exe)],check=True);subprocess.run([str(exe)],cwd=d,check=True)
