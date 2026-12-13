#ifndef SLWALL67_SETTINGS_H
#define SLWALL67_SETTINGS_H
/* Optional appended wallpaper settings; old config files retain defaults. */
static int dm_thresholdColors=4,dm_thresholdTarget=1,dm_transitionStyle=0,dm_arrival=2,dm_lateChance=35,dm_trailMode=0,dm_onion=25;
static int dm_backgroundFade=100;
static float dm_returnSeconds=6.f;
static int sw_signalChance=60;static float sw_signalFade=6.f,sw_signalDuration=30.f;static bool sw_signalForce=false;static int sw_signalStatus=0;
static int bl_blur=2,bl_blurPasses=2,bl_brightness=100;
/* 0 auto, 1 nebula, 2 galaxy, 3 swirl, 4 deep space, 5 clouds */
static int ob_sky=0,ob_skyStrength=65,ob_skyDepth=50,ob_travel=2,ob_wave=65,ob_visible=3,ob_shading=2;
static bool ob_foreground=true;
static float wfx_stickX=0,wfx_stickY=0,wfx_stickPower=0;
/* v68 appended settings. Entitlements are stored separately, per account. */
static unsigned wp_unlockMask=0;
static int dm_fpsCap=0,dm_localChance=45,dm_localSize=1,dm_localPersist=35;
static bool dm_continuous=true,dm_carry=true;
static float dm_resolveSpread=2.f,dm_frozenSeconds=3.f,dm_localSpeed=.8f;
static int sw_signalDensity=100,sw_signalOpacity=80,sw_signalMinDensity=60;
static int lf_fieldCap=0;
static bool fl_adaptive=true,fl_compact=true,wp_fps=true;
static bool bl_hearts=false;
static int fw_style=0,fw_frequency=3,fw_sparks=56,fw_brightness=30,fw_tint=40,fw_complement=15,fw_glow=55,fw_photoBlur=2;
static float fw_depth=20.f,fw_gravity=1.f,fw_trail=.75f,fw_size=1.f;
static bool fw_photo=true,fw_border=true,fw_logo=true;
static float fw_sparkSize=1.f,fw_sparkVariation=0.f,fw_glowSize=1.f;
#endif
