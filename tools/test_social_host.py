#!/usr/bin/env python3
"""Exercise actual local Social Feed input/state/UTF-8 against host C stubs."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
s=(root/'source/slsocial.h').read_text()
# GPU operations are stubs; compile and exercise the complete header.
pre=r'''
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <assert.h>
#include <sys/stat.h>
#define __3DS__ 1
#define SLF_HOST_TEST 1
typedef int SwkbdState;
#define SWKBD_TYPE_NORMAL 0
#define SWKBD_BUTTON_RIGHT 1
#define swkbdInit(...) ((void)0)
#define swkbdSetHintText(...) ((void)0)
#define swkbdSetInitialText(...) ((void)0)
static int swkbdInputText(SwkbdState*k,char*b,size_t n){snprintf(b,n,"Hello from test");return SWKBD_BUTTON_RIGHT;}
typedef uint64_t u64;typedef uint32_t u32;
#define KEY_B 1
#define KEY_DUP 2
#define KEY_DDOWN 4
#define KEY_L 8
#define KEY_R 16
#define KEY_X 32
#define KEY_Y 1024
#define KEY_A 64
#define KEY_TOUCH 128
#define KEY_DLEFT 256
#define KEY_DRIGHT 512
#include "sl_dpad_repeat.h"
#define GPU_RGBA8 0
#define GPU_A8 1
#define GPU_NEAREST 0
#define GPU_SCISSOR_NORMAL 0
#define GPU_SCISSOR_DISABLE 0
typedef struct{int px,py;}touchPosition;typedef struct{int dx,dy;}circlePosition;
static touchPosition pos;static u64 clockms=100;static int resets;
static void hidTouchRead(touchPosition*t){*t=pos;}static void hidCircleRead(circlePosition*p){p->dx=p->dy=0;}
static u64 osGetTime(void){return clockms;}static u64 svcGetSystemTick(void){return clockms*1234567;}static float osGet3DSliderState(void){return 1;}
static float slh_clamp(float x,float a,float b){return fminf(b,fmaxf(a,x));}static void slh_resetClock(void){resets++;}
typedef struct{void *data;} C3D_Tex;typedef struct{int dummy;} C2D_ImageTint;typedef struct{unsigned short w,h;float l,t,r,b;}Tex3DS_SubTexture;typedef struct{C3D_Tex*tex;Tex3DS_SubTexture*sub;}C2D_Image;
#define linearAlloc malloc
#define linearFree free
#define C3D_TexInit(...) true
#define C3D_TexUpload(...) ((void)0)
#define C3D_TexFlush(...) ((void)0)
#define C2D_PlainImageTint(...) ((void)0)
#define printHeaderDate(...) ((void)0)
#define printCounter(...) ((void)0)
static int galleryPreviewRequest;static void clearThumbs(void){}static void clearPreview(void){}static void releaseHeldPreview(void){}
static bool slasset_read(const char*p,void*d,size_t n){return true;}
#define C3D_TexDelete(...) ((void)0)
#define C3D_TexSetFilter(...) ((void)0)
#define C2D_DrawImageAt(...) ((void)0)
#define C2D_Flush(...) ((void)0)
#define C3D_SetScissor(...) ((void)0)
#define C3D_DepthTest(...) ((void)0)
#define C3D_CullFace(...) ((void)0)
#define C2D_DrawRectSolid(...) ((void)0)
#define C2D_Color32(...) 0
#define printTextZ(...) ((void)0)
#define drawPixelLabel(...) ((void)0)
#define drawUiCrop(...) ((void)0)
'''
post=r'''
static void tick(u32 d,u32 h,u32 u){clockms+=16;sls_input(d,h,u);}
int main(void){
 mkdir("sdmc:",0777);mkdir("sdmc:/3ds",0777);mkdir("sdmc:/3ds/StereoLab",0777);mkdir("sdmc:/3ds/StereoLab/data",0777);mkdir("sdmc:/3ds/StereoLab/data/settings",0777);
 sls_ready=true;assert(sls_begin());for(int i=0;i<80;i++)tick(0,0,0);assert(sls_age>=1.05f);assert(sls_selected==0);assert(sls_featured(0)==0&&sls_featured(1)==2);
 assert(sls_find(0,0xf1)&&sls_find(1,0xc1)&&sls_find(2,0x00e9));
 const unsigned char *utf=(const unsigned char*)"\xc3\xb1";assert(sls_utf8(&utf)==0xf1&&!*utf);
 tick(KEY_DDOWN,KEY_DDOWN,0);assert(sls_selected==1);
 for(int i=0;i<12;i++)tick(0,KEY_DDOWN,0);assert(sls_selected==1);
 for(int i=0;i<12;i++)tick(0,KEY_DDOWN,0);assert(sls_selected>=2&&sls_scroll>0&&sls_scroll<sls_scrollTarget);
 for(int i=0;i<80;i++)tick(0,KEY_DDOWN,0);assert(sls_selected==SLS_N-1&&sls_scroll<=SLS_MAX_SCROLL);
 for(int i=0;i<60;i++)tick(0,0,KEY_DDOWN);assert(fabsf(sls_scroll-SLS_MAX_SCROLL)<.01f);
 for(int z=0;z<=25;z++)for(int shift=-18;shift<=18;shift++){
  float u0,v0,u1,v1;sls_photoCrop(z*.01f,shift,&u0,&v0,&u1,&v1);
  assert(u0>=0&&u1<=1&&v0>=0&&v1<=1&&u1>u0&&v1>v0);
  assert(fabsf((u1-u0)-(v1-v0))<.0001f);
 }
 float u0,v0,u1,v1;sls_photoCrop(0,0,&u0,&v0,&u1,&v1);assert(u0==0&&v0==0&&u1==1&&v1==1);

 pos=(touchPosition){305,203};tick(KEY_TOUCH,KEY_TOUCH,0);assert(sls_touch==1);pos.py=41;tick(0,KEY_TOUCH,0);tick(0,0,KEY_TOUCH);assert(sls_scroll==0&&sls_selected==0);
 pos=(touchPosition){150,110};tick(KEY_TOUCH,KEY_TOUCH,0);pos.py=60;tick(0,KEY_TOUCH,0);tick(0,0,KEY_TOUCH);assert(sls_scroll>0);for(int i=0;i<100;i++)tick(0,0,0);assert(sls_scroll>=0&&sls_scroll<=SLS_MAX_SCROLL);
 sls_bottom();sls_top(false);sls_top(true);
 assert(sls_localId>=10000000&&sls_localId<=99999999);u32 profileId=sls_localId;char nickOut[48];strcpy(slf_userId,"89179437");ss84_nick(nickOut);assert(!strcmp(nickOut,"Anonymous#89179437"));slf_userId[0]=0;
 pos=(touchPosition){35,230};tick(KEY_TOUCH,KEY_TOUCH,0);tick(0,0,KEY_TOUCH);assert(sls_settings&&sls_statDraft==sls_cacheDraft);assert(sls_autoLoad);tick(KEY_Y,KEY_Y,0);assert(sls_sceneSettings);pos=(touchPosition){40,70};tick(KEY_TOUCH,KEY_TOUCH,0);assert(!sls_autoLoad);sls_autoLoad=true;sls_loadAuto();assert(!sls_autoLoad);tick(KEY_TOUCH,KEY_TOUCH,0);assert(sls_autoLoad);tick(KEY_B,KEY_B,0);assert(!sls_sceneSettings&&sls_settings);tick(KEY_DDOWN,KEY_DDOWN,0);int cacheBefore=sls_cacheDraft;tick(KEY_DRIGHT,KEY_DRIGHT,0);assert(sls_cacheDraft==cacheBefore);tick(KEY_A,KEY_A,0);assert(sls_cacheDraft==(cacheBefore+1)%4);assert(sls_statDraft==sls_cacheDraft);tick(KEY_X,KEY_X,0);assert(slfc_policy==sls_cacheDraft);tick(KEY_DUP,KEY_DUP,0);tick(KEY_A,KEY_A,0);assert(!strcmp(sls_localNick,"Hello from test"));sls_profileLoaded=false;sls_localId=0;strcpy(sls_localNick,"ANONYMOUS");sls_profileLoad();assert(sls_localId==profileId&&!strcmp(sls_localNick,"Hello from test"));tick(KEY_B,KEY_B,0);
 tick(KEY_A,KEY_A,0);assert(sld_open&&sld_count==20&&sld_selected==0&&sld_pred==2&&sld_confirmed==0);
 tick(KEY_DRIGHT,KEY_DRIGHT,0);assert(sld_selected==1&&sld_mid==2&&sld_confirmed==0);
 tick(0,0,0);tick(KEY_DRIGHT,KEY_DRIGHT,0);assert(sld_selected==2&&sld_animDir==1&&sld_confirmed==0);
 tick(0,0,0);tick(KEY_DUP,KEY_DUP,0);assert(sld_selected==0&&sld_animDir==-1&&sld_mid==-1);
 tick(0,0,0);tick(KEY_DRIGHT,KEY_DRIGHT,0);assert(sld_selected==1);tick(0,0,0);tick(KEY_DRIGHT,KEY_DRIGHT,0);assert(sld_selected==2);
 tick(0,0,0);tick(KEY_DLEFT,KEY_DLEFT,0);assert(sld_selected==1&&sld_animDir==-1&&sld_confirmed==0);
 tick(KEY_A,KEY_A,0);assert(sld_confirmed==1);
 for(int i=0;i<30;i++)tick(0,0,0);assert(sld_anim==1);
 pos=(touchPosition){25,127};tick(KEY_TOUCH,KEY_TOUCH,0);assert(sld_pressed==0);tick(0,0,KEY_TOUCH);assert(sld_reactions[sld_album][1]&1);
 pos=(touchPosition){44,127};tick(KEY_TOUCH,KEY_TOUCH,0);assert(sld_pressed==1);tick(0,0,KEY_TOUCH);assert(sld_modal==2);tick(KEY_A,KEY_A,0);assert(!sld_modal&&(sld_reactions[sld_album][1]&2)&&!strcmp(sld_comments[sld_album][1],"Hello from test"));
 pos=(touchPosition){66,127};tick(KEY_TOUCH,KEY_TOUCH,0);assert(sld_pressed==2);tick(0,0,KEY_TOUCH);assert(sld_reactions[sld_album][1]==7);
 assert(sld_dirty);for(int i=0;i<80;i++)tick(0,0,0);assert(!sld_dirty);
 memset(sld_reactions,0,sizeof(sld_reactions));memset(sld_comments,0,sizeof(sld_comments));sld_loaded=false;sld_read();assert(sld_reactions[sld_album][1]==7&&!strcmp(sld_comments[sld_album][1],"Hello from test"));
 pos=(touchPosition){300,10};tick(KEY_TOUCH,KEY_TOUCH,0);assert(sld_modal==1);
 pos=(touchPosition){229,72};tick(KEY_TOUCH,KEY_TOUCH,0);assert(sld_draftFilter==1&&sld_filter==0);pos=(touchPosition){272,151};tick(KEY_TOUCH,KEY_TOUCH,0);assert(sld_filter==1&&sld_count==1&&sld_order[0]==1);
 sls_bottom();sls_top(false);sls_top(true);
 pos=(touchPosition){43,230};tick(KEY_TOUCH,KEY_TOUCH,0);tick(0,0,KEY_TOUCH);assert(sld_modal==3&&sld_open); /* Host upload placeholder: footer invokes upload, not back. */
 tick(KEY_B,KEY_B,0);assert(!sld_modal&&sld_open);tick(KEY_B,KEY_B,0);assert(!sld_open&&sls_active);
 tick(KEY_B,KEY_B,0);for(int i=0;i<80;i++)tick(0,0,0);assert(!sls_active&&resets==1);
 assert(sls_bounce(0)==1&&sls_bounce(1)==0);for(int i=0;i<=1000;i++){float b=sls_bounce(i/1000.f);assert(isfinite(b)&&b>=-.04f&&b<=1);}
 /* Online data does not reuse the local album's reaction state. */
 sls_ready=true;assert(sls_begin());for(int i=0;i<80;i++)tick(0,0,0);sls_choose(0);slf_online=true;slf_feed.count=2;strcpy(slf_feed.posts[0].title,"Connection test");strcpy(slf_feed.posts[0].nickname,"StereoLab Test");strcpy(slf_feed.posts[1].title,"Another photo");
 tick(KEY_A,KEY_A,0);assert(sld_open&&sld_live&&sld_count==2&&sld_confirmed==0);tick(KEY_DRIGHT,KEY_DRIGHT,0);assert(sld_selected==1&&sld_confirmed==0);sls_autoLoad=false;for(int i=0;i<250;i++)tick(0,0,0);assert(sld_confirmed==0);tick(KEY_A,KEY_A,0);assert(sld_confirmed==1);tick(KEY_DLEFT,KEY_DLEFT,0);assert(sld_selected==0);sls_autoLoad=true;for(int i=0;i<250;i++)tick(0,0,0);assert(sld_confirmed==0);tick(KEY_DRIGHT,KEY_DRIGHT,0);tick(KEY_A,KEY_A,0);assert(sld_confirmed==1);sld_react(2);assert(sld_liveReactions[1]==0); /* No server response: do not fabricate a like. */
 slf_feed.posts[0].likes=2;slf_feed.posts[1].likes=8;sld_filterOpen();sld_draftSort=2;sld_filterApply();assert(sld_order[0]==1&&sld_order[1]==0);sld_filterOpen();sld_draftSort=1;sld_filterApply();assert(sld_order[0]==1);assert(!sld_commentSortReady());sld_filterOpen();sld_draftSort=2;sld_filterStep(1);assert(sld_draftSort==3);tick(KEY_B,KEY_B,0);assert(sld_sort==1);slf_feed.posts[0].hasCommentCount=slf_feed.posts[1].hasCommentCount=true;slf_feed.posts[0].comment_count=9;slf_feed.posts[1].comment_count=3;sld_filterOpen();sld_draftSort=3;sld_filterApply();assert(sld_order[0]==0&&sld_order[1]==1);sld_filterOpen();sld_filterAction(5);assert(sld_draftSort==0&&sld_sort==3);sld_filterApply();assert(sld_sort==0);sls_bottom();sls_top(false);tick(KEY_B,KEY_B,0);assert(!sld_open);slf_online=false;
 puts("PASS: local gallery entry/exit, dummy featured selection, UTF-8 glyph lookup, D-pad, vertical wheel, drag, bounds, transition endpoints; detail open/close, predicted skip, reactions, keyboard mock, persistence, filter");
}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'test.c';p.write_text(pre+s+post);exe=Path(d)/'test';subprocess.run(['cc','-std=c11','-O2','-I',str(root/'source'),str(p),'-lm','-o',str(exe)],check=True);subprocess.run([str(exe)],cwd=d,check=True)
