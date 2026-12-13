#!/usr/bin/env python3
"""Compile actual wallpaper UI with the existing renderer host stubs; exercise state, persistence, cadence."""
from pathlib import Path
import subprocess,tempfile,os,shutil
root=Path(__file__).resolve().parents[1]
base=(root/'tools/test_swirl_renderer_host.py').read_text().split("code=r'''",1)[1].split('int main(void)',1)[0]
# UI sprites can scale in x/y independently.
base=base.replace('sx>0&&sx==sy','sx!=0&&sy>0')
# Use the actual Biomes settings implementation, not a mock of its fields.
base=base.replace('static bool slbm_auto=true,slbm_transitions=true;static float slbm_cycleSeconds=90,slbm_transitionSeconds=20,slsocial_flatten=1,slpng_depthStrength=1,slpng_logoDepth=3;', 'static float slsocial_flatten=1,slpng_depthStrength=1,slpng_logoDepth=3;')
base=base.replace('#define slbm_save() ((void)0)', '')
base=base.replace('#include "slswirl.h"', r'''#include <sys/stat.h>
static float slterrain_roadWidth=.2f;
static bool sl3d_paused=false;
static unsigned terrainInvalidations;
static void slterrainInvalidate(void){++terrainInvalidations;}
static float slterrain_clamp(float x,float lo,float hi){return fmaxf(lo,fminf(hi,x));}
#include "sl_biome_state.h"
#include "slswirl.h"''')
base=base.replace('static float drawX[3];static int drawCount;', 'static float drawX[3];static int drawCount;static int artDraws,fontDraws;')
base=base.replace('if(drawCount<3)drawX[drawCount]=x;', 'if(p){C2D_ImageTint*t=p;if(t->blend==0)artDraws++;else if(t->blend==1)fontDraws++;}if(drawCount<3)drawX[drawCount]=x;')
code=base+r'''
#define KEY_Y 128
#define KEY_L 256
#define KEY_R 512
#define KEY_TOUCH 1024
#define GPU_A8 3
typedef uint16_t u16;
static bool slpng_showLogo=true,slh_debug=false,slterrain_menu=false,dm_dirty=false;
static float slsc_fps=40,fw_fps=20,dm_fieldFps=10,lf_fieldFps=25;
static unsigned uiReady[22];static C3D_Tex uiTex[22];static u32 dark,white;
#define slpng_saveSettings() ((void)0)
#define slh_resetClock() ((void)0)
#define slr_post(...) ((void)0)
#define slc_loadArt() ((void)0)
#define slc_loadFont() ((void)0)
#define slc_art(...) ((void)0)
#define slc_panel(...) ((void)0)
#define slc_pill(...) ((void)0)
#define slc_text(...) ((void)0)
#define printCentered(...) ((void)0)
#define drawUiCrop(...) ((void)0)
#define C2D_DrawTriangle(...) ((void)0)
#define C2D_DrawImageAtRotated(...) ((void)0)
static float slc_width(int f,const char*s){(void)f;return strlen(s)*5;}
static bool slasset_read(const char*p,void*d,size_t n){(void)p;memset(d,0,n);return true;}
typedef struct{int x;}SwkbdState;
#define SWKBD_TYPE_NORMAL 0
#define SWKBD_BUTTON_RIGHT 1
#define swkbdInit(...) ((void)0)
#define swkbdSetHintText(...) ((void)0)
static int swkbdInputText(SwkbdState*k,char*s,size_t n){(void)k;snprintf(s,n,"Test preset");return 1;}
typedef struct{int px,py;}touchPosition;static touchPosition tp;
static void hidTouchRead(touchPosition*t){*t=tp;}
static bool slbench_active=false;
/* Count the first pixel row of each actual rendered reward star. */
static int nameStars,sectionStars;
static void testRewardRect(float x,float y,float z,float w,float h,u32 color){
 (void)color;
 if(z!=.997f||w!=1||h!=1)return;
 if(x>=40&&x<=95&&y==115)++nameStars;
 if(x==187&&y==69)++sectionStars;
}
#undef C2D_DrawRectSolid
#define C2D_DrawRectSolid(x,y,z,w,h,c) testRewardRect(x,y,z,w,h,c)
#include "slwallpaper_ui.h"
int main(void){
 slbm_load();wp_unlockMask=7;sw_menu=1;sw_row=7;wpu_enter();assert(wpu_selection==7&&wpu_active()==0);wpu_settings();assert(sw_menu==9&&wpu_active()==0);assert(wpu_count(9)==18&&wpu_pages()==6);assert(wpu_width("Style:")>0);char line[80];wpu_line(9,0,line);assert(strstr(line,"Style:"));
 int orig=fw_frequency;wpu_adjust(1,1);assert(fw_frequency==orig+1);wpu_undo(-1);assert(fw_frequency==orig);wpu_undo(1);assert(fw_frequency==orig+1);
 wpu_presetNew();assert(wpu_presetCount==1);wpu_adjust(1,1);assert(fw_frequency==orig+2);wpu_presetLoad();assert(wpu_presetCount==1);assert(wpu_apply(9,&wpu_presets[0].snap)&&fw_frequency==orig+1);wpu_presetDelete();wpu_presetLoad();assert(wpu_presetCount==0);
 WpuSnapshot bad=wpu_capture(9);bad.value[0]=999;assert(!wpu_apply(9,&bad));bad=wpu_capture(9);bad.value[1]=NAN;assert(!wpu_apply(9,&bad));
 for(int m=2;m<=9;m++){sw_menu=m;wpu_page=0;int n=wpu_count(m);assert(n>0&&n<=32);WpuSnapshot v=wpu_capture(m);assert(wpu_valid(m,&v));int seen=0;for(int j=0;j<wpu_basePages();j++){wpu_page=j;assert(wpu_first()==seen);seen=wpu_end();for(int i=wpu_first();i<wpu_end();i++){wpu_line(m,i,line);assert(*line);}}assert(seen==(m==7?15:n));for(int j=wpu_basePages();j<wpu_pages();j++){wpu_page=j;for(int i=wpu_first();i<wpu_end();i++){wpu_uiLine(i,line);assert(*line);}}}
 sw_menu=9;wpu_page=0;wpu_compact=false;assert(wpu_maxScroll()>0);wpu_compact=true;assert(wpu_maxScroll()<61);wpu_scroll=999;wpu_clampScroll();assert(wpu_scroll==wpu_maxScroll());
 wpu_selection=7;wpu_loadSelected();assert(wpu_active()==7&&sw_menu==9);wp_unlockMask=0;wpu_select(-2);assert(wpu_selection==5);wpu_loadSelected();assert(wpu_active()==7&&wpu_modal==2);wpu_modal=0;
 wpu_battery=2;wpu_forceFrame=false;wpu_renderAt=100;for(int i=0;i<8;i++)assert(wpu_saverLimits[i]==10&&wpu_fpsLimits[i]==60);assert(!wpu_due(199,true,false));assert(wpu_due(200,true,false));assert(!wpu_due(210,true,false));assert(wpu_due(210,false,false));wpu_battery=1;slsmart_remember(wpu_active(),0,30,0);wpu_smartTick(500);wpu_adaptAt=0;slsc_fps=20;wpu_due(2000,true,false);assert(wpu_qualityTier==1&&wpu_smartRate==30);slsc_fps=60;wpu_due(4000,true,false);assert(wpu_smartRate==30);
 sw_menu=1;wpu_focus=2;int selected=wpu_selection;wpu_input(KEY_DLEFT,0,0);assert(wpu_focus==1&&wpu_selection==selected);wpu_focus=0;int battery=wpu_battery;wpu_input(KEY_DLEFT,0,0);assert(wpu_focus==7&&wpu_battery==battery);wpu_fpsLimits[7]=45;wpu_saverLimits[7]=25;wpu_writePrefs();wpu_battery=0;wpu_readPrefs();assert(wpu_battery==1&&wpu_fpsLimits[7]==45&&wpu_saverLimits[7]==25);
 /* Regression: call the actual draw path, including artwork and glyphs. */
 sw_menu=9;wpu_page=0;wpu_selection=7;wpu_compact=false;wpu_scroll=0;wpu_modal=0;wpu_focus=1;wpu_draw();assert(artDraws>10&&fontDraws>10);assert(wpu_hit(200,89)==30);assert(wpu_hit(200,89+wpu_height(0))==31);wpu_scroll=wpu_maxScroll();assert(wpu_scroll>=0);wpu_draw();
 /* Bubbles is bundled, but both reward marks depend on Hearts entitlement.
    Exercise every mask, including unrelated Datamosh/Fireworks rewards. */
 sw_menu=5;wpu_selection=4;wpu_page=wpu_basePages()+1;wpu_scroll=0;
 for(unsigned mask=0;mask<8;mask++){
  wp_unlockMask=mask;nameStars=sectionStars=0;wpu_draw();
  assert(wp_visible(4));assert(nameStars==((mask&4u)?1:0));
  assert(sectionStars==((mask&4u)?1:0));
 }
 sw_menu=9;wpu_selection=7;wpu_page=0;
 wpu_fpsSince=1000;wpu_fpsFrames=19;wpu_noteFrame(2000,true);assert(wpu_renderFps==20);sw_fireworks=true;assert(wpu_topFps()<=20);
 sw_menu=5;wp_unlockMask=7;wpu_page=wpu_basePages()+1;wpu_historyStart();assert(wpu_uiSet(36,2));wpu_historyCommit();assert(wpu_uiSet(37,75));wpu_historyCommit();wpu_undo(-1);assert(bl_shapeMode==2&&bl_heartChance!=75);wpu_undo(1);assert(bl_heartChance==75);wp_unlockMask=0;assert(!wpu_uiSet(36,1));/* Actual Biomes model: all 11 landscapes, all five public pages. */
 sw_menu=1;wpu_selection=0;wpu_settings();assert(sw_menu==10&&wpu_pages()==5);
 for(int b=0;b<SLBM_COUNT;b++){
  wpu_page=0;assert(wpu_uiSet(0,b));assert(wpu_biome==b);WpuSnapshot v=wpu_capture(10);assert(wpu_valid(10,&v));
  for(int j=0;j<wpu_pages();j++){wpu_page=j;wpu_rowFocus=wpu_rowFirst();wpu_scroll=0;assert(wpu_visibleRow(wpu_rowFocus));int n=0;for(int i=wpu_first();i<wpu_end();i++){if(!wpu_visibleRow(i))continue;++n;wpu_uiLine(i,line);assert(*line&&wpu_helpForRow(i)&&*wpu_helpForRow(i));}assert(n>0);wpu_draw();}
 }
 wpu_page=0;wpu_uiSet(0,SLBM_DESERT);assert(wpu_biomeRow(28).ptr==&slbm_tumbleChance[SLBM_DESERT]);assert(!wpu_visibleRow(23));
 float oldTumble=slbm_tumbleChance[SLBM_DESERT];wpu_page=3;assert(wpu_uiSet(28,.65));wpu_historyCommit();assert(fabs(slbm_tumbleChance[SLBM_DESERT]-.65)<.0001);wpu_undo(-1);assert(slbm_tumbleChance[SLBM_DESERT]==oldTumble);wpu_undo(1);assert(fabs(slbm_tumbleChance[SLBM_DESERT]-.65)<.0001);
 wpu_presetNew();assert(wpu_presetCount==1);wpu_page=0;wpu_uiSet(0,SLBM_UNDERWATER);assert(wpu_presetCount==0&&!wpu_visibleRow(18)&&wpu_biomeRow(28).ptr==&slbm_fishBiomeDensity[SLBM_UNDERWATER]);assert(wpu_biomeRow(23).ptr==&slbm_preset[SLBM_UNDERWATER].weather[SLBM_BUBBLE]);
 wpu_uiSet(0,SLBM_CITY);assert(wpu_biomeRow(11).ptr==&slbm_cityDensity[SLBM_CITY]);wpu_uiSet(0,SLBM_DESERT);assert(wpu_presetCount==1);assert(wpu_apply(10,&wpu_presets[0].snap));
 WpuSnapshot malformed=wpu_capture(10);malformed.value[8]=.9;malformed.value[9]=.1;assert(!wpu_apply(10,&malformed));
 wpu_biomeSave();slbm_save();slbm_tumbleChance[SLBM_DESERT]=0;slbm_v346Load();assert(fabs(slbm_tumbleChance[SLBM_DESERT]-.65)<.0001);
 wpu_page=3;assert(wpu_uiSet(28,.2));wpu_historyCommit();wpu_biomeSave();slbm_tumbleChance[SLBM_DESERT]=0;slbm_v346Load();assert(fabs(slbm_tumbleChance[SLBM_DESERT]-.2)<.0001);
 wpu_page=0;bool oldAuto=slbm_auto;wpu_activateRow(2);assert(slbm_auto!=oldAuto);wpu_activateRow(2);assert(slbm_auto==oldAuto);
 wpu_page=3;wpu_rowFocus=wpu_rowFirst();for(int n=0;n<20;n++){wpu_input(KEY_DDOWN,0,0);assert(wpu_visibleRow(wpu_rowFocus));}

 for(int k=0;k<8;k++){wpu_saverLimits[k]=k+1;}wpu_writePrefs();for(int k=0;k<8;k++)wpu_saverLimits[k]=20;wpu_readPrefs();for(int k=0;k<8;k++)assert(wpu_saverLimits[k]==k+1);
 for(int k=0;k<=19;k++)assert(wpu_saverIndex(wpu_saverFromIndex(k))==k);
 sw_menu=2;wpu_selection=1;wpu_page=wpu_basePages();wpu_historyStart();wpu_touching=true;wpu_sliderDrag=true;wpu_forceFrame=true;assert(!wpu_due(10000,true,false));wpu_touching=wpu_sliderDrag=false;wpu_pauseUntil=0;assert(wpu_due(10150,true,false));
 assert(wpu_uiSet(35,1));wpu_historyCommit();assert(sw_vector);wpu_undo(-1);assert(!sw_vector);wpu_undo(1);assert(sw_vector);
 sw_menu=6;wpu_page=wpu_basePages()+1;wpu_historyStart();assert(wpu_uiSet(39,0)&&wpu_uiSet(40,2)&&wpu_uiSet(41,1));wpu_historyCommit();assert(!dm_smearOn&&dm_smearQuality==2&&dm_smearPermanent);wpu_undo(-1);assert(dm_smearOn&&dm_smearQuality==0&&!dm_smearPermanent);wpu_undo(1);assert(!dm_smearOn&&dm_smearQuality==2&&dm_smearPermanent);
 sw_menu=5;wpu_page=wpu_basePages()+2;assert(wpu_first()==43&&wpu_end()==45);assert(wpu_uiSet(43,55)&&wpu_uiSet(44,7));wpu_writePrefs();wp_photoSeconds[0]=20;wp_photoFade[0]=4;wpu_readPrefs();assert(wp_photoSeconds[0]==55&&wp_photoFade[0]==7);
 /* Learning starts at saved rate/tier and persists independent stereo profiles. */
 wpu_battery=1;wpu_smartKey=-1;wpu_smartStereo=1;int engine=wpu_active();assert(slsmart_remember(engine,1,25,3));wpu_smartTick(20000);assert(wpu_smartRate==25&&wpu_qualityTier==3);assert(slsmart_get(engine,0).rate!=25);wpu_smartRate=30;wpu_qualityTier=2;slsc_fps=57;wpu_profileWriteAt=0;wpu_dirty=false;wpu_touching=false;wpu_smartTick(21500);wpu_smartTick(23000);wpu_smartTick(24500);assert(wpu_profileWriteAt==24500&&slsmart_get(engine,1).rate==30);memset(slsmart_profiles,0,sizeof slsmart_profiles);wpu_readPrefs();assert(slsmart_get(engine,1).rate==30&&slsmart_get(engine,1).tier==2);wpu_battery=0;wpu_due(26000,true,false);assert(wpu_qualityTier==0);wpu_battery=1;wpu_due(27500,true,false);assert(wpu_qualityTier==2&&wpu_smartRate==30);
 wpu_presetDelete();wpu_releaseArt();puts("PASS: wallpaper rows, groups, history, validated presets, unlocks, load separation, scroll limits, cadence, persistence");return 0;}
'''
with tempfile.TemporaryDirectory() as d:
 settings=Path(d)/'sdmc:/3ds/StereoLab/data/settings';settings.mkdir(parents=True)
 fixture=os.environ.get('SL_BIOME_TEST_SETTINGS')
 if fixture: shutil.copyfile(fixture,settings/'biomes_settings.txt')
 p=Path(d)/'test.c';p.write_text(code);exe=Path(d)/'test';subprocess.run(['cc','-std=c11','-O1','-Werror=implicit-function-declaration','-I',str(root/'source'),str(p),'-lm','-o',str(exe)],check=True);subprocess.run([str(exe)],cwd=d,check=True)
