/* Geometric wallpaper. 7 binary A4 textures, same masks for both eyes.
 * Build at most once per scheduled update, draw far-to-near. */
#include "slflake_math.h"
static FlGraph *fl_graph=NULL,*fl_previous=NULL;
static float *fl_delay=NULL,*fl_nextDelay=NULL;static int64_t fl_maskEpoch=INT64_MIN;
static int64_t fl_epoch=0;static int fl_delayMode=-1;static bool fl_delayVariation=false;static bool fl_built=false;
static uint8_t *fl_masks=NULL;
static C3D_Tex fl_tex[FL_LEVELS];
static int fl_texCount=0;
static bool fl_ready=false,fl_dirty=true;
static Tex3DS_SubTexture fl_sub={FL_W,FL_H,0,1,(float)FL_W/FL_TW,1.f-(float)FL_H/FL_TH};
static double fl_time=0;static float fl_driftTime=0,fl_driftX=0,fl_driftY=0;static float fl_boost=1;
static u64 fl_last=0,fl_lastRender=0,fl_fpsStart=0;
static unsigned fl_updates=0,fl_uploadCount=0;static float fl_fps=0,fl_cost=0,fl_rasterCost=0,fl_uploadCost=0;static bool fl_uploaded=false;static bool fl_nonempty[FL_LEVELS];
static void fl_close(void){for(int i=0;i<fl_texCount;i++)C3D_TexDelete(&fl_tex[i]);fl_texCount=0;fl_uploaded=false;if(fl_masks)linearFree(fl_masks);fl_masks=NULL;free(fl_graph);fl_graph=NULL;free(fl_previous);fl_previous=NULL;free(fl_delay);fl_delay=NULL;free(fl_nextDelay);fl_nextDelay=NULL;fl_delayNext=NULL;fl_maskEpoch=INT64_MIN;fl_built=false;fl_ready=false;fl_dirty=true;fl_last=fl_lastRender=0;}
static bool fl_init(void){if(fl_ready)return true;fl_graph=malloc(sizeof *fl_graph);fl_masks=linearAlloc(FL_BYTES*FL_LEVELS);if(!fl_graph||!fl_masks){fl_close();return false;}for(int i=0;i<FL_LEVELS;i++){if(!C3D_TexInit(&fl_tex[i],FL_TW,FL_TH,GPU_A4)){fl_close();return false;}fl_texCount++;C3D_TexSetFilter(&fl_tex[i],GPU_NEAREST,GPU_NEAREST);}fl_ready=true;fl_dirty=true;return true;}
static void fl_tick(float boost){u64 now=osGetTime();float dt=fl_last?fl_clamp((now-fl_last)*.001f,0,.15f):0;fl_last=now;fl_boost+=(boost-fl_boost)*fl_clamp(dt*6,0,1);if(fl_drift){fl_driftTime+=dt;float heading=fl_unit(fl_seed)*6.2831853f+1.4f*sinf(fl_driftTime*.019f)+.7f*sinf(fl_driftTime*.037f);fl_driftX=fmodf(fl_driftX+cosf(heading)*dt*2.f+FL_W,FL_W);fl_driftY=fmodf(fl_driftY+sinf(heading)*dt*2.f+FL_H,FL_H);}fl_time+=dt*fl_speed*fl_boost/fl_cycle;/* Continuous uses signed double phase; loop mode evaluates its fractional part. */}
static void fl_buildEpoch(FlGraph*g,int64_t epoch){uint32_t seed=fl_epochSeed(fl_seed,epoch);fl_buildMixedFields(g,fl_transfer?fl_seed:seed,seed,fl_transfer?fl_fresh:0,fl_spacing,fl_density,fl_branchChance,false);}
static void fl_render(bool new3ds){u64 now=osGetTime();if(!fl_init())return;unsigned interval=fl_fieldCap?(unsigned)(1000/fl_fieldCap):(new3ds?17:50);if(fl_adaptive&&!fl_fieldCap){float rate=fl_clamp((new3ds?30.f:15.f)*sqrtf(fabsf(fl_speed*fl_boost)),new3ds?5.f:3.f,new3ds?40.f:20.f);interval=(unsigned)(1000/rate);}if(wpu_qualityTier>=2&&interval<33)interval=33;if(!fl_dirty&&fl_lastRender&&now-fl_lastRender<interval)return;if(sw_socialPhase>0&&!fl_dirty&&fl_lastRender)return;
 if(fl_continuous){
  if(!fl_previous)fl_previous=malloc(sizeof *fl_previous);
  if(!fl_delay)fl_delay=malloc(FL_MAX*sizeof *fl_delay);
  if(!fl_nextDelay)fl_nextDelay=malloc(FL_MAX*sizeof *fl_nextDelay);
  if(!fl_previous||!fl_delay||!fl_nextDelay){free(fl_previous);fl_previous=NULL;free(fl_delay);fl_delay=NULL;free(fl_nextDelay);fl_nextDelay=NULL;fl_delayNext=NULL;fl_maskEpoch=INT64_MIN;fl_continuous=false;fl_dirty=true;}
 }
 if(fl_continuous){int64_t epoch=(int64_t)floor(fl_time);bool rebuild=fl_dirty||!fl_built;
  if(rebuild){fl_buildEpoch(fl_graph,epoch);fl_buildEpoch(fl_previous,epoch-1);}
  else if(epoch!=fl_epoch){FlGraph*tmp=fl_graph;fl_graph=fl_previous;fl_previous=tmp;
   if(epoch==fl_epoch+1)fl_buildEpoch(fl_graph,epoch);
   else if(epoch==fl_epoch-1)fl_buildEpoch(fl_previous,epoch-1);
   else {fl_buildEpoch(fl_graph,epoch);fl_buildEpoch(fl_previous,epoch-1);}}
  int64_t maskEpoch=(int64_t)floor(fl_time/1.5);
  if(rebuild||fl_delayMode!=fl_mode||fl_delayVariation!=fl_variation||fl_maskEpoch!=maskEpoch){
   if(fl_evolve){fl_evolvingDelays(fl_graph,fl_delay,fl_mode,fl_seed,fl_variation,maskEpoch);fl_evolvingDelays(fl_graph,fl_nextDelay,fl_mode,fl_seed,fl_variation,maskEpoch+1);}else fl_delays(fl_graph,fl_delay,fl_mode,fl_seed,fl_variation);
   fl_delayMode=fl_mode;fl_delayVariation=fl_variation;fl_maskEpoch=maskEpoch;}
  fl_delayNext=fl_evolve?fl_nextDelay:NULL;fl_evolution=fl_smooth((float)(fl_time/1.5-maskEpoch));
  fl_epoch=epoch;fl_built=true;fl_rasterContinuous(fl_previous,fl_graph,fl_delay,fl_masks,fl_time,fl_mode,fl_growth,fl_shrink,fl_width);
 }else {if(fl_previous){free(fl_previous);fl_previous=NULL;}if(fl_delay){free(fl_delay);fl_delay=NULL;free(fl_nextDelay);fl_nextDelay=NULL;fl_delayNext=NULL;fl_maskEpoch=INT64_MIN;}if(fl_dirty||!fl_built){fl_build(fl_graph,fl_seed,fl_spacing,fl_density,fl_branchChance);fl_built=true;}fl_raster(fl_graph,fl_masks,(float)(fl_time-floor(fl_time)),fl_mode,fl_growth,fl_shrink,fl_variation,fl_width);}
 fl_dirty=false;
 u64 uploadStart=osGetTime();fl_rasterCost=(float)(uploadStart-now);fl_uploadCount=0;for(int i=0;i<FL_LEVELS;i++){uint8_t *p=fl_masks+i*FL_BYTES;if(!fl_optimized||!fl_uploaded||memcmp(fl_tex[i].data,p,FL_BYTES)){fl_nonempty[i]=false;for(size_t j=0;j<FL_BYTES;j++)if(p[j]){fl_nonempty[i]=true;break;}C3D_TexUpload(&fl_tex[i],p);fl_uploadCount++;}}fl_uploaded=true;fl_uploadCost=(float)(osGetTime()-uploadStart);
 fl_lastRender=now;fl_cost=(float)(osGetTime()-now);++fl_updates;if(!fl_fpsStart)fl_fpsStart=now;if(now-fl_fpsStart>=1000){fl_fps=fl_updates*1000.f/(now-fl_fpsStart);fl_updates=0;fl_fpsStart=now;}}
static unsigned fl_rgb(int band){unsigned a=sw_paletteRGB(sw_palette,band,sw_currentRoll),b=sw_paletteRGB(sw_next,band,sw_nextRoll);float t=sw_mixPalette;unsigned r=(unsigned)lroundf(fl_mix(a>>16,b>>16,t)),g=(unsigned)lroundf(fl_mix((a>>8)&255,(b>>8)&255,t)),bl=(unsigned)lroundf(fl_mix(a&255,b&255,t));return (r<<16)|(g<<8)|bl;}
static u32 fl_tint(unsigned rgb){return C2D_Color32(rgb>>16,(rgb>>8)&255,rgb&255,255);}
static unsigned fl_background(void){return fl_colorStyle==2?0xffffffu:fl_colorStyle==1?0x171717u:fl_rgb(3);}
static unsigned fl_blendRGB(unsigned a,unsigned b,float t){unsigned r=(unsigned)lroundf(fl_mix(a>>16,b>>16,t)),g=(unsigned)lroundf(fl_mix((a>>8)&255,(b>>8)&255,t)),bl=(unsigned)lroundf(fl_mix(a&255,b&255,t));return (r<<16)|(g<<8)|bl;}
static unsigned fl_foreground(int level){if(fl_colorStyle==2)return 0;if(fl_colorStyle==1)return fl_rgb(0);if(!fl_gradient)return fl_rgb(level<3?0:level<4?1:2);return level<=3?fl_blendRGB(fl_rgb(0),fl_rgb(1),level/3.f):fl_blendRGB(fl_rgb(1),fl_rgb(2),(level-3)/3.f);}
static unsigned fl_colors[7],fl_bgColor;static u32 fl_linkColorA[FL_MAX],fl_linkColorB[FL_MAX];
static void fl_draw(bool right){if(!right){fl_bgColor=fl_background();for(int i=0;i<7;i++)fl_colors[i]=fl_foreground(i);}C2D_DrawRectSolid(0,0,.01f,400,240,fl_tint(fl_bgColor));if(fl_ready){float shrink=1-fl_smooth(fl_clamp(sw_socialPhase/.45f,0,1));if(shrink<.01f){sw_drawBlackFade();return;}shrink*=fl_zoom;float half=.5f*(right?-1.f:1.f)*osGet3DSliderState()*slsocial_flatten*fl_depth;float dx=fl_drift?fl_driftX:0,dy=fl_drift?fl_driftY:0;int copies=fl_drift?2:1;
 for(int i=0;i<FL_LEVELS;i++){if(fl_compact&&!fl_nonempty[i])continue;C2D_Image im={&fl_tex[i],&fl_sub};C2D_ImageTint tint;C2D_PlainImageTint(&tint,fl_tint(fl_colors[i]),1.f);float x=-FL_PAD+dx+half*(i-3)/3.f,y=-FL_PAD_Y+dy;if(fl_drift){if(x>0)x-=FL_W;if(y>0)y-=FL_H;}for(int iy=0;iy<copies;iy++)for(int ix=0;ix<copies;ix++){float px=x+ix*FL_W,py=y+iy*FL_H;if(px<400&&px+FL_W>0&&py<240&&py+FL_H>0)C2D_DrawImageAt(im,200+(px-200)*shrink,120+(py-120)*shrink,.02f+i*.006f,&tint,shrink,shrink);}}
 if(fl_connected||fl_middleSpread){float x=-FL_PAD+dx,y=-FL_PAD_Y+dy;if(fl_drift){if(x>0)x-=FL_W;if(y>0)y-=FL_H;}for(int i=0;i<fl_linkCount;i++){const FlLink*l=&fl_links[i];int a=(int)floorf(l->z),b=(int)floorf(l->ez);if(!right||!fl_optimized){unsigned c=fl_blendRGB(fl_colors[a],fl_colors[a<6?a+1:a],l->z-a),d=fl_blendRGB(fl_colors[b],fl_colors[b<6?b+1:b],l->ez-b);if(l->colorDepth>=0)c=d=fl_colors[l->colorDepth];else if(!fl_gradient)c=d=fl_colors[(int)lroundf(l->ez)];fl_linkColorA[i]=fl_tint(c);fl_linkColorB[i]=fl_tint(d);}for(int iy=0;iy<copies;iy++)for(int ix=0;ix<copies;ix++){float px=x+ix*FL_W,py=y+iy*FL_H;if(px+l->x>420||px+l->x<-20||py+l->y>260||py+l->y<-20)continue;if(l->x==l->ex&&l->y==l->ey&&l->z==l->ez)C2D_DrawRectSolid(200+(l->x+px+half*(l->z-3)/3.f-fl_width*.5f-200)*shrink,120+(l->y+py-fl_width*.5f-120)*shrink,.07f,fl_width*shrink,fl_width*shrink,fl_linkColorA[i]);else C2D_DrawLine(200+(l->x+px+half*(l->z-3)/3.f-200)*shrink,120+(l->y+py-120)*shrink,fl_linkColorA[i],200+(l->ex+px+half*(l->ez-3)/3.f-200)*shrink,120+(l->ey+py-120)*shrink,fl_linkColorB[i],fl_width*shrink,.07f);}}}}
 sw_drawBlackFade();}
