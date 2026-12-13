#!/usr/bin/env python3
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
pre=(root/'tools/test_social_host.py').read_text().split("pre=r'''",1)[1].split("'''",1)[0]
extra=(root/'tools/test_editor_host.py').read_text().split("extra=r'''",1)[1].split('int main(void){',1)[0]
stubs=r'''
static int exportJpegQuality=88,previewPlaceholderMode,galleryScrollSpeed,revealStyle,revealTrigger,revealFrames=24,revealQuality,thumbCachePending=1,thumbCacheMode,thumbCacheBuildPhoto,thumbCacheDone,thumbCacheFailures;
static bool showNames,dayFirst,time24h,dateBlockShowYear,dateBlockLeftAligned,albumStartLeft,exportFeatherCrop,heartWideSwing,gradientBorders,thumbCacheAtlasPending=true,thumbCacheAtlas=true,thumbCacheApplying,thumbCacheIndexDirty,hiddenMode,showHiddenInFavorites,dm_warmed,rightPreviewReady,slider3DActive,revealReplay,stereoRevealPending;
static unsigned filterMask,dateYearMask,dateMonthMask;
#define FAVORITE_FILTER_BIT 16
static int dateRefresh,cacheApplies,rebuilds;
static void savePreviewPlaceholderMode(void){}static void saveTimePreference(void){}static void saveHeartSettings(void){}static void saveRevealPrefs(void){}static void saveFilterMask(void){}static void saveHiddenSettings(void){}static void hiddenRebuildGallery(void){rebuilds++;}static void applyFilterAndKeepSelection(void){rebuilds++;}
static void refreshDateCache(int mode){dateRefresh=mode;}static void thumbCacheApply(void){thumbCacheMode=thumbCachePending;thumbCacheAtlas=thumbCacheAtlasPending;cacheApplies++;}static void dm_cacheClear(void){}static void cancelThumbJob(void){}static bool ga_flush(void){return true;}static void thumbCacheSaveIndex(void){}static int thumbCacheEligibleCount(void){return 100;}
#define SGS_NATIVE_AVAILABLE 1
#include "slgallery_settings.h"
'''
extra=extra.replace('#include "slhelp.h"',stubs+'\n#include "slhelp.h"')
post=r'''
int main(void){
 mkdir("sdmc:",0777);mkdir("sdmc:/3ds",0777);mkdir("sdmc:/3ds/StereoLab",0777);mkdir("sdmc:/3ds/StereoLab/data",0777);mkdir("sdmc:/3ds/StereoLab/data/settings",0777);
 inGallery=true;sgs_begin();assert(settings&&sgs_ready&&settingsPage==0&&gh_screen()==70);
 for(int p=0;p<6;p++){sgs_changePage(p);sgs_draw();gh_register(70+p);assert(gh_n>=4);for(int i=sgs_start[p];i<sgs_start[p+1];i++)assert(sgs_controls[i].id==i);}
 sgs_changePage(0);sgs_set(GS_QUALITY,1,true);assert(exportJpegQuality==1);sgs_set(GS_QUALITY,100,true);assert(exportJpegQuality==100);sgs_set(GS_QUALITY,200,true);assert(exportJpegQuality==100);
 sgs_set(GS_JPEG,3,true);assert(!exportJpegPair);sgs_set(GS_JPEG,0,true);assert(exportJpegPair&&exportJpegMode==0);sgs_set(GS_MPO,0,true);assert(exportCameraMpo&&!exportMpo);
 char modeLabel[64];sgs_set(GS_CROP,2,true);sgs_value(GS_CROP,modeLabel);assert(!strcmp(modeLabel,"Smear")&&sle_get(SE_FLUSH)==2);sgs_set(GS_EDGES,3,true);sgs_value(GS_EDGES,modeLabel);assert(!strcmp(modeLabel,"None")&&sle_get(SE_EDGES)==3);sgs_set(GS_CROP,1,true);sgs_set(GS_EDGES,0,true);
 sgs_set(GS_START,1,true);assert(albumStartLeft&&rebuilds>0);albumStartLeft=false;sgs_loadExtra();assert(albumStartLeft);
 assert(sgs_cacheTargetBytes(0,2)==0&&sgs_cacheTargetBytes(460,4)==0);
 assert(sgs_cacheTargetBytes(100,0)==7ULL*(256*256*4+524));assert(sgs_cacheTargetBytes(100,1)==100ULL*(64*64*4+12));
 gh_context=70;gh_open(-1,"Preview Loading",sgs_controls[GS_PREVIEW].help,220,95,false);int pages;const char *sub;assert(gh_text(&pages,&sub)&&pages==3&&!strcmp(sub,"Preview Loading"));gh_page=1;assert(gh_text(&pages,&sub)&&!strcmp(sub,"Keep Previous"));gh_page=2;assert(gh_text(&pages,&sub)&&!strcmp(sub,"Thumbnail"));gh_state=0;
 gh_context=70;gh_open(-1,"MPO Save",sgs_controls[GS_MPO].help,119,56,false);assert(gh_text(&pages,&sub)&&pages==4);for(int mp=0;mp<2;mp++){gh_page=mp+1;assert(!strcmp(gh_text(&pages,&sub),sle_helpText(SE_MPO,mp)));SLEHelpLayout h=gh_layout();assert(h.n<12&&h.y>=0&&h.y+h.h<=240);}gh_state=0;
 sgs_changePage(4);for(int c=0;c<5;c++){sgs_set(GS_CACHE,c,true);assert(sgs_cacheIndex()==c);}assert(cacheApplies==0);sgs_set(GS_CACHE,3,true);
 pos=(touchPosition){214,103};sgs_input(KEY_TOUCH,KEY_TOUCH,0);sgs_input(0,0,KEY_TOUCH);assert(!dateRefresh);
 pos=(touchPosition){67,103};sgs_input(KEY_TOUCH,KEY_TOUCH,0);pos=(touchPosition){130,103};sgs_input(0,KEY_TOUCH,0);sgs_input(0,0,KEY_TOUCH);assert(!dateRefresh);
 pos=(touchPosition){67,103};sgs_input(KEY_TOUCH,KEY_TOUCH,0);pos=(touchPosition){214,103};sgs_input(0,KEY_TOUCH,0);sgs_input(0,0,KEY_TOUCH);assert(dateRefresh==1);
 pos=(touchPosition){67,186};sgs_input(KEY_TOUCH,KEY_TOUCH,0);pos=(touchPosition){214,186};sgs_input(0,KEY_TOUCH,0);sgs_input(0,0,KEY_TOUCH);assert(cacheApplies==1&&thumbCacheMode==2&&!thumbCacheAtlas);
 sgs_changePage(5);sgs_unlockDigit(0);assert(!sgs_digits);gh_open(-1,"Unlock",sgs_controls[GS_UNLOCK].help,100,170,false);gh_context=75;ghtick(KEY_B,KEY_B,0);assert(sgs_helpRead);
 for(int j=0;j<2;j++){for(int i=0;i<4;i++)sgs_unlockDigit(i);sgs_unlockConfirm();}assert(sgs_lockCode==27&&!sgs_locked);sgs_changePage(0);sgs_changePage(5);assert(sgs_locked);bool before=hiddenMode;sgs_set(GS_MODE,!before,true);assert(hiddenMode==before);
 for(int i=0;i<4;i++)sgs_unlockDigit(0);sgs_unlockConfirm();assert(sgs_locked);for(int i=0;i<4;i++)sgs_unlockDigit(i);sgs_unlockConfirm();assert(!sgs_locked);sgs_set(GS_MODE,!before,true);assert(hiddenMode!=before);
 sgs_changePage(0);sgs_set(GS_QUALITY,35,true);sgs_presetNew();assert(sgs_presetCount==1);sgs_loadPresets();assert(sgs_presetCount==1);sgs_set(GS_QUALITY,80,true);sgs_presetPage=0;sgs_presetAction(1);assert(exportJpegQuality==35&&cacheApplies==1&&sgs_lockCode==27);
 ghtick(KEY_SELECT,KEY_SELECT,0);ghtick(0,0,KEY_SELECT);assert(gh_state==5);ghtick(KEY_B,KEY_B,0);assert(!gh_state);pos=(touchPosition){130,44};ghtick(KEY_TOUCH,KEY_TOUCH,0);assert(gh_state==2&&gh_py>=270);ghtick(0,0,KEY_TOUCH);assert(gh_state==4);ghtick(KEY_B,KEY_B,0);sgs_end();assert(!settings&&!sgs_ready);
 puts("PASS gallery settings: six pages, preference persistence, 1–100 JPEG, five cache modes, complete swipe gate, Help-gated combination, lock, presets, fixed Help");return 0;}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'test.c';p.write_text(pre+extra+post);exe=Path(d)/'test'
 subprocess.run(['cc','-std=c11','-Werror=implicit-function-declaration','-I',str(root/'source'),str(p),'-lm','-o',str(exe)],check=True)
 subprocess.run([str(exe)],cwd=d,check=True)
