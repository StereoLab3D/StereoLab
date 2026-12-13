#include "slwall67_settings.h"
#pragma once
/* Authored loading artwork. This module runs on the render thread only.
   Snapshots are downsampled because the 80% white wash hides fine detail. */
#include "slasset_unpack.h"
#include "slloading_layout.h"
#ifndef SLBENCH_CALL
#define SLBENCH_CALL(stage,expr) do {expr;} while(0)
#endif
#define SL_LOAD_Y_OFFSET 10
#define SL_LOAD_TRACK_X ((320-SL_LOAD_TRACK_W)/2)
#define SL_LOAD_INNER_LEFT (SL_LOAD_TRACK_X+3)
#define SL_LOAD_INNER_RIGHT (SL_LOAD_TRACK_X+SL_LOAD_TRACK_W-3)
static C3D_Tex slload_art,slload_titles,slload_snap[3],slstatic_art;
static bool slload_artReady,slload_titleReady,slload_snapReady[3],slstatic_ready;
static int slload_color=-1,slload_kind;
static bool slload_fromSplash;
static u64 slload_start,slload_last;
static const char *const slload_names[]={"PREPARING GALLERY","PREPARING VIDEOS","GENERATING DATE CACHE","SCANNING GALLERY","SAVING PHOTO","EXPORTING PHOTO"};
static const char *const slload_colors[]={"blue","purp","rasppink","red","orange","yellow","green","lime","teal","gray"};
static const int slload_titleWidths[]={139,129,169,130,100,126};
static bool slload_tex(C3D_Tex *tex,const char *path,int w,int h){
 if(!C3D_TexInit(tex,w,h,GPU_RGBA8))return false;
 if(!slasset_read(path,tex->data,(size_t)w*h*4)){C3D_TexDelete(tex);return false;}
 C3D_TexFlush(tex);C3D_TexSetFilter(tex,GPU_NEAREST,GPU_NEAREST);return true;
}
static void slload_crop(C3D_Tex *tex,int tw,int th,int sx,int sy,int w,int h,float x,float y,float z){
 if(w<=0||h<=0)return;
 Tex3DS_SubTexture sub={(u16)w,(u16)h,sx/(float)tw,1-sy/(float)th,(sx+w)/(float)tw,1-(sy+h)/(float)th};
 C2D_Image im={tex,&sub};C2D_DrawImageAt(im,x,y,z,NULL,1,1);
}
static void slload_artFor(int color){
 if(slload_color==color&&slload_artReady)return;
 if(slload_artReady){C3D_TexDelete(&slload_art);slload_artReady=false;}
 char path[64];snprintf(path,sizeof(path),"romfs:/loading/%s.bin",slload_colors[color]);
 slload_artReady=slload_tex(&slload_art,path,256,256);slload_color=color;
 if(!slload_titleReady)slload_titleReady=slload_tex(&slload_titles,"romfs:/loading/titles.bin",256,128);
}
static unsigned slload_tile(int x,int y){
 unsigned m=0;for(int b=0;b<3;b++){m|=((x>>b)&1)<<(2*b);m|=((y>>b)&1)<<(2*b+1);}
 return ((y/8)*32+x/8)*64+m;
}
static void slload_capture(int slot,gfxScreen_t screen,gfx3dSide_t eye){
 u16 fw=0,fh=0;u8 *fb=gfxGetFramebuffer(screen,eye,&fw,&fh);
 int w=screen==GFX_TOP?200:160;
 if(!fb||fw!=240||fh!=w*2||!C3D_TexInit(&slload_snap[slot],256,128,GPU_RGB565))return;
 GSPGPU_InvalidateDataCache(fb,(u32)fw*fh*3);
 u16 *out=(u16*)slload_snap[slot].data;memset(out,0,256*128*2);
 for(int y=0;y<120;y++)for(int x=0;x<w;x++){
  const u8 *p=fb+((2*x)*240+(239-2*y))*3;
  out[slload_tile(x,y)]=(u16)(((p[2]>>3)<<11)|((p[1]>>2)<<5)|(p[0]>>3));
 }
 C3D_TexFlush(&slload_snap[slot]);C3D_TexSetFilter(&slload_snap[slot],GPU_LINEAR,GPU_LINEAR);slload_snapReady[slot]=true;
}
static void slload_snapshot(int slot,float zoom,float fade){
 int w=slot==2?320:400;
 if(slload_snapReady[slot]){
  Tex3DS_SubTexture sub={(u16)(w/2),120,0,1,(w/2)/256.f,1-120/128.f};
  C2D_Image im={&slload_snap[slot],&sub};C2D_DrawImageAt(im,w*(1-zoom)*.5f,120*(1-zoom),.01f,NULL,2*zoom,2*zoom);
 }
 C2D_DrawRectSolid(0,0,.1f,w,240,C2D_Color32(255,255,255,(u8)roundf(255*fade)));
}
static void slload_text(const char *s,float cy,float scale){
 if(!s||!*s)return;
 C2D_TextParse(&textObj,textBuf,s);C2D_TextOptimize(&textObj);float w=0,h=0;C2D_TextGetDimensions(&textObj,scale,scale,&w,&h);
 if(w>194){scale*=194/w;C2D_TextGetDimensions(&textObj,scale,scale,&w,&h);}
 C2D_DrawText(&textObj,C2D_WithColor,160-w*.5f,cy-h*.5f,.96f,scale,scale,C2D_Color32(50,50,50,255));
}
/* End caps stay at their native 8x13 resolution. The middle is tiled and
   clipped, never rescaled. Short spans reveal the center of the joined caps. */
static void slload_fill(int a,int b){
 if(b<=a)return;
 if(!slload_artReady){C2D_DrawRectSolid(a,159+SL_LOAD_Y_OFFSET,.95f,b-a,13,blue);return;}
 int n=b-a;
 if(n<16){int l=n/2,r=n-l;slload_crop(&slload_art,256,256,0,196,l,13,a,159+SL_LOAD_Y_OFFSET,.95f);slload_crop(&slload_art,256,256,24-r,196,r,13,a+l,159+SL_LOAD_Y_OFFSET,.95f);return;}
 slload_crop(&slload_art,256,256,0,196,8,13,a,159+SL_LOAD_Y_OFFSET,.95f);
 for(int x=a+8;x<b-8;x+=8){int w=b-8-x;if(w>8)w=8;slload_crop(&slload_art,256,256,8,196,w,13,x,159+SL_LOAD_Y_OFFSET,.95f);}
 slload_crop(&slload_art,256,256,16,196,8,13,b-8,159+SL_LOAD_Y_OFFSET,.95f);
}
static void slload_span(u64 elapsed,int done,int total,int *a,int *b){
 const int left=SL_LOAD_INNER_LEFT,right=SL_LOAD_INNER_RIGHT,ball=16;
 if(total>0){float p=fminf(1,fmaxf(0,done/(float)total));*a=left;*b=left+(int)roundf((right-left)*p);return;}
 /* Four stages: extend to right, contract to right ball, extend to left,
    contract to left ball. Smooth endpoints, constant native-sized caps. */
 float t=(elapsed%2000)/500.f;int q=(int)t;float k=t-q;k=k*k*(3-2*k);int d=(int)roundf((right-left-ball)*k);
 if(q==0){*a=left;*b=left+ball+d;}else if(q==1){*a=left+d;*b=right;}else if(q==2){*a=right-ball-d;*b=right;}else{*a=left;*b=right-d;}
}
static void slload_popup(const char *stage,const char *info,int done,int total,u64 elapsed){
 if(slload_artReady){
  /* Nine slices, original guide coordinates; no stretching at this size. */
  const int xs[]={0,16,210,226},ys[]={0,61,144,173};
  for(int y=0;y<3;y++)for(int x=0;x<3;x++)slload_crop(&slload_art,256,256,xs[x],ys[y],xs[x+1]-xs[x],ys[y+1]-ys[y],47+xs[x],18+ys[y]+SL_LOAD_Y_OFFSET,.8f);
  slload_crop(&slload_art,256,256,0,176,SL_LOAD_TRACK_W,19,SL_LOAD_TRACK_X,156+SL_LOAD_Y_OFFSET,.91f);
 }else{C2D_DrawRectSolid(48,43+SL_LOAD_Y_OFFSET,.8f,224,147,white);C2D_DrawRectSolid(48,43+SL_LOAD_Y_OFFSET,.81f,224,33,blue);C2D_DrawRectSolid(SL_LOAD_TRACK_X,156+SL_LOAD_Y_OFFSET,.91f,SL_LOAD_TRACK_W,19,cream);}
 if(slload_titleReady)slload_crop(&slload_titles,256,128,0,slload_kind*20,slload_titleWidths[slload_kind],20,58,49+SL_LOAD_Y_OFFSET,.95f);
 else printTextZ(slload_names[slload_kind],58,53+SL_LOAD_Y_OFFSET,.95f,.40f,white);
 slload_text(stage,97+SL_LOAD_Y_OFFSET,.40f);slload_text(info,125+SL_LOAD_Y_OFFSET,.40f);
 char time[24];snprintf(time,sizeof(time),"%lus",(unsigned long)(elapsed/1000));slload_text(time,139+SL_LOAD_Y_OFFSET,.40f);
 int a,b;slload_span(elapsed,done,total,&a,&b);slload_fill(a,b);
}
static int slload_logoIndex(void){static const int map[11]={2,3,3,4,5,5,5,6,6,1,0};return sw_static?6:(sw_flake||sw_bubbles)?sw_palette:sw_enabled?(sw_published?sw_drawPalette:sw_palette):map[slbm_fromPal%11];}
static void slload_frame(const char *stage,const char *info,int done,int total,float entry){
 if(sl_app_closing||sl_app_suspended)return;
 C2D_TextBufClear(textBuf);
 if(!C3D_FrameBegin(C3D_FRAME_SYNCDRAW))return;
 C3D_SetScissor(GPU_SCISSOR_DISABLE,0,0,0,0);C3D_DepthTest(false,GPU_ALWAYS,GPU_WRITE_COLOR);C3D_CullFace(GPU_CULL_NONE);C3D_AlphaTest(false,GPU_ALWAYS,0);C2D_Prepare();
 C3D_RenderTarget *targets[2]={topTarget,topRightTarget};
 for(int i=0;i<2;i++){
  C2D_TargetClear(targets[i],white);C2D_SceneBegin(targets[i]);
  if(slload_fromSplash){
   /* Transition to an opaque authored logo on white. Existing frame and
      environment are frozen in the capture and zoom away behind the fade. */
   float k=entry*entry*(3-2*entry);slload_snapshot(i,1+.28f*k,k);
   float shift=(i?-.5f:.5f)*slpng_logoDepth*osGet3DSliderState()*(1-k);
   if(slpng_showLogo)slpng_drawOne(slload_logoIndex(),slpng_logoX+shift,slpng_logoY,k,slpng_logoScale);
  }else slload_snapshot(i,1,.8f*entry);
 }
 C2D_TargetClear(bottomTarget,white);C2D_SceneBegin(bottomTarget);slload_snapshot(2,1,.8f*entry);
 if(entry>=1)slload_popup(stage,info,done,total,osGetTime()-slload_start);
 C3D_FrameEnd(0);
}
static void slload_begin(int kind,bool splash){
 if(!sl_app_poll()||sl_app_suspended)return;
 if(slload_active)slload_end();
 slload_active=true;slload_kind=kind;slload_fromSplash=splash;slload_start=osGetTime();slload_last=0;
 C3D_FrameSync();slload_capture(0,GFX_TOP,GFX_LEFT);slload_capture(1,GFX_TOP,GFX_RIGHT);slload_capture(2,GFX_BOTTOM,GFX_LEFT);
 slload_artFor(kind==1?1:0);
 /* A short transition before the synchronous operation starts. */
 unsigned duration=splash?360:140;u64 start=osGetTime();
 while(sl_app_poll()&&osGetTime()-start<duration){float p=(osGetTime()-start)/(float)duration;slload_frame(NULL,NULL,0,0,p);gspWaitForVBlank();}
 if(sl_app_closing){slload_end();return;}
 slload_start=osGetTime();slload_frame("Please wait",NULL,0,0,1);
}
static void slload_update(const char *stage,const char *info,int done,int total,bool force){
 if(!slload_active||sl_app_closing)return;
 u64 now=osGetTime();if(!force&&now-slload_last<66)return;slload_last=now;
 if(!sl_app_poll())return;
 slload_frame(stage,info,done,total,1);
}
static void slload_end(void){
 if(!slload_active&&!slload_artReady&&!slload_titleReady)return;
 sl_gpu_idle();slload_active=false;
 for(int i=0;i<3;i++)if(slload_snapReady[i]){C3D_TexDelete(&slload_snap[i]);slload_snapReady[i]=false;}
 if(slload_artReady){C3D_TexDelete(&slload_art);slload_artReady=false;}if(slload_titleReady){C3D_TexDelete(&slload_titles);slload_titleReady=false;}slload_color=-1;
}
/* Persistent empty-state ribbon: separate from transient network notices. */
static const char *slstatic_wanted;
static SLNotice slstatic_notice;
static u64 slstatic_last;
static u64 slstatic_frameTime;
static u8 *slstatic_source=NULL;
static u64 slstatic_noiseTick=~(u64)0;
static C3D_Tex slstatic_depthTex[8];static int slstatic_depthCount=0;
static float slstatic_partitionMs=0;
static u64 slstatic_depthTick=~(u64)0,slstatic_scrollLast=0;static double slstatic_scrollPhase=0;
static void slstatic_depthFree(void){for(int i=0;i<slstatic_depthCount;i++)C3D_TexDelete(&slstatic_depthTex[i]);slstatic_depthCount=0;slstatic_depthTick=~(u64)0;slstatic_partitionMs=0;}
static bool slstatic_depthAlloc(int count){if(slstatic_depthCount==count)return true;slstatic_depthFree();for(int i=0;i<count;i++){if(!C3D_TexInit(&slstatic_depthTex[i],128,128,GPU_RGBA8)){slstatic_depthFree();return false;}slstatic_depthCount++;C3D_TexSetFilter(&slstatic_depthTex[i],GPU_NEAREST,GPU_NEAREST);}return true;}

/* Screen-space motion is sampled once for both eyes. Stagger the rows so
   repeated streaks do not form a visible rectangular grid. */
static unsigned slstatic_hash(unsigned h){
 h^=h>>16;h*=0x7feb352du;h^=h>>15;h*=0x846ca68bu;return h^(h>>16);
}
static void slstatic_motion(u64 ms,int layer,int *row,float *y,float *jitter){
 const int rates[3]={1,2,3};
 double pixels=slstatic_scrollPhase*rates[layer]+43*layer;double wrapped=pixels-floor(pixels/256.)*256.;
 *row=(int)(wrapped/128);*y=(float)(wrapped-128*(*row))-128.f;
 unsigned h=slstatic_hash((unsigned)(ms/55)+(unsigned)layer*0x9e3779b9u);
 *jitter=(float)((int)(h%7)-3);
}
/* Re-sample the authored static in small, independently changing patches.
 * Pixels flicker in place; slow drift is only a secondary effect. Morton
 * 4x4 blocks are contiguous, so no per-pixel conversion is needed. */
static void slstatic_refresh(u64 ms){
 unsigned period=(unsigned)(45-20*wfx_stickPower);if(!slstatic_source||slstatic_noiseTick==ms/period)return;
 slstatic_noiseTick=ms/period;
 u32 state=slstatic_hash((u32)slstatic_noiseTick)|1u;
 u8 *dst=slstatic_art.data;
 static unsigned offsets[32][32];static bool offsetsReady=false;
 if(!offsetsReady){for(int y=0;y<32;y++)for(int x=0;x<32;x++)offsets[y][x]=slload_tile(x*4,y*4)*4;offsetsReady=true;}
 for(int q=0;q<4;q++){
  unsigned base=((q/2)*16*32+(q&1)*16)*256;
  for(int y=0;y<128;y+=4)for(int x=0;x<128;x+=4){
   state^=state<<13;state^=state>>17;state^=state<<5;
   int sx=(state&31)*4,sy=((state>>8)&31)*4;
   memcpy(dst+base+offsets[y/4][x/4],slstatic_source+base+offsets[sy/4][sx/4],64);
  }
 }
 C3D_TexFlush(&slstatic_art);
}
/* Split only the transparent flecks. Keep the dark opaque backing whole,
 * so disparity cannot expose black rectangular holes. Pixel assignment changes
 * with the flicker tick; one shared partition is used by both eyes. */
/* Constant divisors avoid ARM software division for the small layer counts. */
static inline unsigned slstatic_layerMod(unsigned v,unsigned n){switch(n){case 1:return 0;case 2:return v&1;case 3:return v%3u;case 4:return v&3;default:return n?v%n:0;}}
static void slstatic_partition(u64 ms,int count){
 if(slstatic_depthTick==ms/45)return;
 slstatic_depthTick=ms/45;u64 started=osGetTime();
 for(int i=0;i<count;i++)memset(slstatic_depthTex[i].data,0,128*128*4);
 const u32 *src=slstatic_art.data;unsigned seed=slstatic_hash((unsigned)(ms/45));
 u32 *dst[8];for(int i=0;i<count;i++)dst[i]=slstatic_depthTex[i].data;
 const unsigned split=(unsigned)count/2u;
 /* Source and destination tiles share Morton order. Read contiguous 8x8
    blocks directly, rather than recomputing two swizzled offsets per pixel.
    Transparent source texels need not be copied into an already cleared layer. */
 for(unsigned ty=0;ty<16;ty++)for(unsigned tx=0;tx<16;tx++){
  unsigned base=(ty*16+tx)*64,source=((ty+16)*32+tx)*64;
  for(unsigned m=0;m<64;m++){
   unsigned x=tx*8+(m&1)+((m>>1)&2)+((m>>2)&4);
   unsigned y=ty*8+((m>>1)&1)+((m>>2)&2)+((m>>3)&4);
   unsigned key=(seed+x*73856093u)^(y*19349663u);
   u32 v=src[source+m];if(v&255u)dst[slstatic_layerMod(slstatic_hash(key),split)][base+m]=v;
   v=src[source+16*64+m];if(v&255u)dst[split+slstatic_layerMod(slstatic_hash(key^83492791u),(unsigned)count-split)][base+m]=v;
  }
 }
 for(int i=0;i<count;i++)C3D_TexFlush(&slstatic_depthTex[i]);
 slstatic_partitionMs=(float)(osGetTime()-started);
}
static void slstatic_prepare(void){
 if(!slstatic_ready){slstatic_ready=slload_tex(&slstatic_art,"romfs:/loading/static.bin",256,256);if(slstatic_ready){slstatic_source=malloc(256*256*4);if(slstatic_source)memcpy(slstatic_source,slstatic_art.data,256*256*4);slstatic_noiseTick=~(u64)0;}}
}
static void slstatic_drawNoise(bool right,float strength){
 slstatic_prepare();
 C2D_DrawRectSolid(0,0,.15f,400,240,C2D_Color32(0,0,0,255));if(!slstatic_ready)return;
 if(!right){slstatic_frameTime=osGetTime();u64 now=slstatic_frameTime;double dt=slstatic_scrollLast?fmin(.1,(now-slstatic_scrollLast)*.001):0;slstatic_scrollLast=now;slstatic_scrollPhase+=dt*(sw_staticScroll+8*wfx_stickY);SLBENCH_CALL(slstatic_refresh,slstatic_refresh(now));}
 u64 ms=slstatic_frameTime;unsigned tick=(unsigned)(ms/80);float depth=osGet3DSliderState()*strength*(right?-1:1)*sw_staticDepth/10.f;
 /* At zero disparity every split within a band occupies the same pixels.
    Draw the two authored bands directly; retain the allocated textures so
    moving the 3D slider does not cause allocation churn. */
 int layers=sw_staticLayers;if(wpu_qualityTier>=2){layers-=2*(wpu_qualityTier-1);if(layers<3)layers=3;}
 bool split=layers>3&&fabsf(depth)>.0001f&&slstatic_depthAlloc(layers-1);
 if(layers<=3&&slstatic_depthCount)slstatic_depthFree();
 if(split&&!right)SLBENCH_CALL(slstatic_partition,slstatic_partition(ms,slstatic_depthCount));else if(!split)slstatic_partitionMs=0;
 int count=split?layers:3;
 for(int layer=0;layer<count;layer++){
  int band=layer==0?0:layer<=count/2?1:2,row;float oy,jitter;slstatic_motion(ms,band,&row,&oy,&jitter);
  float disparity=split?depth*(-2.f+5.f*layer/(count-1)):depth*(layer==0?-2:layer==1?0:3);
  for(float y=oy;y<240;y+=128,row++){if(y+128<=0)continue;
   float ox=-128.f+((row&1)?64.f:0.f)+17.f*band+jitter+disparity;while(ox>0)ox-=128;int col=0;while(ox+128<=0){ox+=128;col++;}
   for(float x=ox;x<400;x+=128,col++){
    if(split&&layer>0)slload_crop(&slstatic_depthTex[layer-1],128,128,0,0,128,128,x,y,.2f+.2f*layer/(count-1));
    else {int sx=band?(band-1)*128:((tick+row+col)&1)*128;int sy=band?128:0;slload_crop(&slstatic_art,256,256,sx,sy,128,128,x,y,.2f+.2f*layer/(count-1));}
   }
  }
 }
 if(wfx_stickPower>.03f){unsigned h=slstatic_hash((unsigned)(ms/28));for(int i=0;i<(int)(12*wfx_stickPower);i++){h=slstatic_hash(h+i);float y=(h%240),x=(float)((h>>8)%400);C2D_DrawRectSolid(x,y,.41f,12+(h>>16)%72,1+(h>>24)%3,C2D_Color32(220,220,225,(int)(100*wfx_stickPower)));}}
}
static void slstatic_draw(bool right,const char *message){
 slstatic_wanted=message;slstatic_drawNoise(right,1.f);
}
static void slstatic_ribbon(bool right){
 if(!right){u64 now=osGetTime();float dt=slstatic_last?fminf(.05f,(now-slstatic_last)*.001f):.016f;slstatic_last=now;
  if(slstatic_wanted){snprintf(slstatic_notice.text,sizeof(slstatic_notice.text),"%s",slstatic_wanted);slstatic_notice.shown=fminf(1,slstatic_notice.shown+dt/.18f);}
  else slstatic_notice.shown=fmaxf(0,slstatic_notice.shown-dt/.18f);
 }
 if(slstatic_notice.shown>0)slr_layer(&slstatic_notice,false);
}
static void slstatic_free(void){if(slstatic_ready){sl_gpu_idle();slstatic_depthFree();C3D_TexDelete(&slstatic_art);slstatic_ready=false;}free(slstatic_source);slstatic_source=NULL;slstatic_scrollLast=0;}
/* Development-only shortcut. No scan, export, or settings changes are made. */
static void slload_preview(void){
 int kind=0,mode=0,progress=0,staticCase=0;bool splash=false,playing=true,staticMode=false;u64 t=osGetTime();
 slload_begin(kind,false);
 while(sl_app_poll()){
  hidScanInput();u32 down=hidKeysDown();if(down&KEY_B)break;
  if(down&KEY_X){staticMode=!staticMode;slstatic_wanted=NULL;memset(&slstatic_notice,0,sizeof(slstatic_notice));}
  if(down&KEY_L){kind=(kind+5)%6;progress=0;t=osGetTime();}
  if(down&KEY_R){kind=(kind+1)%6;progress=0;t=osGetTime();}
  if(down&KEY_Y){mode^=1;progress=0;t=osGetTime();}
  if(down&KEY_A){if(staticMode)staticCase=(staticCase+1)%5;else playing=!playing;}
  if(down&KEY_DUP){progress=(progress+10)%110;playing=false;}
  if(down&KEY_DDOWN){progress=progress>=10?progress-10:0;playing=false;}
  if(down&KEY_SELECT){splash=!splash;slload_fromSplash=splash;u64 begin=osGetTime();while(sl_app_poll()&&osGetTime()-begin<360){slload_frame(NULL,NULL,0,0,(osGetTime()-begin)/360.f);gspWaitForVBlank();}t=osGetTime();}
  if(sl_app_closing)break;
  slload_kind=kind;
  if(slload_color!=(kind==1?1:0)){sl_gpu_idle();slload_artFor(kind==1?1:0);}
  if(staticMode){
   static const char *const msg[]={"No photos found","No photos match this filter","No hidden photos","Photo preview unavailable","Video preview unavailable"};
   C2D_TextBufClear(textBuf);if(!C3D_FrameBegin(C3D_FRAME_SYNCDRAW))continue;C2D_Prepare();
   C2D_TargetClear(topTarget,navy);C2D_SceneBegin(topTarget);slstatic_draw(false,msg[staticCase]);slstatic_ribbon(false);
   C2D_TargetClear(topRightTarget,navy);C2D_SceneBegin(topRightTarget);slstatic_draw(true,msg[staticCase]);slstatic_ribbon(true);
   C2D_TargetClear(bottomTarget,white);C2D_SceneBegin(bottomTarget);slload_snapshot(2,1,.8f);slload_text("Static preview — A: next message",110,.4f);slload_text("X: loading UI   B: exit",135,.4f);C3D_FrameEnd(0);
  }else{
   if(mode&&playing)progress=(int)(((osGetTime()-t)/60)%101);
   char info[40];if(mode)snprintf(info,sizeof(info),"%d / 456",progress*456/100);else snprintf(info,sizeof(info),"330 media found");
   const char *const stages[]={"Finding photos and videos","Finding AVI files","Reading photo dates","Scanning DCIM","Saving edits","Rendering photo"};
   slload_frame(stages[kind],info,progress,mode?100:0,1);
  }
  gspWaitForVBlank();
 }
 slload_end();slstatic_wanted=NULL;memset(&slstatic_notice,0,sizeof(slstatic_notice));slstatic_free();
}
