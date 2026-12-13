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
extra=extra.replace('#include "slhelp.h"',r'''
#include "slvideo_prefs.h"
static int videoSettingsPage,videoScrubFramesPerTurn=20,videoResolutionDivisor=1;
static bool videoHardwareNew3DS=true,videoTouchHeld,videoPlaying;
static int vp_saves,vp_resets;
static void videoResetBenchmark(void){vp_resets++;}
static void videoTogglePlayback(void){videoPlaying=!videoPlaying;}
static void saveVideoPlayerSettings(void){vp_saves++;}
#define VPS_NATIVE_AVAILABLE 1
#include "slvideo_settings.h"
#include "slhelp.h"
''')
post=r'''
int main(void){
 mkdir("sdmc:",0777);mkdir("sdmc:/3ds",0777);mkdir("sdmc:/3ds/StereoLab",0777);mkdir("sdmc:/3ds/StereoLab/data",0777);mkdir("sdmc:/3ds/StereoLab/data/settings",0777);
 videoPlayer=true;videoPlaying=true;vps_begin();assert(videoSettingsOpen&&!videoPlaying&&gh_screen()==51);vps_draw();gh_register(51);assert(gh_n==9);
 assert(vp_divisor(0,true)==1&&vp_divisor(0,false)==2&&vp_divisor(3,false)==4);
 for(int i=0;i<VP_COUNT;i++){int old=vp_values[i];vps_step(i,99);assert(vp_values[i]==vp_max[i]);vps_step(i,-99);assert(vp_values[i]==0);vps_step(i,old);assert(vp_values[i]==old);}
 float w,h,c;vp_box(2,1,&w,&h,&c);assert(fabsf(w-320)<.01&&fabsf(h-240)<.01&&fabsf(c-1)<.01);vp_box(2,5,&w,&h,&c);assert(fabsf(w-400)<.01&&h<240&&c>0);
 vps_step(VP_RES,2);assert(videoResolutionDivisor==2&&vp_resets>0);vps_page(1);vps_draw();gh_register(52);assert(gh_n==7);vps_step(VP_SCRUB,1);assert(videoScrubFramesPerTurn==30);
 vps_action(VPS_FOLDER);assert(gh_screen()==53);vps_presetAction(4);assert(vps_presetCount==1);vps_loadPresets();assert(vps_presetCount==1);vps_step(VP_SCRUB,-1);vps_presetAction(1);assert(videoScrubFramesPerTurn==30&&!vps_modal);
 ghtick(KEY_SELECT,KEY_SELECT,0);ghtick(0,0,KEY_SELECT);assert(gh_state==5);ghtick(KEY_B,KEY_B,0);assert(!gh_state);pos=(touchPosition){130,44};ghtick(KEY_TOUCH,KEY_TOUCH,0);assert(gh_state==2&&gh_py>=270);ghtick(0,0,KEY_TOUCH);assert(gh_state==4);ghtick(KEY_B,KEY_B,0);vps_close();assert(!videoSettingsOpen&&!sgs_ready);gh_register(50);assert(gh_n>=15);int count;assert(gh_controls(50,2,&count)&&count==3);
 puts("PASS video settings: two pages, value bounds, resolution, aspect geometry, scrub speed, preset persistence, fixed Help");return 0;}
'''

with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'test.c';p.write_text(pre+extra+post);exe=Path(d)/'test'
 subprocess.run(['cc','-std=c11','-Werror=implicit-function-declaration','-I',str(root/'source'),str(p),'-lm','-o',str(exe)],check=True)
 subprocess.run([str(exe)],cwd=d,check=True)
