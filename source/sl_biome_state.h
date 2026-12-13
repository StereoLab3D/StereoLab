/* StereoLab v1.5.9.3.28 / biome states, transitions, palettes. */
#ifndef SL_BIOME_STATE_H
#define SL_BIOME_STATE_H
#include "slsettings_io.h"
#include "slbiome_storage.h"
#define SLBM_COUNT 11
#define SLBM_CLASSES 6
#define SLBM_WEATHER 6
/* Biomes selectable; City palettes remain eligible for 20% palette swaps. */
enum { SLBM_DESERT,SLBM_VOLCANO,SLBM_SAVANNA,SLBM_AUTUMN,SLBM_MOUNTAIN,SLBM_JUNGLE,SLBM_FOREST,SLBM_SNOW,SLBM_UNDERWATER,SLBM_CITY,SLBM_CITY2 };
enum { SLBM_EDGE,SLBM_TREE,SLBM_SHRUB,SLBM_ROCK,SLBM_LEAF,SLBM_FLOWER };
enum { SLBM_RAIN,SLBM_SNOW_NEAR,SLBM_SNOW_FAR,SLBM_FALL_LEAF,SLBM_FALL_FLOWER,SLBM_BUBBLE };
enum { SLBM_ROAD, SLBM_RIVER, SLBM_ICE };
static const char *slbm_names[SLBM_COUNT]={"DESERT","VOLCANO","SAVANNA","AUTUMN","MOUNTAIN","JUNGLE","FOREST","SNOW","UNDERWATER","CITY 1","CITY 2"};
static const char *slbm_objectNames[SLBM_CLASSES]={"EDGE","TREE","SHRUB","ROCK","LEAF / FERN","FLOWER"};
static const char *slbm_weatherNames[SLBM_WEATHER]={"RAIN","SNOW NEAR","SNOW FAR","LEAVES","FLOWER / PETAL","BUBBLES"};
static const unsigned char slbm_palettes[11][5][3]={
 {{73,11,50},{107,22,77},{198,70,121},{240,115,133},{252,151,183}}, /* Volcano */
 {{139,44,38},{210,69,23},{241,98,32},{255,148,80},{255,185,100}}, /* Desert */
 {{117,53,19},{119,70,0},{187,103,14},{253,149,87},{255,180,142}}, /* Autumn */
 {{118,88,7},{156,123,14},{198,160,30},{213,177,41},{248,208,58}}, /* Savannah */
 {{69,98,0},{98,143,0},{146,194,0},{181,217,0},{226,222,67}}, /* Mountain */
 {{6,76,51},{35,116,39},{85,162,60},{160,205,76},{246,221,129}}, /* Jungle */
 {{13,107,76},{64,143,54},{96,189,85},{156,238,110},{149,247,160}}, /* Forest */
 {{0,50,85},{2,73,105},{2,129,164},{0,213,247},{108,233,255}}, /* Snow */
 {{25,36,92},{44,56,128},{56,83,174},{68,105,193},{110,156,205}}, /* Underwater */
 {{72,38,88},{152,62,149},{202,86,159},{220,123,177},{228,155,200}}, /* City */
 {{60,47,67},{80,64,91},{125,101,135},{151,130,161},{199,166,202}}, /* City 2 */
};
static const unsigned char slbm_defaultPalette[SLBM_COUNT]={1,0,3,2,4,5,6,7,8,9,10};
typedef struct {
 float minHeight,maxHeight,roughness,falloff,centerWidth,widthNoise,roadChance;
 int centerType;
 float chance[SLBM_CLASSES], scale[SLBM_CLASSES];
 float weather[SLBM_WEATHER];
 float rainChance;
} SLBiomePreset;
/* Per-sector rates; defaults favor 32-plane quarter arc and a tight vertex budget. */
static SLBiomePreset slbm_preset[SLBM_COUNT]={
/*min max rough fall width noise road mat  6 classes chance            6 classes scale                  6 weather rates                  rain */
 { .075f,.45f,1.f,.15f,1.f,0.f,1.f,SLBM_ROAD,{.9f,.42f,.36f,.58f,0.f,0.f},{1.f,1.f,1.f,1.f,1.f,1.f},{0.f,0.f,0.f,0.f,0.f,0.f},0.f },
 { .12f,.47f,.85f,.12f,.95f,.10f,.35f,SLBM_ROAD,{.65f,.27f,.38f,.32f,0.f,0.f},{1.1f,1.3f,.95f,.9f,1.f,1.f},{0.f,0.f,0.f,0.f,0.f,0.f},0.f },
 { .04f,.24f,.32f,.23f,1.33f,.07f,.85f,SLBM_ROAD,{0.f,.42f,.30f,.24f,0.f,0.f},{1.f,1.3f,1.f,.95f,1.f,1.f},{0.f,0.f,0.f,0.f,0.f,0.f},0.f },
 { .09f,.39f,.65f,.16f,.95f,.08f,.65f,SLBM_ROAD,{.58f,.55f,.38f,.28f,0.f,0.f},{1.3f,1.4f,1.0f,.9f,1.f,1.f},{.85f,0.f,0.f,1.45f,0.f,0.f},.20f },
 { .13f,.56f,.85f,.12f,1.2f,.40f,.70f,SLBM_RIVER,{.58f,.37f,.27f,.34f,0.f,.12f},{1.3f,1.25f,1.f,1.f,1.f,1.f},{0.f,0.f,0.f,.14f,.14f,0.f},0.f },
 { .12f,.48f,.73f,.13f,.90f,.13f,.15f,SLBM_ROAD,{.68f,.68f,.42f,.20f,.46f,.05f},{1.25f,1.25f,1.1f,.9f,.95f,1.f},{1.1f,0.f,0.f,.75f,.25f,0.f},.34f },
 { .08f,.40f,.60f,.17f,.96f,.06f,.60f,SLBM_ROAD,{.55f,.62f,.34f,.26f,.12f,.36f},{1.2f,1.3f,.95f,.9f,1.f,1.f},{0.f,0.f,0.f,.16f,.3f,0.f},0.f },
 { .06f,.35f,.47f,.19f,1.42f,.45f,.75f,SLBM_ICE,{.62f,.45f,.22f,.24f,0.f,0.f},{1.15f,1.35f,.95f,.9f,1.f,1.f},{0.f,.7f,.95f,0.f,0.f,0.f},0.f },
 { .05f,.29f,.52f,.18f,1.25f,.28f,0.f,SLBM_RIVER,{.52f,.62f,.65f,.16f,0.f,0.f},{1.2f,1.1f,1.1f,.85f,1.f,1.f},{0.f,0.f,0.f,0.f,0.f,.65f},0.f },
 { .045f,.19f,.08f,.14f,1.0f,.05f,.75f,SLBM_ROAD,{.15f,.30f,.12f,.16f,0.f,0.f},{1.f,1.f,1.f,1.f,1.f,1.f},{.15f,0.f,0.f,.08f,0.f,0.f},.15f },
 { .045f,.19f,.08f,.14f,1.0f,.05f,.75f,SLBM_ROAD,{.17f,.24f,.09f,.12f,0.f,0.f},{1.f,1.f,1.f,1.f,1.f,1.f},{.12f,0.f,0.f,.06f,0.f,0.f},.15f }
};
static bool slbm_auto=true,slbm_transitions=true,slbm_altColors=true,slbm_reverseGradient=false;
static float slbm_cycleSeconds=90.f,slbm_transitionSeconds=20.f,slbm_altChance=.20f;
static int slbm_current=SLBM_DESERT,slbm_prev=SLBM_DESERT,slbm_future=-1;
static int slbm_currentPal=1,slbm_futurePal=1,slbm_prevPal=1;
static bool slbm_currentRoad=true,slbm_futureRoad=true,slbm_prevRoad=true;
static bool slbm_started=false,slbm_loaded=false,slbm_rainActive=false;
static u64 slbm_lastMs=0;
static float slbm_elapsed=0.f,slbm_delta=0.f,slbm_mix=0.f,slbm_objects=1.f;
static int slbm_from=SLBM_DESERT,slbm_to=SLBM_DESERT,slbm_fromPal=1,slbm_toPal=1;
static bool slbm_fromRoad=true,slbm_toRoad=true;
static int slbm_selected=0,slbm_objSelected=0,slbm_weatherSelected=0;
static float slbm_wind=.08f,slbm_turbulence=.35f;
static int slbm_maxParticles=100,slbm_vertexLimit=10000;
static bool slbm_autoMeshSize=false,slbm_extendedScale=false;
static float slbm_fishHeight=.20f,slbm_jellyHeight=.38f;
/* v30: per-biome mesh tuning. Rates are multipliers, not probabilities.
   1.0=100%, 2.0=200%, 5.0=500%; each additional attempt uses
   independent deterministic positions so meshes do not pile up. */
#define SLBM_MESH_COUNT 77
static float slbm_meshRate[SLBM_COUNT][SLBM_MESH_COUNT];
static float slbm_meshWidthScale[SLBM_COUNT][SLBM_MESH_COUNT];
static float slbm_meshHeightScale[SLBM_COUNT][SLBM_MESH_COUNT];
static float slbm_meshEmbed[SLBM_COUNT][SLBM_MESH_COUNT];
static float slbm_meshOffset[SLBM_COUNT][SLBM_MESH_COUNT];
static float slbm_biomeDensity[SLBM_COUNT];
static float slbm_biomeCliffOffset[SLBM_COUNT];
static float slbm_biomeEmbed[SLBM_COUNT];
static int slbm_centerMatch[SLBM_COUNT];
static int slbm_rainMode[SLBM_COUNT]; /* 0=AUTO, 1=FORCE ON, 2=OFF */
/* v31: use recycled-sector-local centerline variation rather than screen angle.
   Each biome may return to v30 camera-anchored variation for comparison. */
static int slbm_bankFollow[SLBM_COUNT]={0,0,0,0,1,0,0,0,1,1,1};
/* v32 keeps the per-biome plane counts and particle volume independent of earlier saves. */
static int slbm_planeCount[SLBM_COUNT]={32,32,32,32,32,32,32,32,32,32,32};
static float slbm_particleBoxTop=1.55f,slbm_particleBoxBottom=.55f;
static float slbm_particleBoxHalfWidth=.88f,slbm_particleBoxNear=.10f,slbm_particleBoxFar=.80f;
/* Extra camera-depth translation in world units (negative = closer). */
static float slbm_particleBoxCameraOffset=0.f;
static float slbm_particleLifetime=1.f;
/* v34: explicit per-biome weather emitters, counts and lifetimes in seconds.
   Settings saved separately from v30/v31/v32; no existing tuning is erased. */
static int slbm_spawnCount[SLBM_COUNT][SLBM_WEATHER];
static float slbm_spawnEvery[SLBM_COUNT][SLBM_WEATHER];
static float slbm_lifeSeconds[SLBM_COUNT][SLBM_WEATHER];
static bool slbm_emitReady=false,slbm_wireBox=true;
static float slbm_fishSize=1.f,slbm_fishDensity=1.f;
static float slbm_planeFadeSeconds=1.5f;
/* v34.3: separate edge-instance tuning. Interior copies of the same mesh are unaffected. */
static float slbm_edgeWidth[SLBM_COUNT]={1,1,1,1,1,1,1,1,1,1,1};
static float slbm_edgeHeight[SLBM_COUNT]={1,1,1,1,1,1,1,1,1,1,1};
static float slbm_edgeX[SLBM_COUNT]={0};
static float slbm_edgeY[SLBM_COUNT]={0};
static float slbm_edgeEmbed[SLBM_COUNT]={0};
static float slbm_edgeCoverage[SLBM_COUNT]={1,1,1,1,1,1,1,1,1,1,1};
static float slbm_edgeDistance[SLBM_COUNT]={1,1,1,1,1,1,1,1,1,1,1};
static bool slbm_edgeEnabled[SLBM_COUNT]={true,true,true,true,true,true,true,true,true,true,true};
static bool slbm_edgeMirror[SLBM_COUNT]={true,true,true,true,true,true,true,true,true,true,true};
static int slbm_edgeSelected=0;
/* v1.5.9.3.34.6 — per-biome effects, events and roads. Separate additive save file. */
static float slbm_weatherScale[SLBM_COUNT][SLBM_WEATHER];
static float slbm_fishBiomeScale[SLBM_COUNT],slbm_fishBiomeDensity[SLBM_COUNT];
static float slbm_jellyBiomeScale[SLBM_COUNT];
static float slbm_tumbleChance[SLBM_COUNT]; /* probability when rare-event timer fires */
static int slbm_roadStyle[SLBM_COUNT]; /* 0 classic, 1 dirt */
static float slbm_roadLineWidth[SLBM_COUNT],slbm_roadDash[SLBM_COUNT],slbm_roadGap[SLBM_COUNT];
static bool slbm_tumbleTestRequested=false,slbm_v346Initialized=false;
static int slbm_effectSelected=0,slbm_roadSelected=0,slbm_eventSelected=0;
static void slbm_v346Defaults(void){
 if(slbm_v346Initialized)return;
 slbm_v346Initialized=true;
 for(int b=0;b<SLBM_COUNT;b++){
  for(int k=0;k<SLBM_WEATHER;k++)slbm_weatherScale[b][k]=1.f;
  slbm_fishBiomeScale[b]=1.f;slbm_fishBiomeDensity[b]=1.f;slbm_jellyBiomeScale[b]=1.f;
  slbm_tumbleChance[b]=.15f;slbm_roadStyle[b]=0;
  slbm_roadLineWidth[b]=.026f;slbm_roadDash[b]=.14f;slbm_roadGap[b]=.12f;
 }
}
static void slbm_v346Load(void){
 slbm_v346Defaults();
 FILE *f=slbiome_open("biomes_v346_settings.txt");if(!f)return;
 char tag[24]={0};if(fscanf(f,"%23s",tag)!=1||strcmp(tag,"SLBIOME346")){fclose(f);return;}
 for(int b=0;b<SLBM_COUNT;b++){
  float fishS,fishD,jelly,tumble,line,dash,gap;int road;
  if(fscanf(f,"%f %f %f %f %d %f %f %f",&fishS,&fishD,&jelly,&tumble,&road,&line,&dash,&gap)!=8)break;
  slbm_fishBiomeScale[b]=slterrain_clamp(fishS,.01f,100.f);
  slbm_fishBiomeDensity[b]=slterrain_clamp(fishD,0.f,12.f);
  slbm_jellyBiomeScale[b]=slterrain_clamp(jelly,.01f,100.f);
  slbm_tumbleChance[b]=slterrain_clamp(tumble,0.f,1.f);
  slbm_roadStyle[b]=road==1?1:0;
  slbm_roadLineWidth[b]=slterrain_clamp(line,0.f,.15f);
  slbm_roadDash[b]=slterrain_clamp(dash,.01f,2.f);
  slbm_roadGap[b]=slterrain_clamp(gap,.01f,2.f);
  for(int k=0;k<SLBM_WEATHER;k++){
   float v;if(fscanf(f,"%f",&v)!=1)break;
   slbm_weatherScale[b][k]=slterrain_clamp(v,0.f,50.f);
  }
 }
 fclose(f);
}
static void slbm_v346Save_write(FILE *f){
fprintf(f,"SLBIOME346\n");
 for(int b=0;b<SLBM_COUNT;b++){
  fprintf(f,"%.5f %.5f %.5f %.5f %d %.5f %.5f %.5f\n",slbm_fishBiomeScale[b],slbm_fishBiomeDensity[b],slbm_jellyBiomeScale[b],slbm_tumbleChance[b],slbm_roadStyle[b],slbm_roadLineWidth[b],slbm_roadDash[b],slbm_roadGap[b]);
  for(int k=0;k<SLBM_WEATHER;k++)fprintf(f,"%.5f%c",slbm_weatherScale[b][k],k==SLBM_WEATHER-1?'\n':' ');
 }
}
/* v1.5.9.3.34.5: additional particle-box camera-depth translation. */
/* v1.5.9.3.34.7: additive per-biome options, defaults preserve previous visuals. */
static float slbm_cylinderWidth[SLBM_COUNT],slbm_outerFalloff[SLBM_COUNT],slbm_edgeMargin[SLBM_COUNT];
static float slbm_particleFarRatio[SLBM_COUNT];
static int slbm_groundedCount[SLBM_COUNT];
static bool slbm_bgEnabled[SLBM_COUNT],slbm_topEnabled[SLBM_COUNT],slbm_cloudEnabled[SLBM_COUNT];
static float slbm_bgScale[SLBM_COUNT],slbm_bgShift[SLBM_COUNT],slbm_topScale[SLBM_COUNT];
static float slbm_topStart[SLBM_COUNT],slbm_topEnd[SLBM_COUNT],slbm_cloudHeight[SLBM_COUNT];
static float slbm_cityCrossChance[SLBM_COUNT],slbm_cityDensity[SLBM_COUNT];
static int slbm_bgPageSelected=0,slbm_shapePageSelected=0,slbm_cityPageSelected=0;
/* v348: Clock / Both / None celestial selection and adjustable Y limits.
   Kept in a separate save file to preserve all prior v347 settings. */
static int slbm_celestialMode[SLBM_COUNT]; /* 0=clock, 1=both, 2=none */
static float slbm_celestialBottom[SLBM_COUNT],slbm_celestialTop[SLBM_COUNT];
/* v349: additive stabilization controls. Obsolete v347 top/ground fields stay
   readable for older settings; neither system is simulated or rendered. */
#define SLNEW_CITY_EDIT_COUNT 13
#define SLNEW_LAYER_COUNT 9
static int slbm_celestialChoice[SLBM_COUNT]; /* NONE, SUN, MOON, CLOCK */
static int slbm_previewHour=-1; /* -1 console clock, otherwise 0..23 */
static float slbm_globalSunMoonScale=1.f,slbm_globalCloudScale=1.f;
static float slbm_cloudHeightRandom[SLBM_COUNT];
static float slbm_bgLayerWidth[SLBM_COUNT][SLNEW_LAYER_COUNT];
static float slbm_bgLayerHeight[SLBM_COUNT][SLNEW_LAYER_COUNT];
static int slbm_bgLayerSelected=0;
static bool slbm_city2Chunks=true;
static float slbm_cityMeshRate[SLBM_COUNT][SLNEW_CITY_EDIT_COUNT];
static float slbm_cityMeshWidth[SLBM_COUNT][SLNEW_CITY_EDIT_COUNT];
static float slbm_cityMeshHeight[SLBM_COUNT][SLNEW_CITY_EDIT_COUNT];
static float slbm_cityMeshEmbed[SLBM_COUNT][SLNEW_CITY_EDIT_COUNT];
static float slbm_cityMeshOffset[SLBM_COUNT][SLNEW_CITY_EDIT_COUNT];
static const char *slbm_cityMeshNames[13]={
 "Apartment","Tower","Apartment 2","Apartment 3","House 2","Billboard",
 "Fire Hydrant","House 1","LightPost","Stop Sign","Dry Tree","Fence","Bench"};
/* v350: only new controls live in this file; all older settings remain readable. */
static int slbm_cloudCount[SLBM_COUNT]; /* 0..10 */
static float slbm_celestialSkip[SLBM_COUNT]; /* 0..1 deterministic chance */
static float slbm_backgroundDepth=0.f; /* stereo projection-only offset */
static int slbm_v350Selected=0;
static void slbm_v350Defaults(void){
 for(int b=0;b<SLBM_COUNT;b++){slbm_cloudCount[b]=3;slbm_celestialSkip[b]=.10f;}
 slbm_backgroundDepth=0.f;
}
static void slbm_v350Load(void){
 slbm_v350Defaults();
 FILE *f=slbiome_open("biomes_v351_settings.txt");
 if(!f)return;
 char tag[32]={0};float depth;int counts[SLBM_COUNT];float skip[SLBM_COUNT];
 if(fscanf(f,"%31s %f",tag,&depth)!=2||strcmp(tag,"SLBIOME351")){fclose(f);return;}
 for(int b=0;b<SLBM_COUNT;b++)if(fscanf(f,"%d %f",&counts[b],&skip[b])!=2){fclose(f);return;}
 slbm_backgroundDepth=slterrain_clamp(depth,-.15f,.15f);
 for(int b=0;b<SLBM_COUNT;b++){
  slbm_cloudCount[b]=counts[b]<0?0:(counts[b]>10?10:counts[b]);
  slbm_celestialSkip[b]=slterrain_clamp(skip[b],0.f,1.f);
 }
 fclose(f);
}
static void slbm_v350Save_write(FILE *f){
fprintf(f,"SLBIOME351\n%.5f\n",slbm_backgroundDepth);
 for(int b=0;b<SLBM_COUNT;b++)fprintf(f,"%d %.5f\n",slbm_cloudCount[b],slbm_celestialSkip[b]);
}
static int slbm_celestialSelected=0;
static void slbm_v349Defaults(void){
 for(int b=0;b<SLBM_COUNT;b++){
  slbm_celestialChoice[b]=3;slbm_cloudHeightRandom[b]=.07f;
  for(int j=0;j<SLNEW_LAYER_COUNT;j++){
   slbm_bgLayerWidth[b][j]=1.f;slbm_bgLayerHeight[b][j]=1.f;
  }
  for(int j=0;j<SLNEW_CITY_EDIT_COUNT;j++){
   slbm_cityMeshRate[b][j]=1.f;slbm_cityMeshWidth[b][j]=1.f;
   slbm_cityMeshHeight[b][j]=1.f;slbm_cityMeshEmbed[b][j]=0.f;slbm_cityMeshOffset[b][j]=0.f;
  }
 }
 slbm_globalCloudScale=1.f;slbm_globalSunMoonScale=1.f;
 slbm_previewHour=-1;slbm_city2Chunks=true;
}
static void slbm_v349Load(void){
 slbm_v349Defaults();
 /* Upgrade old CLOCK/BOTH/NONE: BOTH becomes SUN, which can be edited. */
 for(int b=0;b<SLBM_COUNT;b++){
  slbm_celestialChoice[b]=slbm_celestialMode[b]==2?0:(slbm_celestialMode[b]==1?1:3);
 }
 FILE *f=slbiome_open("biomes_v349_settings.txt");
 if(!f)return;
 char tag[24]={0};if(fscanf(f,"%23s",tag)!=1||strcmp(tag,"SLBIOME349")){fclose(f);return;}
 int chunks=1,preview=-1;float sun=1.f,cloud=1.f;
 if(fscanf(f,"%d %f %f %d",&preview,&sun,&cloud,&chunks)!=4){fclose(f);return;}
 slbm_previewHour=preview>=0&&preview<24?preview:-1;
 slbm_globalSunMoonScale=slterrain_clamp(sun,.1f,5.f);
 slbm_globalCloudScale=slterrain_clamp(cloud,.1f,5.f);
 slbm_city2Chunks=chunks!=0;
 for(int b=0;b<SLBM_COUNT;b++){
  int mode;float random;
  if(fscanf(f,"%d %f",&mode,&random)!=2)break;
  slbm_celestialChoice[b]=mode<0?0:(mode>3?3:mode);
  slbm_cloudHeightRandom[b]=slterrain_clamp(random,0.f,1.5f);
  for(int j=0;j<SLNEW_LAYER_COUNT;j++){
   float w,h;if(fscanf(f,"%f %f",&w,&h)!=2)break;
   slbm_bgLayerWidth[b][j]=slterrain_clamp(w,.05f,8.f);
   slbm_bgLayerHeight[b][j]=slterrain_clamp(h,.05f,8.f);
  }
  for(int j=0;j<SLNEW_CITY_EDIT_COUNT;j++){
   float rate,w,h,embed,off;
   if(fscanf(f,"%f %f %f %f %f",&rate,&w,&h,&embed,&off)!=5)break;
   slbm_cityMeshRate[b][j]=slterrain_clamp(rate,0.f,5.f);
   slbm_cityMeshWidth[b][j]=slterrain_clamp(w,.01f,8.f);
   slbm_cityMeshHeight[b][j]=slterrain_clamp(h,.01f,8.f);
   slbm_cityMeshEmbed[b][j]=slterrain_clamp(embed,-2.f,2.f);
   slbm_cityMeshOffset[b][j]=slterrain_clamp(off,-3.f,3.f);
  }
 }
 fclose(f);
}
static void slbm_v349Save_write(FILE *f){
fprintf(f,"SLBIOME349\n%d %.5f %.5f %d\n",slbm_previewHour,slbm_globalSunMoonScale,slbm_globalCloudScale,slbm_city2Chunks);
 for(int b=0;b<SLBM_COUNT;b++){
  fprintf(f,"%d %.5f\n",slbm_celestialChoice[b],slbm_cloudHeightRandom[b]);
  for(int j=0;j<SLNEW_LAYER_COUNT;j++)fprintf(f,"%.5f %.5f\n",slbm_bgLayerWidth[b][j],slbm_bgLayerHeight[b][j]);
  for(int j=0;j<SLNEW_CITY_EDIT_COUNT;j++)fprintf(f,"%.5f %.5f %.5f %.5f %.5f\n",
   slbm_cityMeshRate[b][j],slbm_cityMeshWidth[b][j],slbm_cityMeshHeight[b][j],slbm_cityMeshEmbed[b][j],slbm_cityMeshOffset[b][j]);
 }
}
static void slbm_v348Defaults(void){
 for(int b=0;b<SLBM_COUNT;b++){
  slbm_celestialMode[b]=0;
  slbm_celestialBottom[b]=.72f;
  slbm_celestialTop[b]=1.97f;
 }
}
static void slbm_v348Load(void){
 slbm_v348Defaults();
 FILE *f=slbiome_open("biomes_v348_settings.txt");
 if(!f)return;
 char magic[24]={0};
 if(fscanf(f,"%23s",magic)!=1||strcmp(magic,"SLBIOME348")){fclose(f);return;}
 for(int b=0;b<SLBM_COUNT;b++){
  int mode=0;float bottom=.72f,top=1.97f;
  if(fscanf(f,"%d %f %f",&mode,&bottom,&top)!=3)break;
  slbm_celestialMode[b]=mode<0?0:(mode>2?2:mode);
  slbm_celestialBottom[b]=slterrain_clamp(bottom,-2.f,3.f);
  slbm_celestialTop[b]=slterrain_clamp(top,-2.f,4.f);
 }
 fclose(f);
}
static void slbm_v348Save_write(FILE *f){
fprintf(f,"SLBIOME348\n");
 for(int b=0;b<SLBM_COUNT;b++)
  fprintf(f,"%d %.5f %.5f\n",slbm_celestialMode[b],slbm_celestialBottom[b],slbm_celestialTop[b]);
}
static unsigned slbm_bgCycleSeed=1u;
static bool slbm_v347Initialized=false;
static void slbm_v347Defaults(void){
 if(slbm_v347Initialized)return;
 slbm_v347Initialized=true;
 for(int b=0;b<SLBM_COUNT;b++){
  slbm_cylinderWidth[b]=1.f;slbm_outerFalloff[b]=0.f;slbm_edgeMargin[b]=0.f;
  slbm_particleFarRatio[b]=1.f;
  slbm_groundedCount[b]=0;
  slbm_bgEnabled[b]=b!=SLBM_UNDERWATER;slbm_topEnabled[b]=b!=SLBM_UNDERWATER;
  slbm_cloudEnabled[b]=false;slbm_bgScale[b]=1.f;slbm_bgShift[b]=0.f;slbm_topScale[b]=1.f;
  slbm_topStart[b]=2.4f;slbm_topEnd[b]=2.4f;slbm_cloudHeight[b]=1.42f;
  slbm_cityCrossChance[b]=.18f;slbm_cityDensity[b]=.65f;
 }
}
static void slbm_v347Load(void){
 slbm_v347Defaults();
 FILE *f=slbiome_open("biomes_v347_settings.txt");if(!f)return;
 char tag[24]={0};if(fscanf(f,"%23s",tag)!=1||strcmp(tag,"SLBIOME347")){fclose(f);return;}
 for(int b=0;b<SLBM_COUNT;b++){
  int ground,bg,top,cloud;float w,outer,margin,ratio,scale,shift,ts,starts,ends,ch,cross,density;
  if(fscanf(f,"%f %f %f %f %d %d %d %d %f %f %f %f %f %f %f %f",
   &w,&outer,&margin,&ratio,&ground,&bg,&top,&cloud,&scale,&shift,&ts,&starts,&ends,&ch,&cross,&density)!=16)break;
  slbm_cylinderWidth[b]=slterrain_clamp(w,.8f,2.5f);slbm_outerFalloff[b]=slterrain_clamp(outer,0.f,1.f);
  slbm_edgeMargin[b]=slterrain_clamp(margin,0.f,.5f);slbm_particleFarRatio[b]=slterrain_clamp(ratio,.10f,2.f);
  slbm_groundedCount[b]=ground<0?0:(ground>35?35:ground);
  slbm_bgEnabled[b]=bg!=0;slbm_topEnabled[b]=top!=0;slbm_cloudEnabled[b]=cloud!=0;
  slbm_bgScale[b]=slterrain_clamp(scale,.25f,4.f);slbm_bgShift[b]=slterrain_clamp(shift,-2.f,2.f);
  slbm_topScale[b]=slterrain_clamp(ts,.25f,4.f);slbm_topStart[b]=slterrain_clamp(starts,-2.f,3.f);
  slbm_topEnd[b]=slterrain_clamp(ends,-2.f,3.f);slbm_cloudHeight[b]=slterrain_clamp(ch,.35f,2.5f);
  slbm_cityCrossChance[b]=slterrain_clamp(cross,0.f,1.f);slbm_cityDensity[b]=slterrain_clamp(density,0.f,2.f);
 }
 fclose(f);
}
static void slbm_v347Save_write(FILE *f){
fprintf(f,"SLBIOME347\n");
 for(int b=0;b<SLBM_COUNT;b++)fprintf(f,"%.5f %.5f %.5f %.5f %d %d %d %d %.5f %.5f %.5f %.5f %.5f %.5f %.5f %.5f\n",
  slbm_cylinderWidth[b],slbm_outerFalloff[b],slbm_edgeMargin[b],slbm_particleFarRatio[b],slbm_groundedCount[b],slbm_bgEnabled[b],slbm_topEnabled[b],slbm_cloudEnabled[b],slbm_bgScale[b],slbm_bgShift[b],slbm_topScale[b],slbm_topStart[b],slbm_topEnd[b],slbm_cloudHeight[b],slbm_cityCrossChance[b],slbm_cityDensity[b]);
}

static void slbm_v345Load(void){
 FILE *f=slbiome_open("biomes_v345_settings.txt");
 if(!f)return;
 char tag[24]={0};float value=0.f;
 if(fscanf(f,"%23s %f",tag,&value)==2&&!strcmp(tag,"SLBIOME345"))
  slbm_particleBoxCameraOffset=slterrain_clamp(value,-1.50f,1.50f);
 fclose(f);
}
static void slbm_v345Save_write(FILE *f){
fprintf(f,"SLBIOME345\n%.5f\n",slbm_particleBoxCameraOffset);
}
static void slbm_v343Load(void){
 FILE *f=slbiome_open("biomes_v343_settings.txt");if(!f)return;
 char magic[20]={0};if(fscanf(f,"%19s",magic)!=1||strcmp(magic,"SLBIOME343")){fclose(f);return;}
 for(int i=0;i<SLBM_COUNT;i++){
  int on,mirror;float w,h,x,y,embed,cover,dist;
  if(fscanf(f,"%d %d %f %f %f %f %f %f %f",&on,&mirror,&w,&h,&x,&y,&embed,&cover,&dist)!=9)break;
  slbm_edgeEnabled[i]=on!=0;slbm_edgeMirror[i]=mirror!=0;
  slbm_edgeWidth[i]=slterrain_clamp(w,.01f,1000.f);slbm_edgeHeight[i]=slterrain_clamp(h,.01f,1000.f);
  slbm_edgeX[i]=slterrain_clamp(x,-4.f,4.f);slbm_edgeY[i]=slterrain_clamp(y,-4.f,4.f);
  slbm_edgeEmbed[i]=slterrain_clamp(embed,-4.f,4.f);slbm_edgeCoverage[i]=slterrain_clamp(cover,0.f,1.f);
  slbm_edgeDistance[i]=slterrain_clamp(dist,0.f,4.f);
 }
 fclose(f);
}
static void slbm_v343Save_write(FILE *f){
fprintf(f,"SLBIOME343\n");
 for(int i=0;i<SLBM_COUNT;i++)fprintf(f,"%d %d %.5f %.5f %.5f %.5f %.5f %.5f %.5f\n",
  slbm_edgeEnabled[i],slbm_edgeMirror[i],slbm_edgeWidth[i],slbm_edgeHeight[i],slbm_edgeX[i],
  slbm_edgeY[i],slbm_edgeEmbed[i],slbm_edgeCoverage[i],slbm_edgeDistance[i]);
}
static void slbm_v34Defaults(void){
 if(slbm_emitReady)return;
 slbm_emitReady=true;
 static const float every[SLBM_WEATHER]={.13f,.33f,.30f,.38f,.48f,.20f};
 static const float life[SLBM_WEATHER]={3.5f,6.f,6.f,8.f,7.f,6.f};
 for(int b=0;b<SLBM_COUNT;b++)for(int k=0;k<SLBM_WEATHER;k++){
  slbm_spawnCount[b][k]=(k==SLBM_RAIN?2:1);slbm_spawnEvery[b][k]=every[k];slbm_lifeSeconds[b][k]=life[k];
 }
}
static void slbm_v34Load(void){
 slbm_v34Defaults();
 FILE *f=slbiome_open("biomes_v34_settings.txt");if(!f)return;
 char tag[24]={0};if(fscanf(f,"%23s",tag)!=1||strcmp(tag,"SLBIOME34")){fclose(f);return;}
 int box;float fs,fd,fade;
 if(fscanf(f,"%d %f %f %f",&box,&fs,&fd,&fade)==4){
  slbm_wireBox=box!=0;slbm_fishSize=slterrain_clamp(fs,.1f,30.f);
  slbm_fishDensity=slterrain_clamp(fd,0.f,10.f);slbm_planeFadeSeconds=slterrain_clamp(fade,0.f,5.f);
 }
 for(int b=0;b<SLBM_COUNT;b++)for(int k=0;k<SLBM_WEATHER;k++){
  int count;float every,life;
  if(fscanf(f,"%d %f %f",&count,&every,&life)!=3){fclose(f);return;}
  slbm_spawnCount[b][k]=count<0?0:count>30?30:count;
  slbm_spawnEvery[b][k]=slterrain_clamp(every,.02f,30.f);
  slbm_lifeSeconds[b][k]=slterrain_clamp(life,.1f,60.f);
 }
 fclose(f);
}
static void slbm_v34Save_write(FILE *f){
fprintf(f,"SLBIOME34\n%d %.5f %.5f %.5f\n",slbm_wireBox?1:0,slbm_fishSize,slbm_fishDensity,slbm_planeFadeSeconds);
 for(int b=0;b<SLBM_COUNT;b++)for(int k=0;k<SLBM_WEATHER;k++)
  fprintf(f,"%d %.5f %.5f\n",slbm_spawnCount[b][k],slbm_spawnEvery[b][k],slbm_lifeSeconds[b][k]);
}

static void slbm_v32Load(void){
 FILE *f=slbiome_open("biomes_v32_settings.txt");if(!f)return;
 char tag[24]={0};
 if(fscanf(f,"%23s",tag)==1 && !strcmp(tag,"SLBIOME32")){
  /* Each section is a row, not a fixed count of 11 values. Old files
     have nine counts; parse only the values physically on that row. */
  char row[256];int c;
  do {c=fgetc(f);}while(c==' '||c=='\r'||c=='\n'||c=='\t');
  if(c!=EOF)ungetc(c,f);
  if(fgets(row,sizeof(row),f)){
   char *at=row;
   for(int i=0;i<SLBM_COUNT;i++){
    char *end=NULL;long number=strtol(at,&end,10);if(at==end)break;
    if(number>=16&&number<=64&&number%8==0)slbm_planeCount[i]=(int)number;
    at=end;
   }
  }
  if(fgets(row,sizeof(row),f)){
   float bottom,top,width,near,far,life;
   if(sscanf(row,"%f %f %f %f %f %f",&bottom,&top,&width,&near,&far,&life)==6){
    slbm_particleBoxBottom=slterrain_clamp(bottom,.15f,1.5f);
    slbm_particleBoxTop=slterrain_clamp(top,slbm_particleBoxBottom+.10f,2.5f);
    slbm_particleBoxHalfWidth=slterrain_clamp(width,.25f,1.2f);
    slbm_particleBoxNear=slterrain_clamp(near,0.f,.90f);
    slbm_particleBoxFar=slterrain_clamp(far,slbm_particleBoxNear+.05f,1.5f);
    slbm_particleLifetime=slterrain_clamp(life,.20f,5.f);
   }
  }
 }
 fclose(f);
}
static void slbm_v32Save_write(FILE *f){
fprintf(f,"SLBIOME32\n");
 for(int i=0;i<SLBM_COUNT;i++)fprintf(f,"%d%c",slbm_planeCount[i],i==SLBM_COUNT-1?'\n':' ');
 fprintf(f,"%.5f %.5f %.5f %.5f %.5f %.5f\n",slbm_particleBoxBottom,slbm_particleBoxTop,slbm_particleBoxHalfWidth,slbm_particleBoxNear,slbm_particleBoxFar,slbm_particleLifetime);
}

static void slbm_v31Load(void){
 FILE *f=slbiome_open("biomes_v31_settings.txt");
 if(!f)return;
 char tag[24]={0};
 if(fscanf(f,"%23s",tag)==1 && !strcmp(tag,"SLBIOME31")){
  for(int b=0;b<SLBM_COUNT;b++){int v;if(fscanf(f,"%d",&v)!=1)break;slbm_bankFollow[b]=v!=0;}
 }
 fclose(f);
}
static void slbm_v31Save_write(FILE *f){
fprintf(f,"SLBIOME31\n");
 for(int b=0;b<SLBM_COUNT;b++)fprintf(f,"%d\n",slbm_bankFollow[b]);
}

#define SLBM_POOL_SLOTS 12
/* Local GLTF mesh indices, not rendered scene hierarchy positions. */
static const signed char slbm_pools[SLBM_COUNT][SLBM_CLASSES][SLBM_POOL_SLOTS]={
 /* Desert keeps its previous tuned meshes and reliable slot recycling. */
 { {-1},{-1},{-1},{-1},{-1},{-1} },
 /* Volcano: both cliffs, tall + small trees, shrubs, shared Sav Rock. */
 { {29,-1},{28,30,-1},{25,26,27,-1},{39,-1},{-1},{-1} },
 /* Savannah has no standing edge wall. */
 { {-1},{36,37,38,-1},{35,-1},{39,-1},{-1},{-1} },
 /* Autumn inherits trees but excludes forest flowers. */
 { {64,-1},{52,53,54,59,60,61,62,63,64,-1},{62,64,-1},{39,-1},{-1},{-1} },
 /* Mountain: forest objects with a river and rugged terrain. */
 { {52,53,-1},{52,53,54,59,60,61,62,63,64,-1},{62,64,-1},{39,-1},{-1},{55,56,57,58,-1} },
 /* Jungle foliage forms its own class. Names come from user's top-down order. */
 { {40,-1},{40,48,49,50,-1},{41,47,-1},{39,-1},{42,43,44,45,46,51,-1},{-1} },
 /* Forest. */
 { {61,-1},{52,53,54,59,60,61,62,63,64,-1},{62,64,-1},{39,-1},{-1},{55,56,57,58,-1} },
 /* Snow: occasional forest pine. */
 { {66,67,-1},{68,68,68,68,53,60,-1},{-1},{65,-1},{-1},{-1} },
 /* Underwater: unique coral (76) is only spawned by rare 30s event. */
 { {69,-1},{70,74,-1},{71,72,73,75,-1},{65,-1},{-1},{-1} },
 /* City palettes now have their own playable biomes: existing forest trees. */
 { {-1},{59,61,64,-1},{-1},{39,-1},{-1},{-1} },
 { {-1},{59,61,64,-1},{-1},{39,-1},{-1},{-1} }
};

static const char *slbm_meshNames[SLBM_MESH_COUNT]={
 "Cactus for reference",
 "School of FIsh",
 "Jellyfish",
 "Fish 1",
 "Fish 2",
 "Alt Bubble",
 "Main Bubble",
 "Tumbleweed Particle",
 "Jungle Leaf Particle",
 "Jungle Flower Particle",
 "Rain Splash Particle",
 "Rain Particle",
 "Snowflake Particle",
 "Snowflake Far Away Particle",
 "Circular Snow Particle",
 "Flower 4 Particle",
 "Flower 3 Particle",
 "Flower 2 Particle",
 "Flower 1 Particle",
 "City Skyline Back",
 "City Skyline Mid",
 "City Skyline Front",
 "Mountain Skyline",
 "Volc Skyline",
 "Volc Cliff",
 "Volc Shrub 1",
 "Volc Shrub 2",
 "Volc Shrub 3",
 "Volc Tree",
 "Volc Cliff 2",
 "Tall Volc Tree",
 "Cloud 1",
 "Cloud 2",
 "Cloud 3",
 "Cloud 4",
 "Sav Shrub",
 "Sav Tree",
 "Sav Tree 2",
 "Sav Tree 3",
 "Sav Rock",
 "Jungle Tree",
 "Jungle Shrub 1",
 "Jungle Leaf 1",
 "Jungle Leaf 2",
 "Jungle Leaf 3",
 "Jungle Leaf 4",
 "Jungle Leaf 5",
 "Jungle Shrub 2",
 "Palm Tree 1",
 "Palm Tree 2",
 "Small Palm Tree 1",
 "Palm Frond",
 "Tall Oak Tree",
 "Tall Pine",
 "Tall Birch",
 "Flower 1",
 "Flower 2",
 "Flower 3",
 "Flower 4",
 "Oak Tree",
 "Pine Tree",
 "Birth Tree",
 "Skinny Oak Tree",
 "Medium Birch Tree",
 "Medium Oak Tree",
 "Frozen Rock",
 "Ice Cliff 1",
 "Ice Cliff 2",
 "Frozen Tree",
 "Underwater Cliff",
 "Lillipad",
 "Coral 1",
 "Coral 2",
 "Coral 3",
 "Seaweed",
 "Coral 4",
 "Unique Coral"
};
static int slbm_meshEditorSelected=0,slbm_meshEditorMesh=0,slbm_biomeEditorSelected=0,slbm_desertEditorSelected=0;
static int slbm_targetVisible=65,slbm_depthGradient=true,slbm_visibleLast=0;
static bool slbm_v30Initialized=false;
static void slbm_v30Defaults(void){
 if(slbm_v30Initialized)return;
 slbm_v30Initialized=true;
 for(int b=0;b<SLBM_COUNT;b++){
  slbm_biomeDensity[b]=1.f;slbm_biomeCliffOffset[b]=.35f;slbm_biomeEmbed[b]=.05f;
  for(int i=0;i<SLBM_MESH_COUNT;i++){
   slbm_meshRate[b][i]=1.f;slbm_meshWidthScale[b][i]=1.f;
   slbm_meshHeightScale[b][i]=1.f;slbm_meshEmbed[b][i]=0.f;slbm_meshOffset[b][i]=0.f;
  }
 }
}
static bool slbm_raining(void){return slbm_rainMode[slbm_current]==1 ||
 (slbm_rainMode[slbm_current]==0 && slbm_rainActive);}
static void slbm_v30Load(void){
 slbm_v30Defaults();
 FILE *f=slbiome_open("biomes_v30_settings.txt");if(!f)return;
 char magic[24]={0};if(fscanf(f,"%23s",magic)!=1 || strcmp(magic,"SLBIOME30")){fclose(f);return;}
 int target,depth;
 if(fscanf(f,"%d %d",&target,&depth)==2){slbm_targetVisible=target<0?0:(target>150?150:target);slbm_depthGradient=depth!=0;}
 for(int b=0;b<SLBM_COUNT;b++){
  float dense,cliff,embed;int match,rain;
  if(fscanf(f,"%f %f %f %d %d",&dense,&cliff,&embed,&match,&rain)!=5)break;
  slbm_biomeDensity[b]=slterrain_clamp(dense,0.f,10.f);
  slbm_biomeCliffOffset[b]=slterrain_clamp(cliff,0.f,3.f);
  slbm_biomeEmbed[b]=slterrain_clamp(embed,-1.f,1.f);
  slbm_centerMatch[b]=match!=0;
  slbm_rainMode[b]=rain<0?0:rain>2?2:rain;
  for(int i=0;i<SLBM_MESH_COUNT;i++){
   float rate,width,height,em,off;
   if(fscanf(f,"%f %f %f %f %f",&rate,&width,&height,&em,&off)!=5){fclose(f);return;}
   slbm_meshRate[b][i]=slterrain_clamp(rate,0.f,20.f);
   slbm_meshWidthScale[b][i]=slterrain_clamp(width,.01f,100000.f);
   slbm_meshHeightScale[b][i]=slterrain_clamp(height,.01f,100000.f);
   slbm_meshEmbed[b][i]=slterrain_clamp(em,-1.f,1.f);
   slbm_meshOffset[b][i]=slterrain_clamp(off,-2.f,2.f);
  }
 }
 fclose(f);
}
static void slbm_v30Save_write(FILE *f){
fprintf(f,"SLBIOME30\n%d %d\n",slbm_targetVisible,slbm_depthGradient);
 for(int b=0;b<SLBM_COUNT;b++){
  fprintf(f,"%.5f %.5f %.5f %d %d\n",slbm_biomeDensity[b],slbm_biomeCliffOffset[b],slbm_biomeEmbed[b],slbm_centerMatch[b],slbm_rainMode[b]);
  for(int i=0;i<SLBM_MESH_COUNT;i++)fprintf(f,"%.5f %.5f %.5f %.5f %.5f\n",slbm_meshRate[b][i],slbm_meshWidthScale[b][i],slbm_meshHeightScale[b][i],slbm_meshEmbed[b][i],slbm_meshOffset[b][i]);
 }
}
static unsigned slbm_random=0xB06D47u;
static unsigned slbm_rng(void){slbm_random^=slbm_random<<13;slbm_random^=slbm_random>>17;slbm_random^=slbm_random<<5;return slbm_random;}
static float slbm_rand(void){return (float)(slbm_rng()&65535u)/65536.f;}
static float slbm_smooth(float t){t=slterrain_clamp(t,0.f,1.f);return t*t*(3.f-2.f*t);}
static float slbm_lerp(float a,float b,float t){return a+(b-a)*t;}
static void slbm_roll(int b,int *pal,bool *road){
 int base=slbm_defaultPalette[b];
 if(slbm_altColors && slbm_rand()<slbm_altChance){int roll=(int)(slbm_rng()%10u);if(roll>=base)roll++;*pal=roll;}
 else *pal=base;
 *road=slbm_rand()<slbm_preset[b].roadChance;
}
static int slbm_pickNext(int previous){int r=(int)(slbm_rng()%(SLBM_COUNT-1));return r>=previous?r+1:r;}
static void slbm_load(void){
 if(slbm_loaded)return;
 slbm_loaded=true;
 slbm_v30Load();slbm_v31Load();slbm_v32Load();slbm_v34Load();slbm_v343Load();slbm_v345Load();slbm_v346Load();slbm_v347Load();slbm_v348Load();slbm_v349Load();slbm_v350Load();
 FILE *f=slbiome_open("biomes_settings.txt");if(!f)return;
 char magic[20]={0};if(fscanf(f,"%19s",magic)!=1 || (strcmp(magic,"SLBIOME1")&&strcmp(magic,"SLBIOME2"))){fclose(f);return;}
 /* Legacy files have nine biome preset records followed by global weather
    fields; do not accidentally consume those globals as City 1/2 records. */
 const int presetRecords=!strcmp(magic,"SLBIOME2")?SLBM_COUNT:9;
 int a,t,c,rev;float cycle,duration,pct;
 if(fscanf(f,"%d %d %d %d %f %f %f",&a,&t,&c,&rev,&cycle,&duration,&pct)==7){
  slbm_auto=a!=0;slbm_transitions=t!=0;slbm_altColors=c!=0;slbm_reverseGradient=rev!=0;
  slbm_cycleSeconds=slterrain_clamp(cycle,10.f,300.f);
  slbm_transitionSeconds=slterrain_clamp(duration,1.f,120.f);
  slbm_altChance=slterrain_clamp(pct,0.f,1.f);
 }
 for(int b=0;b<presetRecords;b++){
  SLBiomePreset *p=&slbm_preset[b];float mi,ma,ro,fa,w,no,ch,rc;int mat;
  if(fscanf(f,"%f %f %f %f %f %f %f %d %f",&mi,&ma,&ro,&fa,&w,&no,&ch,&mat,&rc)!=9)break;
  p->minHeight=slterrain_clamp(mi,0.f,1.f);p->maxHeight=slterrain_clamp(ma,p->minHeight,.9f);
  p->roughness=slterrain_clamp(ro,0.f,1.f);p->falloff=slterrain_clamp(fa,0.f,.4f);
  p->centerWidth=slterrain_clamp(w,0.f,2.f);p->widthNoise=slterrain_clamp(no,0.f,1.f);
  p->roadChance=slterrain_clamp(ch,0.f,1.f);p->centerType=mat>=0&&mat<=2?mat:0;
  p->rainChance=slterrain_clamp(rc,0.f,1.f);
  for(int k=0;k<SLBM_CLASSES;k++)if(fscanf(f,"%f",&ch)==1)p->chance[k]=slterrain_clamp(ch,0.f,5.f);
  for(int k=0;k<SLBM_CLASSES;k++)if(fscanf(f,"%f",&ch)==1)p->scale[k]=slterrain_clamp(ch,.01f,1000.f);
  for(int k=0;k<SLBM_WEATHER;k++)if(fscanf(f,"%f",&ch)==1)p->weather[k]=slterrain_clamp(ch,0.f,4.f);
 }
 float wd,tr;int maxp,verts;
 if(fscanf(f," %f %f %d %d",&wd,&tr,&maxp,&verts)==4){
  slbm_wind=slterrain_clamp(wd,-1.f,1.f);
  slbm_turbulence=slterrain_clamp(tr,0.f,1.f);
  if(maxp>=4&&maxp<=150)slbm_maxParticles=maxp;
  if(verts>=4000&&verts<=28000)slbm_vertexLimit=verts;
 }
 int autoSize,extended;float fish,jelly;
 if(fscanf(f," %d %d %f %f",&autoSize,&extended,&fish,&jelly)==4){
  slbm_autoMeshSize=autoSize!=0;slbm_extendedScale=extended!=0;
  slbm_fishHeight=slterrain_clamp(fish,.01f,2.f);slbm_jellyHeight=slterrain_clamp(jelly,.01f,2.f);
 }
 fclose(f);
}
static void slbm_save_write(FILE *f){
fprintf(f,"SLBIOME2\n%d %d %d %d %.4f %.4f %.4f\n",slbm_auto,slbm_transitions,slbm_altColors,slbm_reverseGradient,slbm_cycleSeconds,slbm_transitionSeconds,slbm_altChance);
 for(int b=0;b<SLBM_COUNT;b++){
  SLBiomePreset *p=&slbm_preset[b];
  fprintf(f,"%.5f %.5f %.5f %.5f %.5f %.5f %.5f %d %.5f",p->minHeight,p->maxHeight,p->roughness,p->falloff,p->centerWidth,p->widthNoise,p->roadChance,p->centerType,p->rainChance);
  for(int k=0;k<SLBM_CLASSES;k++)fprintf(f," %.5f",p->chance[k]);
  for(int k=0;k<SLBM_CLASSES;k++)fprintf(f," %.5f",p->scale[k]);
  for(int k=0;k<SLBM_WEATHER;k++)fprintf(f," %.5f",p->weather[k]);
  fputc('\n',f);
 }
 fprintf(f,"%.5f %.5f %d %d\n",slbm_wind,slbm_turbulence,slbm_maxParticles,slbm_vertexLimit);
 fprintf(f,"%d %d %.5f %.5f\n",slbm_autoMeshSize,slbm_extendedScale,slbm_fishHeight,slbm_jellyHeight);
}
static void slbm_save(void){
 if(!slbm_loaded)return;
 FILE *f=slsettings_begin(SL_BIOME_PACK);if(!f)return;
 fputs("SLBIOMEPACK1\n",f);
 fprintf(f,"@SLSECTION biomes_v346_settings.txt\n");
 slbm_v346Save_write(f);
 fprintf(f,"@SLSECTION biomes_v351_settings.txt\n");
 slbm_v350Save_write(f);
 fprintf(f,"@SLSECTION biomes_v349_settings.txt\n");
 slbm_v349Save_write(f);
 fprintf(f,"@SLSECTION biomes_v348_settings.txt\n");
 slbm_v348Save_write(f);
 fprintf(f,"@SLSECTION biomes_v347_settings.txt\n");
 slbm_v347Save_write(f);
 fprintf(f,"@SLSECTION biomes_v345_settings.txt\n");
 slbm_v345Save_write(f);
 fprintf(f,"@SLSECTION biomes_v343_settings.txt\n");
 slbm_v343Save_write(f);
 fprintf(f,"@SLSECTION biomes_v34_settings.txt\n");
 slbm_v34Save_write(f);
 fprintf(f,"@SLSECTION biomes_v32_settings.txt\n");
 slbm_v32Save_write(f);
 fprintf(f,"@SLSECTION biomes_v31_settings.txt\n");
 slbm_v31Save_write(f);
 fprintf(f,"@SLSECTION biomes_v30_settings.txt\n");
 slbm_v30Save_write(f);
 fprintf(f,"@SLSECTION biomes_settings.txt\n");
 slbm_save_write(f);
 fputs("@SLEND\n",f);
 slsettings_finish(f,SL_BIOME_PACK);
}
static void slbm_select(int b){
 if(b<0||b>=SLBM_COUNT)return;
 slbm_prev=slbm_current;slbm_prevPal=slbm_currentPal;slbm_prevRoad=slbm_currentRoad;
 slbm_bgCycleSeed++;
 slbm_current=b;slbm_roll(b,&slbm_currentPal,&slbm_currentRoad);
 slbm_future=-1;slbm_elapsed=0.f;slbm_rainActive=slbm_rand()<slbm_preset[b].rainChance;
 /* Height noise persists across biome changes so it cannot snap. */
}
static void slbm_force(void){
 slbm_future=slbm_pickNext(slbm_current);slbm_roll(slbm_future,&slbm_futurePal,&slbm_futureRoad);
 slbm_elapsed=slbm_transitions?slbm_cycleSeconds-fminf(slbm_transitionSeconds,slbm_cycleSeconds*.45f):slbm_cycleSeconds;
}
static void slbm_tick(void){
 slbm_load();
 u64 now=osGetTime();
 if(!slbm_started){
  slbm_random^=(unsigned)now^(unsigned)(now>>15);if(!slbm_random)slbm_random=0xB06D47u;
  slbm_current=(int)(slbm_rng()%SLBM_COUNT);slbm_prev=slbm_current;
  slbm_roll(slbm_current,&slbm_currentPal,&slbm_currentRoad);
  slbm_prevPal=slbm_currentPal;slbm_prevRoad=slbm_currentRoad;
  slbm_rainActive=slbm_rand()<slbm_preset[slbm_current].rainChance;
  slbm_started=true;slbm_elapsed=0.f;slterrainInvalidate();
 }
 slbm_delta=slbm_lastMs?slterrain_clamp((float)(now-slbm_lastMs)/1000.f,0.f,.075f):.016f;
 slbm_lastMs=now;
 if(!sl3d_paused)slbm_elapsed+=slbm_delta;
 if(slbm_elapsed>=slbm_cycleSeconds && (slbm_auto||slbm_future>=0)){
  bool prepared=slbm_future>=0;
  int next=prepared?slbm_future:slbm_pickNext(slbm_current);
  int palette=slbm_futurePal;bool center=slbm_futureRoad;
  slbm_select(next);
  /* Preserve the exact next palette/road selected at the start of outro.
     Re-rolling here would make colors and terrain jump at 90 seconds. */
  if(prepared){slbm_currentPal=palette;slbm_currentRoad=center;}
 }
 slbm_from=slbm_to=slbm_current;slbm_fromPal=slbm_toPal=slbm_currentPal;
 slbm_fromRoad=slbm_toRoad=slbm_currentRoad;slbm_mix=0.f;slbm_objects=1.f;
 if(slbm_transitions){
  float transition=slbm_transitionSeconds; if(transition>slbm_cycleSeconds*.45f)transition=slbm_cycleSeconds*.45f;
  if(slbm_elapsed<transition)slbm_objects=slbm_smooth(slbm_elapsed/transition);
  else if((slbm_auto||slbm_future>=0) && slbm_elapsed>=slbm_cycleSeconds-transition){
   if(slbm_future<0){slbm_future=slbm_pickNext(slbm_current);slbm_roll(slbm_future,&slbm_futurePal,&slbm_futureRoad);}
   float t=slbm_smooth((slbm_elapsed-(slbm_cycleSeconds-transition))/transition);
   slbm_from=slbm_current;slbm_to=slbm_future;slbm_fromPal=slbm_currentPal;slbm_toPal=slbm_futurePal;
   slbm_fromRoad=slbm_currentRoad;slbm_toRoad=slbm_futureRoad;slbm_mix=t;slbm_objects=1.f-t;
  }
 }
}
static float slbm_param(float a,float b){return slbm_lerp(a,b,slbm_mix);}
static float slbm_minHeight(void){return slbm_param(slbm_preset[slbm_from].minHeight,slbm_preset[slbm_to].minHeight);}
static float slbm_maxHeight(void){return slbm_param(slbm_preset[slbm_from].maxHeight,slbm_preset[slbm_to].maxHeight);}
static float slbm_roughness(void){return slbm_param(slbm_preset[slbm_from].roughness,slbm_preset[slbm_to].roughness);}
static float slbm_falloff(void){return slbm_param(slbm_preset[slbm_from].falloff,slbm_preset[slbm_to].falloff);}
static float slbm_widthNoise(void){return slbm_param(slbm_preset[slbm_from].widthNoise,slbm_preset[slbm_to].widthNoise);}
static float slbm_targetWidth(int b,bool hasRoad){return hasRoad?slbm_preset[b].centerWidth:0.f;}
static float slbm_centerWidth(void){return slbm_param(slbm_targetWidth(slbm_from,slbm_fromRoad),slbm_targetWidth(slbm_to,slbm_toRoad));}
static float slbm_edgeAt(float angle){
 float w=slterrain_roadWidth*slbm_centerWidth();
 float noise=slbm_widthNoise();
 if(noise>0.f){float x=angle*6.f;float shaped=.65f*sinf(x)+.35f*sinf(x*2.3f+1.8f);w*=fmaxf(.03f,1.f+shaped*noise);}
 return slterrain_clamp(w,0.f,.75f);
}
static void slbm_rgbAt(int stop,float *r,float *g,float *b){
 int p=slbm_fromPal,q=slbm_toPal;
 *r=slbm_lerp(slbm_palettes[p][stop][0],slbm_palettes[q][stop][0],slbm_mix);
 *g=slbm_lerp(slbm_palettes[p][stop][1],slbm_palettes[q][stop][1],slbm_mix);
 *b=slbm_lerp(slbm_palettes[p][stop][2],slbm_palettes[q][stop][2],slbm_mix);
}
static u32 slbm_sky(void){float r,g,b;slbm_rgbAt(4,&r,&g,&b);return C2D_Color32((int)r,(int)g,(int)b,255);}
#endif
