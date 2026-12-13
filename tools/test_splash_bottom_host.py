#!/usr/bin/env python3
"""Exercise the actual home input/animation C code with host stubs (not a GPU test)."""
from pathlib import Path
import subprocess,tempfile,os
root=Path(__file__).resolve().parents[1]
code=(root/'source/slhome.h').read_text().split('/* One RGBA8 atlas')[0].replace('#include "slhome_vsh_shbin.h"','')
pre=r'''
#include <stdbool.h>
#include <stdint.h>
#include <math.h>
#include <stdlib.h>
#include <assert.h>
#include <stdio.h>
typedef uint32_t u32;typedef uint64_t u64;
static int sw_menu=0,sw_row=0;static bool sw_enabled=false,sw_static=false,sw_flake=false,sw_bubbles=false,sw_datamosh=false,sw_lattice=false,sw_observatory=false,sw_fireworks=false;
#define KEY_A 1
#define KEY_B 2
#define KEY_SELECT 4
#define KEY_L 8
#define KEY_R 16
#define KEY_DUP 32
#define KEY_DDOWN 64
#define KEY_DLEFT 128
#define KEY_DRIGHT 256
#define KEY_TOUCH 512
typedef struct {int px,py;} touchPosition;
static touchPosition pos;
static u64 ms=100;
static u64 osGetTime(void){return ms;}
static void hidTouchRead(touchPosition *t){*t=pos;}
static bool slterrain_menu=false,inGallery=false,popup=false,videoPlayer=false,prefer3D=false;
static int selected=0,photoCount=3,cellCount=3,selectedCell=0;
static int galleryCells[3]={0,1,2};
static void ensureVisible(void){} static void gallerySyncScroll(void){}
static struct {bool isVideo,hasMpo,mode3D;} photos[3]={{false,0,0},{true,0,0},{true,0,0}};
static bool hiddenAllowed(int i){return i!=2;}
static void enterGallery(void){inGallery=true;}
static void videoStop(void){videoPlayer=false;}
static void videoStart(void){videoPlayer=photos[selected].isVideo;}
static bool directVideoOpen(void){selected=1;videoStart();inGallery=true;return videoPlayer;}
static void directVideoRestore(void){selected=0;inGallery=false;}
static void clearPreview(void){} static void releaseHeldPreview(void){} static void cancelPreviewJob(void){} static void cancelThumbJob(void){}
static void slc_inboxOpen(void){}
static void sl3dInput(u32 d,u32 h){(void)h;if(d&KEY_SELECT)slterrain_menu=!slterrain_menu;if(d&KEY_B)slterrain_menu=false;}
'''
post=r'''
static void frame(u32 d,u32 h,u32 u){ms+=16;slh_input(d,h,u);}
static void tap(int x,int y){pos=(touchPosition){x,y};frame(KEY_TOUCH,KEY_TOUCH,0);frame(0,0,KEY_TOUCH);}
static void settle(void){for(int i=0;i<100;i++)frame(0,0,0);}
int main(void){
 slh_ready=true;for(int p=0;p<3;p++)slh_anim[p][0]=(SLHAnim){1,1,0,1,0};
 frame(KEY_L,KEY_L,0);assert(slh_page()==2);frame(KEY_R,KEY_R,0);assert(slh_page()==0);
 for(int i=0;i<25;i++)frame(KEY_R,KEY_R,0);settle();assert(fabsf(slh_pagePos-slh_pageTarget)<.002f);
 tap(36,82);settle();assert(slh_page()==0);
 for(int i=0;i<22;i++)frame(KEY_DDOWN,KEY_DDOWN,0);settle();assert(slh_row[0]==2);
 for(int i=0;i<5;i++){assert(isfinite(slh_anim[0][i].icon));assert(fabsf(slh_anim[0][i].icon-(i==2))<.001f);assert(fabsf(slh_anim[0][i].platter-(i==2))<.001f);}
 pos=(touchPosition){180,30};frame(KEY_TOUCH,KEY_TOUCH,0);pos=(touchPosition){61,30};frame(0,KEY_TOUCH,0);assert(!slh_ribbonReleased);pos.px=60;frame(0,KEY_TOUCH,0);assert(slh_ribbonReleased&&slh_socialPending);frame(0,0,KEY_TOUCH);settle();assert(slh_ribbon<.01f);slh_socialPending=false;
 pos=(touchPosition){90,150};frame(KEY_TOUCH,KEY_TOUCH,0);pos=(touchPosition){109,163};frame(0,KEY_TOUCH,0);assert(slh_touch==5&&slh_dragX>0&&slh_dragX<=7&&slh_dragY>0);frame(0,0,KEY_TOUCH);settle();assert(fabsf(slh_dragX)<.01f&&fabsf(slh_dragY)<.01f);
 pos=(touchPosition){35,33};frame(KEY_TOUCH,KEY_TOUCH,0);assert(!slh_debug);frame(0,0,KEY_TOUCH);assert(sw_menu==1&&!slh_debug);sw_menu=0;frame(KEY_SELECT,KEY_SELECT,0);assert(sw_menu==10&&!slterrain_menu&&!slh_debug);sw_menu=0;
 sw_static=true;tap(35,33);assert(sw_menu==1&&sw_row==2);sw_menu=0;sw_static=false;
 tap(36,94);settle();assert(slh_page()==1);tap(200,131);assert(inGallery&&videoPlayer&&slh_videoFromHome&&selected==1);slh_leaveVideo();assert(!inGallery&&!videoPlayer&&selected==0);
 tap(200,116);assert(inGallery&&!videoPlayer);inGallery=false;
 pos=(touchPosition){205,152};frame(KEY_TOUCH,KEY_TOUCH,0);pos.py=92;frame(0,KEY_TOUCH,0);frame(0,0,KEY_TOUCH);settle();assert(slh_page()==2&&!inGallery);
 puts("PASS: wrapping, rapid page/category input, ribbon threshold, release-only buttons, public Biomes shortcut, direct video return, gallery tap, swipe separation");
}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'test.c';p.write_text(pre+code+post);exe=Path(d)/'test'
 subprocess.run([os.environ.get('CC','cc'),'-std=c11','-O2','-I',str(root/'source'),str(p),'-lm','-o',str(exe)],check=True)
 subprocess.run([str(exe)],check=True)
