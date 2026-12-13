#include "slsettings_io.h"
/* Experimental procedural splash wallpaper, separate from the biome renderer.
 * Color field is evaluated once. Layered modes composite three shared masks
 * at different horizontal stereo offsets over a solid main color. */
#include "slswirl_math.h"
#include "slwall67_settings.h"
#include "slflake_math.h"
#if !defined(SLSWIRL_MATH_API) || SLSWIRL_MATH_API < 4
#error "Outdated slswirl_math.h: install both swirl headers from the current StereoLab update."
#endif
#define SW_W 200
#define SW_H 120
#define SW_PAD 8
#define SW_FW (SW_W+2*SW_PAD)
#define SW_CW (SW_FW/2+1)
#define SW_CH (SW_H/2+1)
#define SW_WORK_MS 4
#define SW_MODE_COUNT 12
#define SW_ADAPTIVE_HALF 11
#define SW_TURBO_FULL 9
#define SW_ADAPTIVE 10
#define SW_REFINE_ROW_LIMIT 12
#define SW_TURBO 7
#define SW_SMOOTH 8
#define SW_TURBO_WORK_MS 17
/* Modes 0-6 retain the previous reference renderers. */
#define SW_TW 256
#define SW_TH 128
static bool sw_enabled=false,sw_variation=false,sw_ready=false,sw_dirty=true;
static bool sw_static=false,sw_flake=false,sw_bubbles=false,sw_datamosh=false,sw_lattice=false,sw_observatory=false,sw_fireworks=false; /* mutually exclusive wallpaper modes */
/* Appended config fields preserve older wallpaper settings. */
static int fl_mode=0,fl_spacing=6,fl_density=90,fl_branchChance=15;
static float fl_speed=1.f,fl_cycle=12.f,fl_growth=.26f,fl_shrink=.24f,fl_depth=12.f;
static bool fl_variation=true,fl_continuous=true;
static uint32_t fl_seed=1;
static int fl_width=3,fl_colorStyle=0; /* palette, monotone, black */
static int sw_staticScroll=1; /* -1 up, 0 still, +1 down */
static int bl_count=18;static float bl_size=28,bl_variation=.45f,bl_lifetime=30,bl_spawn=2,bl_death=1,bl_speed=1,bl_depth=12;static int bl_overlap=1;static bool bl_motion=false;static float bl_jump=1.f,bl_sizeDepth=1.f;
/* New wallpaper config is appended to existing settings. */
static int dm_mode=0,dm_bands=7;static float dm_smear=.65f,dm_noise=.35f,dm_channel=.55f,dm_seconds=20;static bool dm_clip=true,dm_randomFirst=false;
static float dm_speed=.25f;static int dm_motion=1,dm_blockSize=4,dm_corrupt=35;static bool dm_advect=true;static int dm_blockStretch=2;
static int sw_signalStrength=50;static bool ob_pixel=true,ob_dither=false;static int ob_pixelSize=64;
static int lf_mode=2,lf_style=2,lf_density=21,lf_palette=-1;static float lf_speed=.55f,lf_wave=.8f,lf_drift=.75f,lf_fresnel=1.3f,lf_wire=1.f,lf_depth=10.f;
static bool bl_photo=true,bl_vignette=false;
static bool sw_staticSignal=true;
static int ob_effectivePalette=0;
static int ob_world=0,ob_palette=-1;static unsigned ob_seed=1234;static float ob_speed=.5f,ob_depth=14,ob_interval=60;static bool ob_auto=true,ob_life=true,ob_rings=true;
static const char*const ob_names[]={"AUTO","ATMOSPHERIC","FRAGMENTED","CRYSTAL","GAS GIANT","ANOMALY","CRATERED","VOLCANIC","FROZEN","MARBLED","STORM","ARCHIPELAGO"};
static const char*const dm_names[]={"DATAMOSH DRIFT","JPEG BLOCKS","CHANNEL TEAR","DEPTH SMEAR","SCAN MELT"};
static const char*const lf_names[]={"WIRE TUNNEL","DUAL THROAT","LOW-POLY BASIN","WAVE LATTICE","RIBBON VORTEX","ROLLING DUNES","SILK","INTERFERENCE","ORIGAMI","TOPOGRAPHY","HONEYCOMB","STRATA","CELLULAR"};
static bool lf_morph=false,lf_clip=false,lf_ortho=false;static int lf_topology=0;static float lf_morphSeconds=30.f;
static int fl_fieldCap=0;
static int sw_staticLayers=3;static float sw_staticDepth=10.f;
static int sw_capNew=60,sw_capOld=20,sw_capField=0;static u64 sw_lastPublish=0;
/* v3581: independent wallpaper settings and nonpersistent adaptive tier. */
static float sw_zoom=1.f;
static int sw_vector=0;
static int bl_shapeMode=0,bl_heartChance=50,bl_spawnBounce=0,bl_bounceStrength=40;
static int dm_smearLimit=0,dm_smearBlocks=12,dm_smearInterval=3;
static int dm_smearOn=1,dm_smearQuality=0,dm_smearPermanent=0;
static int wp_photoSeconds[2]={20,20},wp_photoFade[2]={4,4},dm_classicFade=4;
static int wpu_qualityTier=0;
static int sw_menu=0,sw_row=0,sw_palette=6,sw_next=0;
static float sw_weights[4]={42,18,28,12},sw_scale=.6f,sw_detail=1.5f,sw_speed=.1f,sw_depth=12;
static float sw_time=0,sw_age=0,sw_driftAge=0,sw_mixPalette=0,sw_accum=0,sw_boost=1;
static u64 sw_last=0;
static C3D_Tex sw_tex[3];
static float sw_grid[SW_CH][SW_CW];
static u8 *sw_pixels=NULL;
static bool sw_published=false,sw_job=false,sw_publishedStereo=false;
static int sw_fieldRow=0,sw_tileRow=0,sw_refineRow=0;
/* Conservative screen-space crop: the frame aperture is x20..380/y20..207.
 * Retain a margin for both eye offsets, scanlines and rounded corners.
 * Keep the whole scalar lattice so social transitions can restore full coverage. */
static bool sw_cropJob=false,sw_cropPublished=false;
static int sw_protect=0,sw_quality=2,sw_jobQuality=2;static bool sw_bridge=false;
static unsigned sw_refined=0,sw_lastRefined=0;
static int sw_jobPalette,sw_jobNext,sw_drawPalette,sw_drawNext;
static float sw_drawMix;
static float sw_jobTime,sw_jobScale,sw_jobDetail,sw_jobDepth,sw_jobMix;
static float sw_cuts[3],sw_sum;
static int sw_bands[4],sw_bandCount;
static u32 sw_rgba[4];
static unsigned sw_morton[8][8];
static float sw_lastDepth=-1,sw_lastMix=-1;
static int sw_mode=SW_ADAPTIVE,sw_allocMode=-1,sw_texCount=0,sw_tw=0,sw_th=0,sw_factor=1;
static size_t sw_bytes=0;
static Tex3DS_SubTexture sw_sub;
static u32 sw_drawBase;
static float sw_liveDepth=0;
/* Social entrance: preserve the last fully published field, never an in-flight
 * lattice. Shrink its color bands geometrically, revealing the opaque base. */
static float sw_socialPhase=0.f,sw_shrink=0.f,sw_lastCollapse=-1.f;
static bool sw_snapshotReady=false,sw_collapsing=false;
static float sw_snapshotGrid[SW_CH][SW_CW],sw_snapshotCuts[3],sw_snapshotSum;
static int sw_snapshotBands[4],sw_snapshotCount;
static u32 sw_snapshotRGBA[4];
static bool sw_cropWanted(void){return slpng_showFrame&&slpng_offscreenClip&&slsocial_frameZoom<=1.001f&&slsocial_frameAlpha>=.999f&&sw_mode>=SW_TURBO&&sw_mode!=SW_SMOOTH&&!sw_bridge;}
static int sw_cropX0(void){return sw_cropJob?14*sw_factor:0;}
static int sw_cropX1(void){return sw_cropJob?202*sw_factor:SW_FW*sw_factor;}
static int sw_cropY0(void){return sw_cropJob?8*sw_factor:0;}
static int sw_cropY1(void){return sw_cropJob?108*sw_factor:SW_H*sw_factor;}

static float sw_shrinkLo[4],sw_shrinkHi[4];
static void sw_captureField(void){
 memcpy(sw_snapshotGrid,sw_grid,sizeof sw_grid);
 memcpy(sw_snapshotCuts,sw_cuts,sizeof sw_cuts);
 memcpy(sw_snapshotBands,sw_bands,sizeof sw_bands);
 memcpy(sw_snapshotRGBA,sw_rgba,sizeof sw_rgba);
 sw_snapshotSum=sw_sum;sw_snapshotCount=sw_bandCount;sw_snapshotReady=true;
}
static void sw_setShrink(float amount){
 sw_shrink=sw_clamp(amount,0,1);
 for(int i=0;i<sw_bandCount;i++){
  float lo=i?sw_cuts[i-1]:0.f,hi=i+1<sw_bandCount?sw_cuts[i]:sw_sum;
  /* Include clamped tails of the original outermost bands. */
  if(!i)lo=-.23f/.54f*sw_sum;
  if(i+1==sw_bandCount)hi=.77f/.54f*sw_sum;
  float inset=(hi-lo)*.5f*sw_shrink;
  sw_shrinkLo[i]=lo+inset;sw_shrinkHi[i]=hi-inset;
 }
}
static bool sw_showFps=true;
static u32 sw_drawColors[3];
static u64 sw_fpsStart=0,sw_fieldMs=0,sw_maskMs=0;
static unsigned sw_frames=0,sw_updates=0;
static float sw_appFps=0,sw_patternFps=0,sw_lastFieldMs=0,sw_lastMaskMs=0,sw_uploadMs=0;
static bool sw_alpha(void){return sw_mode>=3;}
static int sw_gridStep(void){return sw_mode>=SW_TURBO_FULL&&sw_jobQuality==2?1:sw_mode>=6?2:1;}
static SwNoiseCell sw_noiseCells[9];
static float sw_jobX[SW_CW],sw_jobY[SW_CH];
static float sw_rawCuts[3];
static unsigned sw_fastMasks[4];
static float sw_interval(void){return sw_mode<3?.085f:sw_mode==5?.15f:0.f;}
static void sw_countFrame(u64 now){
 if(!sw_fpsStart||now-sw_fpsStart>2000){sw_fpsStart=now;sw_frames=sw_updates=0;}
 ++sw_frames;
 if(now-sw_fpsStart>=1000){float k=1000.f/(now-sw_fpsStart);sw_appFps=sw_frames*k;sw_patternFps=sw_updates*k;sw_fpsStart=now;sw_frames=sw_updates=0;}
}

#define SW_DARK_RGB 0x423b31u
static const unsigned sw_colors[7][4]={
 {0x8054be,0xae86c9,0xdccb9b,SW_DARK_RGB},
 {0xd862a1,0xa477b9,0xdccb9b,SW_DARK_RGB},
 {0xd94849,0xe88a72,0xdccb9b,SW_DARK_RGB},
 {0xe88931,0xd6b047,0xdccb9b,SW_DARK_RGB},
 {0xe3c238,0xa6a854,0xdccb9b,SW_DARK_RGB},
 {0x43a65b,0x77b5a2,0xdccb9b,SW_DARK_RGB},
 {0x02a6ce,0x54b48a,0xdccb9b,SW_DARK_RGB}
};
/* Foreground-only contrast choices, indexed by the existing logo palette.
 * Roll once per palette, not once per frame or per eye. The preselected
 * next roll is promoted at the cycle boundary to preserve the color fade. */
/* Authored, palette-specific alternatives. Never select arbitrary RGB values.
 * The green logo palette has a teal accent; its contrast is violet. */
static const unsigned sw_contrast[7]={
 0xe3c238, /* purple: golden yellow */
 0x54b48a, /* pink: sea green */
 0x609b68, /* red: leaf green */
 0x527eb5, /* orange: slate blue */
 0x8054be, /* yellow: violet */
 0x8054be, /* green/teal: violet */
 0x85878a  /* blue: cool gray */
};
static int sw_contrastChance=20;
static unsigned sw_currentRoll=99,sw_nextRoll=99;
static uint32_t sw_colorRng=1;
static unsigned sw_rollColor(void){
 sw_colorRng^=sw_colorRng<<13;sw_colorRng^=sw_colorRng>>17;sw_colorRng^=sw_colorRng<<5;
 return sw_colorRng%100u;
}
static unsigned sw_paletteRGB(int palette,int band,unsigned roll){
 return band==3&&roll<(unsigned)sw_contrastChance?sw_contrast[palette]:sw_colors[palette][band];
}
static void sw_rollPalettePair(void){sw_currentRoll=sw_rollColor();sw_nextRoll=sw_rollColor();}

static const char *const sw_names[]={"Purple","Pink","Red","Orange","Yellow","Green","Blue"};
static void sw_load(void){u64 seed=osGetTime();sw_driftAge=(float)(seed%600000u)*.001f;sw_colorRng=(uint32_t)(seed^(seed>>32))|1u;sw_rollPalettePair();FILE*f=fopen(SL_SETTINGS_ROOT "/swirl.cfg","r");if(!f)f=fopen(SL_SETTINGS_ROOT "/swirl.cfg.bak","r");if(!f)return;int on=0,drift=0,p=6;float w[4],s,d,v,z;if(fscanf(f,"%d %d %d %f %f %f %f %f %f %f %f",&on,&drift,&p,&w[0],&w[1],&w[2],&w[3],&s,&d,&v,&z)==11){sw_enabled=on==1;sw_static=on==2;sw_flake=on==3;sw_bubbles=on==4;sw_datamosh=on==5;sw_lattice=on==6;sw_observatory=false;sw_fireworks=on==8;sw_variation=drift!=0;sw_palette=p>=0&&p<7?p:6;sw_next=(sw_palette+1)%7;for(int i=0;i<4;i++)sw_weights[i]=sw_clamp(w[i],0,100);sw_scale=sw_clamp(s,.5f,2);sw_detail=sw_clamp(d,0,2);sw_speed=sw_clamp(v,.1f,3);sw_depth=sw_clamp(z,0,24);int mode,show=1;if(fscanf(f,"%d",&mode)==1&&mode>=0&&mode<SW_MODE_COUNT){sw_mode=mode;if(fscanf(f,"%d",&show)!=1){if(mode==1)sw_mode=3;if(mode==2)sw_mode=4;}sw_showFps=show!=0;int chance;if(fscanf(f,"%d",&chance)==1)sw_contrastChance=(int)sw_clamp(chance,0,100);int protect,bridge;if(fscanf(f,"%d %d",&protect,&bridge)==2){sw_protect=(int)sw_clamp(protect,0,3);sw_bridge=bridge!=0;int quality;if(fscanf(f,"%d",&quality)==1)sw_quality=(int)sw_clamp(quality,0,2);}}}
 int fm,sp,den,ch,var,ns,os,sl;unsigned fs;float speed,cycle,grow,shrink,depth,sd;
 if(fscanf(f,"%d %d %d %d %f %f %f %f %f %d %u",&fm,&sp,&den,&ch,&speed,&cycle,&grow,&shrink,&depth,&var,&fs)==11){
  fl_mode=(int)sw_clamp(fm,0,6);fl_spacing=(int)sw_clamp(sp,6,14);fl_density=(int)sw_clamp(den,20,100);fl_branchChance=(int)sw_clamp(ch,0,30);fl_speed=sw_clamp(speed,.1f,3);fl_cycle=sw_clamp(cycle,4,40);fl_growth=sw_clamp(grow,.1f,.4f);fl_shrink=sw_clamp(shrink,.1f,.4f);fl_depth=sw_clamp(depth,0,24);fl_variation=var!=0;fl_seed=fs?fs:1;
  if(fscanf(f,"%d %f %d %d",&sl,&sd,&ns,&os)==4){sw_staticLayers=(int)sw_clamp(sl,3,9);if(!(sw_staticLayers&1))sw_staticLayers--;sw_staticDepth=sw_clamp(sd,0,24);sw_capNew=(int)sw_clamp(ns,0,60);sw_capOld=(int)sw_clamp(os,0,60);int continuous;if(fscanf(f,"%d",&continuous)==1){fl_continuous=continuous!=0;int width,style;if(fscanf(f,"%d %d",&width,&style)==2){fl_width=width<=1?1:width>=5?5:3;fl_colorStyle=(int)sw_clamp(style,0,2);}}}
 }int grad,conn,flakeDrift,transfer,px,fresh,scroll,bc,over,motion;float bs,bv,life,spawn,death,bspd,bd;
 if(fscanf(f,"%d %d %d %d %d %d %d",&grad,&conn,&flakeDrift,&transfer,&px,&fresh,&scroll)==7){fl_gradient=grad!=0;fl_connected=conn!=0;fl_drift=flakeDrift!=0;fl_transfer=transfer!=0;fl_pixelSize=(int)sw_clamp(px,1,6);fl_fresh=(int)sw_clamp(fresh,0,100);sw_staticScroll=(int)sw_clamp(scroll,-1,1);}
 if(fscanf(f,"%d %f %f %f %f %f %f %f %d %d",&bc,&bs,&bv,&life,&spawn,&death,&bspd,&bd,&over,&motion)==10){bl_count=(int)sw_clamp(bc,4,48);bl_size=sw_clamp(bs,10,45);bl_variation=sw_clamp(bv,0,.7f);bl_lifetime=sw_clamp(life,5,90);bl_spawn=sw_clamp(spawn,.5f,8);bl_death=sw_clamp(death,.25f,3);bl_speed=sw_clamp(bspd,.25f,3);bl_depth=sw_clamp(bd,0,24);bl_overlap=(int)sw_clamp(over,0,2);bl_motion=motion!=0;}int fc;float jump,sz;if(fscanf(f,"%d %f %f",&fc,&jump,&sz)==3){sw_capField=(int)sw_clamp(fc,0,60);bl_jump=sw_clamp(jump,.25f,2.f);bl_sizeDepth=sw_clamp(sz,0,1);}
 int dm,bands,clip,random,mode2,style2,density2,palette2;float smear,noise,channel,seconds,spd,wave,dr,fr,wire,dep;
 if(fscanf(f,"%d %d %f %f %f %f %d %d",&dm,&bands,&smear,&noise,&channel,&seconds,&clip,&random)==8){dm_mode=(int)sw_clamp(dm,0,4);dm_bands=(int)sw_clamp(bands,5,10);dm_smear=sw_clamp(smear,0,5);dm_noise=sw_clamp(noise,0,1);dm_channel=sw_clamp(channel,0,2);dm_seconds=sw_clamp(seconds,10,90);dm_clip=clip!=0;dm_randomFirst=random!=0;}
 if(fscanf(f,"%d %d %d %d %f %f %f %f %f %f",&mode2,&style2,&density2,&palette2,&spd,&wave,&dr,&fr,&wire,&dep)==10){lf_mode=(int)sw_clamp(mode2,0,12);lf_style=(int)sw_clamp(style2,0,2);lf_density=(int)sw_clamp(density2,9,29);lf_palette=(int)sw_clamp(palette2,-1,10);lf_speed=sw_clamp(spd,.1f,2);lf_wave=sw_clamp(wave,0,1.5f);lf_drift=sw_clamp(dr,0,1.5f);lf_fresnel=sw_clamp(fr,0,3);lf_wire=sw_clamp(wire,.5f,3);lf_depth=sw_clamp(dep,0,24);}
 int ev,rev,mid,bp,bv2,ow,op,oa,ol,orr;unsigned seed2;float osp,od,oi;
 if(fscanf(f,"%d %d %d %d %d %d %d %u %f %f %f %d %d %d",&ev,&rev,&mid,&bp,&bv2,&ow,&op,&seed2,&osp,&od,&oi,&oa,&ol,&orr)==14){fl_evolve=ev!=0;fl_reverseDeath=rev!=0;fl_middleSpread=(int)sw_clamp(mid,0,100);bl_photo=bp!=0;bl_vignette=bv2!=0;ob_world=(int)sw_clamp(ow,0,11);ob_palette=(int)sw_clamp(op,-1,10);ob_seed=seed2?seed2:1;ob_speed=sw_clamp(osp,.1f,3);ob_depth=sw_clamp(od,0,24);ob_interval=sw_clamp(oi,15,180);ob_auto=oa!=0;ob_life=ol!=0;ob_rings=orr!=0;}else if(lf_mode==0&&lf_style==0){lf_mode=2;lf_style=2;}int signal;if(fscanf(f,"%d",&signal)==1)sw_staticSignal=signal!=0;int morph,clipL,ortho,topology;float secondsL;if(fscanf(f,"%d %d %d %d %f",&morph,&clipL,&ortho,&topology,&secondsL)==5){lf_morph=morph!=0;lf_clip=clipL!=0;lf_ortho=ortho!=0;lf_topology=(int)sw_clamp(topology,0,2);lf_morphSeconds=sw_clamp(secondsL,10,120);}int opt,cap;if(fscanf(f,"%d %d",&opt,&cap)==2){fl_optimized=opt!=0;fl_fieldCap=(int)sw_clamp(cap,0,60);}float ds;int motion2,block2,corrupt2,signal2,pixel2,dither2,res2;if(fscanf(f,"%f %d %d %d %d %d %d %d",&ds,&motion2,&block2,&corrupt2,&signal2,&pixel2,&dither2,&res2)==8){dm_speed=sw_clamp(ds,0,2);dm_motion=(int)sw_clamp(motion2,0,2);dm_blockSize=block2==0||block2==2||block2==4||block2==8||block2==16?block2:4;dm_corrupt=(int)sw_clamp(corrupt2,0,100);sw_signalStrength=(int)sw_clamp(signal2,0,100);ob_pixel=pixel2!=0;ob_dither=dither2!=0;ob_pixelSize=res2==48||res2==64||res2==80?res2:64;}int adv,stretch;if(fscanf(f,"%d %d",&adv,&stretch)==2){dm_advect=adv!=0;dm_blockStretch=(int)sw_clamp(stretch,1,4);}
 int tc,tt,ts,ar,late,tr,onion67,bg,sc,br,bp3,bb,sky,ss,travel,owave,visible,shade,fg;float ret,sf,sdur;
 if(fscanf(f,"%d %d %d %d %d %d %d %d %f",&tc,&tt,&ts,&ar,&late,&tr,&onion67,&bg,&ret)==9){dm_thresholdColors=(int)sw_clamp(tc,3,5);dm_thresholdTarget=tt!=0;dm_transitionStyle=ts!=0;dm_arrival=(int)sw_clamp(ar,0,2);dm_lateChance=(int)sw_clamp(late,0,100);dm_trailMode=(int)sw_clamp(tr,0,2);dm_onion=(int)sw_clamp(onion67,0,100);dm_backgroundFade=(int)sw_clamp(bg,0,100);dm_returnSeconds=sw_clamp(ret,2,15);}
 if(fscanf(f,"%d %f %f %d %d %d",&sc,&sf,&sdur,&br,&bp3,&bb)==6){sw_signalChance=(int)sw_clamp(sc,0,100);sw_signalFade=sw_clamp(sf,0,15);sw_signalDuration=sw_clamp(sdur,5,90);bl_blur=(int)sw_clamp(br,0,12);bl_blurPasses=(int)sw_clamp(bp3,1,3);bl_brightness=(int)sw_clamp(bb,25,100);}
 if(fscanf(f,"%d %d %d %d %d %d %d",&sky,&ss,&travel,&owave,&visible,&shade,&fg)==7){ob_sky=(int)sw_clamp(sky,0,5);ob_skyStrength=(int)sw_clamp(ss,0,100);ob_travel=(int)sw_clamp(travel,0,2);ob_wave=(int)sw_clamp(owave,0,100);ob_visible=(int)sw_clamp(visible,1,5);ob_shading=(int)sw_clamp(shade,0,3);ob_foreground=fg!=0;}int skyDepth;if(fscanf(f,"%d",&skyDepth)==1)ob_skyDepth=(int)sw_clamp(skyDepth,0,100);
 int cf,cc,cs,cp,co,cy,sd68,so,ad,compact,fps,heart;float spread,hold,local;
 if(fscanf(f,"%d %d %d %d %d %d %f %f %f %d %d %d %d %d %d",&cf,&cc,&cs,&cp,&co,&cy,&spread,&hold,&local,&sd68,&so,&ad,&compact,&fps,&heart)==15){dm_fpsCap=(int)sw_clamp(cf,0,30);dm_localChance=(int)sw_clamp(cc,0,100);dm_localSize=(int)sw_clamp(cs,0,2);dm_localPersist=(int)sw_clamp(cp,0,100);dm_continuous=co!=0;dm_carry=cy!=0;dm_resolveSpread=sw_clamp(spread,.1f,10);dm_frozenSeconds=sw_clamp(hold,.1f,15);dm_localSpeed=sw_clamp(local,0,2);sw_signalDensity=(int)sw_clamp(sd68,0,100);sw_signalOpacity=(int)sw_clamp(so,0,100);fl_adaptive=ad!=0;fl_compact=compact!=0;wp_fps=fps!=0;bl_hearts=heart!=0;}
 int fst,ff,fspark,fb,ft,fcmp,fglo,fblur,fphoto,fborder,flogo;float fd,fgrav,ftrail,fsize;
 if(fscanf(f,"%d %d %d %d %d %d %d %d %f %f %f %f %d %d %d",&fst,&ff,&fspark,&fb,&ft,&fcmp,&fglo,&fblur,&fd,&fgrav,&ftrail,&fsize,&fphoto,&fborder,&flogo)==15){fw_style=(int)sw_clamp(fst,0,5);fw_frequency=(int)sw_clamp(ff,1,9);fw_sparks=(int)sw_clamp(fspark,16,96);fw_brightness=(int)sw_clamp(fb,0,100);fw_tint=(int)sw_clamp(ft,0,100);fw_complement=(int)sw_clamp(fcmp,0,100);fw_glow=(int)sw_clamp(fglo,0,100);fw_photoBlur=(int)sw_clamp(fblur,0,12);fw_depth=sw_clamp(fd,0,24);fw_gravity=sw_clamp(fgrav,0,3);fw_trail=sw_clamp(ftrail,0,2);fw_size=sw_clamp(fsize,.5f,2);fw_photo=fphoto!=0;fw_border=fborder!=0;fw_logo=flogo!=0;}
 float sparkSize,sparkVariation,glowSize;int signalMin,latticeCap;
 if(fscanf(f,"%f %f %f %d %d",&sparkSize,&sparkVariation,&glowSize,&signalMin,&latticeCap)==5){fw_sparkSize=sw_clamp(sparkSize,.25f,4);fw_sparkVariation=sw_clamp(sparkVariation,0,1);fw_glowSize=sw_clamp(glowSize,.25f,3);sw_signalMinDensity=(int)sw_clamp(signalMin,0,100);lf_fieldCap=(int)sw_clamp(latticeCap,0,60);}
 fclose(f);}
static void sw_save(void){FILE*f=slsettings_begin(SL_SETTINGS_ROOT "/swirl.cfg");if(!f)return;fprintf(f,"%d %d %d %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %d %d %d %d %d %d\n",(sw_fireworks?8:sw_lattice?6:sw_datamosh?5:sw_bubbles?4:sw_flake?3:sw_static?2:sw_enabled?1:0),sw_variation,sw_palette,sw_weights[0],sw_weights[1],sw_weights[2],sw_weights[3],sw_scale,sw_detail,sw_speed,sw_depth,sw_mode,sw_showFps,sw_contrastChance,sw_protect,sw_bridge,sw_quality);fprintf(f,"%d %d %d %d %.3f %.3f %.3f %.3f %.3f %d %u\n%d %.3f %d %d %d %d %d\n",fl_mode,fl_spacing,fl_density,fl_branchChance,fl_speed,fl_cycle,fl_growth,fl_shrink,fl_depth,fl_variation,(unsigned)fl_seed,sw_staticLayers,sw_staticDepth,sw_capNew,sw_capOld,fl_continuous,fl_width,fl_colorStyle);fprintf(f,"%d %d %d %d %d %d %d\n%d %.3f %.3f %.3f %.3f %.3f %.3f %.3f %d %d\n",fl_gradient,fl_connected,fl_drift,fl_transfer,fl_pixelSize,fl_fresh,sw_staticScroll,bl_count,bl_size,bl_variation,bl_lifetime,bl_spawn,bl_death,bl_speed,bl_depth,bl_overlap,bl_motion);fprintf(f,"%d %.3f %.3f\n",sw_capField,bl_jump,bl_sizeDepth);fprintf(f,"%d %d %.3f %.3f %.3f %.3f %d %d\n%d %d %d %d %.3f %.3f %.3f %.3f %.3f %.3f\n",dm_mode,dm_bands,dm_smear,dm_noise,dm_channel,dm_seconds,dm_clip,dm_randomFirst,lf_mode,lf_style,lf_density,lf_palette,lf_speed,lf_wave,lf_drift,lf_fresnel,lf_wire,lf_depth);fprintf(f,"%d %d %d %d %d %d %d %u %.3f %.3f %.3f %d %d %d\n",fl_evolve,fl_reverseDeath,fl_middleSpread,bl_photo,bl_vignette,ob_world,ob_palette,ob_seed,ob_speed,ob_depth,ob_interval,ob_auto,ob_life,ob_rings);fprintf(f,"%d\n%d %d %d %d %.3f\n",sw_staticSignal,lf_morph,lf_clip,lf_ortho,lf_topology,lf_morphSeconds);fprintf(f,"%d %d\n",fl_optimized,fl_fieldCap);fprintf(f,"%.3f %d %d %d %d %d %d %d\n",dm_speed,dm_motion,dm_blockSize,dm_corrupt,sw_signalStrength,ob_pixel,ob_dither,ob_pixelSize);fprintf(f,"%d %d\n",dm_advect,dm_blockStretch);fprintf(f,"%d %d %d %d %d %d %d %d %.3f\n",dm_thresholdColors,dm_thresholdTarget,dm_transitionStyle,dm_arrival,dm_lateChance,dm_trailMode,dm_onion,dm_backgroundFade,dm_returnSeconds);fprintf(f,"%d %.3f %.3f %d %d %d\n",sw_signalChance,sw_signalFade,sw_signalDuration,bl_blur,bl_blurPasses,bl_brightness);fprintf(f,"%d %d %d %d %d %d %d\n",ob_sky,ob_skyStrength,ob_travel,ob_wave,ob_visible,ob_shading,ob_foreground);fprintf(f,"%d\n",ob_skyDepth);fprintf(f,"%d %d %d %d %d %d %.3f %.3f %.3f %d %d %d %d %d %d\n",dm_fpsCap,dm_localChance,dm_localSize,dm_localPersist,dm_continuous,dm_carry,dm_resolveSpread,dm_frozenSeconds,dm_localSpeed,sw_signalDensity,sw_signalOpacity,fl_adaptive,fl_compact,wp_fps,bl_hearts);fprintf(f,"%d %d %d %d %d %d %d %d %.3f %.3f %.3f %.3f %d %d %d\n",fw_style,fw_frequency,fw_sparks,fw_brightness,fw_tint,fw_complement,fw_glow,fw_photoBlur,fw_depth,fw_gravity,fw_trail,fw_size,fw_photo,fw_border,fw_logo);fprintf(f,"%.3f %.3f %.3f %d %d\n",fw_sparkSize,fw_sparkVariation,fw_glowSize,sw_signalMinDensity,lf_fieldCap);slsettings_finish(f,SL_SETTINGS_ROOT "/swirl.cfg");}
static void sw_close(void){
 for(int i=0;i<sw_texCount;i++)C3D_TexDelete(&sw_tex[i]);
 if(sw_pixels)linearFree(sw_pixels);
 sw_pixels=NULL;sw_texCount=0;sw_lastPublish=0;sw_ready=false;sw_published=false;sw_job=false;sw_allocMode=-1;
}
static bool sw_init(void){
 if(sw_ready&&sw_allocMode==sw_mode)return true;
 sw_close();
 sw_factor=(sw_mode==2||sw_mode==4||(sw_mode>=SW_TURBO_FULL&&sw_mode!=SW_ADAPTIVE_HALF))?2:1;sw_tw=SW_TW*sw_factor;sw_th=SW_TH*sw_factor;
 sw_bytes=sw_alpha()?(size_t)sw_tw*sw_th/2:(size_t)sw_tw*sw_th*4;
 int count=sw_mode?3:2;
 sw_pixels=linearAlloc(count*sw_bytes);if(!sw_pixels)return false;
 for(int i=0;i<count;i++){
  if(!C3D_TexInit(&sw_tex[i],sw_tw,sw_th,sw_alpha()?GPU_A4:GPU_RGBA8)){sw_close();return false;}
  sw_texCount++;C3D_TexSetFilter(&sw_tex[i],sw_mode==SW_SMOOTH?GPU_LINEAR:GPU_NEAREST,sw_mode==SW_SMOOTH?GPU_LINEAR:GPU_NEAREST);
 }
 int w=(sw_mode?SW_FW:SW_W)*sw_factor,h=SW_H*sw_factor;
 sw_sub=(Tex3DS_SubTexture){w,h,0,1,(float)w/sw_tw,1.f-(float)h/sw_th};
 for(int y=0;y<8;y++)for(int x=0;x<8;x++){unsigned m=0;for(int b=0;b<3;b++)m|=((x>>b)&1)<<(b*2)|((y>>b)&1)<<(b*2+1);sw_morton[y][x]=m;}
 sw_sin_init();sw_published=false;sw_job=false;sw_dirty=true;sw_ready=true;sw_allocMode=sw_mode;return true;
}
static void sw_tick(float boost){u64 now=osGetTime();float dt=sw_last?sw_clamp((now-sw_last)*.001f,0,.15f):.016f;sw_last=now;sw_driftAge+=dt;sw_accum+=dt;sw_boost+=(boost-sw_boost)*sw_clamp(dt*6,0,1);float speed=sw_variation?sw_drift(sw_speed,sw_driftAge,6,.1f,3):sw_speed;sw_time+=dt*speed*sw_boost;if(slbm_auto){sw_age+=dt;if(sw_age>=slbm_cycleSeconds){sw_palette=sw_next;sw_next=(sw_palette+1)%7;sw_currentRoll=sw_nextRoll;sw_nextRoll=sw_rollColor();sw_age=0;sw_dirty=true;}}else sw_age=0;float duration=fminf(slbm_transitionSeconds,slbm_cycleSeconds*.45f);sw_mixPalette=slbm_auto&&slbm_transitions?sw_smooth((sw_age-(slbm_cycleSeconds-duration))/duration):0;}
/* Build a half-resolution scalar lattice; reconstruct full-size rows before
 * palette quantization. Stereo uses the same field and time snapshot. */
static float sw_sample(const float *row,float x){x=sw_clamp(x,0,SW_FW-1.001f);int a=(int)x;return sw_mix(row[a],row[a+1],x-a);}
static int sw_jobBand(float v){
 if(!sw_bandCount||sw_shrink>=1.f)return 0;
 float raw=(v-.23f)/.54f*sw_sum;
 float value=sw_clamp(raw,0,sw_sum);
 int i=0;while(i<sw_bandCount-1&&value>=sw_cuts[i])i++;
 int band=sw_bands[i];
 if(band&&sw_shrink>0.f&&(raw<sw_shrinkLo[i]||raw>=sw_shrinkHi[i]))return 0;
 return band;
}
static void sw_prepareFastCuts(void){
 for(int i=0;i<3;i++)sw_rawCuts[i]=i<sw_bandCount-1?.23f+.54f*(sw_cuts[i]/sw_sum):2.f;
 for(int i=0;i<4;i++){int band=i<sw_bandCount?sw_bands[i]:0;sw_fastMasks[i]=band==3?7u:band==2?2u:band==1?1u:0u;}
}
static void sw_startJob(float depth){
 sw_jobQuality=sw_quality==2&&wpu_qualityTier>=2?1:sw_quality;
 sw_setShrink(0);sw_job=true;sw_dirty=false;sw_accum=0;sw_fieldRow=sw_tileRow=sw_refineRow=0;sw_refined=0;sw_fieldMs=sw_maskMs=0;
 sw_cropJob=sw_cropWanted();sw_jobTime=sw_time;sw_jobDepth=depth;sw_jobMix=sw_mixPalette;sw_jobPalette=sw_palette;sw_jobNext=sw_next;
 sw_jobScale=sw_variation?sw_drift(sw_scale,sw_driftAge,4,.5f,2):sw_scale;
 sw_jobScale/=fmaxf(1,sw_zoom);
 sw_jobDetail=sw_variation?sw_drift(sw_detail,sw_driftAge,5,0,2):sw_detail;if(wpu_qualityTier>=3)sw_jobDetail*=wpu_qualityTier==4?.7f:.85f;
 sw_sum=0;sw_bandCount=0;
 for(int i=0;i<4;i++){
  float w=sw_variation?sw_drift(sw_weights[i],sw_driftAge,i,0,100):sw_weights[i];
  if(w>0){sw_sum+=w;sw_bands[sw_bandCount]=i;if(sw_bandCount<3)sw_cuts[sw_bandCount]=sw_sum;sw_bandCount++;}
  unsigned a=sw_paletteRGB(sw_palette,i,sw_currentRoll),b=sw_paletteRGB(sw_next,i,sw_nextRoll);
  unsigned rgb=0;for(int j=0;j<3;j++){int shift=16-8*j;rgb|=(unsigned)roundf(sw_mix((a>>shift)&255,(b>>shift)&255,sw_jobMix))<<shift;}
  sw_rgba[i]=(rgb<<8)|255u;
 }
 sw_prepareFastCuts();
 for(int x=0;x<SW_CW;x++)sw_jobX[x]=((x*2-SW_PAD+.5f)/SW_W-.5f)*3.4f*sw_jobScale;
 for(int y=0;y<SW_CH;y++)sw_jobY[y]=(.5f-(y*2+.5f)/SW_H)*2.04f*sw_jobScale;
 memset(sw_noiseCells,0,sizeof sw_noiseCells);
 memset(sw_pixels,0,sw_texCount*sw_bytes);
}
static void sw_makeFieldRow(int y){
 int step=sw_gridStep();
 if(step==2&&(y&1))return;
 float fy=sw_jobY[y];
 for(int x=0;x<SW_CW;x+=step){
  float fx=sw_jobX[x];
  sw_grid[y][x]=sw_fieldCached(fx,fy,sw_jobTime,sw_jobDetail,sw_noiseCells);
 }
 if(step==2){
  for(int x=1;x<SW_CW-1;x+=2)sw_grid[y][x]=.5f*(sw_grid[y][x-1]+sw_grid[y][x+1]);
  if(y>0)for(int x=0;x<SW_CW;x++)sw_grid[y-1][x]=.5f*(sw_grid[y-2][x]+sw_grid[y][x]);
 }
}
/* Refine selected half-step samples around fragile boundaries. All cells
 * share the same lattice; no tile seams, no new seed, no fractional alpha.
 * Limit extra samples per row and distribute them across the entire row. */
static void sw_refineFieldRow(int y){
 int candidates[SW_CW],n=0;
 int y0=y&~1,y1=y0+2<SW_CH?y0+2:y0;
 for(int x=0;x<SW_CW;x++){
  if(!(x&1)&&!(y&1))continue;
  int x0=x&~1,x1=x0+2<SW_CW?x0+2:x0;
  float a=sw_grid[y0][x0],b=sw_grid[y0][x1],c=sw_grid[y1][x0],d=sw_grid[y1][x1];
  float lo=fminf(fminf(a,b),fminf(c,d)),hi=fmaxf(fmaxf(a,b),fmaxf(c,d));
  float range=hi-lo;bool fragile=false;
  for(int k=0;k<sw_bandCount-1;k++){
   float cut=sw_rawCuts[k];
   if(lo>cut+.004f||hi<cut-.004f)continue;
   float width=1.f;
   if(k>0)width=fminf(width,cut-sw_rawCuts[k-1]);
   if(k+1<sw_bandCount-1)width=fminf(width,sw_rawCuts[k+1]-cut);
   if(range>.027f||range>width*.45f){fragile=true;break;}
  }
  if(fragile)candidates[n++]=x;
 }
 int limit=(sw_mode==SW_ADAPTIVE||sw_mode==SW_ADAPTIVE_HALF)?(sw_jobQuality==1?SW_REFINE_ROW_LIMIT*2:SW_REFINE_ROW_LIMIT):SW_REFINE_ROW_LIMIT;
 int count=n<limit?n:limit;
 for(int i=0;i<count;i++){
  int x=candidates[((2*i+1)*n)/(2*count)];
  float fx=sw_jobX[x];
  float fy=sw_jobY[y];
  sw_grid[y][x]=sw_fieldCached(fx,fy,sw_jobTime,sw_jobDetail,sw_noiseCells);sw_refined++;
 }
}
static void sw_makeTileRow(int ty){
 u32 *left=(u32*)sw_pixels,*right=(u32*)(sw_pixels+sw_bytes);
 bool mono=sw_jobDepth<.0001f;float d=sw_jobDepth*(SW_W/400.f)*.5f;
 for(int y=ty*8;y<(ty+1)*8&&y<SW_H;y++){
  float row[SW_FW];int cy=y/2;float f=(y&1)*.5f;
  for(int x=0;x<SW_FW;x+=2){float a=sw_mix(sw_grid[cy][x/2],sw_grid[cy+1][x/2],f),b=sw_mix(sw_grid[cy][x/2+1],sw_grid[cy+1][x/2+1],f);row[x]=a;row[x+1]=.5f*(a+b);}
  for(int x=0;x<SW_W;x++){
   float z=mono?0:d*sw_fast_sin(row[x+SW_PAD]*12);
   unsigned off=((ty*(SW_TW/8)+x/8)*64)+sw_morton[y&7][x&7];
   left[off]=sw_rgba[sw_jobBand(sw_sample(row,x+SW_PAD-z))];
   if(!mono)right[off]=sw_rgba[sw_jobBand(sw_sample(row,x+SW_PAD+z))];
  }
 }
}
/* Exactly the same palette band as the legacy renderer; only the masks differ.
 * Both middle masks cover black, but do not cover each other's exclusive band. */
static unsigned sw_layerMask(int band){return band==3?7u:band==2?2u:band==1?1u:0u;}
static void sw_makeLayerTileRow(int ty){
 u32 *layers[3]={(u32*)sw_pixels,(u32*)(sw_pixels+sw_bytes),(u32*)(sw_pixels+2*sw_bytes)};
 int w=SW_FW*sw_factor,h=SW_H*sw_factor;
 for(int y=ty*8;y<(ty+1)*8&&y<h;y++){
  float row[SW_FW];float gy=(float)y/(2*sw_factor);int cy=(int)gy;float f=gy-cy;
  for(int x=0;x<SW_FW;x+=2){float a=sw_mix(sw_grid[cy][x/2],sw_grid[cy+1][x/2],f),b=sw_mix(sw_grid[cy][x/2+1],sw_grid[cy+1][x/2+1],f);row[x]=a;row[x+1]=.5f*(a+b);}
  for(int x=0;x<w;x++){
   float v=sw_factor==1?row[x]:sw_sample(row,x*.5f);
   unsigned mask=sw_layerMask(sw_jobBand(v));
   unsigned off=((ty*(sw_tw/8)+x/8)*64)+sw_morton[y&7][x&7];
   for(int i=0;i<3;i++)layers[i][off]=(mask&(1u<<i))?sw_rgba[i+1]:0u;
  }
 }
}
/* A4: two horizontal texels per byte (even Morton index is low nibble).
 * Classify each pixel once. The main color is a solid GPU rectangle.
 * A black pixel appears in all three masks, as in the .46 renderer. */
static void sw_makeAlphaTileRow(int ty){
 u8 *a=sw_pixels,*b=a+sw_bytes,*c=b+sw_bytes;
 const int w=SW_FW*sw_factor,h=SW_H*sw_factor;
 for(int y=ty*8;y<(ty+1)*8&&y<h;y++){
  float row[SW_FW];float gy=(float)y/(2*sw_factor);int cy=(int)gy;float f=gy-cy;
  for(int x=0;x<SW_FW;x+=2){float v0=sw_mix(sw_grid[cy][x/2],sw_grid[cy+1][x/2],f),v1=sw_mix(sw_grid[cy][x/2+1],sw_grid[cy+1][x/2+1],f);row[x]=v0;row[x+1]=.5f*(v0+v1);}
  for(int x=0;x<w;x+=2){
   float v0=sw_factor==1?row[x]:sw_sample(row,x*.5f);
   float v1=sw_factor==1?row[x+1]:sw_sample(row,(x+1)*.5f);
   unsigned m0=sw_layerMask(sw_jobBand(v0)),m1=sw_layerMask(sw_jobBand(v1));
   unsigned off=((ty*(sw_tw/8)+x/8)*64+sw_morton[y&7][x&7])/2;
   a[off]=(m0&1?15:0)|(m1&1?240:0);
   b[off]=(m0&2?15:0)|(m1&2?240:0);
   c[off]=(m0&4?15:0)|(m1&4?240:0);
  }
 }
}
/* Fast mode: classify in the original scalar field, using precomputed cuts
 * instead of doing normalization, clamping and a loop for every texel. */
static inline unsigned sw_fastIndex(float v){
 return (unsigned)(v>=sw_rawCuts[0])+(unsigned)(v>=sw_rawCuts[1])+(unsigned)(v>=sw_rawCuts[2]);
}
static inline unsigned sw_fastMask(float v){
 return sw_fastMasks[sw_fastIndex(v)];
}
/* Estimate coverage by the range of the local interpolated field across a
 * texel. Interiors stay binary; only threshold crossings use fractional A4.
 * A narrow band entirely within the footprint can still receive coverage. */
static inline unsigned sw_coverage(float lo,float hi,float v){
 unsigned first=sw_fastIndex(lo),last=sw_fastIndex(hi);
 if(first==last||hi-lo<1e-7f){unsigned m=sw_fastMask(v);return (m&1?15u:0u)|(m&2?240u:0u)|(m&4?3840u:0u);}
 float coverage[3]={0,0,0};float inv=15.f/(hi-lo);
 for(unsigned i=first;i<=last;i++){
  float a=i==first?lo:sw_rawCuts[i-1],b=i==last?hi:sw_rawCuts[i];
  float part=(b-a)*inv;unsigned m=sw_fastMasks[i];
  if(m&1)coverage[0]+=part;
  if(m&2)coverage[1]+=part;
  if(m&4)coverage[2]+=part;
 }
 return (unsigned)(sw_clamp(coverage[0],0,15)+.5f)|((unsigned)(sw_clamp(coverage[1],0,15)+.5f)<<4)|((unsigned)(sw_clamp(coverage[2],0,15)+.5f)<<8);
}
/* Native 400x240 raster. Interpolate one row at a time, retain binary A4.
 * Optional narrow-band rescue only chooses a missed intermediate band when
 * the local footprint actually spans BOTH of its scalar boundaries. */
static float sw_fullValue(int x,int y){
 x=x<0?0:x>=SW_FW*2?SW_FW*2-1:x;y=y<0?0:y>=SW_H*2?SW_H*2-1:y;
 int cx=x/4,cy=y/4;float fx=(x&3)*.25f,fy=(y&3)*.25f;
 return sw_mix(sw_mix(sw_grid[cy][cx],sw_grid[cy][cx+1],fx),sw_mix(sw_grid[cy+1][cx],sw_grid[cy+1][cx+1],fx),fy);
}
static unsigned sw_rescueMask(float v,float radius,unsigned original){
 if(!sw_protect||sw_shrink>0)return original;
 float best=radius;int winner=-1;
 for(int k=1;k<sw_bandCount-1;k++){
  float lo=sw_rawCuts[k-1],hi=sw_rawCuts[k];
  if(sw_bands[k]==0||(v>=lo&&v<hi)||hi-lo>radius*2.f)continue;
  if(v-radius>lo||v+radius<hi)continue;
  float distance=fabsf(v-(lo+hi)*.5f);
  if(distance<best){best=distance;winner=k;}
 }
 return winner<0?original:sw_fastMasks[winner];
}
static void sw_fullMaskRow(int y,u8 *row){
 int cy=y/4;float fy=(y&3)*.25f;
 float vals[SW_CW];for(int x=0;x<SW_CW;x++)vals[x]=sw_mix(sw_grid[cy][x],sw_grid[cy+1][x],fy);
 for(int x=sw_cropJob?(sw_cropX0()&~3):0;x<sw_cropX1();x+=4){
  float v=vals[x/4],delta=(vals[x/4+1]-v)*.25f;
  for(int i=0;i<4;i++){
   float q=v+delta*i;unsigned m=sw_shrink>0?sw_layerMask(sw_jobBand(q)):sw_fastMask(q);
   if(sw_protect&&sw_shrink==0){
    float dy=fabsf(sw_fullValue(x+i,y+1)-sw_fullValue(x+i,y-1))*.5f;
    float radius=(fabsf(delta)+dy)*(.35f+.2f*sw_protect);
    m=sw_rescueMask(q,radius,m);
   }
   row[x+i]=(u8)m;
  }
 }
}
static void sw_makeFullTurboTileRow(int ty){
 u8 *a=sw_pixels,*b=a+sw_bytes,*c=b+sw_bytes;
 const int w=SW_FW*2,h=SW_H*2;u8 rows[3][SW_FW*2];
 bool bridge=sw_bridge&&sw_shrink==0;
 int start=ty*8,end=start+8<h?start+8:h;
 if(start<sw_cropY0())start=sw_cropY0();
 if(end>sw_cropY1())end=sw_cropY1();
 if(start>=end)return;
 sw_fullMaskRow(start,rows[1]);
 if(bridge){sw_fullMaskRow(start>0?start-1:start,rows[0]);sw_fullMaskRow(start+1<h?start+1:start,rows[2]);}
 for(int y=start;y<end;y++){
  u8 *cur=rows[1],*prev=rows[0],*next=rows[2];
  for(int x=sw_cropX0();x<sw_cropX1();x+=2){
   unsigned m[2]={cur[x],cur[x+1]};
   if(bridge)for(int i=0;i<2;i++){
    int px=x+i;unsigned v=m[i];
    /* Only bridge one-pixel gaps between two matching foreground texels.
     * Dark foreground may bridge over a middle band; other bands only bridge over base. */
    if(v!=7){
     unsigned pairs[4]={0,0,0,0};
     if(px>0&&px+1<w&&cur[px-1]==cur[px+1])pairs[0]=cur[px-1];
     if(prev[px]==next[px])pairs[1]=prev[px];
     if(px>0&&px+1<w&&prev[px-1]==next[px+1])pairs[2]=prev[px-1];
     if(px>0&&px+1<w&&prev[px+1]==next[px-1])pairs[3]=prev[px+1];
     for(int j=0;j<4;j++)if(pairs[j]&&(!v||pairs[j]==7)){m[i]=pairs[j];break;}
    }
   }
   unsigned off=(ty*(sw_tw/8)+x/8)*32+sw_morton[y&7][x&7]/2;
   a[off]=(m[0]&1?15:0)|(m[1]&1?240:0);b[off]=(m[0]&2?15:0)|(m[1]&2?240:0);c[off]=(m[0]&4?15:0)|(m[1]&4?240:0);
  }
  if(y+1<end){if(bridge){memcpy(rows[0],rows[1],w);memcpy(rows[1],rows[2],w);sw_fullMaskRow(y+2<h?y+2:h-1,rows[2]);}else sw_fullMaskRow(y+1,rows[1]);}
 }
}
static void sw_makeFastTileRow(int ty){
 u8 *a=sw_pixels,*b=a+sw_bytes,*c=b+sw_bytes;
 bool smooth=sw_mode==SW_SMOOTH;
 for(int y=ty*8;y<(ty+1)*8&&y<sw_cropY1();y++){
  if(y<sw_cropY0())continue;
  float row[SW_FW+1],dy[SW_FW+1];int cy=y/2;float f=(y&1)*.5f;
  for(int x=sw_cropX0();x<sw_cropX1();x+=2){
   float t0=sw_grid[cy][x/2],t1=sw_grid[cy][x/2+1];
   float d0=sw_grid[cy+1][x/2]-t0,d1=sw_grid[cy+1][x/2+1]-t1;
   float v0=t0+d0*f,v1=t1+d1*f;
   row[x]=v0;row[x+1]=.5f*(v0+v1);
   if(smooth){dy[x]=d0*.5f;dy[x+1]=.25f*(d0+d1);}
  }
  row[SW_FW]=sw_mix(sw_grid[cy][SW_CW-1],sw_grid[cy+1][SW_CW-1],f);
  for(int x=sw_cropX0();x<sw_cropX1();x+=2){
   unsigned off=(ty*(SW_TW/8)+x/8)*32+sw_morton[y&7][x&7]/2;
   if(!smooth){
    unsigned m0=sw_fastMask(row[x]),m1=sw_fastMask(row[x+1]);
    a[off]=(m0&1?15:0)|(m1&1?240:0);
    b[off]=(m0&2?15:0)|(m1&2?240:0);
    c[off]=(m0&4?15:0)|(m1&4?240:0);
   }else{
    unsigned packed[2];
    for(int i=0;i<2;i++){
     int px=x+i;float v=row[px];
     float dx=fmaxf(fabsf(row[px+1]-v),fabsf(v-row[px?px-1:0]));
     float radius=.5f*(dx+fabsf(dy[px]));
     packed[i]=sw_coverage(v-radius,v+radius,v);
    }
    a[off]=(packed[0]&15)|((packed[1]&15)<<4);
    b[off]=((packed[0]>>4)&15)|(packed[1]&240);
    c[off]=((packed[0]>>8)&15)|((packed[1]>>4)&240);
   }
  }
 }
}
static void sw_renderCollapse(float depth){
 /* The last published field survives GPU texture eviction while Social Feed
  * is open, allowing the same shapes to expand again on the way back. */
 if(!sw_snapshotReady){sw_lastCollapse=-1;return;}
 float amount=sw_smooth(sw_socialPhase);
 sw_drawBase=sw_snapshotRGBA[0];
 if(amount>=1.f){sw_job=false;sw_collapsing=true;sw_lastCollapse=1.f;return;}
 if(sw_collapsing&&sw_published&&fabsf(amount-sw_lastCollapse)<.025f)return;
 memcpy(sw_grid,sw_snapshotGrid,sizeof sw_grid);
 memcpy(sw_cuts,sw_snapshotCuts,sizeof sw_cuts);
 memcpy(sw_bands,sw_snapshotBands,sizeof sw_bands);
 memcpy(sw_rgba,sw_snapshotRGBA,sizeof sw_rgba);
 sw_sum=sw_snapshotSum;sw_bandCount=sw_snapshotCount;
 sw_setShrink(amount);sw_jobDepth=depth;sw_job=false;sw_cropJob=false;sw_cropPublished=false;
 memset(sw_pixels,0,sw_texCount*sw_bytes);
 /* No fractal/noise work here: reclassify the frozen field for this frame. */
 for(int row=0;row<(SW_H*sw_factor+7)/8;row++){
  if(sw_alpha())sw_makeAlphaTileRow(row);
  else if(sw_mode)sw_makeLayerTileRow(row);
  else sw_makeTileRow(row);
 }
 if(sw_mode){for(int i=0;i<3;i++){C3D_TexUpload(&sw_tex[i],sw_pixels+i*sw_bytes);sw_drawColors[i]=sw_rgba[i+1];}}
 else {C3D_TexUpload(&sw_tex[0],sw_pixels);sw_publishedStereo=depth>=.0001f;if(sw_publishedStereo)C3D_TexUpload(&sw_tex[1],sw_pixels+sw_bytes);}
 sw_published=true;sw_collapsing=true;sw_lastCollapse=amount;
}
static float sw_blackFade(void){return sw_smooth((sw_socialPhase-.72f)/.28f);}
static void sw_drawBlackFade(void){float a=sw_blackFade();if(a>0)C2D_DrawRectSolid(0,0,.06f,400,240,C2D_Color32(0,0,0,(int)roundf(255*a)));}
static u32 sw_baseColor(void){
 unsigned rgb=sw_snapshotReady?sw_snapshotRGBA[0]:(sw_colors[sw_palette][0]<<8)|255u;
 float f=1-sw_blackFade();return C2D_Color32((int)roundf((rgb>>24)*f),(int)roundf(((rgb>>16)&255)*f),(int)roundf(((rgb>>8)&255)*f),255);
}
static void sw_render(void){
 sw_countFrame(osGetTime());
 if(!sw_init()){if(sw_mode>=3)sw_mode=1;else if(sw_mode==2)sw_mode=1;else sw_mode=0;if(!sw_init()){sw_mode=0;if(!sw_init())return;}}
 float stereo=osGet3DSliderState()*slsocial_flatten*slpng_depthStrength;
 float depth=(sw_variation?sw_drift(sw_depth,sw_driftAge,7,0,24):sw_depth)*stereo;
 sw_liveDepth=slpng_logoDepth*osGet3DSliderState()*slsocial_flatten;
 if(sw_socialPhase>0.f){sw_renderCollapse(depth);return;}
 if(sw_collapsing){sw_collapsing=false;sw_job=false;sw_dirty=true;sw_lastCollapse=-1;}
 if(sw_job&&sw_cropJob!=sw_cropWanted()){sw_job=false;sw_dirty=true;}
 if(sw_published&&sw_cropPublished!=sw_cropWanted())sw_dirty=true;
 if(!sw_job){if(!sw_dirty&&sw_accum<sw_interval()&&(sw_mode||fabsf(depth-sw_lastDepth)<.2f)&&fabsf(sw_mixPalette-sw_lastMix)<.02f)return;sw_startJob(depth);}
 /* Limit CPU work per UI frame; keep displaying the last completed pair.
  * Never publish a half-built texture or eyes from different snapshots. */
 u64 start=osGetTime();
 /* Alpha modes may use more of a 25 ms (40 FPS) frame budget; the
  * mesh mode retains a smaller slice to favor display smoothness. */
 unsigned budget=sw_mode>=SW_TURBO?SW_TURBO_WORK_MS:sw_mode==5?4:sw_alpha()?9:SW_WORK_MS;if(wpu_qualityTier&&budget>8)budget=wpu_qualityTier>=3?5:8;
 while(sw_fieldRow<SW_CH){
  sw_makeFieldRow(sw_fieldRow);
  sw_fieldRow+=sw_mode>=SW_TURBO?sw_gridStep():1;
  if(osGetTime()-start>=budget){sw_fieldMs+=osGetTime()-start;return;}
 }
 if(sw_mode>=SW_TURBO_FULL&&sw_jobQuality!=2&&(sw_mode==SW_ADAPTIVE||sw_mode==SW_ADAPTIVE_HALF||sw_jobQuality==1))while(sw_refineRow<SW_CH){
  sw_refineFieldRow(sw_refineRow++);
  if(osGetTime()-start>=budget){sw_fieldMs+=osGetTime()-start;return;}
 }
 u64 rasterStart=osGetTime();sw_fieldMs+=rasterStart-start;
 while(sw_tileRow<(SW_H*sw_factor+7)/8){
  if(sw_mode>=SW_TURBO_FULL&&sw_mode!=SW_ADAPTIVE_HALF)sw_makeFullTurboTileRow(sw_tileRow++);
  else if(sw_mode>=SW_TURBO)sw_makeFastTileRow(sw_tileRow++);
  else if(sw_alpha())sw_makeAlphaTileRow(sw_tileRow++);
  else if(sw_mode)sw_makeLayerTileRow(sw_tileRow++);
  else sw_makeTileRow(sw_tileRow++);
  if(osGetTime()-start>=budget&&(sw_mode<SW_TURBO||sw_tileRow<(SW_H*sw_factor+7)/8)){sw_maskMs+=osGetTime()-rasterStart;return;}
 }
 u64 uploadStart=osGetTime();sw_maskMs+=uploadStart-rasterStart;
 if(sw_capField>0&&sw_published&&sw_lastPublish&&uploadStart-sw_lastPublish<(1000u+(unsigned)sw_capField-1)/(unsigned)sw_capField)return;
 sw_lastPublish=uploadStart;
 if(sw_mode){for(int i=0;i<3;i++){C3D_TexUpload(&sw_tex[i],sw_pixels+i*sw_bytes);sw_drawColors[i]=sw_rgba[i+1];}sw_drawBase=sw_rgba[0];}
 else {C3D_TexUpload(&sw_tex[0],sw_pixels);sw_publishedStereo=sw_jobDepth>=.0001f;if(sw_publishedStereo)C3D_TexUpload(&sw_tex[1],sw_pixels+sw_bytes);}
 sw_lastRefined=sw_refined;sw_lastFieldMs=(float)sw_fieldMs;sw_lastMaskMs=(float)sw_maskMs;sw_uploadMs=(float)(osGetTime()-uploadStart);++sw_updates;
 sw_cropPublished=sw_cropJob;sw_published=true;sw_job=false;sw_lastDepth=sw_jobDepth;sw_lastMix=sw_jobMix;
 sw_drawPalette=sw_jobPalette;sw_drawNext=sw_jobNext;sw_drawMix=sw_jobMix;
 sw_drawBase=sw_rgba[0];sw_captureField();
}
static void sw_draw(bool right){
 if(sw_socialPhase>=1.f||(sw_socialPhase>0.f&&!sw_snapshotReady)){
  C2D_DrawRectSolid(0,0,.01f,400,240,sw_baseColor());return;
 }
 if(!sw_ready||!sw_published)return;
 if(!sw_allocMode){C2D_Image im={&sw_tex[right&&sw_publishedStereo&&osGet3DSliderState()>0?1:0],&sw_sub};C2D_DrawImageAt(im,0,0,.01f,NULL,400.f/SW_W,240.f/SW_H);sw_drawBlackFade();return;}
 C2D_DrawRectSolid(0,0,.01f,400,240,C2D_Color32(sw_drawBase>>24,(sw_drawBase>>16)&255,(sw_drawBase>>8)&255,255));
 float half=sw_liveDepth*.25f*(right?-1.f:1.f);
 float scale=2.f/sw_factor;
 for(int i=0;i<3;i++){
  C2D_Image im={&sw_tex[i],&sw_sub};
  if(sw_allocMode>=3){u32 rgb=sw_drawColors[i];C2D_ImageTint tint;C2D_PlainImageTint(&tint,C2D_Color32(rgb>>24,(rgb>>16)&255,(rgb>>8)&255,255),1.f);C2D_DrawImageAt(im,-2.f*SW_PAD+half*(i-1),0,.02f+i*.01f,&tint,scale,scale);}
  else C2D_DrawImageAt(im,-2.f*SW_PAD+half*(i-1),0,.02f+i*.01f,NULL,scale,scale);
 }
 sw_drawBlackFade();
}
#include "slflake.h"
#include "slbubbles.h"
static bool wp_visible(int row){return row==5?(wp_unlockMask&1)!=0:row==7?(wp_unlockMask&2)!=0:true;}
/* Runtime activation is separate from settings persistence. */
static void sw_activateWallpaper(int row){
 if((row==1&&!sw_enabled)||(row==3&&!sw_flake)||(row==4&&!sw_bubbles)){
  sw_rollPalettePair();
 }
 sw_enabled=row==1;sw_static=row==2;sw_flake=row==3;sw_bubbles=row==4;sw_datamosh=row==5;sw_lattice=row==6;sw_observatory=false;sw_fireworks=row==7;sw_dirty=true;sw_last=0;fl_last=0;
}
static void sw_menuInput(u32 down){if(down&KEY_B){int page=sw_menu;sw_menu=0;sw_save();if(page==2||page==3||page==5)slbm_save();if(page==2)slpng_saveClip();return;}if(sw_menu==1){if(down&KEY_X){wp_fps=!wp_fps;sw_save();}if(down&KEY_DUP)do{sw_row=(sw_row+7)%8;}while(!wp_visible(sw_row));if(down&KEY_DDOWN)do{sw_row=(sw_row+1)%8;}while(!wp_visible(sw_row));if((down&KEY_A)&&wp_visible(sw_row)){sw_activateWallpaper(sw_row);sw_save();sw_menu=sw_enabled?2:sw_flake?3:sw_static?4:sw_bubbles?5:sw_datamosh?6:sw_lattice?7:sw_fireworks?9:0;sw_row=0;}return;}
 if(sw_menu==9){int count=18;if(down&KEY_DUP)sw_row=(sw_row+count-1)%count;if(down&KEY_DDOWN)sw_row=(sw_row+1)%count;int d=(down&KEY_DRIGHT)||(down&KEY_A)?1:(down&KEY_DLEFT)?-1:0;if(!d)return;switch(sw_row){case 0:fw_style=(fw_style+d+6)%6;break;case 1:fw_frequency=(int)sw_clamp(fw_frequency+d,1,9);break;case 2:fw_sparks=(int)sw_clamp(fw_sparks+d*8,16,96);break;case 3:fw_size=sw_clamp(fw_size+d*.1f,.5f,2);break;case 4:fw_depth=sw_clamp(fw_depth+d,0,24);break;case 5:fw_gravity=sw_clamp(fw_gravity+d*.1f,0,3);break;case 6:fw_trail=sw_clamp(fw_trail+d*.1f,0,2);break;case 7:fw_glow=(int)sw_clamp(fw_glow+d*5,0,100);break;case 8:fw_complement=(int)sw_clamp(fw_complement+d*5,0,100);break;case 9:fw_photo=!fw_photo;break;case 10:fw_brightness=(int)sw_clamp(fw_brightness+d*5,0,100);break;case 11:fw_photoBlur=(int)sw_clamp(fw_photoBlur+d,0,12);break;case 12:fw_tint=(int)sw_clamp(fw_tint+d*5,0,100);break;case 13:fw_border=!fw_border;break;case 14:fw_logo=!fw_logo;break;case 15:fw_sparkSize=sw_clamp(fw_sparkSize+d*.25f,.25f,4);break;case 16:fw_sparkVariation=sw_clamp(fw_sparkVariation+d*.1f,0,1);break;case 17:fw_glowSize=sw_clamp(fw_glowSize+d*.25f,.25f,3);break;}return;}
 if(sw_menu==8){int count=20;if(down&KEY_DUP)sw_row=(sw_row+count-1)%count;if(down&KEY_DDOWN)sw_row=(sw_row+1)%count;int d=(down&KEY_DRIGHT)||(down&KEY_A)?1:(down&KEY_DLEFT)?-1:0;if(!d)return;switch(sw_row){case 0:ob_world=(ob_world+d+12)%12;break;case 1:if(down&KEY_A)ob_seed=fl_hash(ob_seed+(uint32_t)osGetTime())|1u;else ob_seed+=(unsigned)d;if(!ob_seed)ob_seed=1;break;case 2:ob_speed=sw_clamp(ob_speed+d*.1f,.1f,3);break;case 3:ob_depth=sw_clamp(ob_depth+d,0,24);break;case 4:ob_auto=!ob_auto;break;case 5:ob_interval=sw_clamp(ob_interval+d*5,15,180);break;case 6:ob_rings=!ob_rings;break;case 7:ob_life=!ob_life;break;case 8:ob_palette=(ob_palette+1+d+12)%12-1;break;case 9:ob_pixel=!ob_pixel;break;case 10:ob_pixelSize=48+16*((((ob_pixelSize-48)/16)+d+3)%3);break;case 11:ob_dither=!ob_dither;break;case 12:ob_sky=(ob_sky+d+6)%6;break;case 13:ob_skyStrength=(int)sw_clamp(ob_skyStrength+d*5,0,100);break;case 14:ob_travel=(ob_travel+d+3)%3;break;case 15:ob_wave=(int)sw_clamp(ob_wave+d*5,0,100);break;case 16:ob_visible=(int)sw_clamp(ob_visible+d,1,5);break;case 17:ob_shading=(ob_shading+d+4)%4;break;case 18:ob_foreground=!ob_foreground;break;case 19:ob_skyDepth=(int)sw_clamp(ob_skyDepth+d*5,0,100);break;}return;}
 if(sw_menu==6||sw_menu==7){int count=sw_menu==6?32:18;if(down&KEY_DUP)sw_row=(sw_row+count-1)%count;if(down&KEY_DDOWN)sw_row=(sw_row+1)%count;int d=(down&KEY_DRIGHT)||(down&KEY_A)?1:(down&KEY_DLEFT)?-1:0;if(!d)return;if(sw_menu==6){switch(sw_row){case 0:dm_mode=(dm_mode+d+5)%5;break;case 1:dm_bands=(int)sw_clamp(dm_bands+d,5,10);break;case 2:dm_smear=sw_clamp(dm_smear+d*.1f,0,5);break;case 3:dm_noise=sw_clamp(dm_noise+d*.05f,0,1);break;case 4:dm_channel=sw_clamp(dm_channel+d*.1f,0,2);break;case 5:dm_seconds=sw_clamp(dm_seconds+d*5,10,90);break;case 6:dm_clip=!dm_clip;break;case 7:dm_randomFirst=!dm_randomFirst;break;case 8:dm_speed=sw_clamp(dm_speed+d*.05f,0,2);break;case 9:dm_motion=(dm_motion+d+3)%3;break;case 10:{const int sizes[]={0,2,4,8,16};int k=0;while(k<4&&sizes[k]!=dm_blockSize)k++;dm_blockSize=sizes[(k+d+5)%5];break;}case 11:dm_corrupt=(int)sw_clamp(dm_corrupt+d*5,0,100);break;case 12:dm_advect=!dm_advect;break;case 13:dm_blockStretch=(int)sw_clamp(dm_blockStretch+d,1,4);break;case 14:dm_thresholdTarget=!dm_thresholdTarget;break;case 15:dm_thresholdColors=(int)sw_clamp(dm_thresholdColors+d,3,5);break;case 16:dm_transitionStyle=!dm_transitionStyle;break;case 17:dm_arrival=(dm_arrival+d+3)%3;break;case 18:dm_lateChance=(int)sw_clamp(dm_lateChance+d*5,0,100);break;case 19:dm_trailMode=(dm_trailMode+d+3)%3;break;case 20:dm_onion=(int)sw_clamp(dm_onion+d*5,0,100);break;case 21:dm_backgroundFade=(int)sw_clamp(dm_backgroundFade+d*5,0,100);break;case 22:dm_returnSeconds=sw_clamp(dm_returnSeconds+d,2,15);break;case 23:dm_fpsCap=(dm_fpsCap+d*5+35)%35;break;case 24:dm_continuous=!dm_continuous;break;case 25:dm_resolveSpread=sw_clamp(dm_resolveSpread+d*(dm_resolveSpread<=1?.1f:.5f),.1f,10);break;case 26:dm_localChance=(int)sw_clamp(dm_localChance+d*5,0,100);break;case 27:dm_frozenSeconds=sw_clamp(dm_frozenSeconds+d*(dm_frozenSeconds<=1?.1f:.5f),.1f,15);break;case 28:dm_localPersist=(int)sw_clamp(dm_localPersist+d*5,0,100);break;case 29:dm_localSize=(dm_localSize+d+3)%3;break;case 30:dm_carry=!dm_carry;break;case 31:dm_localSpeed=sw_clamp(dm_localSpeed+d*.1f,0,2);break;}}else {switch(sw_row){case 0:lf_mode=(lf_mode+d+13)%13;break;case 1:lf_style=(lf_style+d+3)%3;break;case 2:lf_density=(int)sw_clamp(lf_density+d*2,9,29);break;case 3:lf_speed=sw_clamp(lf_speed+d*.1f,.1f,2);break;case 4:lf_wave=sw_clamp(lf_wave+d*.1f,0,1.5f);break;case 5:lf_drift=sw_clamp(lf_drift+d*.1f,0,1.5f);break;case 6:lf_fresnel=sw_clamp(lf_fresnel+d*.1f,0,3);break;case 7:lf_wire=sw_clamp(lf_wire+d*.25f,.5f,3);break;case 8:lf_depth=sw_clamp(lf_depth+d,0,24);break;case 9:lf_palette=(lf_palette+1+d+12)%12-1;break;case 10:lf_morph=!lf_morph;break;case 11:lf_morphSeconds=sw_clamp(lf_morphSeconds+d*5,10,120);break;case 12:lf_clip=!lf_clip;break;case 13:lf_topology=(lf_topology+d+3)%3;break;case 14:lf_ortho=!lf_ortho;break;case 15:lf_fieldCap=(lf_fieldCap+d*5+65)%65;break;case 16:sw_capNew=(sw_capNew+d*5+65)%65;break;case 17:sw_capOld=(sw_capOld+d*5+65)%65;break;}}return;}
 if(sw_menu==3||sw_menu==4||sw_menu==5){int count=sw_menu==3?32:sw_menu==4?14:20;if(down&KEY_DUP)sw_row=(sw_row+count-1)%count;if(down&KEY_DDOWN)sw_row=(sw_row+1)%count;int d=(down&KEY_DRIGHT)?1:(down&KEY_DLEFT)?-1:0;if(down&KEY_A)d=1;if(!d)return;
  if(sw_menu==3){switch(sw_row){case 0:fl_mode=(fl_mode+FL_MODES+d)%FL_MODES;break;case 1:sw_palette=(sw_palette+7+d)%7;sw_next=(sw_palette+1)%7;sw_age=0;sw_mixPalette=0;sw_rollPalettePair();break;case 2:fl_spacing=(int)sw_clamp(fl_spacing-d,6,14);fl_dirty=true;break;case 3:fl_density=(int)sw_clamp(fl_density+d*5,20,100);fl_dirty=true;break;case 4:fl_branchChance=(int)sw_clamp(fl_branchChance+d*5,0,30);fl_dirty=true;break;case 5:fl_speed=sw_clamp(fl_speed+d*.1f,.1f,3);break;case 6:fl_cycle=sw_clamp(fl_cycle+d,4,40);break;case 7:fl_growth=sw_clamp(fl_growth+d*.02f,.1f,.4f);break;case 8:fl_shrink=sw_clamp(fl_shrink+d*.02f,.1f,.4f);break;case 9:fl_depth=sw_clamp(fl_depth+d,0,24);break;case 10:fl_variation=!fl_variation;break;case 11:if(down&KEY_A)fl_seed=fl_hash(fl_seed+(uint32_t)osGetTime())|1u;else fl_seed+=(uint32_t)d;if(!fl_seed)fl_seed=d>0?1u:UINT32_MAX;fl_dirty=true;break;case 12:slbm_auto=!slbm_auto;break;case 13:sw_capNew=(sw_capNew+d*5+65)%65;break;case 14:sw_capOld=(sw_capOld+d*5+65)%65;break;case 15:fl_continuous=!fl_continuous;fl_dirty=true;break;case 16:fl_width=(int)sw_clamp(fl_width+d*2,1,5);break;case 17:fl_colorStyle=(fl_colorStyle+3+d)%3;break;case 18:fl_gradient=!fl_gradient;break;case 19:fl_connected=!fl_connected;break;case 20:fl_drift=!fl_drift;break;case 21:fl_pixelSize=(int)sw_clamp(fl_pixelSize+d,1,6);fl_dirty=true;break;case 22:fl_transfer=!fl_transfer;fl_dirty=true;break;case 23:fl_fresh=(int)sw_clamp(fl_fresh+d*5,0,100);fl_dirty=true;break;case 24:fl_evolve=!fl_evolve;fl_dirty=true;break;case 25:fl_reverseDeath=!fl_reverseDeath;break;case 26:fl_middleSpread=(int)sw_clamp(fl_middleSpread+d*5,0,100);break;case 27:fl_optimized=!fl_optimized;break;case 28:fl_fieldCap=(fl_fieldCap+d*5+65)%65;break;case 29:sw_showFps=!sw_showFps;break;case 30:fl_adaptive=!fl_adaptive;break;case 31:fl_compact=!fl_compact;break;}}
  else if(sw_menu==4){switch(sw_row){case 0:sw_staticLayers=(int)sw_clamp(sw_staticLayers+d*2,3,9);break;case 1:sw_staticDepth=sw_clamp(sw_staticDepth+d,0,24);break;case 2:sw_capNew=(sw_capNew+d*5+65)%65;break;case 3:sw_capOld=(sw_capOld+d*5+65)%65;break;case 4:sw_staticScroll=(sw_staticScroll+1+d+3)%3-1;break;case 5:sw_staticSignal=!sw_staticSignal;break;case 6:sw_signalStrength=(int)sw_clamp(sw_signalStrength+d*5,0,100);break;case 7:sw_signalFade=sw_clamp(sw_signalFade+d,0,15);break;case 8:sw_signalDuration=sw_clamp(sw_signalDuration+d*5,5,90);break;case 9:sw_signalChance=(int)sw_clamp(sw_signalChance+d*5,0,100);break;case 10:sw_staticSignal=true;sw_signalForce=true;break;case 11:sw_signalDensity=(int)sw_clamp(sw_signalDensity+d*5,0,100);break;case 12:sw_signalOpacity=(int)sw_clamp(sw_signalOpacity+d*5,0,100);break;case 13:sw_signalMinDensity=(int)sw_clamp(sw_signalMinDensity+d*5,0,100);break;}}
 else {switch(sw_row){case 0:bl_count=(int)sw_clamp(bl_count+d,4,48);break;case 1:bl_size=sw_clamp(bl_size+d*2,10,45);break;case 2:bl_variation=sw_clamp(bl_variation+d*.05f,0,.7f);break;case 3:bl_overlap=(bl_overlap+d+3)%3;break;case 4:bl_lifetime=sw_clamp(bl_lifetime+d*5,5,90);break;case 5:bl_spawn=sw_clamp(bl_spawn+d*.5f,.5f,8);break;case 6:bl_death=sw_clamp(bl_death+d*.25f,.25f,3);break;case 7:bl_speed=sw_clamp(bl_speed+d*.25f,.25f,3);break;case 8:bl_depth=sw_clamp(bl_depth+d,0,24);break;case 9:bl_motion=!bl_motion;break;case 10:sw_palette=(sw_palette+7+d)%7;sw_next=(sw_palette+1)%7;sw_age=0;sw_mixPalette=0;sw_rollPalettePair();break;case 11:slbm_auto=!slbm_auto;break;case 12:bl_jump=sw_clamp(bl_jump+d*.25f,.25f,2.f);break;case 13:bl_sizeDepth=sw_clamp(bl_sizeDepth+d*.1f,0,1);break;case 14:bl_photo=!bl_photo;break;case 15:bl_vignette=!bl_vignette;break;case 16:bl_blur=(int)sw_clamp(bl_blur+d,0,12);break;case 17:bl_blurPasses=(int)sw_clamp(bl_blurPasses+d,1,3);break;case 18:bl_brightness=(int)sw_clamp(bl_brightness+d*5,25,100);break;case 19:if(wp_unlockMask&4)bl_hearts=!bl_hearts;break;}}return;}
 if(down&KEY_DUP)sw_row=(sw_row+23)%24;
 if(down&KEY_DDOWN)sw_row=(sw_row+1)%24;
 int dir=(down&KEY_DRIGHT)?1:(down&KEY_DLEFT)?-1:0;if(down&KEY_A)dir=1;if(!dir)return;switch(sw_row){case 0:sw_variation=!sw_variation;break;case 1:sw_palette=(sw_palette+7+dir)%7;sw_next=(sw_palette+1)%7;sw_age=0;sw_rollPalettePair();break;case 2:case 3:case 4:case 5:sw_weights[sw_row-2]=sw_clamp(sw_weights[sw_row-2]+dir*2,0,100);break;case 6:sw_scale=sw_clamp(sw_scale+dir*.1f,.5f,2);break;case 7:sw_detail=sw_clamp(sw_detail+dir*.1f,0,2);break;case 8:sw_speed=sw_clamp(sw_speed+dir*.1f,.1f,3);break;case 9:sw_depth=sw_clamp(sw_depth+dir,0,24);break;case 10:slbm_auto=!slbm_auto;break;case 11:slbm_cycleSeconds=sw_clamp(slbm_cycleSeconds+dir*5,10,300);break;case 12:slbm_transitions=!slbm_transitions;break;case 13:slbm_transitionSeconds=sw_clamp(slbm_transitionSeconds+dir,1,120);break;case 14:sw_mode=(sw_mode+SW_MODE_COUNT+dir)%SW_MODE_COUNT;break;case 15:sw_showFps=!sw_showFps;break;case 16:sw_contrastChance=(int)sw_clamp(sw_contrastChance+dir*5,0,100);break;case 17:sw_protect=(sw_protect+4+dir)%4;break;case 18:sw_bridge=!sw_bridge;break;case 19:sw_quality=(sw_quality+3+dir)%3;break;case 20:sw_capNew=(sw_capNew+dir*5+65)%65;break;case 21:sw_capOld=(sw_capOld+dir*5+65)%65;break;case 22:slpng_offscreenClip=!slpng_offscreenClip;break;case 23:sw_capField=(sw_capField+dir*5+65)%65;break;}sw_dirty=true;}
static float sw_live(float base,int i,float lo,float hi){return sw_variation?sw_drift(base,sw_driftAge,i,lo,hi):base;}
#ifdef SL_LEGACY_RENDER_TEST
static void sw_menuDraw(void){u32 fg=C2D_Color32(240,240,232,255);C2D_DrawRectSolid(0,0,.9f,320,240,C2D_Color32(29,44,55,255));printTextZ(sw_menu==1?"WALLPAPER":sw_menu==3?"SNOWFLAKE SETTINGS":sw_menu==4?"TV STATIC SETTINGS":sw_menu==5?"BUBBLES SETTINGS":sw_menu==6?"DATAMOSH SETTINGS":sw_menu==7?"LATTICE SETTINGS":sw_menu==8?"OBSERVATORY SETTINGS":sw_menu==9?"FIREWORKS SETTINGS":"SWIRL SETTINGS",12,5,.99f,.44f,fg);if(sw_menu==1){const char*names[]={"BIOMES","SWIRLS","TV STATIC","SNOWFLAKE","BUBBLES","DATAMOSH","LATTICE","FIREWORKS"};int visibleRow=0;for(int i=0;i<8;i++){if(!wp_visible(i))continue;char line[48];snprintf(line,sizeof line,"%s %s",sw_row==i?">":" ",names[i]);printTextZ(line,20,27+visibleRow++*21,.99f,.44f,fg);}printTextZ(wp_fps?"A: SELECT  X: FPS ON  B: BACK":"A: SELECT  X: FPS OFF  B: BACK",12,210,.99f,.32f,fg);return;}
 if(sw_menu==9){int first=sw_row>14?sw_row-14:0;for(int i=first;i<18&&i<first+15;i++){char line[80];switch(i){case 0:snprintf(line,sizeof line,"Style: %s",(const char*[]){"MIXED","CHRYSANTHEMUM","WILLOW","RING","PALM","CRACKLE"}[fw_style]);break;case 1:snprintf(line,sizeof line,"Frequency: %d",fw_frequency);break;case 2:snprintf(line,sizeof line,"Sparks: %d",fw_sparks);break;case 3:snprintf(line,sizeof line,"Burst size: %.1fx",fw_size);break;case 4:snprintf(line,sizeof line,"Stereo depth: %.0f",fw_depth);break;case 5:snprintf(line,sizeof line,"Gravity: %.1f",fw_gravity);break;case 6:snprintf(line,sizeof line,"Trail length: %.1f",fw_trail);break;case 7:snprintf(line,sizeof line,"Glow: %d%%",fw_glow);break;case 8:snprintf(line,sizeof line,"Complement chance: %d%%",fw_complement);break;case 9:snprintf(line,sizeof line,"Photo: %s",fw_photo?"ON":"OFF");break;case 10:snprintf(line,sizeof line,"Photo brightness: %d%%",fw_brightness);break;case 11:snprintf(line,sizeof line,"Photo blur: %d px",fw_photoBlur);break;case 12:snprintf(line,sizeof line,"Gradient tint: %d%%",fw_tint);break;case 13:snprintf(line,sizeof line,"Cross border: %s",fw_border?"ON":"OFF");break;case 14:snprintf(line,sizeof line,"Cross logo: %s",fw_logo?"ON":"OFF");break;case 15:snprintf(line,sizeof line,"Spark size: %.2fx",fw_sparkSize);break;case 16:snprintf(line,sizeof line,"Spark variation: %.0f%%",fw_sparkVariation*100);break;case 17:snprintf(line,sizeof line,"Glow size: %.2fx",fw_glowSize);break;}printTextZ(line,20,27+(i-first)*12,.99f,.33f,i==sw_row?C2D_Color32(255,210,100,255):fg);}printTextZ("D-PAD: ADJUST   B: SAVE",12,218,.99f,.32f,fg);return;}
 if(sw_menu==8){int first=sw_row>16?sw_row-16:0;for(int i=first;i<20&&i<first+17;i++){char line[80];switch(i){case 0:snprintf(line,sizeof line,"World: %s",ob_names[ob_world]);break;case 1:snprintf(line,sizeof line,"Seed: %u (A: random)",ob_seed);break;case 2:snprintf(line,sizeof line,"Speed: %.1f",ob_speed);break;case 3:snprintf(line,sizeof line,"Depth: %.0f px",ob_depth);break;case 4:snprintf(line,sizeof line,"Auto discover: %s",ob_auto?"ON":"OFF");break;case 5:snprintf(line,sizeof line,"World interval: %.0fs",ob_interval);break;case 6:snprintf(line,sizeof line,"Rings: %s",ob_rings?"ON":"OFF");break;case 7:snprintf(line,sizeof line,"Life / city lights: %s",ob_life?"ON":"OFF");break;case 8:snprintf(line,sizeof line,"Biome palette: %d (-1 auto)",ob_palette);break;case 9:snprintf(line,sizeof line,"Style: %s",ob_pixel?"PIXEL":"SMOOTH");break;case 10:snprintf(line,sizeof line,"Pixel resolution: %d",ob_pixelSize);break;case 11:snprintf(line,sizeof line,"Dither: %s",ob_dither?"ON":"OFF");break;case 12:snprintf(line,sizeof line,"Sky: %s",(const char*[]){"AUTO","NEBULA","GALAXY","SWIRL","DEEP SPACE","CLOUDS"}[ob_sky]);break;case 13:snprintf(line,sizeof line,"Sky intensity: %d%%",ob_skyStrength);break;case 14:snprintf(line,sizeof line,"Travel: %s",(const char*[]){"CLASSIC","FLYBY","WAVE"}[ob_travel]);break;case 15:snprintf(line,sizeof line,"Wave amplitude: %d%%",ob_wave);break;case 16:snprintf(line,sizeof line,"Visible worlds: %d",ob_visible);break;case 17:snprintf(line,sizeof line,"Lighting: %s",(const char*[]){"FLAT","CEL","FRESNEL","SMOOTH"}[ob_shading]);break;case 18:snprintf(line,sizeof line,"Foreground flyby: %s",ob_foreground?"ON":"OFF");break;case 19:snprintf(line,sizeof line,"Sky depth: %d%%",ob_skyDepth);break;}if(i==sw_row)C2D_DrawRectSolid(6,25+(i-first)*11,.95f,308,11,C2D_Color32(65,105,132,255));printTextZ(line,12,25+(i-first)*11,.99f,.32f,fg);}printTextZ("D-PAD: ADJUST   B: SAVE / BACK",10,218,.99f,.3f,fg);return;}
 if(sw_menu==6||sw_menu==7){int visibleRows=sw_menu==6?17:15;int first=sw_row>=visibleRows?sw_row-visibleRows+1:0;for(int i=first;i<(sw_menu==6?32:18)&&i<first+visibleRows;i++){char line[80];if(sw_menu==6){switch(i){case 0:snprintf(line,sizeof line,"Mode: %s",dm_names[dm_mode]);break;case 1:snprintf(line,sizeof line,"Luminance bands: %d",dm_bands);break;case 2:snprintf(line,sizeof line,"Smear: %.2f",dm_smear);break;case 3:snprintf(line,sizeof line,"Pixel noise: %.0f%%",dm_noise*100);break;case 4:snprintf(line,sizeof line,"Channel split: %.2f",dm_channel);break;case 5:snprintf(line,sizeof line,"Photo interval: %.0fs",dm_seconds);break;case 6:snprintf(line,sizeof line,"Clip to border: %s",dm_clip?"ON":"OFF");break;case 7:snprintf(line,sizeof line,"First photo: %s",dm_randomFirst?"RANDOM":"LATEST STEREO");break;case 8:snprintf(line,sizeof line,"Motion speed: %.2fx",dm_speed);break;case 9:snprintf(line,sizeof line,"Motion: %s",(const char*[]){"CONTINUOUS","STOP / GO","STILL"}[dm_motion]);break;case 10:if(dm_blockSize)snprintf(line,sizeof line,"Block size: %d x %d",dm_blockSize,dm_blockSize);else snprintf(line,sizeof line,"Blockless smear");break;case 11:snprintf(line,sizeof line,"Corrupt blocks: %d%%",dm_corrupt);break;case 12:snprintf(line,sizeof line,"Corruption travel: %s",dm_advect?"MOVING":"LEGACY");break;case 13:snprintf(line,sizeof line,"Block horizontal scale: %dx",dm_blockStretch);break;case 14:snprintf(line,sizeof line,"Color targeting: %s",dm_thresholdTarget?"ON":"OFF");break;case 15:snprintf(line,sizeof line,"Threshold colors: %d",dm_thresholdColors);break;case 16:snprintf(line,sizeof line,"Transition: %s",dm_transitionStyle?"THRESHOLD RETURN":"CLASSIC");break;case 17:snprintf(line,sizeof line,"Arrival: %s",(const char*[]){"RESOLVE","PASS THROUGH","MIXED"}[dm_arrival]);break;case 18:snprintf(line,sizeof line,"Late blocks: %d%%",dm_lateChance);break;case 19:snprintf(line,sizeof line,"Trails: %s",(const char*[]){"OFF","PRINT","ONION"}[dm_trailMode]);break;case 20:snprintf(line,sizeof line,"Trail strength: %d%%",dm_onion);break;case 21:snprintf(line,sizeof line,"Background fade: %d%%",dm_backgroundFade);break;case 22:snprintf(line,sizeof line,"Return time: %.0fs",dm_returnSeconds);break;case 23:snprintf(line,sizeof line,"Field FPS cap: %d (0=auto)",dm_fpsCap);break;case 24:snprintf(line,sizeof line,"Continuous corruption: %s",dm_continuous?"ON":"OFF");break;case 25:snprintf(line,sizeof line,"Resolve spread: %.1fs",dm_resolveSpread);break;case 26:snprintf(line,sizeof line,"Local event rate: %d%%",dm_localChance);break;case 27:snprintf(line,sizeof line,"Frozen duration: %.1fs",dm_frozenSeconds);break;case 28:snprintf(line,sizeof line,"Long hold chance: %d%%",dm_localPersist);break;case 29:snprintf(line,sizeof line,"Local size: %s",(const char*[]){"SMALL","MEDIUM","LARGE"}[dm_localSize]);break;case 30:snprintf(line,sizeof line,"Carry into next photo: %s",dm_carry?"ON":"OFF");break;case 31:snprintf(line,sizeof line,"Local speed: %.1fx",dm_localSpeed);break;}}else{switch(i){case 0:snprintf(line,sizeof line,"Mode: %s",lf_names[lf_mode]);break;case 1:snprintf(line,sizeof line,"Style: %s",(const char*[]){"WIRE","SOLID","HYBRID"}[lf_style]);break;case 2:snprintf(line,sizeof line,"Grid density: %d",lf_density);break;case 3:snprintf(line,sizeof line,"Speed: %.2f",lf_speed);break;case 4:snprintf(line,sizeof line,"Wave: %.1f",lf_wave);break;case 5:snprintf(line,sizeof line,"Camera drift: %.1f",lf_drift);break;case 6:snprintf(line,sizeof line,"Fresnel: %.1f",lf_fresnel);break;case 7:snprintf(line,sizeof line,"Wire thickness: %.2f",lf_wire);break;case 8:snprintf(line,sizeof line,"Depth: %.0f px",lf_depth);break;case 9:snprintf(line,sizeof line,"Biome palette: %s",lf_palette<0?"AUTO":(const char*[]){"VOLCANO","DESERT","AUTUMN","SAVANNA","MOUNTAIN","JUNGLE","FOREST","SNOW","UNDERWATER","CITY 1","CITY 2"}[lf_palette]);break;case 10:snprintf(line,sizeof line,"Morph landscapes: %s",lf_morph?"ON":"OFF");break;case 11:snprintf(line,sizeof line,"Morph interval: %.0fs",lf_morphSeconds);break;case 12:snprintf(line,sizeof line,"Clip to border: %s",lf_clip?"ON":"OFF");break;case 13:snprintf(line,sizeof line,"Grid: %s",(const char*[]){"AUTO","QUAD","TRIANGLE"}[lf_topology]);break;case 14:snprintf(line,sizeof line,"Projection: %s",lf_ortho?"ORTHOGRAPHIC":"PERSPECTIVE");break;case 15:snprintf(line,sizeof line,"Field FPS cap: %d (0=auto)",lf_fieldCap);break;case 16:snprintf(line,sizeof line,"N3DS app cap: %d (0=off)",sw_capNew);break;case 17:snprintf(line,sizeof line,"O3DS app cap: %d (0=off)",sw_capOld);break;}}int rowH=sw_menu==6?11:12;if(i==sw_row)C2D_DrawRectSolid(6,25+(i-first)*rowH,.95f,308,rowH,C2D_Color32(65,105,132,255));printTextZ(line,12,25+(i-first)*rowH,.99f,sw_menu==6?.32f:.30f,fg);}printTextZ("D-PAD: ADJUST   B: SAVE / BACK",10,218,.99f,.3f,fg);return;}
 if(sw_menu==3||sw_menu==4||sw_menu==5){int count=sw_menu==3?32:sw_menu==4?14:20;int first=sw_row>16?sw_row-16:0;for(int i=first;i<count&&i<first+17;i++){char line[80];if(sw_menu==3){switch(i){case 0:snprintf(line,sizeof line,"Mode: %s",fl_names[fl_mode]);break;case 1:snprintf(line,sizeof line,"Color: %s",sw_names[sw_palette]);break;case 2:snprintf(line,sizeof line,"Spacing: %d px",fl_spacing);break;case 3:snprintf(line,sizeof line,"Density: %d%%",fl_density);break;case 4:snprintf(line,sizeof line,"Depth branch chance: %d%%",fl_branchChance);break;case 5:snprintf(line,sizeof line,"Speed: %.1f",fl_speed);break;case 6:snprintf(line,sizeof line,"Cycle: %.0fs",fl_cycle);break;case 7:snprintf(line,sizeof line,"Grow: %.0f%%",fl_growth*100);break;case 8:snprintf(line,sizeof line,"Shrink: %.0f%%",fl_shrink*100);break;case 9:snprintf(line,sizeof line,"Depth span: %.0f px",fl_depth);break;case 10:snprintf(line,sizeof line,"Timing variation: %s",fl_variation?"ON":"OFF");break;case 11:snprintf(line,sizeof line,"Seed: %u (A: random)",(unsigned)fl_seed);break;case 12:snprintf(line,sizeof line,"Auto palette: %s",slbm_auto?"ON":"OFF");break;case 13:snprintf(line,sizeof line,"N3DS cap: %d (0=off)",sw_capNew);break;case 14:snprintf(line,sizeof line,"O3DS cap: %d (0=off)",sw_capOld);break;case 15:snprintf(line,sizeof line,"Playback: %s",fl_continuous?"CONTINUOUS":"LOOP");break;case 16:snprintf(line,sizeof line,"Line width: %d px",fl_width);break;case 17:snprintf(line,sizeof line,"Color style: %s",(const char*[]){"PALETTE","MONOTONE","BLACK / WHITE"}[fl_colorStyle]);break;case 18:snprintf(line,sizeof line,"Depth gradients: %s",fl_gradient?"ON":"OFF");break;case 19:snprintf(line,sizeof line,"Connect in 3D: %s",fl_connected?"ON":"OFF");break;case 20:snprintf(line,sizeof line,"Wide drift: %s",fl_drift?"ON":"OFF");break;case 21:snprintf(line,sizeof line,"Pixel size: %dx",fl_pixelSize);break;case 22:snprintf(line,sizeof line,"Growth: %s",fl_transfer?"TRANSFER":"SPAWN");break;case 23:snprintf(line,sizeof line,"Fresh growth: %d%%",fl_fresh);break;case 24:snprintf(line,sizeof line,"Evolving mask: %s",fl_evolve?"ON":"OFF");break;case 25:snprintf(line,sizeof line,"Death: %s",fl_reverseDeath?"DOWNWARD":"LEGACY");break;case 26:snprintf(line,sizeof line,"Middle depth spread: %d%%",fl_middleSpread);break;case 27:snprintf(line,sizeof line,"Renderer: %s",fl_optimized?"OPTIMIZED":"ORIGINAL");break;case 28:snprintf(line,sizeof line,"Field cap: %d (0=auto)",fl_fieldCap);break;case 29:snprintf(line,sizeof line,"Show FPS: %s",sw_showFps?"ON":"OFF");break;case 30:snprintf(line,sizeof line,"Adaptive field rate: %s",fl_adaptive?"ON":"OFF");break;case 31:snprintf(line,sizeof line,"Skip empty layers: %s",fl_compact?"ON":"OFF");break;}}else if(sw_menu==4){switch(i){case 0:snprintf(line,sizeof line,"Layers: %d",sw_staticLayers);break;case 1:snprintf(line,sizeof line,"Depth span: %.0f px",sw_staticDepth);break;case 2:snprintf(line,sizeof line,"N3DS cap: %d (0=off)",sw_capNew);break;case 3:snprintf(line,sizeof line,"O3DS cap: %d (0=off)",sw_capOld);break;case 4:snprintf(line,sizeof line,"Scroll: %s",sw_staticScroll<0?"UP":sw_staticScroll>0?"DOWN":"OFF");break;case 5:snprintf(line,sizeof line,"Photos: %s",sw_staticSignal?"ON":"OFF");break;case 6:snprintf(line,sizeof line,"Signal visibility: %d%%",sw_signalStrength);break;case 7:snprintf(line,sizeof line,"Signal fade: %.0fs",sw_signalFade);break;case 8:snprintf(line,sizeof line,"Signal duration: %.0fs",sw_signalDuration);break;case 9:snprintf(line,sizeof line,"Signal chance: %d%%",sw_signalChance);break;case 10:snprintf(line,sizeof line,"Force signal (A): %s",sw_signalStatus==2?"ACTIVE":sw_signalStatus==1?"QUIET":"WAITING");break;case 11:snprintf(line,sizeof line,"Signal peak pixels: %d%%",sw_signalDensity);break;case 12:snprintf(line,sizeof line,"Signal opacity: %d%%",sw_signalOpacity);break;case 13:snprintf(line,sizeof line,"Signal min pixels: %d%%",sw_signalMinDensity);break;}}else {switch(i){case 0:snprintf(line,sizeof line,"Bubble count: %d",bl_count);break;case 1:snprintf(line,sizeof line,"Radius: %.0f px",bl_size);break;case 2:snprintf(line,sizeof line,"Size variation: %.0f%%",bl_variation*100);break;case 3:snprintf(line,sizeof line,"Overlap: %s",(const char*[]){"OFF","ON","RANDOM"}[bl_overlap]);break;case 4:snprintf(line,sizeof line,"Lifetime: %.0fs",bl_lifetime);break;case 5:snprintf(line,sizeof line,"Spawn: %.1f/s",bl_spawn);break;case 6:snprintf(line,sizeof line,"Death rate: %.2fx",bl_death);break;case 7:snprintf(line,sizeof line,"Speed: %.2fx",bl_speed);break;case 8:snprintf(line,sizeof line,"Depth: %.0f px",bl_depth);break;case 9:snprintf(line,sizeof line,"Motion sensor: %s",bl_motion?"ON":"OFF");break;case 10:snprintf(line,sizeof line,"Color: %s",sw_names[sw_palette]);break;case 11:snprintf(line,sizeof line,"Auto palette: %s",slbm_auto?"ON":"OFF");break;case 12:snprintf(line,sizeof line,"Jump acceleration: %.2fx",bl_jump);break;case 13:snprintf(line,sizeof line,"Depth size scaling: %.0f%%",bl_sizeDepth*100);break;case 14:snprintf(line,sizeof line,"Gallery photo background: %s",bl_photo?"ON":"OFF");break;case 15:snprintf(line,sizeof line,"White vignette: %s",bl_vignette?"ON":"OFF");break;case 16:snprintf(line,sizeof line,"Photo blur radius: %d",bl_blur);break;case 17:snprintf(line,sizeof line,"Blur passes: %d",bl_blurPasses);break;case 18:snprintf(line,sizeof line,"Photo brightness: %d%%",bl_brightness);break;case 19:snprintf(line,sizeof line,"Shape: %s",!(wp_unlockMask&4)?"BUBBLES (HEARTS LOCKED)":bl_hearts?"HEARTS":"BUBBLES");break;}}if(i==sw_row)C2D_DrawRectSolid(6,25+(i-first)*11,.95f,308,11,C2D_Color32(65,105,132,255));printTextZ(line,12,25+(i-first)*11,.99f,.32f,fg);}printTextZ("D-PAD: ADJUST   B: SAVE / BACK",10,218,.99f,.3f,fg);return;}
 int first=sw_row>16?sw_row-16:0;for(int i=first;i<first+17;i++){char line[80];switch(i){case 0:snprintf(line,sizeof line,"Random variation: %s",sw_variation?"ON":"OFF");break;case 1:snprintf(line,sizeof line,"Color: %s",sw_names[sw_palette]);break;case 2:case 3:case 4:case 5:snprintf(line,sizeof line,"%s amount: %.0f",(const char*[]){"Main","Accent","Beige","Top"}[i-2],sw_live(sw_weights[i-2],i-2,0,100));break;case 6:snprintf(line,sizeof line,"Scale: %.1f",sw_live(sw_scale,4,.5f,2));break;case 7:snprintf(line,sizeof line,"Detail: %.1f",sw_live(sw_detail,5,0,2));break;case 8:snprintf(line,sizeof line,"Speed: %.1f",sw_live(sw_speed,6,.1f,3));break;case 9:snprintf(line,sizeof line,"Legacy depth: %.0f (original)",sw_live(sw_depth,7,0,24));break;case 10:snprintf(line,sizeof line,"Auto cycle: %s",slbm_auto?"ON":"OFF");break;case 11:snprintf(line,sizeof line,"Cycle: %.0fs",slbm_cycleSeconds);break;case 12:snprintf(line,sizeof line,"Transitions: %s",slbm_transitions?"ON":"OFF");break;case 13:snprintf(line,sizeof line,"Transition: %.0fs",slbm_transitionSeconds);break;case 14:snprintf(line,sizeof line,"Render: %s",(const char*[]){"Original 200x120","RGBA 200x120","RGBA 400x240","A4 200x120","A4 400x240","A4 MESH EXP","A4 FAST EXP","A4 TURBO","A4 TURBO AA","A4 TURBO 400px","A4 ADAPTIVE EXP","A4 ADAPTIVE 200px"}[sw_mode]);break;case 15:snprintf(line,sizeof line,"Show FPS: %s",sw_showFps?"ON":"OFF");break;case 16:snprintf(line,sizeof line,"Contrast chance: %d%%",sw_contrastChance);break;case 17:snprintf(line,sizeof line,"400px contour: %s",(const char*[]){"OFF","LOW","MED","HIGH"}[sw_protect]);break;case 18:snprintf(line,sizeof line,"400px gap bridge: %s",sw_bridge?"ON":"OFF");break;case 19:snprintf(line,sizeof line,"Noise quality: %s",(const char*[]){"FAST","BALANCED","FULL"}[sw_quality]);break;case 20:snprintf(line,sizeof line,"N3DS cap: %d (0=off)",sw_capNew);break;case 21:snprintf(line,sizeof line,"O3DS cap: %d (0=off)",sw_capOld);break;case 22:snprintf(line,sizeof line,"Border crop: %s",slpng_offscreenClip?"ON":"OFF");break;default:snprintf(line,sizeof line,"Swirl field cap: %d (0=off)",sw_capField);break;}if(i==sw_row)C2D_DrawRectSolid(6,25+(i-first)*11,.95f,308,11,C2D_Color32(65,105,132,255));printTextZ(line,12,25+(i-first)*11,.99f,.32f,fg);}printTextZ("D-PAD: ADJUST   B: SAVE / BACK",10,218,.99f,.3f,fg);}


#endif
