#!/usr/bin/env python3
"""Compile the actual editor with host UI stubs and test history, controls and presets."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
pre=(root/'tools/test_social_host.py').read_text().split("pre=r'''",1)[1].split("'''",1)[0]
extra=r'''
typedef uint16_t u16;
#define KEY_SELECT 1024
#ifndef KEY_Y
#define KEY_Y 2048
#endif
#define C2D_DrawImageAtRotated(...) ((void)0)
#define printText(...) ((void)0)
#define printCentered(...) ((void)0)
#define drawInfoPill(...) ((void)0)
#define drawFilterWindow(...) ((void)0)
static u32 white,dark,blue,cream;
static bool uiReady[20];static C3D_Tex uiTex[20];
#define SLF_NATIVE_NETWORK 1
#include "slcommunity_art.h"
static bool slc_texReady=true;
static bool slc_loadArt(void){return true;}
static int closeFocusDraws,pressedCloseDraws,grayHeaders,redHeaders,platterDraws,platterX[4];
static float bubbleIconX,bubbleIconY;static bool trackOverlay,overlayDepthOff;
static void slc_art(int id,float x,float y,float w,float h,bool flip,float z){if(id==SLC_CLOSEFOCUS)closeFocusDraws++;if(id==SLC_GRAYLEFT)grayHeaders++;}
#include "slsocial_assets.h"
static unsigned sls_utf8(const unsigned char**pp){unsigned c=**pp;if(c)(*pp)++;return c;}
static const SLSGlyph*sls_find(int f,unsigned cp){(void)f;for(unsigned i=0;i<sizeof(sls_font_medium)/sizeof(*sls_font_medium);i++)if(sls_font_medium[i].cp==cp)return &sls_font_medium[i];return NULL;}
static const char*slc_line(const char*s,char*out,size_t cap,float w,bool e){(void)e;size_t n=0,last=0;float width=0;while(s[n]&&n<cap-1){const SLSGlyph*g=sls_find(0,(unsigned char)s[n]);width+=g?g->advance:8;if(width>w)break;if(s[n]==' ')last=n;n++;}if(s[n]&&last)n=last;if(!n&&*s)n=1;memcpy(out,s,n);out[n]=0;const char*p=s+n;while(*p==' ')p++;return p;}
static void slc_loadFont(void){}
#define SL_HELP_GLYPH_METRICS 1
static void slc_text(int f,const char*s,float x,float y,float r,u32 c,float z){}
#define SP_POPUP_TOP_LEFT_RED 1
#define SP_POPUP_TOP_RED 2
#define SP_POPUP_TOP_RIGHT_RED 3
static void drawPopupTile(int tile,float x,float y,float w,float h,float z){redHeaders++;}
#define C2D_TextParse(...) ((void)0)
#define C2D_TextOptimize(...) ((void)0)
#define C2D_TextGetDimensions(o,x,y,w,h) (*(w)=40,*(h)=10)
#define C2D_DrawText(...) ((void)0)
#undef C2D_DrawImageAt
static void C2D_DrawImageAt(C2D_Image im,float x,float y,float z,void*t,float sx,float sy){if(im.sub->w==27&&im.sub->h==26&&y==31&&platterDraws<4){platterX[platterDraws++]=(int)x;}if(trackOverlay){assert(overlayDepthOff);if(im.sub->w==30&&im.sub->h==32){bubbleIconX=x;bubbleIconY=y;}}}
#undef drawUiCrop
static void drawUiCrop(int i,int sx,int sy,int w,int h,float x,float y,float z){if(i==10)pressedCloseDraws++;}

static int editCrop,editBrightness,editContrast,stereoEyeMovementMode,exportJpegMode,exportZoomMode,featherMode,editRefreshDelay,editPage,circleAxis,editorCstickRepeat;
static int exportCropMode=1;
static bool editMirrorV,editMirror,editInvert,editorCropVerticalAlignment,exportJpegPair,exportCameraMpo,exportMpo,smoothZoom,exportOriginalTime,stereoAlignmentGuide,stereoGhostOverlay,editorCropPanMode,editorOpen,editorBeforeAfter,editorLUsed;
static float editorCropPanX,editorCropPanY,stereoShift,viewZoom,stereoVerticalOffset,previewAspect=4.f/3;
enum {ADJ_HUE,ADJ_EXPOSURE,ADJ_SHADOWS,ADJ_HIGHLIGHTS,ADJ_SATURATION,ADJ_VIBRANCE,ADJ_SHARPEN,ADJ_BLACK,ADJ_WHITE,ADJ_GAMMA,ADJ_COUNT};
static int editAdj[ADJ_COUNT], saves;
static char exportMessage[80];
static int clampStep(int a,int l,int h){return a<l?l:a>h?h:a;}
static void clampEditorCropPan(void){}
static void slr_post(const char*s,bool b){}
static bool slload_tex(C3D_Tex*t,const char*p,int w,int h){return true;}
static void refreshEditedColors(void){}
static void saveExportPreferences(void){}
static bool savePhotoEdits(void){saves++;return true;}
static void exportEdited(void){}
static void slh_spring(float*x,float*v,float t,float k,float d,float dt){*x=t;*v=0;}
static bool previewModal;
static void slep_open(void){previewModal=true;}
static void slep_close(void){previewModal=false;}
static void slep_input(u32 down){(void)down;}
static void slep_sync(void){}
#include "sleditor.h"
static bool thumbCachePrompt,sharePanel,sls_active,uploadPicker,sls_settings,sls_sceneSettings,sld_open,videoPlayer,videoGalleryView,videoSettingsOpen,inGallery,popup,popupConfirm,dateSelectorOpen,filterOpen,settings,slh_debug;
static int slc_mode,slc_read=-1,sld_modal,settingsPage,sw_menu,popupX,popupY,selected,photoCount;
static struct {bool isVideo;} photos[1];
static int popupOptionButtonX(int i){return popupX+3+(i%2)*74;}
static int slh_page(void){return 0;}
#define C2D_DrawTriangle(...) ((void)0)
#define C2D_Prepare(...) (overlayDepthOff=false)
#define C2D_SceneBegin(...) (overlayDepthOff=false)
#undef C3D_DepthTest
#define C3D_DepthTest(enable,func,mask) (overlayDepthOff=!(enable))
#include "slhelp.h"
static void ghtick(u32 d,u32 h,u32 u){clockms+=16;gh_input(&d,&h,&u);}
int main(void){
 mkdir("sdmc:",0777);mkdir("sdmc:/3ds",0777);mkdir("sdmc:/3ds/StereoLab",0777);mkdir("sdmc:/3ds/StereoLab/data",0777);mkdir("sdmc:/3ds/StereoLab/data/settings",0777);
 sle_begin();assert(sle_ready&&sle_historyCount==1);
 sle_action(SE_EXPORT+100);assert(sle_modal==2&&previewModal);sle_modalInput(KEY_B,0,0);assert(!sle_modal&&!previewModal);
 sle_action(SE_EXPORT+100);sle_choice=0;sle_modalInput(KEY_A,KEY_A,0);sle_modalInput(0,0,KEY_A);assert(!sle_modal&&!previewModal);
 char modeLabel[40];for(int i=0;i<4;i++){sle_set(SE_EDGES,i);assert(sle_get(SE_EDGES)==i);assert(sle_helpText(SE_EDGES,i));}sle_value(&sle_controls[25],modeLabel);assert(!strcmp(modeLabel,"None")&&featherMode==3);sle_set(SE_EDGES,2);
 for(int i=0;i<3;i++){sle_set(SE_FLUSH,i);assert(sle_get(SE_FLUSH)==i);assert(sle_helpText(SE_FLUSH,i));}sle_value(&sle_controls[24],modeLabel);assert(!strcmp(modeLabel,"Smear"));sle_set(SE_FLUSH,1);assert(sle_helpCount(SE_EDGES)==4&&sle_helpCount(SE_FLUSH)==3);sle_set(SE_CROP,9000);sle_commit();assert(sle_photoChanged());sle_undo(-1);assert(!editCrop);sle_undo(1);assert(editCrop==9000);sle_undo(-1);sle_set(SE_INVERT,1);sle_commit();assert(sle_historyCount==2);sle_undo(1);assert(editInvert);
 sle_changePage(2);assert(sle_page()==2);sle_drag(11,258,100);assert(editAdj[ADJ_HUE]>2300);sle_set(SE_BRIGHT,100);sle_presetNew();assert(sle_presetCount==1);sle_loadPresets();assert(sle_presetCount==1);sle_set(SE_BRIGHT,0);sle_presetApply(0);assert(editBrightness==100);assert(sle_helpCount(SE_MPO)==3);assert(strstr(sle_helpText(SE_MPO,0),"640x480 (4:3)")&&strstr(sle_helpText(SE_MPO,0),"even when uploaded"));assert(strstr(sle_helpText(SE_MPO,1),"cropped aspect ratio"));for(int mp=0;mp<3;mp++){SLEHelpLayout h=sle_helpLayout(sle_helpText(SE_MPO,mp),sle_helpSubtitle(SE_MPO,mp),160,120,150);assert(h.n<12&&h.y>=0&&h.y+h.h<=240);assert(strstr(sle_helpText(SE_MPO,mp),h.lines[h.n-1])!=NULL);const char *body=sle_helpText(SE_MPO,mp);size_t tail=strlen(h.lines[h.n-1]);assert(tail<=strlen(body)&&!strcmp(body+strlen(body)-tail,h.lines[h.n-1]));}sle_finish(true);assert(saves==1);
 sle_begin();sle_set(SE_TIME,!exportOriginalTime);assert(!sle_photoChanged());sle_finish(true);assert(saves==1);
 sle_begin();sle_set(SE_CROP,5000);sle_finish(false);assert(editCrop==0);assert(saves==1);
 sle_begin();sle_draw();assert(platterDraws==3);for(int i=0;i<3;i++)assert(platterX[i]==134+32*i);
 sle_focus=SE_HELP+100;platterDraws=0;sle_draw();assert(platterDraws==3);
 clockms+=16;sle_input(KEY_A,KEY_A,0);assert(sle_helpDrag);clockms+=16;sle_input(0,0,KEY_A);assert(sle_modal==3&&!sle_helpDrag&&sle_helpId==SE_HELP);sle_input(KEY_B,KEY_B,0);
 clockms+=16;sle_input(KEY_A,KEY_A,0);for(int i=0;i<12;i++){clockms+=16;sle_input(0,KEY_A|KEY_DDOWN,0);}clockms+=16;sle_input(0,0,KEY_A);assert(sle_modal==3&&sle_helpId==SE_CROP);
 uiReady[9]=uiReady[10]=true;sle_draw();assert(closeFocusDraws);clockms+=16;sle_input(KEY_A,KEY_A,0);sle_draw();assert(pressedCloseDraws);sle_input(0,0,KEY_A);assert(!sle_modal);
 pos=(touchPosition){147,44};clockms+=16;sle_input(KEY_TOUCH,KEY_TOUCH,0);pos=(touchPosition){8,230};clockms+=16;sle_input(0,KEY_TOUCH,0);sle_input(0,0,KEY_TOUCH);assert(!sle_modal&&sle_respawnAt);
 pos=(touchPosition){147,44};clockms+=16;sle_input(KEY_TOUCH,KEY_TOUCH,0);pos=(touchPosition){200,105};clockms+=16;sle_input(0,KEY_TOUCH,0);sle_input(0,0,KEY_TOUCH);assert(sle_modal==3&&sle_helpId==SE_PAN);sle_input(KEY_B,KEY_B,0);
 sle_focus=3;editCrop=5000;float py=editorCropPanY;clockms+=16;sle_input(KEY_A,KEY_A,0);clockms+=16;sle_input(KEY_DDOWN,KEY_A|KEY_DDOWN,0);assert(sle_focus==3&&editorCropPanY<py);sle_input(0,0,KEY_A);
 sle_changePage(3);sle_focus=20;float vy=stereoVerticalOffset;clockms+=16;sle_input(KEY_A,KEY_A,0);clockms+=16;sle_input(KEY_DUP,KEY_A|KEY_DUP,0);assert(sle_focus==20&&stereoVerticalOffset<vy);sle_input(0,0,KEY_A);
 sle_modal=4;sle_presetFocus=5;sle_draw();assert(grayHeaders);sle_input(KEY_A,KEY_A,0);sle_draw();sle_input(0,0,KEY_A);assert(!sle_modal);
 sle_modal=1;sle_draw();assert(redHeaders==3);SLEHelpLayout a=sle_helpLayout("one line",NULL,150,120,150);assert(a.h-(a.arrowY+13)==4);int bot=-10;for(const unsigned char*ink=(const unsigned char*)a.lines[a.n-1];*ink;){const SLSGlyph*g=sls_find(0,sls_utf8(&ink));if(g&&g->r.h&&g->oy+g->r.h>bot)bot=g->oy+g->r.h;}assert(a.arrowY-(a.bodyY+(a.n-1)*11+bot)==18);SLEHelpLayout b=sle_helpLayout("A substantially longer piece of help text that should require multiple lines in the window.",NULL,150,120,150);assert(b.h>a.h);sle_modal=0;sle_finish(false);
 /* Global Help: SELECT summons, second short press opens controls; holding
  SELECT drags, consumes input, and invalid drops do not respawn. */
 inGallery=false;gh_state=0;ghtick(KEY_SELECT,KEY_SELECT,0);assert(gh_state==1);ghtick(0,0,KEY_SELECT);assert(gh_state==1);for(int i=0;i<60;i++)ghtick(0,0,0);
 trackOverlay=true;gh_draw();assert(overlayDepthOff&&fabsf(bubbleIconX-(gh_x-13))<.001f&&fabsf(bubbleIconY-(gh_y-12))<.001f);trackOverlay=false;
 ghtick(KEY_SELECT,KEY_SELECT,0);ghtick(0,0,KEY_SELECT);assert(gh_state==5);gh_draw();ghtick(KEY_B,KEY_B,0);assert(!gh_state);
 ghtick(KEY_SELECT,KEY_SELECT,0);ghtick(0,0,KEY_SELECT);for(int i=0;i<40;i++)ghtick(0,0,0);ghtick(KEY_SELECT,KEY_SELECT,0);for(int i=0;i<60;i++)ghtick(0,KEY_SELECT|KEY_DLEFT,0);assert(gh_state==2);ghtick(0,0,KEY_SELECT);assert(gh_state==3);for(int i=0;i<90;i++)ghtick(0,0,0);assert(!gh_state);
 ghtick(KEY_SELECT,KEY_SELECT,0);ghtick(0,0,KEY_SELECT);for(int i=0;i<50;i++)ghtick(0,0,0);pos=(touchPosition){(int)gh_x,(int)gh_y};ghtick(KEY_TOUCH,KEY_TOUCH,0);assert(gh_state==2);pos=(touchPosition){135,30};ghtick(0,KEY_TOUCH,0);ghtick(0,0,KEY_TOUCH);assert(gh_state==4&&!strcmp(gh_title,"INBOX"));ghtick(KEY_B,KEY_B,0);assert(!gh_state);
 ghtick(KEY_SELECT,KEY_SELECT,0);ghtick(0,0,KEY_SELECT);ghtick(KEY_A,KEY_A,0);ghtick(0,0,KEY_A);assert(gh_state==4);ghtick(KEY_B,KEY_B,0);assert(!gh_state);
 u32 d=KEY_SELECT,h=KEY_SELECT|KEY_L,u=0;gh_input(&d,&h,&u);assert(d==KEY_SELECT&&gh_legacy);d=h=0;u=KEY_SELECT;gh_input(&d,&h,&u);assert(!gh_legacy);
 /* Built-in editor Help has a fixed platter and first SELECT opens guide. */
 editorOpen=true;sle_begin();ghtick(KEY_SELECT,KEY_SELECT,0);assert(gh_state==0);ghtick(0,0,KEY_SELECT);assert(gh_state==5);ghtick(KEY_B,KEY_B,0);assert(!gh_state);
 ghtick(KEY_SELECT,KEY_SELECT,0);ghtick(0,KEY_SELECT|KEY_DDOWN,0);assert(gh_state==2&&gh_py>=270&&sle_globalHelpMoving);platterDraws=0;sle_draw();assert(platterDraws==3);for(int i=0;i<3;i++)assert(platterX[i]==134+32*i);
 for(int i=0;i<20;i++)ghtick(0,KEY_SELECT|KEY_DDOWN,0);ghtick(0,0,KEY_SELECT);assert(gh_state==4);ghtick(KEY_B,KEY_B,0);assert(!gh_state&&!sle_globalHelpMoving);
 pos=(touchPosition){147,44};ghtick(KEY_TOUCH,KEY_TOUCH,0);assert(gh_state==2&&gh_py>=270);ghtick(0,0,KEY_TOUCH);assert(gh_state==4);ghtick(KEY_B,KEY_B,0);sle_finish(false);
 /* Topmost gallery and community popup contexts receive Help, not the background. */
 inGallery=true;filterOpen=true;assert(gh_screen()==63);gh_register(63);assert(!strcmp(gh_targets[8].title,"CLEAR"));dateSelectorOpen=true;assert(gh_screen()==62);gh_register(62);assert(gh_n==5);dateSelectorOpen=filterOpen=inGallery=false;
 slc_mode=1;assert(gh_screen()==31);slc_read=0;assert(gh_screen()==33);gh_register(33);assert(gh_n==6&&!strcmp(gh_targets[0].title,"SOFTWARE UPDATE")&&!strcmp(gh_targets[3].title,"WRITE"));slc_mode=2;assert(gh_screen()==32);slc_mode=0;slc_read=-1;
 puts("PASS fixed Help: first SELECT guide, fixed platter on drag, touch self-help, popup context and final overlay state/offset");
 puts("PASS global Help: summon, short press controls, drag, invalid dismissal, touch target, self Help and legacy shortcuts");
 puts("PASS editor: native render path, exact platter coordinates, valid/invalid Help drops, touch and A+D-pad, Pan/V-Align, popup states, history, hue, presets, save/discard, export-only preferences");return 0;}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'test.c';p.write_text(pre+extra);exe=Path(d)/'test'
 subprocess.run(['cc','-std=c11','-Werror=implicit-function-declaration','-I',str(root/'source'),str(p),'-lm','-o',str(exe)],check=True)
 subprocess.run([str(exe)],cwd=d,check=True)
