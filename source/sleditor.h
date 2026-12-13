#pragma once
/* Native-resolution five-page image editor. State snapshots are small and
 * independent of the immutable JPEG/MPO source. A gesture creates one history
 * entry; a new edit after undo truncates the redo branch. */
#include "sleditor_assets.h"
#include "slphoto_zoom.h"
#define SLE_HISTORY 64
#define SLE_PRESETS 32
#define SLE_PRESET_PATH "sdmc:/3ds/StereoLab/data/settings/editor_presets.bin"
static C3D_Tex sle_tex;
static bool sle_ready,sle_globalHelpMoving;
static int sle_focus,sle_side=1,sle_pressed=-1,sle_pressKind,sle_modal,sle_choice=1;
static int sle_helpId,sle_helpPage,sle_presetPage,sle_presetFocus;
static int sle_touchX,sle_touchY,sle_lastX,sle_lastY;
static bool sle_helpDrag,sle_gesture,sle_repeatDone;
static int sle_helpFocus=210,sle_padRepeat;
static int sle_helpDropX,sle_helpDropY;
static float sle_helpCursorX,sle_helpCursorY;
static u64 sle_downAt,sle_repeatAt,sle_clock,sle_respawnAt;
static float sle_pagePos,sle_pageVel,sle_helpAngle,sle_helpVel,sle_helpVX,sle_helpVY;
static u64 sle_iconJump[4];
static int sle_pageTarget;
/* Units are hundredths of the old adjustment step. This allows fine control
 * without silently changing the appearance of legacy sidecars. */
enum {SE_CROP,SE_MV,SE_MH,SE_PAN,SE_EYE,SE_BRIGHT,SE_CONTRAST,SE_EXPOSURE,
 SE_SHADOW,SE_HIGHLIGHT,SE_VIBRANCE,SE_HUE,SE_SAT,SE_GAMMA,SE_SHARP,SE_INVERT,
 SE_WHITE,SE_BLACK,SE_GRID,SE_GHOST,SE_ALIGN,SE_VCROP,SE_JPEG,SE_MPO,SE_FLUSH,
 SE_EDGES,SE_ZOOM,SE_TIME,SE_EXPORT,SE_FOLDER,SE_HELP,SE_UNDO,SE_REDO,SE_HEADER};
typedef struct {int id,x,y,w,label,lo,hi,step,kind;} SLEControl;
/* Coordinates taken from the supplied 320x240 mockups; y is label top.
 * kind: 0 range, 1 discrete, 2 two-axis pad, 3 informational shortcut. */
static const SLEControl sle_controls[]={
 {SE_CROP,56,77,104,SLE_LABEL_CROP,0,9000,100,0}, {SE_MV,56,119,76,SLE_LABEL_MIRROR_V,0,1,1,1}, {SE_MH,56,161,76,SLE_LABEL_MIRROR_H,0,1,1,1},
 {SE_PAN,176,77,104,SLE_LABEL_PAN,0,0,0,2},{SE_EYE,176,161,104,SLE_LABEL_EYE,0,2,1,1},
 {SE_BRIGHT,56,77,104,SLE_LABEL_BRIGHTNESS,-1275,1275,13,0},{SE_CONTRAST,56,119,104,SLE_LABEL_CONTRAST,-625,2500,6,0},{SE_EXPOSURE,56,161,104,SLE_LABEL_EXPOSURE,-2000,2000,40,0},
 {SE_SHADOW,176,77,104,SLE_LABEL_SHADOWS,-2222,2222,22,0},{SE_HIGHLIGHT,176,119,104,SLE_LABEL_HIGHLIGHTS,-2222,2222,22,0},{SE_VIBRANCE,176,161,104,SLE_LABEL_VIBRANCE,-555,2222,6,0},
 {SE_HUE,56,77,224,SLE_LABEL_HUE,-2417,2417,13,0},{SE_SAT,56,119,104,SLE_LABEL_SATURATION,-555,2222,6,0},{SE_GAMMA,56,161,104,SLE_LABEL_GAMMA,-1935,2768,20,0},
 {SE_SHARP,176,119,104,SLE_LABEL_SHARPEN,0,1515,3,0},{SE_INVERT,176,161,76,SLE_LABEL_INVERT,0,1,1,1},
 {SE_WHITE,56,60+1,104,SLE_LABEL_WHITE,-400,2700,29,0},{SE_BLACK,56,103,104,SLE_LABEL_BLACK,-400,2700,29,0},
 {SE_GRID,56,145,112,SLE_LABEL_GRID,0,1,1,3},{SE_GHOST,56,169,112,SLE_LABEL_GHOST,0,1,1,3},
 {SE_ALIGN,176,61,104,SLE_LABEL_VALIGN,0,0,0,2},{SE_VCROP,176,145,76,SLE_LABEL_VCROP,0,1,1,1},
 {SE_JPEG,56,61,76,SLE_LABELJPEG,0,3,1,1},{SE_MPO,56,103,76,SLE_LABELMPO,0,2,1,1},{SE_FLUSH,56,145,76,SLE_LABEL_CROP,0,2,1,1},
 {SE_EDGES,176,61,76,SLE_LABEL_EDGES,0,3,1,1},{SE_ZOOM,176,103,76,SLE_LABEL_ZOOM,0,2,1,1},{SE_TIME,176,145,76,SLE_LABEL_TIME,0,1,1,1}
};
static const int sle_start[6]={0,5,11,16,22,28};
/* Page 4 and 5 mockups share the same interior y positions as the others;
 * their screenshots were stacked at y=240. */
static int sle_y(const SLEControl*c){return c->id>=SE_WHITE?c->y+16:c->y;}
static int sle_get(int id){switch(id){
 case SE_CROP:return editCrop;case SE_MV:return editMirrorV;case SE_MH:return editMirror;case SE_EYE:return stereoEyeMovementMode;
 case SE_BRIGHT:return editBrightness;case SE_CONTRAST:return editContrast;case SE_EXPOSURE:return editAdj[ADJ_EXPOSURE];case SE_SHADOW:return editAdj[ADJ_SHADOWS];case SE_HIGHLIGHT:return editAdj[ADJ_HIGHLIGHTS];case SE_VIBRANCE:return editAdj[ADJ_VIBRANCE];
 case SE_HUE:return editAdj[ADJ_HUE];case SE_SAT:return editAdj[ADJ_SATURATION];case SE_GAMMA:return editAdj[ADJ_GAMMA];case SE_SHARP:return editAdj[ADJ_SHARPEN];case SE_INVERT:return editInvert;
 case SE_WHITE:return editAdj[ADJ_WHITE];case SE_BLACK:return editAdj[ADJ_BLACK];case SE_GRID:return stereoAlignmentGuide;case SE_GHOST:return stereoGhostOverlay;case SE_VCROP:return editorCropVerticalAlignment;
 case SE_JPEG:return exportJpegPair?exportJpegMode:3;case SE_MPO:return exportCameraMpo?0:exportMpo?1:2;case SE_FLUSH:return exportCropMode;case SE_EDGES:return featherMode==0?2:featherMode==3?3:featherMode-1;case SE_ZOOM:return exportZoomMode;case SE_TIME:return exportOriginalTime;default:return 0;}}
static void sle_set(int id,int v){int old=sle_get(id);if(old==v)return;switch(id){
 case SE_CROP:editCrop=v;clampEditorCropPan();break;case SE_MV:editMirrorV=v;break;case SE_MH:editMirror=v;break;case SE_EYE:stereoEyeMovementMode=v;break;
 case SE_BRIGHT:editBrightness=v;break;case SE_CONTRAST:editContrast=v;break;case SE_EXPOSURE:editAdj[ADJ_EXPOSURE]=v;break;case SE_SHADOW:editAdj[ADJ_SHADOWS]=v;break;case SE_HIGHLIGHT:editAdj[ADJ_HIGHLIGHTS]=v;break;case SE_VIBRANCE:editAdj[ADJ_VIBRANCE]=v;break;
 case SE_HUE:editAdj[ADJ_HUE]=v;break;case SE_SAT:editAdj[ADJ_SATURATION]=v;break;case SE_GAMMA:editAdj[ADJ_GAMMA]=v;break;case SE_SHARP:editAdj[ADJ_SHARPEN]=v;break;case SE_INVERT:editInvert=v;break;
 case SE_WHITE:editAdj[ADJ_WHITE]=v;break;case SE_BLACK:editAdj[ADJ_BLACK]=v;break;case SE_GRID:stereoAlignmentGuide=v;break;case SE_GHOST:stereoGhostOverlay=v;break;case SE_VCROP:editorCropVerticalAlignment=v;break;
 case SE_JPEG:exportJpegMode=v;exportJpegPair=v!=3;break;case SE_MPO:exportCameraMpo=v==0;exportMpo=v==1;break;case SE_FLUSH:exportCropMode=v;break;case SE_EDGES:featherMode=v==3?3:v==2?0:v+1;break;case SE_ZOOM:exportZoomMode=v;smoothZoom=v==2;break;case SE_TIME:exportOriginalTime=v;break;default:break;}
 if(id==SE_MV||id==SE_MH||(id>=SE_BRIGHT&&id<=SE_BLACK))editRefreshDelay=3;
}
typedef struct {int crop,mv,mh,brightness,contrast,adj[ADJ_COUNT],invert,eye,vcrop,jpeg,mpo,flush,edges,zoomMode,time,grid,ghost;float panX,panY,shift,zoom,vertical;} SLESnapshot;
static SLESnapshot sle_history[SLE_HISTORY+1],sle_initial;
static int sle_historyCount,sle_historyAt;
static SLESnapshot sle_snapshot(void){SLESnapshot v={0};v.crop=editCrop;v.mv=editMirrorV;v.mh=editMirror;v.brightness=editBrightness;v.contrast=editContrast;memcpy(v.adj,editAdj,sizeof(v.adj));v.invert=editInvert;v.eye=stereoEyeMovementMode;v.vcrop=editorCropVerticalAlignment;v.jpeg=sle_get(SE_JPEG);v.mpo=sle_get(SE_MPO);v.flush=sle_get(SE_FLUSH);v.edges=sle_get(SE_EDGES);v.zoomMode=exportZoomMode;v.time=exportOriginalTime;v.grid=stereoAlignmentGuide;v.ghost=stereoGhostOverlay;v.panX=editorCropPanX;v.panY=editorCropPanY;v.shift=stereoShift;v.zoom=viewZoom;v.vertical=stereoVerticalOffset;return v;}
static bool sle_equal(SLESnapshot a,SLESnapshot b){return memcmp(&a,&b,sizeof(a))==0;}
static void sle_restore(const SLESnapshot*v){editCrop=v->crop;editMirrorV=v->mv;editMirror=v->mh;editBrightness=v->brightness;editContrast=v->contrast;memcpy(editAdj,v->adj,sizeof(editAdj));editInvert=v->invert;stereoEyeMovementMode=v->eye;editorCropVerticalAlignment=v->vcrop;sle_set(SE_JPEG,v->jpeg);sle_set(SE_MPO,v->mpo);sle_set(SE_FLUSH,v->flush);sle_set(SE_EDGES,v->edges);sle_set(SE_ZOOM,v->zoomMode);sle_set(SE_TIME,v->time);stereoAlignmentGuide=v->grid;stereoGhostOverlay=v->ghost;editorCropPanX=v->panX;editorCropPanY=v->panY;stereoShift=v->shift;viewZoom=v->zoom;stereoVerticalOffset=v->vertical;editRefreshDelay=1;}
static void sle_commit(void){SLESnapshot now=sle_snapshot();if(sle_equal(now,sle_history[sle_historyAt]))return;if(sle_historyAt==SLE_HISTORY){memmove(sle_history,sle_history+1,SLE_HISTORY*sizeof(*sle_history));sle_historyAt--;}sle_history[++sle_historyAt]=now;sle_historyCount=sle_historyAt+1;}
static void sle_undo(int dir){if(dir<0&&sle_historyAt>0){sle_restore(&sle_history[--sle_historyAt]);slr_post("Undone",false);}else if(dir>0&&sle_historyAt+1<sle_historyCount){sle_restore(&sle_history[++sle_historyAt]);slr_post("Redone",false);}}
/* Presets contain color/light only, not geometry or export settings. */
typedef struct {char name[33];int brightness,contrast,adj[ADJ_COUNT],invert;} SLEPreset;
static SLEPreset sle_presets[SLE_PRESETS];static int sle_presetCount;
static void sle_loadPresets(void){sle_presetCount=0;FILE*f=fopen(SLE_PRESET_PATH,"rb");if(!f)return;unsigned magic=0,n=0;if(fread(&magic,4,1,f)==1&&fread(&n,4,1,f)==1&&magic==0x534C5032&&n<=SLE_PRESETS&&fread(sle_presets,sizeof(*sle_presets),n,f)==n){sle_presetCount=n;for(int i=0;i<sle_presetCount;i++)sle_presets[i].name[32]=0;}fclose(f);}
static bool sle_savePresets(void){FILE*f=fopen(SLE_PRESET_PATH ".tmp","wb");if(!f)return false;unsigned magic=0x534C5032,n=sle_presetCount;bool ok=fwrite(&magic,4,1,f)==1&&fwrite(&n,4,1,f)==1&&fwrite(sle_presets,sizeof(*sle_presets),n,f)==n;if(fclose(f)!=0)ok=false;if(ok){remove(SLE_PRESET_PATH ".bak");bool backup=rename(SLE_PRESET_PATH,SLE_PRESET_PATH ".bak")==0;ok=rename(SLE_PRESET_PATH ".tmp",SLE_PRESET_PATH)==0;if(ok)remove(SLE_PRESET_PATH ".bak");else if(backup)rename(SLE_PRESET_PATH ".bak",SLE_PRESET_PATH);}remove(SLE_PRESET_PATH ".tmp");return ok;}
static void sle_presetNew(void){if(sle_presetCount>=SLE_PRESETS){slr_post("Preset list full",false);return;}char name[33]={0};SwkbdState k;swkbdInit(&k,SWKBD_TYPE_NORMAL,2,32);swkbdSetHintText(&k,"Preset name");if(swkbdInputText(&k,name,sizeof(name))!=SWKBD_BUTTON_RIGHT||!name[0])return;SLEPreset*p=&sle_presets[sle_presetCount++];memset(p,0,sizeof(*p));snprintf(p->name,sizeof(p->name),"%s",name);p->brightness=editBrightness;p->contrast=editContrast;memcpy(p->adj,editAdj,sizeof(p->adj));p->invert=editInvert;if(!sle_savePresets()){sle_presetCount--;slr_post("Preset save failed",false);}else{sle_presetPage=(sle_presetCount-1)/2;slr_post("Preset saved",false);}}
static void sle_presetApply(int i){if(i<0||i>=sle_presetCount)return;SLEPreset*p=&sle_presets[i];editBrightness=clampStep(p->brightness,-1275,1275);editContrast=clampStep(p->contrast,-625,2500);for(int k=0;k<ADJ_COUNT;k++)editAdj[k]=clampStep(p->adj[k],-5000,5000);editInvert=p->invert!=0;editRefreshDelay=1;sle_commit();sle_modal=0;slr_post("Preset applied",false);}
static void sle_presetDelete(int i){if(i<0||i>=sle_presetCount)return;SLEPreset old=sle_presets[i];memmove(sle_presets+i,sle_presets+i+1,(sle_presetCount-i-1)*sizeof(*sle_presets));sle_presetCount--;if(!sle_savePresets()){memmove(sle_presets+i+1,sle_presets+i,(sle_presetCount-i)*sizeof(*sle_presets));sle_presets[i]=old;sle_presetCount++;slr_post("Preset delete failed",false);}if(sle_presetPage>0&&sle_presetPage*2>=sle_presetCount)sle_presetPage--;}
static bool sle_load(void){if(sle_ready)return true;sle_ready=slload_tex(&sle_tex,"romfs:/editor/atlas.bin",SLE_W,SLE_H);return sle_ready;}
static void sle_free(void){slep_close();if(sle_ready)C3D_TexDelete(&sle_tex);sle_ready=false;}
static void sle_spritePart(int id,int sx,int sy,int w,int h,float x,float y,float z,float scale,float angle){if(!sle_ready||w<=0||h<=0)return;const int ax=sle_assets[id].x+sx,ay=sle_assets[id].y+sy;Tex3DS_SubTexture sub={(u16)w,(u16)h,ax/(float)SLE_W,1-ay/(float)SLE_H,(ax+w)/(float)SLE_W,1-(ay+h)/(float)SLE_H};C2D_Image im={&sle_tex,&sub};if(angle!=0)C2D_DrawImageAtRotated(im,x+w*scale*.5f,y+h*scale*.5f,z,angle,NULL,scale,scale);else C2D_DrawImageAt(im,x,y,z,NULL,scale,scale);}
static void sle_sprite(int id,float x,float y,float z){sle_spritePart(id,0,0,sle_assets[id].w,sle_assets[id].h,x,y,z,1,0);}
static int sle_page(void){return (sle_pageTarget%5+5)%5;}
static void sle_changePage(int p){sle_pageTarget=p;editPage=sle_page();sle_focus=sle_start[editPage];sle_side=1;}
static void sle_begin(void){editPage=0;sle_pageTarget=0;sle_pagePos=sle_pageVel=0;sle_focus=0;sle_side=1;sle_modal=0;sle_pressed=-1;sle_helpDrag=sle_gesture=false;sle_pressKind=0;sle_respawnAt=0;sle_padRepeat=0;sle_helpFocus=210;sle_clock=osGetTime();sle_initial=sle_snapshot();sle_history[0]=sle_initial;sle_historyAt=0;sle_historyCount=1;editorCropPanMode=false;sle_loadPresets();sle_load();
#ifdef SLF_NATIVE_NETWORK
 slc_loadArt();
#endif
}
static void sle_value(const SLEControl*c,char out[40]){int v=sle_get(c->id);switch(c->id){case SE_CROP:snprintf(out,40,"%d%%",v/100);break;case SE_MV:case SE_MH:case SE_INVERT:case SE_VCROP:snprintf(out,40,"%s",v?"ON":"OFF");break;case SE_EYE:snprintf(out,40,"%s",(const char*[]){"Symmetric","Left Fixed","Right Fixed"}[clampStep(v,0,2)]);break;case SE_PAN:snprintf(out,40,"H%+.0f,V%+.0f",-editorCropPanX,-editorCropPanY);break;case SE_ALIGN:snprintf(out,40,"H%+.0f,V%+.0f",stereoShift,stereoVerticalOffset);break;case SE_HUE:snprintf(out,40,"%+d deg",(int)roundf(v*.0744845f));break;case SE_EXPOSURE:snprintf(out,40,"%+.1f EV",v*.0025f);break;case SE_BRIGHT:snprintf(out,40,"%+d%%",(int)roundf(v*.0784314f));break;case SE_CONTRAST:snprintf(out,40,"%+d%%",(int)roundf(v*.16f));break;case SE_SHADOW:case SE_HIGHLIGHT:snprintf(out,40,"%+d%%",(int)roundf(v*.045f));break;case SE_SAT:case SE_VIBRANCE:snprintf(out,40,"%+d%%",(int)roundf(v*.18f));break;case SE_SHARP:snprintf(out,40,"%d%%",(int)roundf(v*.33f));break;case SE_GAMMA:snprintf(out,40,"%.2f",powf(2,-v*.0012f));break;case SE_WHITE:case SE_BLACK:snprintf(out,40,"%d%%",(int)roundf(v*.035f));break;case SE_GRID:snprintf(out,40,"%s",v?"ON":"OFF");break;case SE_GHOST:snprintf(out,40,"%s",v?"ON":"OFF");break;case SE_JPEG:snprintf(out,40,"%s",(const char*[]){"Left","Right","Both","None"}[clampStep(v,0,3)]);break;case SE_MPO:snprintf(out,40,"%s",(const char*[]){"3DS","Std","None"}[clampStep(v,0,2)]);break;case SE_FLUSH:snprintf(out,40,"%s",(const char*[]){"Black bars","Flush","Smear"}[clampStep(v,0,2)]);break;case SE_EDGES:snprintf(out,40,"%s",(const char*[]){"L/R","Up/Down","All","None"}[clampStep(v,0,3)]);break;case SE_ZOOM:snprintf(out,40,"%s",(const char*[]){"ON","OFF","Unlim."}[clampStep(v,0,2)]);break;case SE_TIME:snprintf(out,40,"%s",v?"Original":"Current");break;default:out[0]=0;}}
static const char* sle_title(int id){static const char*const t[]={"CROP","MIRROR V","MIRROR H","PAN","EYE MOVEMENT","BRIGHTNESS","CONTRAST","EXPOSURE","SHADOWS","HIGHLIGHTS","VIBRANCE","HUE","SATURATION","GAMMA","SHARPEN","INVERT","WHITE LEVEL","BLACK LEVEL","GRID","GHOST","V-ALIGN","V-ALIGN CROP","JPEG SAVE","MPO SAVE","EXPORT CROP","EDGES","ZOOM STEPS","SAVE TIME","EXPORT","PRESETS","HELP","UNDO","REDO","CONVERGENCE / ZOOM"};return id>=0&&id<=SE_HEADER?t[id]:"HELP";}
static int sle_helpCount(int id){switch(id){case SE_JPEG:case SE_EDGES:return 4;case SE_EYE:case SE_MPO:case SE_FLUSH:case SE_ZOOM:return 3;case SE_TIME:case SE_ALIGN:return 2;default:return 1;}}
/* Shared with Gallery Settings so both MPO help popups explain the same format. */
static const char sle_mpoHelp3DS[] = "Saves to DCIM in 640x480 (4:3) for 3DS Camera. Widescreen crops may have black bars baked in, even when uploaded.";
static const char sle_mpoHelpStandard[] = "Saves to StereoLab exports, keeping the cropped aspect ratio. Use for widescreen sharing instead of 3DS mode.";
static const char* sle_helpText(int id,int pg){switch(id){case SE_CROP:return "Magnify both eyes equally. At 0% nothing is cropped; 90% keeps 10% of each dimension.";case SE_MV:return "Flip both eyes vertically. The original photograph is not changed.";case SE_MH:return "Flip horizontally and swap the stereo eyes to preserve depth.";case SE_PAN:return "Drag the pad, or hold A and use the D-pad, to move the cropped image.";case SE_EYE:return (const char*[]){"Move both eyes equally in opposite directions.","Keep the left eye vertically fixed and move the right eye.","Keep the right eye vertically fixed and move the left eye."}[pg];case SE_BRIGHT:return "Add or subtract brightness from the image.";case SE_CONTRAST:return "Increase separation between dark and bright tones. Extreme values clip colors.";case SE_EXPOSURE:return "Exposure in EV. +1 doubles light; -1 halves it before clipping.";case SE_SHADOW:return "Lift or darken the darker portions of the image.";case SE_HIGHLIGHT:return "Lift or darken bright portions of the image.";case SE_VIBRANCE:return "Adjust less saturated colors more than already vivid colors.";case SE_HUE:return "Rotate colors through the entire color wheel, from -180 to +180 degrees.";case SE_SAT:return "Reduce color to gray or boost its intensity.";case SE_GAMMA:return "Adjust the midtones without moving the black and white endpoints.";case SE_SHARP:return "Enhance local detail and edges. Large amounts may exaggerate noise.";case SE_INVERT:return "Invert each color channel to make a photographic negative.";case SE_WHITE:return "Move the white input level. More adjustment maps brighter tones to white.";case SE_BLACK:return "Move the black input level. More adjustment maps darker tones to black.";case SE_GRID:return "Press X to toggle the alignment grid. It is not saved in the exported image.";case SE_GHOST:return "Hold L and press X to compare the other eye as a colored ghost.";case SE_ALIGN:return pg==0?"Move horizontally for convergence and vertically to align the eyes. Hold A and use the D-pad.":"Crop removes the shared vertical margin on export. Off keeps the original framing.";case SE_VCROP:return "Yes crops the vertical offset margins on export. No keeps the original vertical framing.";case SE_JPEG:return (const char*[]){"Save the left JPEG only.","Save the right JPEG only (requires stereo).","Save separate JPEGs for both eyes.","Do not keep any standalone JPEG files."}[pg];case SE_MPO:return (const char*[]){sle_mpoHelp3DS,sle_mpoHelpStandard,"Do not save any MPO."}[pg];case SE_FLUSH:return (const char*[]){"Retain uncovered convergence margins as black areas.","Crop to the common image area of both eyes.","Keep the framing and extend the outermost pixels sideways."}[pg];case SE_EDGES:return (const char*[]){"Feather the left and right edges.","Feather the top and bottom edges.","Feather all four edges, including rounded corners.","No feathering; keep sharp image edges."}[pg];case SE_ZOOM:return (const char*[]){"Snap to fit, fill and overscan stops.","Use only fit and fill stops.","Allow continuous zoom between fit and overscan."}[pg];case SE_TIME:return pg==0?"Use the time of export for the new photo.":"Preserve the original capture time when available.";case SE_EXPORT:return "Export previews the selected formats on the top screen. The checkerboard is not saved. Your original remains unchanged.";case SE_FOLDER:return "Save a color and lighting preset with a name. Apply it to another photo or delete it.";case SE_UNDO:return "Undo the last adjustment. A held button or slider drag is one change.";case SE_REDO:return "Redo the last undone adjustment.";case SE_HEADER:return "Circle Pad left/right: convergence. Up/down: zoom. C-stick: pan, or alignment on page 4.";default:return "Drag the question mark onto a red rectangle for help. Flick it away to dismiss. SELECT opens the physical controls guide.";}}
static const char* sle_helpSubtitle(int id,int pg){switch(id){
 case SE_JPEG:return (const char*[]){"Left","Right","Both","None"}[pg];
 case SE_MPO:return (const char*[]){"3DS","Standard","None"}[pg];
 case SE_EYE:return (const char*[]){"Symmetric","Left Fixed","Right Fixed"}[pg];
 case SE_EDGES:return (const char*[]){"Left / Right","Up / Down","All edges","None"}[pg];
 case SE_ZOOM:return (const char*[]){"On","Off","Unlimited"}[pg];
 case SE_FLUSH:return (const char*[]){"Black Bars","Flush","Smear"}[pg];
 case SE_TIME:return pg==0?"Current":"Original";
 case SE_ALIGN:return pg==0?"Adjustment":"Crop on export";
 default:return NULL;
 }}
static void sle_fitText(const char*s,float x,float y,float width,float scale,float z,u32 color){
#ifdef SLF_NATIVE_NETWORK
 C2D_TextParse(&textObj,textBuf,s);C2D_TextOptimize(&textObj);float w=0,h=0;C2D_TextGetDimensions(&textObj,scale,scale,&w,&h);
 if(width<=0)return;
 if(w>width)scale*=width/w;
 C2D_DrawText(&textObj,C2D_WithColor,x,y,z,scale,scale,color);
#else
 (void)width;printTextZ(s,x,y,z,scale,color);
#endif
}
static void sle_centerFitText(const char*s,float center,float y,float width,float scale,float z,u32 color){
#ifdef SLF_NATIVE_NETWORK
 C2D_TextParse(&textObj,textBuf,s);C2D_TextOptimize(&textObj);float w=0,h=0;C2D_TextGetDimensions(&textObj,scale,scale,&w,&h);
 if(w>width){scale*=width/w;w=width;}
 C2D_DrawText(&textObj,C2D_WithColor,center-w*.5f,y,z,scale,scale,color);
#else
 (void)width;printCentered(s,center,y,z,scale,color);
#endif
}
/* Wrap native glyphs, not an assumed number of characters. Fit the full
   explanation into the five-line mockup body without silently truncating it. */
/* Shared layout; last line ink to arrow = 18, arrow bottom to window = 4. */
typedef struct {int x,y,w,h,arrowY,bodyY,n,above,pointX;char lines[12][128];} SLEHelpLayout;
static SLEHelpLayout sle_helpLayout(const char*body,const char*sub,int ax,int ay,int width){
 SLEHelpLayout a={0};a.w=width;a.x=clampStep(ax-width/2,3,317-width);a.pointX=clampStep(ax-12,a.x+10,a.x+width-35);
 const char*cur=body;
#ifdef SLF_NATIVE_NETWORK
 while(*cur&&a.n<12){const char*next=slc_line(cur,a.lines[a.n],sizeof(a.lines[0]),width-18,false);if(next<=cur)break;cur=next;a.n++;}
#else
 snprintf(a.lines[0],sizeof(a.lines[0]),"%s",cur);a.n=1;
#endif
 if(a.n==0)a.n=1;
 a.bodyY=sub?59:35;int inkBottom=2;
#ifdef SL_HELP_GLYPH_METRICS
 const unsigned char*ink=(const unsigned char*)a.lines[a.n-1];inkBottom=-10;
 while(*ink){const SLSGlyph*g=sls_find(0,sls_utf8(&ink));if(g&&g->r.h&&g->oy+g->r.h>inkBottom)inkBottom=g->oy+g->r.h;}
 if(inkBottom==-10)inkBottom=2;
#endif
 int lastBottom=a.bodyY+(a.n-1)*11+inkBottom;
 a.arrowY=lastBottom+18;a.h=a.arrowY+13+4;
 a.above=ay>=a.h+13 || ay>120;
 a.y=clampStep(a.above?ay-a.h-13:ay+13, a.above?3:13, a.above?240-a.h-13:240-a.h-3);
 if(ax<0){a.x=(320-width)/2;a.y=(240-a.h)/2;a.above=0;}
 return a;
}
static void sle_dashed(int x,int y,int w,int h){u32 c=C2D_Color32(218,39,48,255);for(int a=0;a<w;a+=7){C2D_DrawRectSolid(x+a,y,.94f,fminf(4,w-a),1,c);C2D_DrawRectSolid(x+a,y+h-1,.94f,fminf(4,w-a),1,c);}for(int a=0;a<h;a+=7){C2D_DrawRectSolid(x,y+a,.94f,1,fminf(4,h-a),c);C2D_DrawRectSolid(x+w-1,y+a,.94f,1,fminf(4,h-a),c);}}
static void sle_panLimits(float *lx,float *ly){
 float a=previewAspect>0.1f?previewAspect:4.f/3.f,w=240*a,h=240;
 float z=slphoto_scale(a,viewZoom,false);
 float crop=1/fmaxf(.1f,1-editCrop*.0001f);
 *lx=editCrop>0?fmaxf(0,(w*z*crop-400)*.5f):0;*ly=editCrop>0?fmaxf(0,(h*z*crop-240)*.5f):0;
}
/* Mockup coordinates are logical, unrotated 320x240 bottom-screen pixels. */
static void sle_pill(int x,int y,int w,float z){
#ifdef SLF_NATIVE_NETWORK
 if(slc_texReady){slc_art(SLC_PILLLEFT,x,y,9,16,false,z);slc_art(SLC_PILLCENTER,x+9,y,w-18,16,false,z);slc_art(SLC_PILLRIGHT,x+w-9,y,9,16,false,z);return;}
#endif
 C2D_DrawRectSolid(x,y,z,w,16,cream);
}
static void sle_track(int x,int y,int w,int fill){
 sle_sprite(SLE_LEFTSCROLLBARBACK,x,y,.74f);
 for(int i=7;i<w-7;i+=3)sle_spritePart(SLE_MIDSCROLLBARBACK,0,0,w-7-i<3?w-7-i:3,11,x+i,y,.74f,1,0);
 sle_sprite(SLE_RIGHTSCROLLBARBACK,x+w-7,y,.74f);
 if(fill>0){int cap=fill<7?fill:7;sle_spritePart(SLE_LEFTSCROLLBARFRONT,0,0,cap,11,x,y,.75f,1,0);
  int limit=fill<w-7?fill:w-7;
  for(int i=7;i<limit;i+=3)sle_spritePart(SLE_MIDSCROLLBARFRONT,0,0,limit-i<3?limit-i:3,11,x+i,y,.75f,1,0);
  if(fill>w-7)sle_spritePart(SLE_RIGHTSCROLLBARFRONT,0,0,fill-(w-7),11,x+w-7,y,.75f,1,0);
 }
}
static void sle_controlDraw(int idx,float offset,bool current){
 const SLEControl*c=&sle_controls[idx];int x=c->x,y=sle_y(c)+(int)roundf(offset);if(y+84<70||y>205)return;
 char val[40];sle_value(c,val);int labelW=sle_assets[c->label].w;

#ifdef SL_SHARED_FONT12
 char label[64];snprintf(label,sizeof label,"%s:",sle_title(c->id));for(int k=1;label[k];k++)if(label[k]>='A'&&label[k]<='Z'&&label[k-1]!=' ')label[k]+=32;
 labelW=(int)ceilf(sl12_draw(label,x,y+10,x>=176||c->id==SE_HUE?293:174,C2D_Color32(37,37,37,255),.72f)-x);
#else
 sle_sprite(c->label,x,y,.72f);
#endif
 /* Native labels have a common baseline; live values use a 2px taller font. */
 if(c->id!=SE_EYE&&c->id!=SE_FLUSH){int vx=x+labelW+3;int right=c->id==SE_HUE||x>=176?293:174;sle_fitText(val,vx,y,right-vx,.42f,.73f,dark);}
 bool focus=current&&sle_focus==idx;
 if(c->kind==2){
  sle_sprite(SLE_SETTINGSPAD,x+1,y+13,.73f);
  float px=c->id==SE_PAN?editorCropPanX:stereoShift,py=c->id==SE_PAN?editorCropPanY:stereoVerticalOffset;float lx,ly;sle_panLimits(&lx,&ly);
  float dx=c->id==SE_PAN?(lx>0?-40*px/lx:0):px*2.1f,dy=c->id==SE_PAN?(ly>0?-22*py/ly:0):py*1.8f;
  sle_sprite(SLE_SETTINGSCROLL,x+41+roundf(dx),y+35+roundf(dy),.76f);
  if(focus)sle_dashed(x,y+12,105,69);
  return;
 }
 if(c->kind==3)return;
 int yy=y+17,trackX=x+23,trackW=c->w-44;int v=sle_get(c->id);float f=fmaxf(0,fminf(1,(v-c->lo)/(float)(c->hi-c->lo)));
 if(c->id==SE_EYE||c->id==SE_FLUSH){int pw=c->id==SE_FLUSH?60:c->w-40;sle_pill(x+(c->w-pw)/2,yy+1,pw,.75f);sle_fitText(val,x+(c->w-pw)/2+3,yy+3,pw-6,.36f,.78f,dark);}
 else{
  if(c->id==SE_HUE){trackW=182;sle_sprite(SLE_COLORSCROLLBAR,trackX,yy+4,.74f);}
  else sle_track(trackX,yy+4,trackW,(int)roundf(f*trackW));
  /* Keep the complete knob within the space between the two arrow buttons. */
  sle_sprite(SLE_SETTINGSCROLL,trackX+roundf(f*(trackW-22)),yy-1,.77f);
 }
 int li=focus&&sle_side==0?SLE_LEFTSETTINGBUTTON_SELECTED:SLE_LEFTSETTINGBUTTON;
 int ri=focus&&sle_side==1?SLE_RIGHTSETTINGBUTTON_SELECTED:SLE_RIGHTSETTINGBUTTON;
 if(current&&sle_pressed==idx&&sle_pressKind==1)li=SLE_LEFTSETTINGBUTTON_PRESSED;
 if(current&&sle_pressed==idx&&sle_pressKind==2)ri=SLE_RIGHTSETTINGBUTTON_PRESSED;
 sle_sprite(li,x+1,yy,.79f);sle_sprite(ri,x+c->w-17,yy,.79f);
}
/* Match the Inbox's exact 70x27 button cell and +37,+4 text placement. */
static void sle_modalButton(int x,int y,const char*label,int id,int focus,int color){
 bool press=sle_pressed==id,active=focus==id;int sx=0,sy=0;
 if(color==0)sx=(press?3:active?1:0)*75;
 else if(color==1){sx=press?75:0;sy=active&&!press?68:34;}
 else{sx=press?225:active?75:150;sy=active&&!press?68:34;}
 if(uiReady[7])drawUiCrop(7,sx,sy,70,27,x,y-5,.985f);
 else C2D_DrawRectSolid(x,y,.985f,66,20,active?blue:cream);
 printCentered(label,x+37,y+4,.999f,.34f,press?white:dark);
}
static void sle_modalFrame(const char*title,int x,int y,int w,int h,int header){
 drawFilterWindow(x,y,w,h,.97f);
 if(header==SLE_HEADER_RED){
  /* Same red header tiles as the gallery confirmation, not loading art. */
#ifdef SLF_NATIVE_NETWORK
  drawPopupTile(SP_POPUP_TOP_LEFT_RED,x,y,14,23,.981f);drawPopupTile(SP_POPUP_TOP_RED,x+14,y,w-28,23,.981f);drawPopupTile(SP_POPUP_TOP_RIGHT_RED,x+w-14,y,14,23,.981f);
#endif
 }else if(header==SLE_HEADER_GRAY){
#ifdef SLF_NATIVE_NETWORK
  if(slc_texReady){slc_art(SLC_GRAYLEFT,x,y,14,23,false,.981f);slc_art(SLC_GRAYCENTER,x+14,y,w-28,23,false,.981f);slc_art(SLC_GRAYRIGHT,x+w-14,y,14,23,false,.981f);}
#endif
 }
 sle_fitText(title,x+8,y+2,w-30,.53f,.99f,white);
}
static void sle_closeButton(int x,int y,int id,int focus){
 if(!uiReady[9])return;
 if(sle_pressed==id)drawUiCrop(10,0,0,17,16,x,y,.999f);
 else if(focus==id){
#ifdef SLF_NATIVE_NETWORK
  if(slc_texReady){slc_art(SLC_CLOSEFOCUS,x,y,17,16,false,.999f);return;}
#endif
  drawUiCrop(9,0,0,17,16,x,y,.999f);
 }else drawUiCrop(9,0,0,17,16,x,y,.999f);
}
static void sle_arrow(int x,int y,bool right,int id,int focus,bool enabled){
#ifdef SLF_NATIVE_NETWORK
 if(enabled&&(focus==id||sle_pressed==id)&&slc_texReady){slc_art(SLC_ARROWFOCUS,x,y,20,13,right,.995f);return;}
 if(uiReady[14]){Tex3DS_SubTexture sub={20,13,(right?105:85)/512.f,1-25/256.f,(right?85:105)/512.f,1-38/256.f};C2D_Image im={&uiTex[14],&sub};C2D_DrawImageAt(im,x,y,.995f,NULL,1,1);return;}
#endif
 (void)x;(void)y;(void)right;(void)id;(void)focus;(void)enabled;
}
static void sle_helpPanel(SLEHelpLayout*a,const char*title,const char*sub,int page,int pages,int focus,bool pointer){
 sle_modalFrame(title,a->x,a->y,a->w,a->h,SLE_HEADER_BLUE);
 if(pointer&&uiReady[11])drawUiCrop(11,0,a->above?13:0,25,13,a->pointX,a->above?a->y+a->h:a->y-13,.985f);
 sle_closeButton(a->x+a->w-20,a->y+2,210,focus);
 if(sub){sle_pill(a->x+6,a->y+28,a->w-12,.984f);printTextZ(sub,a->x+12,a->y+31,.995f,.36f,dark);}
#ifdef SLF_NATIVE_NETWORK
 for(int i=0;i<a->n;i++)slc_text(0,a->lines[i],a->x+9,a->y+a->bodyY+11*i,a->x+a->w-9,dark,.997f);
#endif
 char p[16];snprintf(p,sizeof(p),"%d/%d",page+1,pages);printCentered(p,a->x+a->w/2,a->y+a->arrowY,.998f,.36f,dark);
 sle_arrow(a->x+21,a->y+a->arrowY,false,211,focus,page>0);sle_arrow(a->x+a->w-38,a->y+a->arrowY,true,212,focus,page+1<pages);
}
static int sle_helpPanelHit(SLEHelpLayout*a,int x,int y){
 if(x>=a->x+a->w-21&&x<a->x+a->w&&y>=a->y&&y<a->y+20)return 210;
 if(y>=a->y+a->arrowY-4&&y<a->y+a->h){if(x>=a->x+16&&x<a->x+46)return 211;if(x>=a->x+a->w-43&&x<a->x+a->w-13)return 212;}
 return -1;
}
static SLEHelpLayout sle_currentHelp(void){return sle_helpLayout(sle_helpText(sle_helpId,sle_helpPage),sle_helpSubtitle(sle_helpId,sle_helpPage),sle_helpDropX,sle_helpDropY,150);}
static int sle_presetPages(void){return sle_presetCount?(sle_presetCount+1)/2:1;}
static void sle_helpStart(int x,int y){sle_helpDrag=true;sle_respawnAt=0;sle_helpAngle=sle_helpVel=sle_helpVX=sle_helpVY=0;sle_helpCursorX=x;sle_helpCursorY=y;sle_lastX=x;sle_lastY=y;}
static void sle_draw(void){
 if(!sle_ready){printText("EDITOR ASSET UNAVAILABLE - B: BACK",10,36,.4f,dark);return;}
 sle_sprite(SLE_IMAGEEDITORBACK,0,0,.62f);
 char conv[32],zoom[32];snprintf(conv,sizeof(conv),"CONVERGENCE: %+d",(int)roundf(stereoShift));
 snprintf(zoom,sizeof(zoom),"ZOOM: %d%%",(int)roundf(slphoto_percent(previewAspect,viewZoom,false)/fmaxf(.1f,1-editCrop*.0001f)));
 float zw=58,cw=109,h=0,scale=.38f;
#ifdef SLF_NATIVE_NETWORK
 C2D_TextParse(&textObj,textBuf,zoom);C2D_TextGetDimensions(&textObj,scale,scale,&zw,&h);
 C2D_TextParse(&textObj,textBuf,conv);C2D_TextGetDimensions(&textObj,scale,scale,&cw,&h);
#endif
 if(zw+cw>169){scale*=169/(zw+cw);zw*=scale/.38f;cw*=scale/.38f;}
 sle_fitText(zoom,315-zw,8,zw+.5f,scale,.9f,white);
 sle_fitText(conv,315-zw-5-cw,8,cw+.5f,scale,.9f,white);
 sle_sprite(sle_pressed==SE_EXPORT+100?SLE_EXPORT_PRESSED:sle_focus==SE_EXPORT+100?SLE_EXPORT_SELECTED:SLE_EXPORT_NORMAL,0,33,.8f);
 /* Preset folder has no platter. The remaining three retain their mockup centers;
    icons are the four contiguous 30px cells, placed at x=105+30*i, y=31. */
 for(int i=0;i<4;i++){
  int id=SE_FOLDER+i+100,x=105+i*30;
  if(i!=0)sle_sprite(SLE_SETTINGSPLATTER,102+i*32,31,.78f);
  if(i==1&&(sle_globalHelpMoving||sle_helpDrag||sle_respawnAt))continue;
  float scale=1;
  if(scale>0)sle_spritePart(sle_focus==id?SLE_SETTINGSICONS_SELECTED:SLE_SETTINGSICONS,i*30,0,30,32,x+(1-scale)*15,31+(1-scale)*16-(sle_iconJump[i]&&osGetTime()-sle_iconJump[i]<240?5*sinf(3.14159f*(osGetTime()-sle_iconJump[i])/240.f):0),.82f,scale,0);
 }
 /* GPU is rotated; use the proven bottom-screen vertical scissor convention.
    Full logical width avoids clipping the right column (old limit x=271). */
 C2D_Flush();C3D_SetScissor(GPU_SCISSOR_NORMAL,240-205,0,240-70,320);
 for(int p=0;p<5;p++){float d=p-sle_pagePos;while(d>2.5f)d-=5;while(d< -2.5f)d+=5;if(fabsf(d)>1.1f)continue;for(int i=sle_start[p];i<sle_start[p+1];i++)sle_controlDraw(i,d*139,p==sle_page());}
 C2D_Flush();C3D_SetScissor(GPU_SCISSOR_DISABLE,0,0,0,0);
 for(int p=0;p<5;p++)sle_sprite(p==sle_page()?SLE_EMPTY_DOT:SLE_FULL_DOT,33,78+p*9,.85f);
 if(sle_respawnAt){float t=(osGetTime()-sle_respawnAt)*.001f;float x=sle_helpDropX+sle_helpVX*t,y=sle_helpDropY+sle_helpVY*t+650*t*t;
  if(y>260||y< -40||x< -40||x>360)sle_respawnAt=0;else sle_spritePart(SLE_SETTINGSICONS,30,0,30,32,x-15,y-16,.96f,1,sle_helpAngle+t);}
 if(sle_helpDrag){
  for(int i=sle_start[sle_page()];i<sle_start[sle_page()+1];i++){const SLEControl*c=&sle_controls[i];sle_dashed(c->x-2,sle_y(c)-2,c->w+4,c->kind==2?82:c->kind==3?18:39);}
  sle_dashed(0,31,97,25);for(int i=0;i<4;i++)sle_dashed(102+i*32,29,30,31);sle_dashed(145,0,175,25);
  sle_spritePart(SLE_SETTINGSICONS,30,0,30,32,sle_lastX-15,sle_lastY-16,.96f,1,sle_helpAngle);
 }
 if(sle_modal==1||sle_modal==2){
  sle_modalFrame(sle_modal==1?"SAVE CHANGES?":"EXPORT PHOTO?",47,62,226,118,SLE_HEADER_RED);
  if(sle_modal==1){sle_pill(55,89,210,.984f);printCentered("This does not export the photo.",160,92,.995f,.35f,dark);sle_centerFitText("Approve to show saved edits in gallery preview.",160,120,210,.34f,.995f,dark);}else {printCentered("PREVIEW ON TOP SCREEN",160,93,.995f,.38f,dark);sle_centerFitText("L/R: format   X: eye (2D)",160,116,210,.34f,.995f,dark);}
  sle_modalButton(74,150,"YES",200,200+sle_choice,2);sle_modalButton(172,150,"NO",201,200+sle_choice,2);
 }else if(sle_modal==3){
  SLEHelpLayout a=sle_currentHelp();sle_helpPanel(&a,sle_title(sle_helpId),sle_helpSubtitle(sle_helpId,sle_helpPage),sle_helpPage,sle_helpCount(sle_helpId),sle_helpFocus,true);
 }else if(sle_modal==4){
  sle_modalFrame("PRESETS",89,60,150,163,SLE_HEADER_GRAY);sle_closeButton(219,62,225,220+sle_presetFocus);
  for(int r=0;r<2;r++){int i=sle_presetPage*2+r,y=86+r*45;if(i>=sle_presetCount)continue;
   sle_pill(95,y,138,.984f);char clipped[23];snprintf(clipped,sizeof(clipped),"%.22s",sle_presets[i].name);printTextZ(clipped,102,y+3,.995f,.36f,dark);
   sle_modalButton(93,y+23,"DELETE",220+r*2,220+sle_presetFocus,2);sle_modalButton(163,y+23,"APPLY",221+r*2,220+sle_presetFocus,1);
  }
  char p[24];snprintf(p,sizeof(p),"%d/%d",sle_presetPage+1,sle_presetPages());printCentered(p,164,177,.998f,.36f,dark);
  sle_arrow(110,178,false,226,220+sle_presetFocus,sle_presetPage>0);sle_arrow(200,178,true,227,220+sle_presetFocus,sle_presetPage+1<sle_presetPages());
  sle_modalButton(127,196,"NEW",224,220+sle_presetFocus,0);
 }
}
static int sle_hit(int x,int y,int *kind){*kind=0;if(y<25&&x>=145)return SE_HEADER+100;if(y>=29&&y<60){if(x<97)return SE_EXPORT+100;if(x>=102&&x<230)return SE_FOLDER+100+(x-102)/32;}if(x>=27&&x<46&&y>=74&&y<124){*kind=5;return clampStep((y-74)/9,0,4);}for(int i=sle_start[sle_page()];i<sle_start[sle_page()+1];i++){const SLEControl*c=&sle_controls[i];int yy=sle_y(c);if(x<c->x-2||x>=c->x+c->w+2||y<yy-2||y>=yy+(c->kind==2?80:c->kind==3?16:37))continue;if(c->kind==2){*kind=4;return i;}if(c->kind==3){*kind=6;return i;}*kind=x<c->x+20?1:x>=c->x+c->w-20?2:3;return i;}return -1;}
static void sle_increment(int idx,int dir,int count){if(idx<0||idx>=28)return;const SLEControl*c=&sle_controls[idx];if(c->kind==2)return;if(c->kind==3){sle_set(c->id,!sle_get(c->id));return;}int v=sle_get(c->id);if(c->kind==1)count=1;sle_set(c->id,clampStep(v+dir*c->step*count,c->lo,c->hi));}
static void sle_drag(int idx,int x,int y){if(idx<0||idx>=28)return;const SLEControl*c=&sle_controls[idx];if(c->id==SE_EYE)return;if(c->kind==2){float fx=fmaxf(-1,fminf(1,(x-c->x-51)/40.f)),fy=fmaxf(-1,fminf(1,(y-sle_y(c)-46)/23.f));if(c->id==SE_PAN){float lx,ly;sle_panLimits(&lx,&ly);editorCropPanX=-fx*lx;editorCropPanY=-fy*ly;clampEditorCropPan();}else{stereoShift=fx*18;stereoVerticalOffset=fy*12;}return;}float f=fmaxf(0,fminf(1,(x-c->x-34)/fmaxf(1,c->w-66)));int v=c->lo+(int)roundf(f*(c->hi-c->lo));if(c->kind==0){v=(int)roundf(v/(float)c->step)*c->step;}sle_set(c->id,clampStep(v,c->lo,c->hi));}
static void sle_action(int target){if(target>=SE_FOLDER+100&&target<=SE_REDO+100)sle_iconJump[target-SE_FOLDER-100]=osGetTime();if(target==SE_EXPORT+100){sle_modal=2;sle_choice=1;if(editRefreshDelay){refreshEditedColors();editRefreshDelay=0;}slep_open();}else if(target==SE_FOLDER+100){sle_modal=4;sle_presetFocus=4;sle_presetPage=0;}else if(target==SE_HELP+100){sle_helpId=SE_HELP;sle_helpPage=0;sle_helpFocus=210;sle_helpDropX=147;sle_helpDropY=44;sle_modal=3;}else if(target==SE_UNDO+100)sle_undo(-1);else if(target==SE_REDO+100)sle_undo(1);else if(target==SE_HEADER+100){sle_modal=3;sle_helpId=SE_HEADER;sle_helpDropX=250;sle_helpDropY=14;sle_helpPage=0;sle_helpFocus=210;}}
static bool sle_photoChanged(void){SLESnapshot a=sle_snapshot(),b=sle_initial;
 a.jpeg=b.jpeg;a.mpo=b.mpo;a.flush=b.flush;a.edges=b.edges;a.zoomMode=b.zoomMode;a.time=b.time;a.grid=b.grid;a.ghost=b.ghost;return !sle_equal(a,b);}
static void sle_finish(bool save){if(save){if(sle_photoChanged()&&!savePhotoEdits()){slr_post("Could not save edits",false);return;}saveExportPreferences();slr_post("Edits saved",false);}else sle_restore(&sle_initial);editorOpen=false;sle_modal=0;editRefreshDelay=0;refreshEditedColors();sle_free();}
static bool sle_modalEnabled(int id){
 if(sle_modal==3)return id==210||(id==211&&sle_helpPage>0)||(id==212&&sle_helpPage+1<sle_helpCount(sle_helpId));
 if(sle_modal==4){if(id>=220&&id<224)return sle_presetPage*2+(id-220)/2<sle_presetCount;return id==224||id==225||(id==226&&sle_presetPage>0)||(id==227&&sle_presetPage+1<sle_presetPages());}
 return id==200||id==201;
}
static int sle_modalHit(int x,int y){
 if(sle_modal<=2){if(y>=145&&y<174)return x>=74&&x<144?200:x>=172&&x<242?201:-1;}
 else if(sle_modal==3){SLEHelpLayout a=sle_currentHelp();return sle_helpPanelHit(&a,x,y);}
 else if(sle_modal==4){if(x>=219&&x<236&&y>=62&&y<78)return 225;if(y>=191&&y<217&&x>=127&&x<197)return 224;if(y>=175&&y<194)return x>=105&&x<135?226:x>=195&&x<225?227:-1;
  for(int r=0;r<2;r++)if(y>=104+r*45&&y<126+r*45&&x>=93&&x<233)return 220+r*2+(x>=163);
 }
 return -1;
}
static void sle_modalInput(u32 down,u32 held,u32 up){
 if(down&KEY_B){slep_close();sle_modal=0;sle_pressed=-1;return;}
 if(sle_modal==2){slep_sync();slep_input(down);}
 int first=sle_modal<=2?200:sle_modal==3?210:220,last=sle_modal<=2?201:sle_modal==3?212:227;
 int focus=sle_modal<=2?200+sle_choice:sle_modal==3?sle_helpFocus:220+sle_presetFocus;
 if(sle_modal==3){if((down&KEY_L)&&sle_helpPage>0)sle_helpPage--;if((down&KEY_R)&&sle_helpPage+1<sle_helpCount(sle_helpId))sle_helpPage++;}
 if(sle_modal==4){if((down&KEY_L)&&sle_presetPage>0)sle_presetPage--;if((down&KEY_R)&&sle_presetPage+1<sle_presetPages())sle_presetPage++;}
 if(!sle_modalEnabled(focus))focus=sle_modal==3?210:sle_modal==4?224:201;
 if(down&(KEY_DLEFT|KEY_DRIGHT|KEY_DUP|KEY_DDOWN)){int dir=down&(KEY_DLEFT|KEY_DUP)?-1:1;for(int i=0;i<=last-first;i++){focus=first+(focus-first+dir+last-first+1)%(last-first+1);if(sle_modalEnabled(focus))break;}}
 if(down&KEY_A)sle_pressed=focus;
 if(down&KEY_TOUCH){touchPosition t;hidTouchRead(&t);int a=sle_modalHit(t.px,t.py);sle_pressed=sle_modalEnabled(a)?a:-1;if(sle_pressed>=0)focus=sle_pressed;}
 if(held&KEY_TOUCH){touchPosition t;hidTouchRead(&t);if(sle_modalHit(t.px,t.py)!=sle_pressed)sle_pressed=-1;}
 if(sle_modal<=2)sle_choice=focus-200;else if(sle_modal==3)sle_helpFocus=focus;else sle_presetFocus=focus-220;
 if(!(up&(KEY_A|KEY_TOUCH)))return;
 int a=sle_pressed;sle_pressed=-1;if(a!=focus||!sle_modalEnabled(a))return;
 if(sle_modal<=2){int m=sle_modal;slep_close();sle_modal=0;if(m==1)sle_finish(a==200);else if(a==200){if(editRefreshDelay){refreshEditedColors();editRefreshDelay=0;}exportEdited();slr_post(exportMessage,false);}return;}
 if(sle_modal==3){if(a==210)sle_modal=0;else if(a==211)sle_helpPage--;else if(a==212)sle_helpPage++;return;}
 if(a>=220&&a<224){int i=sle_presetPage*2+(a-220)/2;if(a%2)sle_presetApply(i);else sle_presetDelete(i);}
 else if(a==224)sle_presetNew();else if(a==225)sle_modal=0;else if(a==226)sle_presetPage--;else if(a==227)sle_presetPage++;
}
/* Same rectangle boundaries for drawing and drop hit-testing; Help itself is a target. */
static int sle_helpTarget(int x,int y){
 if(y>=0&&y<25&&x>=145&&x<320)return SE_HEADER;
 if(y>=31&&y<56&&x>=0&&x<97)return SE_EXPORT;
 if(y>=29&&y<60)for(int i=0;i<4;i++)if(x>=102+i*32&&x<132+i*32)return SE_FOLDER+i;
 for(int i=sle_start[sle_page()];i<sle_start[sle_page()+1];i++){const SLEControl*c=&sle_controls[i];int yy=sle_y(c);int h=c->kind==2?82:c->kind==3?18:39;if(x>=c->x-2&&x<c->x+c->w+2&&y>=yy-2&&y<yy-2+h)return c->id;}
 return -1;
}
static void sle_helpRelease(u64 now){int id=sle_helpTarget(sle_lastX,sle_lastY);sle_helpDrag=false;sle_helpDropX=sle_lastX;sle_helpDropY=sle_lastY;
 if(id>=0){sle_helpId=id;sle_helpPage=0;sle_helpFocus=210;sle_modal=3;sle_respawnAt=0;}
 else{sle_helpDropX=sle_lastX;sle_helpDropY=sle_lastY;sle_respawnAt=now?now:1;}
}
static void sle_input(u32 down,u32 held,u32 up){u64 now=osGetTime();float dt=fminf(.05f,(now-sle_clock)*.001f);sle_clock=now;while(dt>0){float d=fminf(dt,1.f/120);dt-=d;slh_spring(&sle_pagePos,&sle_pageVel,sle_pageTarget,260,32,d);}if(abs(sle_pageTarget)>300&&fabsf(sle_pagePos-sle_pageTarget)<.001f){int k=sle_pageTarget-sle_page();sle_pageTarget-=k;sle_pagePos-=k;}
 if(sle_modal){sle_modalInput(down,held,up);return;}if(editorBeforeAfter)return;if(down&KEY_B){sle_commit();if(sle_equal(sle_snapshot(),sle_initial))sle_finish(false);else{sle_modal=1;sle_choice=1;}return;}if(!sle_ready)return;
 if((held&KEY_L)&&(down&KEY_X)){sle_set(SE_GHOST,!stereoGhostOverlay);editorLUsed=true;sle_commit();}else if(down&KEY_X){if(held&KEY_SELECT)stereoShift=0;else sle_set(SE_GRID,!stereoAlignmentGuide);sle_commit();}
 if((up&KEY_L)&&!editorLUsed)sle_changePage(sle_pageTarget-1);
 if(up&KEY_L)editorLUsed=false;
 if(up&KEY_R)sle_changePage(sle_pageTarget+1);
 if(down&KEY_Y){sle_action(SE_EXPORT+100);return;}
 /* A+D-pad moves the help token, or adjusts a selected pad without changing focus. */
 if((down&KEY_A)&&sle_focus==SE_HELP+100){sle_helpStart(147,44);sle_pressed=sle_focus;sle_gesture=true;}
 if(sle_helpDrag&&(held&KEY_A)){
  int dx=((held&KEY_DRIGHT)!=0)-((held&KEY_DLEFT)!=0),dy=((held&KEY_DDOWN)!=0)-((held&KEY_DUP)!=0);
  sle_helpCursorX=fmaxf(0,fminf(319,sle_helpCursorX+dx*3));sle_helpCursorY=fmaxf(0,fminf(239,sle_helpCursorY+dy*3));sle_lastX=(int)sle_helpCursorX;sle_lastY=(int)sle_helpCursorY;sle_helpAngle=dx*.15f;sle_helpVX=dx*180;sle_helpVY=dy*180;return;
 }
 if(sle_helpDrag&&(up&KEY_A)){sle_helpRelease(now);sle_pressed=-1;sle_gesture=false;return;}
 if((held&KEY_A)&&sle_focus>=0&&sle_focus<28&&sle_controls[sle_focus].kind==2){
  if(down&KEY_A){sle_pressed=sle_focus;sle_gesture=true;sle_pressKind=4;sle_padRepeat=0;}
  int dx=((held&KEY_DRIGHT)!=0)-((held&KEY_DLEFT)!=0),dy=((held&KEY_DDOWN)!=0)-((held&KEY_DUP)!=0);
  if(dx||dy){if(++sle_padRepeat==1||sle_padRepeat>8){if(sle_controls[sle_focus].id==SE_PAN){editorCropPanX-=dx;editorCropPanY-=dy;clampEditorCropPan();}else{stereoShift=fmaxf(-18,fminf(18,stereoShift+dx*.25f));stereoVerticalOffset=fmaxf(-12,fminf(12,stereoVerticalOffset+dy*.5f));}}}else sle_padRepeat=0;
  return;
 }
 int start=sle_start[sle_page()],end=sle_start[sle_page()+1];if(down&KEY_DUP){if(sle_focus>=100)sle_focus=end-1;else if(sle_focus<=start)sle_focus=SE_EXPORT+100;else sle_focus--;}if(down&KEY_DDOWN){if(sle_focus>=100)sle_focus=start;else if(sle_focus>=end-1)sle_focus=SE_EXPORT+100;else sle_focus++;}
 if(down&(KEY_DLEFT|KEY_DRIGHT)){int dir=(down&KEY_DRIGHT)?1:-1;if(sle_focus>=100)sle_focus=SE_EXPORT+100+(sle_focus-(SE_EXPORT+100)+dir+5)%5;else if(sle_focus>=start&&sle_focus<end){int currentCol=sle_controls[sle_focus].x>=176;int side=dir>0;if(sle_side==side||sle_controls[sle_focus].kind==2||sle_controls[sle_focus].kind==3){int best=-1,dist=999;for(int j=start;j<end;j++){if((sle_controls[j].x>=176)==currentCol)continue;if((dir>0&&currentCol)||(dir<0&&!currentCol))continue;int d=abs(sle_y(&sle_controls[j])-sle_y(&sle_controls[sle_focus]));if(d<dist){best=j;dist=d;}}if(best>=0){sle_focus=best;sle_side=dir<0;}else sle_side=side;}else sle_side=side;}}
 if(down&KEY_A){sle_pressed=sle_focus;sle_pressKind=sle_side+1;sle_downAt=sle_repeatAt=now;sle_repeatDone=false;sle_gesture=true;if(sle_pressed>=0&&sle_pressed<28&&sle_controls[sle_pressed].kind<2){sle_increment(sle_pressed,sle_side?1:-1,1);sle_repeatDone=true;}}
 if(down&KEY_TOUCH){touchPosition t;hidTouchRead(&t);sle_touchX=sle_lastX=t.px;sle_touchY=sle_lastY=t.py;int kind=0;sle_pressed=sle_hit(t.px,t.py,&kind);sle_pressKind=kind;sle_downAt=sle_repeatAt=now;sle_repeatDone=false;sle_gesture=true;if(sle_pressed==SE_HELP+100){sle_helpStart(t.px,t.py);}else if(sle_pressed>=0&&kind!=5){sle_focus=sle_pressed;if(kind==1||kind==2)sle_side=kind-1;if(kind==3||kind==4)sle_drag(sle_pressed,t.px,t.py);}}
 if(held&KEY_TOUCH){touchPosition t;hidTouchRead(&t);if(sle_helpDrag){sle_helpVX=.4f*sle_helpVX+.6f*(t.px-sle_lastX)*60;sle_helpVY=.4f*sle_helpVY+.6f*(t.py-sle_lastY)*60;sle_helpVel+=(t.px-sle_lastX)*.012f;sle_helpVel*=.8f;sle_helpAngle=fmaxf(-.7f,fminf(.7f,sle_helpAngle*.86f+sle_helpVel));}sle_lastX=t.px;sle_lastY=t.py;if(!sle_helpDrag&&(sle_pressKind==3||sle_pressKind==4))sle_drag(sle_pressed,t.px,t.py);}
 if(sle_pressed>=0&&sle_pressed<28&&(sle_pressKind==1||sle_pressKind==2)&&(held&(KEY_TOUCH|KEY_A))&&now-sle_downAt>=380&&now-sle_repeatAt>=95){int k=0;bool inside=!(held&KEY_TOUCH)||(sle_hit(sle_lastX,sle_lastY,&k)==sle_pressed&&k==sle_pressKind);if(inside&&sle_controls[sle_pressed].kind==0){sle_increment(sle_pressed,sle_pressKind==1?-1:1,5);sle_repeatDone=true;sle_repeatAt=now;}}
 if(up&(KEY_A|KEY_TOUCH)){int target=sle_pressed,kind=sle_pressKind;int endKind=0,endHit=(up&KEY_TOUCH)?sle_hit(sle_lastX,sle_lastY,&endKind):target;if(sle_helpDrag){sle_helpRelease(now);}else if(target>=0&&target==endHit&&(!(up&KEY_TOUCH)||kind==endKind)){if(kind==5){int delta=(target-sle_page()+5)%5;if(delta>2)delta-=5;sle_changePage(sle_pageTarget+delta);}else if(target>=100)sle_action(target);else if((kind==1||kind==2||kind==6)&&!sle_repeatDone)sle_increment(target,kind==1?-1:1,1);}sle_pressed=-1;sle_pressKind=0;sle_gesture=false;sle_commit();}
 /* Circle/C-stick changes occur in the main input loop. Commit once on release. */
 if(!sle_gesture&&circleAxis==0&&editorCstickRepeat==0&&!editorBeforeAfter)sle_commit();
 if(editRefreshDelay>0&&--editRefreshDelay==0)refreshEditedColors();
}
