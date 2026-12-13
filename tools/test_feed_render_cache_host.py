#!/usr/bin/env python3
"""Host test of the actual network header using real libjpeg and GPU/thread shims.
Requires desktop C compiler, libjpeg, libcurl, libcrypto development libraries.
No HTTPS request is made by this test.
"""
from pathlib import Path
import tempfile, subprocess, json, sys
from PIL import Image
root=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as d:
 p=Path(d)
 (p/'test.c').write_text(r'''
#define SL_LEGACY_RENDER_TEST 1
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <math.h>
#include <errno.h>
#include <assert.h>
#include <setjmp.h>
#include <sys/stat.h>
#include <unistd.h>
#include <malloc.h>
#include <jpeglib.h>
#define __3DS__ 1
#define SL_VERSION "host-test"
static bool videoHardwareNew3DS=true;
#define PREVIEW_W 512
#define PREVIEW_H 256
#define GPU_RGBA8 0
#define GPU_LINEAR 0
#define GPU_NEAREST 0
#define U64_MAX UINT64_MAX
#define R_SUCCEEDED(x) ((x)>=0)
#define R_FAILED(x) ((x)<0)
typedef uint64_t u64;
typedef int Result;
static int cfgInitResult=0,cfgHashResult=0,cfgRefs=0;
static uint64_t cfgHash=UINT64_C(0x0123456789abcdef);
static Result cfguInit(void){if(cfgInitResult<0)return cfgInitResult;cfgRefs++;return 0;}
static void cfguExit(void){assert(cfgRefs==1);cfgRefs--;}
static Result CFGU_GenHashConsoleUnique(uint32_t salt,u64 *out){assert(cfgRefs==1&&salt==0xc4231u);*out=cfgHash;return cfgHashResult;}
#define linearAlloc malloc
#define linearFree free
typedef void* Thread;
static Thread threadCreate(void(*f)(void*),void*a,int b,int c,int d,bool e){return NULL;}
static void threadJoin(Thread t,uint64_t n){} static void threadFree(Thread t){} static int socInit(void*p,size_t n){return -1;}static void socExit(void){}
typedef struct{void*data;size_t n;} C3D_Tex;
typedef struct{unsigned short w,h;float l,t,r,b;}Tex3DS_SubTexture;
typedef struct{C3D_Tex*tex;Tex3DS_SubTexture*sub;}C2D_Image;
static bool C3D_TexInit(C3D_Tex*t,int w,int h,int format){t->n=w*h*4;t->data=malloc(t->n);return !!t->data;}static void C3D_TexUpload(C3D_Tex*t,void*p){memcpy(t->data,p,t->n);}static void C3D_TexSetFilter(C3D_Tex*t,int a,int b){}static void C3D_TexDelete(C3D_Tex*t){free(t->data);t->data=NULL;}
static void C2D_DrawImageAt(C2D_Image im,float x,float y,float z,void*t,float sx,float sy){assert(im.sub->l>=0&&im.sub->r<=1&&im.sub->b>=0&&im.sub->t<=1&&im.sub->l<im.sub->r&&im.sub->b<im.sub->t);}
static float previewAspect;static Tex3DS_SubTexture previewSub;
static bool loadPreview(const char*p,long offset,C3D_Tex*t,unsigned char**b){return false;}
typedef struct{struct jpeg_error_mgr pub;jmp_buf jump;int warnings;} ShareJpegError;
static void shareJpegFatal(j_common_ptr c){longjmp(((ShareJpegError*)c->err)->jump,1);}static void shareJpegMessage(j_common_ptr c,int l){if(l<0)((ShareJpegError*)c->err)->warnings++;}
static unsigned osGetWifiStrength(void){return 0;}
static uint64_t osGetTime(void){return 1000;}
static void C3D_TexFlush(C3D_Tex*t){}
static bool sw_datamosh=false,sw_fireworks=false;
#include "slfeed_net.h"
typedef uint8_t u8;typedef int16_t s16;typedef uint32_t u32;
#define MICU_ENCODING_PCM16_SIGNED 3
#define MICU_SAMPLE_RATE_8180 3
static int micInit(u8*b,u32 n){return -1;}static void micExit(void){}static int MICU_StartSampling(int a,int b,u32 c,u32 d,bool e){return -1;}static void MICU_StopSampling(void){}static u32 micGetSampleDataSize(void){return 0x3ffc;}static u32 micGetLastSampleOffset(void){return 0;}
static float slh_clamp(float x,float a,float b){return fminf(b,fmaxf(a,x));}static float osGet3DSliderState(void){return 1;}static u32 C2D_Color32(int r,int g,int b,int a){return 0;}static void C2D_DrawRectSolid(float x,float y,float z,float w,float h,u32 c){assert(w>=0&&h>=0);}

/* Compile the actual production mesh branch, not the non-GPU fallback. */
typedef struct {float x,y,z,w,u,v,r,g,b,a;} SLHVertex;
static bool slh_programReady=true;static int slh_program,slh_proj,topTarget,topRightTarget;
typedef int C3D_Mtx;typedef int C3D_AttrInfo;typedef int C3D_BufInfo;typedef int C3D_TexEnv;
#define C3D_BindProgram(...) ((void)0)
#define Mtx_OrthoTilt(...) ((void)0)
#define C3D_FVUnifMtx4x4(...) ((void)0)
#define C3D_GetAttrInfo() NULL
#define AttrInfo_Init(...) ((void)0)
#define AttrInfo_AddLoader(...) ((void)0)
#define C3D_GetBufInfo() NULL
#define BufInfo_Init(...) ((void)0)
static SLHVertex*drawVertices;static int drawCalls;
#define BufInfo_Add(b,ptr,...) (drawVertices=(ptr))
#define GSPGPU_FlushDataCache(...) ((void)0)
#define C3D_GetTexEnv(...) NULL
#define C3D_TexEnvInit(...) ((void)0)
#define C3D_TexEnvSrc(...) ((void)0)
#define C3D_TexEnvFunc(...) ((void)0)
#define C3D_DepthTest(...) ((void)0)
#define C3D_AlphaTest(...) ((void)0)
#define C3D_CullFace(...) ((void)0)
#define C3D_AlphaBlend(...) ((void)0)
#define C3D_SetScissor(...) ((void)0)
#define C3D_TexBind(...) ((void)0)
#define C2D_Flush() ((void)0)
#define C2D_Prepare() ((void)0)
#define C2D_SceneBegin(...) ((void)0)
#define GPU_TRIANGLES 0
static void C3D_DrawArrays(int type,int first,int count){assert(first>=0&&count>=0&&first+count<=2304&&count%3==0);drawCalls++;for(int i=first;i<first+count;i++){SLHVertex v=drawVertices[i];assert(isfinite(v.x)&&isfinite(v.y)&&v.u>=0&&v.u<=1&&v.v>=0&&v.v<=1&&v.a>=0&&v.a<=1);}}
static bool slasset_read(const char*p,void*d,size_t n){memset(d,0,n);return true;}
#define SLFILM_GPU 1
#include "slfilmstrip.h"

int main(int argc,char**argv){
 char ch[96],again[96];assert(slf_consoleHeader(ch)&&!cfgRefs);assert(!strcmp(ch,"X-StereoLab-Console: 7147a4ea09bf7c96bfa55248b18bcac433e41ae3b166a00ddfad69ebcf358ddc"));assert(slf_consoleHeader(again)&&!strcmp(ch,again));cfgHash++;assert(slf_consoleHeader(again)&&strcmp(ch,again));cfgHash=0;assert(!slf_consoleHeader(again)&&!cfgRefs);cfgHash=1;cfgHashResult=-1;assert(!slf_consoleHeader(again)&&!cfgRefs);cfgHashResult=0;cfgInitResult=-1;assert(!slf_consoleHeader(again)&&!cfgRefs);cfgInitResult=0;

 assert(slf_canCheckUpdate(1000));slf_lastUpdateCheck=1000;assert(!slf_canCheckUpdate(600999));assert(slf_canCheckUpdate(601000));assert(slf_canCheckUpdate(999));slf_lastUpdateCheck=0;float decodedAspect=0;unsigned char*decoded=slf_decodePreview(argv[1],&decodedAspect);assert(decoded&&fabsf(decodedAspect-1.f)<.001f&&decoded[0]==255);linearFree(decoded);assert(slf_loadAtlas(argv[1]));slf_atlasReady=true;slf_feed.count=20;for(int i=0;i<20;i++)slf_feed.posts[i].likes=i;assert(slf_featuredId(0)==19&&slf_featuredId(3)==16);slf_makeCover();assert(slf_coverReady);unsigned char*pix=slf_coverTex.data;for(int y=0;y<65;y++)for(int x=0;x<88;x++)assert(pix[slf_tileOffset(x,y,128)]==slf_coverMask[y*88+x]);for(int i=0;i<20;i++)assert(slf_drawAtlas(i,0,0,120,77,0,0));assert(slf_coverTop(0,0));slf_current=0;slf_page=0;slfilm_tick(.016f);slfilm_draw(0,0,false);slfilm_draw(0,0,true);assert(drawCalls==8&&slfilm_n==1584+18*6);slfilm_dustCount=32;slfilm_drawMode(0,0,0,false,false,false);assert(slfilm_n==144+32*6);slfilm_roomLayer=false;slfilm_drawMode(0,0,0,false,false,false);assert(slfilm_n==32*6);slfilm_roomLayer=true;slfilm_dustLayer=false;slfilm_drawMode(0,0,0,false,false,false);assert(slfilm_n==144);slfilm_dustLayer=true;slfilm_motionState=(SLFMotion){.dial=0,.zoom=2,.morph=.5f,.view=0,.detail=true};slf_texReady=true;slf_loaded=0;slf_aspect=4.f/3;slfilm_drawMode(0,0,0,false,true,true);assert(slfilm_n==1584+32*6+66);slf_texReady=false;slf_loaded=-1;float a,b,c,d2;slfm_project(80,0,0,1,0,&a,&b);slfm_project(80,0,0,1,0,&c,&d2);assert(a==c&&b==d2);slfm_project(200,0,0,-1,0,&c,&d2);slfm_project(200,0,0,1,0,&a,&b);assert(a>c&&b==d2);slfilm_free();mkdir("sdmc:",0777);mkdir("sdmc:/3ds",0777);mkdir("sdmc:/3ds/StereoLab",0777);mkdir("sdmc:/3ds/StereoLab/data",0777);mkdir(SLF_DIR,0777);slf_index.count=2;slf_index.revision=42;strcpy(slf_index.libs[0].id,"lib0");strcpy(slf_index.libs[1].id,"lib1");slf_saveLibraryCover(0);slf_saveLibraryCover(1);assert(slf_hasCover(0)&&slf_hasCover(1));for(int y=0;y<65;y++)for(int x=0;x<88;x++)assert(((unsigned char*)slf_libCover[0].data)[slf_tileOffset(x,y+188,256)]==slf_coverMask[y*88+x]);assert(slf_drawLibraryTop(0,0,.25f)&&slf_drawLibraryCover(1,0,0,0));/* Inactive atlas survives a browse switch; transfer ownership back without redecoding. */
 int cachedCount=0;void*atlasData=slf_atlasTex.data;slf_keepAtlas();assert(!slf_atlasReady&&slf_recentStrip(0,&cachedCount)&&cachedCount==20);slf_current=1;assert(slf_loadAtlas(argv[1]));slf_atlasReady=true;slf_keepAtlas();assert(slf_recentStrip(0,&cachedCount));assert(slf_takeAtlas(0,0,20)&&slf_atlasTex.data==atlasData);slf_current=0;slf_atlasReady=true;slf_dropRecentAtlases();assert(!slf_recentStrip(1,&cachedCount));
 slf_suspend();assert(slf_hasCover(0)&&slf_hasCover(1)&&!slf_atlasReady);slf_clearCovers();assert(!slf_hasCover(0)&&!slf_hasCover(1));assert(slf_restoreCover(0)&&slf_restoreCover(1));slf_clearCovers();slf_index.revision=43;assert(!slf_restoreCover(0));
 mkdir("sdmc:",0777);mkdir("sdmc:/3ds",0777);mkdir("sdmc:/3ds/StereoLab",0777);mkdir("sdmc:/3ds/StereoLab/data",0777);mkdir(SLF_DIR,0777);SLFPost post={0};post.bytes=10;for(int i=0;i<25;i++){snprintf(post.id,sizeof(post.id),"p%d",i);snprintf(post.sha256,sizeof(post.sha256),"%064x",i);char path[256];slf_cachePath(path,sizeof(path),post.sha256);FILE*f=fopen(path,"wb");assert(f);fwrite("0123456789",1,10,f);fclose(f);slfc_record(&post,true);snprintf(path,sizeof(path),SLF_DIR "/%s.right.jpg",post.sha256);f=fopen(path,"wb");assert(f);fwrite("0123456789",1,10,f);fclose(f);}slf_cacheSave();assert(slfc_count==20);char evict[256];snprintf(evict,sizeof(evict),SLF_DIR "/%064x.right.jpg",0);assert(access(evict,F_OK)!=0);slfc_mark(&post,true);slf_cacheCycle(3);slf_cacheSave();assert(slfc_count==1&&slfc_items[0].present&&slfc_items[0].favorite);slfc_count=0;slfc_policy=0;assert(slf_cacheIndexRead(SLF_DIR "/index.txt"));assert(slfc_policy==3&&slfc_count==1&&slfc_items[0].present&&slfc_items[0].favorite);int n,target;unsigned long long bytes,estimate;slf_cacheStats(&n,&bytes,&target,&estimate,&slf_feed);assert(n==1&&target==1&&bytes==20&&estimate==20);return 0;}
''')
 a=p/'atlas.jpg';Image.new('RGB',(512,512),(90,140,70)).save(a,quality=95)
 exe=p/'test';subprocess.run(['cc','-std=c11','-I',str(p),'-I',str(root/'tools/fixtures/updater_crypto'),'-I',str(root/'source'),str(p/'test.c'),'-o',str(exe),'-ljpeg','-lcurl','-lcrypto','-lm'],check=True);subprocess.run([str(exe),str(a)],cwd=p,check=True)
print('PASS: actual network header compiles with desktop platform shims; console digest stability, separation and CFG failures; full atlas JPEG decode, exact cover alpha, UVs, ranked cover, persistent cover reload and revision invalidation, paired-eye eviction, curved stereo UV bounds and persisted policy')
