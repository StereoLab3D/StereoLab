#!/usr/bin/env python3
"""Exercise actual Datamosh decoding, timing, privacy and lattice geometry using desktop libjpeg."""
from pathlib import Path
import subprocess,tempfile
from PIL import Image
root=Path(__file__).resolve().parents[1]
code=r'''
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <math.h>
#include <setjmp.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include <jpeglib.h>
typedef uint64_t u64;typedef uint32_t u32;
#define PHOTO_PATH_LEN 192
#define HIDDEN_HASH_CAP 20000
#define HIDDEN_FILE "hidden.bin"
#define DM_CACHE_FILE "wallpaper.sbs"
static int thumbCacheMode=1;
typedef struct {char stem[192],mpo[192],jpg[192],videoRight[192];bool isVideo,hasMpo,hasJpg;long long mpoMtime,jpgMtime;} Photo;
static Photo catalog[80],*photos=catalog;static int photoCount=3;static bool galleryInventoryReady=true;
static bool hiddenIsListed(int i){return i==2;}
static const char*extension(const char*p){const char*s=strrchr(p,'.');return s?s:"";}
static int compareHash(const void*a,const void*b){unsigned x=*(const unsigned*)a,y=*(const unsigned*)b;return x<y?-1:x>y;}
static bool hasHash(const unsigned*a,int n,unsigned h){return bsearch(&h,a,n,sizeof *a,compareHash)!=NULL;}
struct JpegError{struct jpeg_error_mgr pub;jmp_buf jump;};static void jpegFail(j_common_ptr c){longjmp(((struct JpegError*)c->err)->jump,1);}
typedef struct{void*data;} C3D_Tex;
#define GPU_RGBA8 0
#define GPU_NEAREST 0
static bool C3D_TexInit(C3D_Tex*t,int w,int h,int fmt){(void)fmt;return (t->data=calloc(w*h,4))!=NULL;}
static void C3D_TexDelete(C3D_Tex*t){free(t->data);t->data=NULL;}
#define C3D_TexSetFilter(...) ((void)0)
#define C3D_TexFlush(...) ((void)0)
typedef struct{unsigned short w,h;float l,t,r,b;}Tex3DS_SubTexture;typedef struct{C3D_Tex*tex;const Tex3DS_SubTexture*sub;} C2D_Image;
typedef struct {u32 color;float blend;} C2D_ImageTint;static void C2D_PlainImageTint(C2D_ImageTint*t,u32 c,float b){t->color=c;t->blend=b;}
static int imageCalls,lineCalls,triangleCalls;static void C2D_DrawImageAt(C2D_Image im,float x,float y,float z,void*t,float sx,float sy){(void)x;(void)y;(void)z;(void)t;assert(im.tex->data&&((im.sub->w==160&&sx==2.5&&sy==2.5)||(im.sub->w==200&&sx>=2&&sx==sy)||(im.sub->w>=16&&im.sub->w<=112&&sx>0&&sx==sy)));imageCalls++;}
#define C2D_Color32(r,g,b,a) ((u32)(r)|((u32)(g)<<8)|((u32)(b)<<16)|((u32)(a)<<24))
static void C2D_DrawRectSolid(float x,float y,float z,float w,float h,u32 c){(void)c;assert(isfinite(x+y+z+w+h));}
#define C2D_Flush() ((void)0)
#define C3D_SetScissor(...) ((void)0)
static void C2D_DrawLine(float a,float b,u32 c,float d,float e,u32 f,float g,float h){(void)c;(void)f;(void)h;assert(isfinite(a+b+d+e+g));lineCalls++;}
static void C2D_DrawTriangle(float a,float b,u32 c,float d,float e,u32 f,float g,float h,u32 i,float j){(void)c;(void)f;(void)i;(void)j;assert(isfinite(a+b+d+e+g+h));triangleCalls++;}
static u64 now=1000;static u64 osGetTime(void){return now;}
static float slider=1;static float osGet3DSliderState(void){return slider;}
static float slsocial_flatten=1,slsocial_frameZoom=1;static bool slpng_showFrame=true;
static bool sw_fireworks=false;
static float sw_blackFade(void){return 0;}static void sw_drawBlackFade(void){}
static int dm_mode=0,dm_bands=7;static float dm_smear=.65f,dm_noise=.35f,dm_channel=.55f,dm_seconds=20;static bool dm_clip=true,dm_randomFirst=false;
static bool lf_morph=false,lf_clip=false,lf_ortho=false;static int lf_topology=0;static float lf_morphSeconds=30.f;
static int lf_mode=0,lf_style=0,lf_density=29,lf_palette=-1;static float lf_speed=.55f,lf_wave=.8f,lf_drift=.75f,lf_fresnel=1.3f,lf_wire=1.f,lf_depth=10.f;
static float dm_speed=.25f;static int dm_motion=1,dm_blockSize=4,dm_corrupt=35,sw_signalStrength=35;static bool dm_advect=true;static int dm_blockStretch=2;
static float slbm_transitionSeconds=4,slpng_logoFadeSeconds=4;
static int slbm_fromPal=0,slbm_toPal=1;static float slbm_mix=.5;static const unsigned char slbm_palettes[11][5][3]={{{10,20,30},{20,30,40},{30,40,50},{40,50,60},{50,60,70}},{{100,20,30},{20,30,40},{30,40,50},{40,50,60},{50,60,70}}};
#define SLWALLFX_LEGACY_TEST
static int wpu_qualityTier=0,dm_smearLimit=0,dm_smearBlocks=12,dm_smearInterval=3;
static int dm_smearOn=1,dm_smearQuality=0,dm_smearPermanent=0,wp_photoSeconds[2]={20,20},wp_photoFade[2]={4,4},dm_classicFade=4;
#include "slwallfx.h"
static int ob_world=0,ob_palette=-1,ob_effectivePalette=0;static unsigned ob_seed=1234;static float ob_speed=.5f,ob_depth=14,ob_interval=60;static bool ob_auto=true,ob_life=true,ob_rings=true;
static bool ob_pixel=true,ob_dither=false;static int ob_pixelSize=64;
#include "slobservatory.h"
static float slpng_logoDepth=8;
#include "slfireworks.h"
int main(void){
 strcpy(catalog[0].stem,"a");strcpy(catalog[0].mpo,"pair.mpo");catalog[0].hasMpo=true;catalog[0].mpoMtime=10;
 strcpy(catalog[1].stem,"b");strcpy(catalog[1].jpg,"other.jpg");catalog[1].hasJpg=true;catalog[1].jpgMtime=20;
 strcpy(catalog[2].stem,"secret");strcpy(catalog[2].mpo,"secret.mpo");catalog[2].hasMpo=true;catalog[2].mpoMtime=100;
 assert(dm_init()&&dm_current&&dm_fallback&&!dm_texN);assert(memcmp(dm_rgb[0][0],dm_rgb[0][1],DM_N));for(int i=0;i<150&&dm_fallback;i++){now+=33;dm_tick();}assert(dm_current&&!dm_fallback&&dm_stereo[dm_slot]&&dm_poolN==2);assert(strcmp(dm_source.path,"pair.mpo")==0);assert(memcmp(dm_rgb[dm_slot][0],dm_rgb[dm_slot][1],DM_N)!=0);dm_update(true);for(int y=0;y<DM_H;y++)for(int x=0;x<DM_W;x++){unsigned off=(((y>>3)*(DM_TW/8)+(x>>3))*64+dm_morton(x,y))*4;const uint8_t *rgb=dm_history[0]+3*(y*DM_W+x);const uint8_t *p=(const uint8_t*)dm_tex[0].data+off;assert(p[0]==255&&p[1]==rgb[2]&&p[2]==rgb[1]&&p[3]==rgb[0]);}dm_draw(false);dm_draw(true);assert(imageCalls==2);
 /* Mono renders only left; enabling stereo forces the right texture to refresh. */
 slider=0;now+=100;dm_update(true);assert(!dm_renderStereo);assert(!memcmp(dm_history[0],dm_history[1],DM_N));unsigned char rightSaved[DM_TW*DM_TH*4];memcpy(rightSaved,dm_tex[1].data,sizeof rightSaved);now+=100;dm_dirty=true;dm_update(true);assert(!memcmp(rightSaved,dm_tex[1].data,sizeof rightSaved));slider=1;dm_update(true);assert(dm_renderStereo);for(int y=0;y<DM_H;y++)for(int x=0;x<DM_W;x++){unsigned off=(((y>>3)*(DM_TW/8)+(x>>3))*64+dm_morton(x,y))*4;const uint8_t*rgb=dm_history[1]+3*(y*DM_W+x);const uint8_t*q=(const uint8_t*)dm_tex[1].data+off;assert(q[0]==255&&q[1]==rgb[2]&&q[2]==rgb[1]&&q[3]==rgb[0]);}
 for(int i=0;i<150&&!dm_pending;i++){now+=33;dm_tick();}assert(dm_pending&&!strcmp(dm_source.path,"other.jpg"));int old=dm_slot;dm_age=dm_seconds-1;for(int i=0;i<200&&dm_slot==old;i++){now+=33;dm_tick();dm_update(true);}assert(dm_slot!=old&&dm_current&&!dm_pending);
 /* Photo-only mode has ordinary crossfades, no corruption. */
 bl_blur=0;dm_setMode(true,false);dm_age=20;dm_pending=true;dm_blendAge=2;dm_dirty=true;
 for(int k=0;k<4;k++)dm_update(true);assert(dm_gpuPhotos&&dm_photoIncomingReady());int before=imageCalls;dm_draw(false);assert(imageCalls==before+2);for(int slot=0;slot<2;slot++){const uint8_t *rgb=dm_rgb[slot][0],*tex=dm_photoTexture(slot,0)->data;for(int y=0;y<DM_H;y++)for(int x=0;x<DM_W;x++){unsigned off=(((y>>3)*(DM_TW/8)+(x>>3))*64+dm_morton(x,y))*4;int j=3*(y*DM_W+x);assert(tex[off]==255&&tex[off+1]==rgb[j+2]&&tex[off+2]==rgb[j+1]&&tex[off+3]==rgb[j]);}}
 /* Only sparse colored flecks, with all pixels transparent in quiet periods. */
 dm_setMode(true,true);dm_age=12;sw_signalDensity=25;dm_dirty=true;dm_signalUpdate();int colored=0;
 for(int e=0;e<2;e++){uint8_t *d=dm_tex[e].data;for(int i=0;i<DM_TW*DM_TH;i++)if(d[i*4])colored++;}assert(colored>3000&&colored<8000);assert(dm_signalColorSlot==dm_slot);for(int j=0;j<DM_N;j+=3){const uint8_t*c=dm_rgb[dm_slot][0]+j;unsigned mx=c[0]>c[1]?c[0]:c[1];if(c[2]>mx)mx=c[2];for(int k=0;k<3;k++)assert(dm_signalColor[j+k]==22+((unsigned)c[k]*220)/(mx+24));}dm_signalDraw(false,10);dm_signalDraw(true,10);
 sw_signalMinDensity=60;sw_signalDensity=100;sw_signalOpacity=100;sw_signalStrength=100;dm_signalLastAge=-1;dm_signalChosen=true;dm_age=sw_signalFade*.25f;dm_dirty=true;now+=200;dm_signalUpdate();int low=0;for(int e=0;e<2;e++){uint8_t*d=dm_tex[e].data;for(int i=0;i<DM_TW*DM_TH;i++)low+=d[i*4]!=0;}dm_age=sw_signalDuration*.5f;dm_dirty=true;now+=200;dm_signalUpdate();int peak=0;for(int e=0;e<2;e++){uint8_t*d=dm_tex[e].data;for(int i=0;i<DM_TW*DM_TH;i++)peak+=d[i*4]!=0;}assert(peak>low&&peak==DS_W*DS_H&&low>DS_W*DS_H*.5f);sw_signalStrength=50;
 sw_signalDensity=0;now+=200;dm_signalUpdate();for(int e=0;e<2;e++){uint8_t*d=dm_tex[e].data;for(int i=0;i<DM_TW*DM_TH*4;i++)assert(d[i]==0);}
 sw_signalDensity=100;sw_signalOpacity=0;now+=200;dm_signalUpdate();for(int e=0;e<2;e++){uint8_t*d=dm_tex[e].data;for(int i=0;i<DM_TW*DM_TH*4;i++)assert(d[i]==0);}sw_signalDensity=65;sw_signalOpacity=80;
 dm_age=31;dm_dirty=true;dm_signalUpdate();for(int e=0;e<2;e++){uint8_t*d=dm_tex[e].data;for(int i=0;i<DM_TW*DM_TH*4;i++)assert(d[i]==0);}dm_photoOnly=dm_signalOnly=false;
 /* A late-ready photo still gets a full 4-second transition. */
 dm_age=90;dm_pending=true;dm_blendAge=0;old=dm_slot;now+=33;dm_tick();assert(dm_slot==old&&dm_blendAge<.2f);
 for(int i=0;i<5;i++){dm_mode=i;dm_update(true);now+=100;}dm_close();assert(!dm_storage&&!dm_j.active&&!dm_texN&&!dm_dirN);assert(dm_sharedValid&&access(DM_CACHE_FILE,F_OK)==0);dm_sharedValid=false;assert(dm_init()&&!dm_fallback&&dm_sharedValid&&dm_current);dm_close();
 /* Warm startup with no GPU, recover a valid backup, then verify opt-out. */
 assert(rename(DM_CACHE_FILE,DM_CACHE_FILE ".bak")==0);FILE*bad=fopen(DM_CACHE_FILE,"wb");assert(bad);fputs("torn",bad);fclose(bad);dm_sharedValid=false;assert(dm_init()&&!dm_fallback);dm_close();
 /* A warm first photo must prefetch a distinct candidate during a long scan. */
 photoCount=80;assert(dm_init()&&!dm_fallback);now+=33;dm_tick();assert(!dm_discovered&&dm_j.active);assert(strcmp(dm_displaySource.stem,dm_source.stem));dm_close();photoCount=3;
 dm_cacheClear();thumbCacheMode=0;dm_warmOnly=true;dm_warmed=false;for(int i=0;i<200&&!dm_warmed;i++){now+=33;dm_tick();}assert(dm_warmed&&dm_sharedValid&&!dm_texN&&access(DM_CACHE_FILE,F_OK)!=0);dm_close();dm_warmOnly=false;assert(dm_init()&&!dm_fallback&&!dm_texN);dm_close();thumbCacheMode=1;dm_cacheClear();

 FILE*f=fopen(HIDDEN_FILE,"wb");assert(f);unsigned h=2166136261u;for(const char*p="a";*p;p++){h^=(unsigned char)*p;h*=16777619u;}fwrite(&h,4,1,f);fclose(f);assert(dm_init());dm_discoverStep();assert(dm_poolN==1&&!strcmp(dm_newest.path,"other.jpg"));dm_close();
 /* Corrupt hidden metadata must not lead to accidental display. */
 f=fopen(HIDDEN_FILE,"ab");fputc(1,f);fclose(f);assert(dm_init());assert(!dm_privacyOK&&dm_discovered&&dm_poolN==0);dm_close();
 DmBlock dm_blocks[DM_BLOCKS];uint8_t rgb[DM_N],bands[DM_BLOCKS],out[DM_N];for(int i=0;i<DM_N;i++)rgb[i]=i%251;for(int n=5;n<=10;n++){dm_analyze(rgb,bands,n);for(int i=0;i<DM_BLOCKS;i++)assert(bands[i]<n);dm_plan(dm_blocks,bands,n,4,1,0,0,0,0);dm_render(rgb,rgb,NULL,out,dm_blocks,0);assert(!memcmp(rgb,out,DM_N));}
 for(int bs=0;bs<=16;bs=bs?bs*2:2){dm_motionField(dm_motionPlan,bands,10,6,1,0,.25f,1,bs,35,.65f,.55f);dm_renderMotion(rgb,rgb,rgb,out,dm_motionPlan,bs,1,1);assert(!memcmp(rgb,out,DM_N));dm_motionField(dm_motionPlan,bands,10,6,0,0,.25f,1,bs,0,.65f,.55f);dm_renderMotion(rgb,NULL,rgb,out,dm_motionPlan,bs,0,1);assert(!memcmp(rgb,out,DM_N));}for(int bs=2;bs<=16;bs*=2)for(int stretch=1;stretch<=4;stretch++){dm_motionFieldEx(dm_motionPlan,bands,10,6,1,0,.25f,1,bs,35,.65f,.55f,stretch,true,25.5f,-9.f);dm_renderMotionEx(rgb,rgb,rgb,out,dm_motionPlan,bs,0,1,stretch,true,25.5f,-9.f);assert(!memcmp(rgb,out,DM_N));}for(int i=0;i<(DM_W/4)*(DM_H/4);i++)dm_motionPlan[i].feedback=128;dm_limitSmear(dm_motionPlan,4,1,12,123);int active=0;for(int i=0;i<(DM_W/4)*(DM_H/4);i++)active+=dm_motionPlan[i].feedback!=0;assert(active==12);assert(dm_motionEnvelope(0,1)==0&&dm_motionEnvelope(6,1)>.9f&&dm_motionEnvelope(6,2)==0);
 /* 3-5 RGB clusters: same-luminance different hues must separate. */
 uint8_t groups[DM_BLOCKS],mask[DM_W*DM_H],trail[DM_W*DM_H];static uint8_t rgb2[DM_N],blur[DM_N],temp[DM_N];
 for(int y=0;y<DM_H;y++)for(int x=0;x<DM_W;x++){int p=3*(y*DM_W+x);rgb[p]=x<DM_W/2?230:0;rgb[p+1]=x<DM_W/2?0:118;rgb[p+2]=30;rgb2[p]=12;rgb2[p+1]=40;rgb2[p+2]=200;}
 for(int n=3;n<=5;n++){int selected=dm_colorGroups(rgb,groups,n,17);assert(selected>=0&&selected<n);assert(groups[0]!=groups[DM_W/DM_B-1]);for(int i=0;i<DM_BLOCKS;i++)assert(groups[i]<n);}
 dm_boxPass(rgb2,temp,12,false);dm_boxPass(temp,blur,12,true);assert(!memcmp(blur,rgb2,DM_N));dm_boxPass(rgb,temp,4,false);assert(memcmp(temp,rgb,DM_N));assert(temp[3*(DM_W/2)]>0&&temp[3*(DM_W/2)]<230);
 int target=groups[0];for(int arrival=0;arrival<3;arrival++){dm_returnFrame(rgb,rgb2,NULL,out,groups,target,4,3,100,.3f,1,.2f,arrival,100,100,15,mask);int used=0;for(int i=0;i<DM_W*DM_H;i++)used+=mask[i];assert(used>0&&memcmp(out,rgb2,DM_N));dm_returnFrame(rgb,rgb2,NULL,out,groups,target,4,3,100,1.f,1,.2f,arrival,100,100,15,mask);assert(!memcmp(out,rgb2,DM_N));for(int i=0;i<DM_W*DM_H;i++)assert(!mask[i]);}
 memset(trail,0,sizeof trail);memset(mask,0,sizeof mask);mask[5]=1;memcpy(out,rgb2,DM_N);dm_applyTrail(out,rgb,mask,2,100,trail,true);assert(trail[5]==255);mask[5]=0;dm_applyTrail(out,rgb,mask,2,100,trail,true);assert(trail[5]==231&&out[15]!=rgb2[15]);for(int j=0;j<12;j++)dm_applyTrail(out,rgb,mask,2,100,trail,true);assert(!trail[5]);
 /* Local frozen snapshots retain distinct eye data and survive independent movement. */
 assert(dm_init());dm_fallback=false;dm_historyReady=true;memset(dm_history[0],33,DM_N);memset(dm_history[1],190,DM_N);dm_continuous=true;dm_localChance=100;dm_localSize=1;dm_localSpeed=1;dm_frozenSeconds=3;dm_localReset();dm_localTick(1,1,0);assert(dm_local[0].active);assert(dm_local[0].rgb[0][0]==33&&dm_local[0].rgb[1][0]==190);float lx=dm_local[0].x;dm_localTick(.1f,1,0);assert(dm_local[0].x>lx);memset(out,0,DM_N);dm_localDraw(0,out);int nz=0;for(int j=0;j<DM_N;j++)nz+=out[j]!=0;assert(nz>0);dm_localReset();dm_close();dm_localChance=45;
 /* Signal forced despite zero chance and zero ordinary strength, then held. */
 remove(HIDDEN_FILE);assert(dm_init());for(int i=0;i<180&&dm_fallback;i++){now+=33;dm_tick();}assert(!dm_fallback);assert(dm_discovered);unsigned savedPool=dm_poolN;dm_closeMode(true);assert(dm_catalogRetained&&!dm_storage);assert(dm_init()&&dm_discovered&&dm_poolN==savedPool);dm_closeMode(true);dm_forgetCatalog();assert(dm_init()&&!dm_discovered);for(int i=0;i<180&&dm_fallback;i++){now+=33;dm_tick();}assert(!dm_fallback);dm_setMode(true,true);sw_signalChance=0;sw_signalStrength=0;sw_signalForce=true;dm_signalUpdate();assert(sw_signalStatus==2&&!sw_signalForce);now+=100;dm_age+=.1f;dm_signalUpdate();assert(sw_signalStatus==2);dm_close();
 for(int m=0;m<LF_MODES;m++){lf_mode=m;for(int style=0;style<3;style++){lf_style=style;now+=100;lf_tick(true,1);assert(lf_nx<=29&&lf_ny<=21);for(int i=0;i<lf_nx*lf_ny;i++)assert(isfinite(lf_v[i].x+lf_v[i].y+lf_v[i].z)&&lf_v[i].shade>=0&&lf_v[i].shade<=1);lf_draw(false);lf_draw(true);}}assert(lineCalls&&triangleCalls);lf_mode=5;lf_morph=lf_clip=lf_ortho=true;lf_topology=2;for(int i=0;i<12;i++){lf_t=i*lf_morphSeconds-.1f;now+=100;lf_tick(true,1);lf_draw(false);lf_draw(true);}lf_morph=lf_clip=lf_ortho=false;int oldTri=triangleCalls;ob_travel=0;ob_sky=4;for(int w=0;w<12;w++){ob_world=w;for(int i=0;i<3;i++){now+=100;ob_tick(i==2?-3:1);ob_draw(false);ob_draw(true);assert(ob_effectivePalette>=0&&ob_effectivePalette<11);}}assert(triangleCalls>=oldTri&&ob_pixelReady);ob_pixelBuild(1,0,1234,1,7,60);assert(memcmp(ob_pixelTex[0].data,ob_pixelTex[1].data,128*128*4));ob_pixelBuild(1,0,1234,1,0,60);assert(!memcmp(ob_pixelTex[0].data,ob_pixelTex[1].data,128*128*4));for(int i=0;i<3;i++){ob_pixelSize=48+i*16;now+=200;ob_draw(false);assert(ob_cache[ob_poses[ob_poseN-1].slot].n==ob_pixelSize);ob_draw(true);}ob_pixel=false;ob_draw(false);ob_draw(true);ob_travel=2;ob_sky=3;ob_visible=5;ob_prepare(true);assert(ob_poseN==5&&ob_skyReady);for(int sky=1;sky<=5;sky++){ob_sky=sky;ob_prepareSky(0);assert(ob_skyReady&&ob_skyKind==sky);}ObPose a1,a2;ob_pose(17,.01f,7,&a1);ob_pose(17,-.01f,7,&a2);assert(fabsf(a1.x-a2.x)<5&&fabsf(a1.y-a2.y)<5&&fabsf(a1.r-a2.r)<3);for(int i=0;i<5;i++){now+=200;ob_time+=ob_interval*.25;ob_draw(false);ob_draw(true);ob_drawForeground(false);ob_drawForeground(true);}ob_close();assert(!ob_pixelReady);bl_drawVignette();fw_burst(true);int sparks=0;for(int i=0;i<FW_MAX;i++)sparks+=fw_particles[i].active;assert(sparks==fw_sparks);float oldAge=fw_particles[0].age;fw_credit=10;now+=16;fw_advance(true,false);int during=0;for(int i=0;i<FW_MAX;i++)during+=fw_particles[i].active;assert(during==sparks&&fw_particles[0].age>oldAge&&fw_credit==10);fw_credit=0;for(int i=0;i<300;i++){now+=16;fw_tick(true);fw_background(false);for(int j=0;j<3;j++){fw_drawPass(false,j);fw_drawPass(true,j);}}fw_close();for(int i=0;i<FW_MAX;i++)assert(!fw_particles[i].active);lf_close();assert(!lf_nx);puts("PASS: stereo MPO decode, bounded discovery, early cold-scan prefetch, privacy, timed transition, deterministic corruption, thirteen lattice modes, photo crossfade, sparse color signals, twelve observatory choices, RGB clusters, blur, directed return, trail decay, forced signal and cleanup");
}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d);Image.new('RGB',(640,480),(210,45,80)).save(p/'left.jpg');Image.new('RGB',(640,480),(35,180,210)).save(p/'right.jpg');(p/'pair.mpo').write_bytes((p/'left.jpg').read_bytes()+ (p/'right.jpg').read_bytes());Image.new('RGB',(640,480),(80,120,40)).save(p/'other.jpg');(p/'test.c').write_text(code);subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-I',str(root/'source'),str(p/'test.c'),'-ljpeg','-lm','-o',str(p/'test')],check=True);subprocess.run([str(p/'test')],cwd=d,check=True)
