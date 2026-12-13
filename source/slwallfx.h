/* New wallpaper engines. Photo work is cooperative and read-only. */
#include "slwallfx_math.h"
#ifndef SLBENCH_CALL
#define SLBENCH_CALL(stage,expr) do {expr;} while(0)
#endif
#ifndef SLBENCH_RESULT
#define SLBENCH_RESULT(stage,dest,expr) ((dest)=(expr))
#endif
#include "slwall67_settings.h"
#define DM_TW 256
#define DM_TH 128
#define DM_POOL 128
/* Catalog-free cold start: walk camera directories in small batches, retaining
 * the newest stereo candidate and a uniform bounded reservoir. */
typedef struct {char path[PHOTO_PATH_LEN],right[PHOTO_PATH_LEN],stem[PHOTO_PATH_LEN];long long stamp;bool mpo;} DmSource;
static DmSource dm_pool[DM_POOL],dm_newest,dm_source,dm_displaySource;static unsigned dm_seen,dm_poolN,dm_catalogAt,dm_rng=0x93147ab1u;
static DIR*dm_dirs[4];static char dm_dirPath[4][PHOTO_PATH_LEN];static int dm_dirN;static bool dm_discovered,dm_catalogScan,dm_privacyOK;
static unsigned dm_hidden[HIDDEN_HASH_CAP];static int dm_hiddenN;
static bool dm_catalogRetained=false,dm_catalogReusable=false;
static void dm_forgetCatalog(void){dm_catalogRetained=false;dm_catalogReusable=false;}
static C3D_Tex dm_tex[2];static int dm_texN;static uint8_t *dm_storage;static uint8_t *dm_rgb[2][2],*dm_history[2],*dm_out;static uint8_t dm_band[DM_BLOCKS];static DmMotion dm_motionPlan[DM_W*DM_H/4];
static bool dm_photoOnly=false,dm_signalOnly=false,dm_warmOnly=false,dm_warmed=false;
static bool dm_fallback=false,dm_latestAttempted=false,dm_booting=false;static float dm_travelX=0,dm_travelY=0;static u64 dm_clockAt=0,dm_bootDeadline=0;
#ifndef DM_CACHE_FILE
#define DM_CACHE_FILE THUMB_CACHE_DIR "/wallpaper.sbs"
#endif
/* The small shared source survives wallpaper switches; only a validated
 * recent photo is persisted, and only with thumbnail-cache consent. */
typedef struct {uint32_t magic,checksum;DmSource source;long long size[2],mtime[2];uint32_t stereo;} DmCacheHeader;
static DmCacheHeader dm_sharedHeader;static uint8_t dm_shared[2][DM_N];static bool dm_sharedValid=false;
static void dm_cacheClear(void){dm_sharedValid=false;remove(DM_CACHE_FILE);remove(DM_CACHE_FILE ".tmp");remove(DM_CACHE_FILE ".bak");}
static uint32_t dm_checksum(const void *data,size_t n){const uint8_t*p=data;uint32_t h=2166136261u;while(n--){h^=*p++;h*=16777619u;}return h;}
static bool dm_same(const DmSource*a,const DmSource*b){return a->path[0]&&!strcmp(a->path,b->path)&&!strcmp(a->right,b->right)&&a->stamp==b->stamp;}
static bool dm_fingerprint(const DmSource*s,long long*size,long long*mtime){for(int i=0;i<2;i++){const char*p=i?s->right:s->path;struct stat st;if(!*p){size[i]=mtime[i]=0;continue;}if(stat(p,&st)||!S_ISREG(st.st_mode)||st.st_size<=0)return false;size[i]=st.st_size;mtime[i]=st.st_mtime;}return true;}

static float dm_signalInterval=30.f;
static uint8_t dm_groups[2][DM_BLOCKS],dm_trail[DM_W*DM_H],dm_activeMask[DM_W*DM_H];static int dm_groupTarget[2],dm_groupCount[2];
static uint8_t *dm_blurStorage=NULL;static uint8_t dm_blurValid[2];static int dm_blurRadius=-1,dm_blurPass=-1,dm_blurBrightness=-1;
static bool dm_renderStereo=false;
static C3D_Tex dm_photoAlt[2];static int dm_photoAltN=0;
static unsigned dm_photoReady[2],dm_photoShown[2];static bool dm_gpuPhotos=false;static u64 dm_photoRetry=0;
static int dm_prepSlot=-1,dm_prepEye=0,dm_prepPass=0,dm_prepLine=0;
static int dm_prepRadius=-1,dm_prepPasses=-1,dm_prepBrightness=-1;
static void dm_photoReset(void){dm_photoReady[0]=dm_photoReady[1]=dm_photoShown[0]=dm_photoShown[1]=0;dm_prepSlot=-1;dm_prepRadius=dm_prepPasses=dm_prepBrightness=-1;dm_gpuPhotos=false;}
static void dm_photoFree(void){while(dm_photoAltN)C3D_TexDelete(&dm_photoAlt[--dm_photoAltN]);dm_photoReset();}
static int dm_signalColorSlot=-1;
static uint8_t dm_signalColor[DM_N];
static bool dm_signalChosen=true,dm_signalForced=false;static float dm_signalLastAge=-1;static int dm_signalLastChance=-1;
static float dm_transitionDuration(void){return dm_signalOnly?4.f:dm_photoOnly?wp_photoFade[sw_fireworks]:dm_transitionStyle?dm_returnSeconds+dm_resolveSpread:dm_classicFade;}
static float dm_displayDuration(void){return dm_signalOnly?dm_signalInterval:dm_photoOnly?wp_photoSeconds[sw_fireworks]:dm_seconds;}
static void dm_resetTrail(void){memset(dm_trail,0,sizeof dm_trail);}
static void dm_invalidateSlot(int slot){dm_groupCount[slot]=0;dm_blurValid[slot]=false;dm_photoReady[slot]=dm_photoShown[slot]=0;if(dm_prepSlot==slot)dm_prepSlot=-1;if(dm_signalColorSlot==slot)dm_signalColorSlot=-1;}
static void dm_getGroups(int slot){if(dm_groupCount[slot]!=dm_thresholdColors){dm_groupTarget[slot]=dm_colorGroups(dm_rgb[slot][0],dm_groups[slot],dm_thresholdColors,dm_checksum(dm_rgb[slot][0],DM_N));dm_groupCount[slot]=dm_thresholdColors;}}
static const uint8_t *dm_blurred(int slot,int eye){int radius=sw_fireworks?fw_photoBlur:bl_blur,passes=sw_fireworks?2:bl_blurPasses;if(wpu_qualityTier&&passes>1)passes=1;if(!radius)return dm_rgb[slot][eye];if(!dm_blurStorage)dm_blurStorage=malloc(DM_N*5);if(!dm_blurStorage)return dm_rgb[slot][eye];if(dm_blurRadius!=radius||dm_blurPass!=passes){dm_blurRadius=radius;dm_blurPass=passes;dm_blurValid[0]=dm_blurValid[1]=false;}if(!(dm_blurValid[slot]&(1u<<eye))){uint8_t*temp=dm_blurStorage+4*DM_N;int e=eye;{uint8_t*dst=dm_blurStorage+(slot*2+e)*DM_N;const uint8_t*src=dm_rgb[slot][e];for(int pass=0;pass<passes;pass++){dm_boxPass(src,temp,radius,false);dm_boxPass(temp,dst,radius,true);src=dst;}}dm_blurValid[slot]|=1u<<eye;}return dm_blurStorage+(slot*2+eye)*DM_N;}

static float dm_fieldFps=0;static u64 dm_fpsSince=0;static unsigned dm_fieldFrames=0;
static bool dm_current,dm_pending,dm_dirty,dm_historyReady,dm_stereo[2],dm_triedFirst;static int dm_slot,dm_eye,dm_analyzedBands;static unsigned dm_tickNo;static float dm_age,dm_blendAge;static long dm_firstEnd;static u64 dm_lastRender,dm_retry;
static struct {FILE*f;struct jpeg_decompress_struct j;struct JpegError error;bool created,active;unsigned nextY;unsigned xByte[DM_W],yRow[DM_H];bool mapReady;uint8_t*row;} dm_j;
static unsigned dm_random(void){dm_rng=wfx_hash(dm_rng+0x9e3779b9u);return dm_rng;}
/* Persistent local glitches: snapshot actual previous RGB for each eye, then
 * travel, hold and decay independently of the main transition. Bounded RAM. */
#define DM_LOCAL_MAX 8
#define DM_LOCAL_W 32
#define DM_LOCAL_H 16
typedef struct {float x,y,vx,vy,age,hold,move;int w,h;bool active;uint8_t rgb[2][DM_LOCAL_W*DM_LOCAL_H*3];} DmLocal;
static DmLocal dm_local[DM_LOCAL_MAX];
static void dm_localReset(void){memset(dm_local,0,sizeof dm_local);}
static void dm_localTick(float dt,float dx,float dy){
 if(!dm_continuous){dm_localReset();return;}for(int i=0;i<DM_LOCAL_MAX;i++)if(dm_local[i].active){DmLocal*l=&dm_local[i];l->age+=dt;if(l->age<l->move){l->x+=l->vx*dt;l->y+=l->vy*dt;}if(l->age>l->move+l->hold+.8f)l->active=false;}
 if(!dm_historyReady||dm_random()%10000>=(unsigned)(dm_localChance*dt*100.f))return;
 int i=0;while(i<DM_LOCAL_MAX&&dm_local[i].active)i++;if(i==DM_LOCAL_MAX)return;DmLocal*l=&dm_local[i];int w=8<<dm_localSize,h=4<<dm_localSize;int x=(int)(dm_random()%(DM_W-w+1)),y=(int)(dm_random()%(DM_H-h+1));l->x=x;l->y=y;l->w=w;l->h=h;l->vx=dx*22*dm_localSpeed;l->vy=dy*22*dm_localSpeed;l->age=0;l->move=.3f+(dm_random()%90)*.01f;l->hold=dm_frozenSeconds*(dm_random()%100< (unsigned)dm_localPersist?2.f: .3f+(dm_random()%70)*.01f);l->active=true;
 for(int e=0;e<2;e++)for(int r=0;r<h;r++)memcpy(l->rgb[e]+r*w*3,dm_history[e]+3*((y+r)*DM_W+x),w*3);
}
static void dm_localDraw(int eye,uint8_t*out){for(int i=0;i<DM_LOCAL_MAX;i++){DmLocal*l=&dm_local[i];if(!l->active)continue;int mix=(int)(256*wfx_clamp((l->move+l->hold+.8f-l->age)/.8f,0,1));int ox=(int)lroundf(l->x),oy=(int)lroundf(l->y);for(int y=0;y<l->h;y++)for(int x=0;x<l->w;x++){int xx=ox+x,yy=oy+y;if(xx<0||xx>=DM_W||yy<0||yy>=DM_H)continue;int q=(yy*DM_W+xx)*3,r=(y*l->w+x)*3;for(int c=0;c<3;c++)out[q+c]=(uint8_t)dm_mix8(out[q+c],l->rgb[eye][r+c],mix);}}}
static void dm_cancelDecode(void){if(dm_j.created)jpeg_destroy_decompress(&dm_j.j);if(dm_j.f)fclose(dm_j.f);free(dm_j.row);memset(&dm_j,0,sizeof dm_j);}
static void dm_closeMode(bool retainCatalog){
 bool keep=retainCatalog&&dm_discovered&&dm_privacyOK&&dm_catalogReusable;
 dm_catalogRetained=keep;
 dm_photoFree();dm_renderStereo=false;dm_signalColorSlot=-1;dm_localReset();free(dm_blurStorage);dm_blurStorage=NULL;dm_invalidateSlot(0);dm_invalidateSlot(1);dm_resetTrail();dm_cancelDecode();while(dm_dirN)closedir(dm_dirs[--dm_dirN]);for(int i=0;i<dm_texN;i++)C3D_TexDelete(&dm_tex[i]);dm_texN=0;free(dm_storage);dm_storage=NULL;memset(dm_rgb,0,sizeof dm_rgb);memset(dm_history,0,sizeof dm_history);dm_out=NULL;dm_photoRetry=0;dm_fpsSince=0;dm_fieldFrames=0;dm_fieldFps=0;dm_current=dm_pending=dm_discovered=dm_historyReady=dm_dirty=false;if(!keep)dm_seen=dm_poolN=dm_catalogAt=0;dm_age=dm_blendAge=0;dm_triedFirst=false;dm_fallback=false;dm_latestAttempted=false;dm_clockAt=0;dm_travelX=dm_travelY=0;dm_firstEnd=0;dm_lastRender=dm_retry=0;dm_slot=0;dm_signalInterval=30.f;if(!keep)memset(&dm_newest,0,sizeof dm_newest);memset(&dm_source,0,sizeof dm_source);memset(&dm_displaySource,0,sizeof dm_displaySource);}
static void dm_close(void){dm_closeMode(false);}
static bool dm_privacy(void){dm_hiddenN=0;FILE*f=fopen(HIDDEN_FILE,"rb");if(!f){if(access(HIDDEN_FILE,F_OK)==0)return false;f=fopen(HIDDEN_FILE ".bak","rb");}if(!f)return access(HIDDEN_FILE,F_OK)!=0&&access(HIDDEN_FILE ".bak",F_OK)!=0;dm_hiddenN=(int)fread(dm_hidden,sizeof(unsigned),HIDDEN_HASH_CAP,f);bool ok=!ferror(f)&&fgetc(f)==EOF;long end=ftell(f);ok=ok&&end==(long)(dm_hiddenN*sizeof(unsigned));fclose(f);qsort(dm_hidden,dm_hiddenN,sizeof(unsigned),compareHash);return ok;}
static bool dm_hiddenStem(const char*stem){unsigned h=2166136261u;for(const unsigned char*p=(const unsigned char*)stem;*p;p++){h^=*p;h*=16777619u;}return hasHash(dm_hidden,dm_hiddenN,h);}
static bool dm_cacheAllowed(const DmCacheHeader*h){
 const DmSource*s=&h->source;long long size[2],mtime[2];
 if(!dm_privacyOK||h->magic!=0x534c5731u||h->stereo>1||!memchr(s->path,0,sizeof s->path)||!memchr(s->right,0,sizeof s->right)||!memchr(s->stem,0,sizeof s->stem)||!s->path[0]||!s->stem[0]||dm_hiddenStem(s->stem))return false;
 if(galleryInventoryReady)for(int i=0;i<photoCount;i++)if(!strcmp(photos[i].stem,s->stem)&&hiddenIsListed(i))return false;
 return dm_fingerprint(s,size,mtime)&&!memcmp(size,h->size,sizeof size)&&!memcmp(mtime,h->mtime,sizeof mtime);
}
static bool dm_readCache(const char*path){FILE*f=fopen(path,"rb");if(!f)return false;DmCacheHeader h;bool ok=fread(&h,1,sizeof h,f)==sizeof h&&dm_cacheAllowed(&h)&&fread(dm_shared,1,sizeof dm_shared,f)==sizeof dm_shared&&fgetc(f)==EOF&&!ferror(f)&&h.checksum==dm_checksum(dm_shared,sizeof dm_shared);fclose(f);if(ok){dm_sharedHeader=h;dm_sharedValid=true;}return ok;}
static void dm_loadShared(void){if(dm_sharedValid&&!dm_cacheAllowed(&dm_sharedHeader))dm_cacheClear();if(dm_sharedValid||!thumbCacheMode)return;if(!dm_readCache(DM_CACHE_FILE)&&!dm_readCache(DM_CACHE_FILE ".bak"))dm_cacheClear();}
static void dm_storeShared(int slot){DmCacheHeader h={0};h.magic=0x534c5731u;h.source=dm_source;h.stereo=dm_stereo[slot];if(!dm_fingerprint(&h.source,h.size,h.mtime)||!dm_cacheAllowed(&h))return;for(int e=0;e<2;e++)memcpy(dm_shared[e],dm_rgb[slot][e],DM_N);h.checksum=dm_checksum(dm_shared,sizeof dm_shared);dm_sharedHeader=h;dm_sharedValid=true;if(!thumbCacheMode)return;
 FILE*f=fopen(DM_CACHE_FILE ".tmp","wb");if(!f)return;bool ok=fwrite(&h,1,sizeof h,f)==sizeof h&&fwrite(dm_shared,1,sizeof dm_shared,f)==sizeof dm_shared;if(fclose(f))ok=false;if(ok){/* Preserve a valid backup when recovering an interrupted commit. */if(access(DM_CACHE_FILE,F_OK)==0){remove(DM_CACHE_FILE ".bak");if(rename(DM_CACHE_FILE,DM_CACHE_FILE ".bak"))ok=false;}if(ok&&rename(DM_CACHE_FILE ".tmp",DM_CACHE_FILE)){rename(DM_CACHE_FILE ".bak",DM_CACHE_FILE);ok=false;}if(ok)remove(DM_CACHE_FILE ".bak");}remove(DM_CACHE_FILE ".tmp");}
static void dm_seedFallback(void){dm_invalidateSlot(0);for(int e=0;e<2;e++)for(int y=0;y<DM_H;y++)for(int x=0;x<DM_W;x++){unsigned v=0;for(int l=0;l<3;l++){unsigned h=wfx_hash((unsigned)(x+e*(l-1)+DM_W)*353u+(unsigned)y*1193u+l*7919u);v+=(h&31)+(h%13==0?48:0);}uint8_t*p=dm_rgb[0][e]+3*(y*DM_W+x);p[0]=(uint8_t)(v/3);p[1]=(uint8_t)(v/3+2);p[2]=(uint8_t)(v/3+4);}dm_fallback=true;dm_stereo[0]=true;dm_current=true;dm_dirty=true;dm_historyReady=false;if(!dm_photoOnly){dm_analyze(dm_rgb[0][0],dm_band,dm_bands);dm_analyzedBands=dm_bands;}else dm_analyzedBands=0;}
static void dm_offer(const DmSource*s){if(!s->path[0])return;unsigned n=++dm_seen;unsigned k=n<=DM_POOL?n-1:dm_random()%n;if(k<DM_POOL){dm_pool[k]=*s;if(dm_poolN<DM_POOL)dm_poolN++;}bool stereo=s->mpo||s->right[0],oldStereo=dm_newest.mpo||dm_newest.right[0];if(!dm_newest.path[0]||(stereo&&!oldStereo)||(stereo==oldStereo&&s->stamp>dm_newest.stamp))dm_newest=*s;}
static bool dm_push(const char*path){if(dm_dirN>=4||strlen(path)>=PHOTO_PATH_LEN)return false;DIR*d=opendir(path);if(!d)return false;dm_dirs[dm_dirN]=d;strcpy(dm_dirPath[dm_dirN++],path);return true;}
static bool dm_init(void){if(dm_storage)return true;dm_storage=malloc(DM_N*7);if(!dm_storage)return false;for(int s=0;s<2;s++)for(int e=0;e<2;e++)dm_rgb[s][e]=dm_storage+(s*2+e)*DM_N;dm_history[0]=dm_storage+4*DM_N;dm_history[1]=dm_storage+5*DM_N;dm_out=dm_storage+6*DM_N;memset(dm_storage,0,DM_N*7);dm_rng^=(unsigned)osGetTime();/* A complete reservoir is small and can be reused between splash effects.
  * Recheck the hidden list before reuse; gallery entry/suspend invalidates it. */
 unsigned hiddenBefore=dm_checksum(dm_hidden,(size_t)dm_hiddenN*sizeof *dm_hidden);
 int hiddenCountBefore=dm_hiddenN;
 dm_privacyOK=dm_privacy();
 bool reuse=dm_catalogRetained&&dm_privacyOK&&hiddenCountBefore==dm_hiddenN&&hiddenBefore==dm_checksum(dm_hidden,(size_t)dm_hiddenN*sizeof *dm_hidden)&&dm_catalogScan==galleryInventoryReady;
 dm_catalogRetained=false;dm_catalogReusable=true;
 if(!reuse){dm_seen=dm_poolN=dm_catalogAt=0;memset(&dm_newest,0,sizeof dm_newest);}
 dm_catalogScan=galleryInventoryReady;
 dm_discovered=reuse||!dm_privacyOK||(!dm_catalogScan&&!dm_push("sdmc:/DCIM"));dm_loadShared();
 if(dm_sharedValid&&(!dm_randomFirst||dm_warmOnly||dm_photoOnly)){for(int e=0;e<2;e++)memcpy(dm_rgb[0][e],dm_shared[e],DM_N);dm_source=dm_sharedHeader.source;dm_displaySource=dm_source;dm_current=true;dm_stereo[0]=dm_sharedHeader.stereo!=0;dm_dirty=true;if(!dm_photoOnly){dm_analyze(dm_rgb[0][0],dm_band,dm_bands);dm_analyzedBands=dm_bands;}else dm_analyzedBands=0;}else dm_seedFallback();return true;}
static bool dm_ensureTextures(void){if(dm_texN==2)return true;while(dm_texN<2){int e=dm_texN;if(!C3D_TexInit(&dm_tex[e],DM_TW,DM_TH,GPU_RGBA8)){while(dm_texN)C3D_TexDelete(&dm_tex[--dm_texN]);return false;}dm_texN++;C3D_TexSetFilter(&dm_tex[e],GPU_NEAREST,GPU_NEAREST);}dm_dirty=true;return true;}

static void dm_discoverStep(void){if(dm_discovered)return;if(dm_catalogScan){for(int n=0;n<16&&dm_catalogAt<(unsigned)photoCount;n++,dm_catalogAt++){const Photo*p=&photos[dm_catalogAt];if(p->isVideo||hiddenIsListed(dm_catalogAt)||dm_hiddenStem(p->stem))continue;DmSource s={0};snprintf(s.stem,sizeof s.stem,"%s",p->stem);if(p->hasMpo){snprintf(s.path,sizeof s.path,"%s",p->mpo);s.mpo=true;if(p->videoRight[0]){snprintf(s.right,sizeof s.right,"%s",p->videoRight);s.mpo=false;}s.stamp=p->mpoMtime;}else if(p->hasJpg){snprintf(s.path,sizeof s.path,"%s",p->jpg);s.stamp=p->jpgMtime;}dm_offer(&s);}if(dm_catalogAt>=(unsigned)photoCount)dm_discovered=true;return;}
 for(int n=0;n<(dm_booting?16:1)&&dm_dirN;n++){struct dirent*e=readdir(dm_dirs[dm_dirN-1]);if(!e){closedir(dm_dirs[--dm_dirN]);continue;}if(e->d_name[0]=='.')continue;char path[PHOTO_PATH_LEN];int len=snprintf(path,sizeof path,"%s/%s",dm_dirPath[dm_dirN-1],e->d_name);if(len<0||len>=(int)sizeof path)continue;struct stat st;if(stat(path,&st))continue;if(S_ISDIR(st.st_mode)){dm_push(path);continue;}if(!S_ISREG(st.st_mode))continue;const char*ext=extension(path);bool mpo=!strcasecmp(ext,".mpo");if(!mpo&&strcasecmp(ext,".jpg")&&strcasecmp(ext,".jpeg"))continue;char stem[PHOTO_PATH_LEN];size_t k=strlen(path)-strlen(ext);memcpy(stem,path,k);stem[k]=0;if(dm_hiddenStem(stem))continue;/* Prefer MPO over its JPG sidecar. */if(!mpo){char pair[PHOTO_PATH_LEN];int m=snprintf(pair,sizeof pair,"%s.MPO",stem);if(m>0&&m<(int)sizeof pair&&access(pair,F_OK)==0)continue;m=snprintf(pair,sizeof pair,"%s.mpo",stem);if(m>0&&m<(int)sizeof pair&&access(pair,F_OK)==0)continue;}DmSource s={0};strcpy(s.path,path);strcpy(s.stem,stem);s.stamp=st.st_mtime;s.mpo=mpo;dm_offer(&s);}if(!dm_dirN)dm_discovered=true;
}
static long dm_nextJpeg(const char*path,long firstEnd){if(firstEnd<2)return -1;FILE*f=fopen(path,"rb");if(!f)return -1;if(fseek(f,firstEnd,SEEK_SET)){fclose(f);return -1;}long result=-1;unsigned char buf[1024];int last=0;long pos=firstEnd;for(int i=0;i<64;i++){size_t n=fread(buf,1,sizeof buf,f);for(size_t j=0;j<n;j++){if(last==255&&buf[j]==216){result=pos+(long)j-1;goto done;}last=buf[j];}pos+=(long)n;if(n<sizeof buf)break;}done:fclose(f);return result;}
static bool dm_startEye(int eye){dm_cancelDecode();dm_eye=eye;const char*path=eye&&dm_source.right[0]?dm_source.right:dm_source.path;long off=eye&&dm_source.mpo?dm_nextJpeg(path,dm_firstEnd):0;if(off<0)return false;dm_j.f=fopen(path,"rb");if(!dm_j.f)return false;if(off&&fseek(dm_j.f,off,SEEK_SET)){dm_cancelDecode();return false;}dm_j.j.err=jpeg_std_error(&dm_j.error.pub);dm_j.error.pub.error_exit=jpegFail;if(setjmp(dm_j.error.jump)){dm_cancelDecode();return false;}jpeg_create_decompress(&dm_j.j);dm_j.created=true;jpeg_stdio_src(&dm_j.j,dm_j.f);if(jpeg_read_header(&dm_j.j,TRUE)!=JPEG_HEADER_OK){dm_cancelDecode();return false;}if(dm_j.j.image_width>4096||dm_j.j.image_height>4096){dm_cancelDecode();return false;}dm_j.j.scale_num=1;dm_j.j.scale_denom=4;dm_j.j.out_color_space=JCS_RGB;dm_j.j.dct_method=JDCT_IFAST;dm_j.j.do_fancy_upsampling=FALSE;dm_j.j.do_block_smoothing=FALSE;if(!jpeg_start_decompress(&dm_j.j)){dm_cancelDecode();return false;}if(!dm_j.j.output_width||!dm_j.j.output_height||dm_j.j.output_components!=3){dm_cancelDecode();return false;}dm_j.row=malloc(dm_j.j.output_width*3);if(!dm_j.row){dm_cancelDecode();return false;}dm_j.active=true;return true;}
/* A few scanlines per UI frame. Resample the middle 5:3 crop directly into
 * a tiny buffer; no full-resolution intermediate. */
static int dm_decodeStep(void){if(setjmp(dm_j.error.jump)){dm_cancelDecode();return -1;}unsigned w=dm_j.j.output_width,h=dm_j.j.output_height,cw=w,ch=h;if(w*DM_H>h*DM_W)cw=h*DM_W/DM_H;else ch=w*DM_H/DM_W;if(!cw)cw=1;if(!ch)ch=1;unsigned x0=(w-cw)/2,y0=(h-ch)/2;if(!dm_j.mapReady){for(unsigned x=0;x<DM_W;x++)dm_j.xByte[x]=3*(x0+x*cw/DM_W);for(unsigned y=0;y<DM_H;y++)dm_j.yRow[y]=y0+y*ch/DM_H;dm_j.mapReady=true;}int target=dm_current?1-dm_slot:dm_slot;uint8_t*dst=dm_rgb[target][dm_eye];for(int n=0;n<(dm_booting?16:4)&&dm_j.j.output_scanline<h;n++){unsigned sy=dm_j.j.output_scanline;JSAMPROW row=dm_j.row;if(jpeg_read_scanlines(&dm_j.j,&row,1)!=1){dm_cancelDecode();return -1;}while(dm_j.nextY<DM_H&&dm_j.yRow[dm_j.nextY]<=sy){for(unsigned x=0;x<DM_W;x++)memcpy(dst+3*(dm_j.nextY*DM_W+x),row+dm_j.xByte[x],3);dm_j.nextY++;}}if(dm_j.j.output_scanline<h)return 0;bool ok=dm_j.nextY==DM_H;if(!jpeg_finish_decompress(&dm_j.j)){dm_cancelDecode();return -1;}if(dm_eye==0){long end=ftell(dm_j.f);dm_firstEnd=end<0?-1:end-(long)dm_j.j.src->bytes_in_buffer;}ok=ok&&dm_j.error.pub.num_warnings==0;dm_cancelDecode();return ok?1:-1;}
static void dm_finishPhoto(bool stereo){int target=dm_current?1-dm_slot:dm_slot;dm_invalidateSlot(target);if(!stereo)memcpy(dm_rgb[target][1],dm_rgb[target][0],DM_N);dm_stereo[target]=stereo;if(dm_same(&dm_source,&dm_newest)&&(!dm_sharedValid||!dm_same(&dm_sharedHeader.source,&dm_source)||(!dm_sharedHeader.stereo&&stereo)))SLBENCH_CALL(dm_storeShared,dm_storeShared(target));if(dm_fallback){dm_displaySource=dm_source;dm_slot=target;dm_fallback=false;dm_current=true;dm_pending=false;dm_age=dm_blendAge=0;if(!dm_photoOnly){dm_analyze(dm_rgb[dm_slot][0],dm_band,dm_bands);dm_analyzedBands=dm_bands;}else dm_analyzedBands=0;dm_historyReady=false;dm_dirty=true;return;}if(!dm_current){dm_displaySource=dm_source;dm_current=true;dm_age=0;if(!dm_photoOnly){dm_analyze(dm_rgb[dm_slot][0],dm_band,dm_bands);dm_analyzedBands=dm_bands;}else dm_analyzedBands=0;dm_historyReady=false;dm_dirty=true;}else {dm_pending=true;dm_blendAge=0;}}
static bool dm_photoIncomingReady(void){unsigned need=osGet3DSliderState()*slsocial_flatten>.001f?3u:1u;return !dm_gpuPhotos||((dm_photoReady[dm_slot]&need)==need&&(dm_photoReady[1-dm_slot]&need)==need);}
static void dm_clock(void){u64 now=osGetTime();float dt=dm_clockAt?wfx_clamp((now-dm_clockAt)*.001f,0,.15f):0;dm_clockAt=now;if(dm_current&&!dm_booting&&!dm_warmOnly){dm_age+=dt;if(dm_pending&&dm_age>=dm_displayDuration()&&dm_photoIncomingReady())dm_blendAge+=dt*(dm_photoOnly?1.f:1.f+wfx_stickPower*.5f);}}
static void dm_tick(void){if(!dm_init())return;u64 now=osGetTime();dm_clock();if(!dm_discovered)SLBENCH_CALL(dm_discoverStep,dm_discoverStep());if(dm_discovered&&(!dm_poolN||(dm_sharedValid&&dm_same(&dm_sharedHeader.source,&dm_newest))))dm_warmed=true;if(dm_j.active){int r;SLBENCH_RESULT(dm_decodeStep,r,dm_decodeStep());if(r){if(dm_eye==0&&r>0){if((dm_source.mpo||dm_source.right[0])&&(!dm_signalOnly||dm_same(&dm_source,&dm_newest))){bool opened;SLBENCH_RESULT(dm_startEye,opened,dm_startEye(1));if(opened)return;}dm_finishPhoto(false);}else if(dm_eye==1)dm_finishPhoto(r>0);else dm_retry=now+1500;}return;}
 if(dm_warmOnly&&dm_warmed&&!dm_j.active)return;
 if(dm_warmOnly&&dm_discovered&&!dm_j.active&&(!dm_poolN||dm_latestAttempted||(dm_sharedValid&&dm_same(&dm_sharedHeader.source,&dm_newest)))){dm_warmed=true;return;}
 if(!dm_pending&&(dm_discovered||(!dm_warmOnly&&dm_current&&!dm_fallback&&dm_poolN>1)||(dm_booting&&dm_fallback&&dm_bootDeadline&&now+1500>=dm_bootDeadline))&&dm_poolN&&now>=dm_retry){DmSource s=dm_newest;bool latest=!dm_latestAttempted&&(dm_warmOnly||!dm_randomFirst||dm_photoOnly);if(latest){dm_latestAttempted=true;if(dm_displaySource.path[0]&&!strcmp(dm_displaySource.stem,s.stem))latest=false;}
 if(!latest){unsigned k=dm_random()%dm_poolN;bool found=false;for(unsigned i=0;i<dm_poolN;i++){s=dm_pool[(k+i)%dm_poolN];if(!dm_displaySource.path[0]||strcmp(s.stem,dm_displaySource.stem)){found=true;break;}}if(!found){dm_retry=now+1000;return;}}dm_source=s;dm_triedFirst=true;bool opened;SLBENCH_RESULT(dm_startEye,opened,dm_startEye(0));dm_retry=now+(opened?1000:1500);}
 if(dm_current&&!dm_photoOnly&&dm_analyzedBands!=dm_bands){dm_analyze(dm_rgb[dm_slot][0],dm_band,dm_bands);dm_analyzedBands=dm_bands;}
 if(dm_current&&dm_pending&&dm_age>=dm_displayDuration()&&dm_blendAge>=dm_transitionDuration()&&dm_photoIncomingReady()){dm_slot=1-dm_slot;dm_displaySource=dm_source;if(!dm_carry){dm_resetTrail();dm_localReset();}if(!dm_photoOnly&&!dm_carry&&(dm_transitionStyle||dm_smearPermanent))dm_historyReady=false;dm_pending=false;dm_age=dm_blendAge=0;if(dm_signalOnly){dm_signalInterval=sw_signalDuration;dm_signalChosen=dm_random()%100<(unsigned)sw_signalChance;dm_signalForced=false;dm_signalLastAge=-1;}if(!dm_photoOnly){dm_analyze(dm_rgb[dm_slot][0],dm_band,dm_bands);dm_analyzedBands=dm_bands;}else dm_analyzedBands=0;dm_dirty=true;}
}
static void dm_setMode(bool photo,bool signal){if(dm_photoOnly==photo&&dm_signalOnly==signal)return;dm_photoFree();dm_photoOnly=photo;dm_signalOnly=signal;dm_localReset();dm_historyReady=false;dm_dirty=true;dm_lastRender=0;dm_age=dm_blendAge=0;if(!photo)dm_analyzedBands=0;dm_signalInterval=sw_signalDuration;dm_signalChosen=true;dm_signalForced=false;dm_signalLastAge=-1;dm_resetTrail();dm_travelX=dm_travelY=0;}
static unsigned dm_morton(int x,int y){return (x&1)|((y&1)<<1)|((x&2)<<1)|((y&2)<<2)|((x&4)<<2)|((y&4)<<3);}
/* Convert the RGB field to the GPU tiled ABGR layout one tile at a time.
 * Reuses a 64-entry Morton map instead of recomputing it per pixel. */
static void dm_uploadField(uint8_t *dst,const uint8_t *rgb){
 static unsigned char offset[64];static bool initialized=false;
 if(!initialized){for(int y=0;y<8;y++)for(int x=0;x<8;x++)offset[y*8+x]=(unsigned char)(4*dm_morton(x,y));initialized=true;}
 for(int ty=0;ty<DM_H/8;ty++)for(int tx=0;tx<DM_W/8;tx++){
  uint8_t *tile=dst+(ty*(DM_TW/8)+tx)*256;
  for(int y=0;y<8;y++){
   const uint8_t *src=rgb+((ty*8+y)*DM_W+tx*8)*3;
   for(int x=0;x<8;x++,src+=3){uint8_t *p=tile+offset[y*8+x];p[0]=255;p[1]=src[2];p[2]=src[1];p[3]=src[0];}
  }
 }
}
/* Photo-only wallpapers: prepare one small blur slice per render call. The
 * source slot remains immutable until its incoming texture has been published.
 * GPU alpha blending eliminates the full-field CPU mix and repeated uploads. */
static C3D_Tex *dm_photoTexture(int slot,int eye){return slot?&dm_photoAlt[eye]:&dm_tex[eye];}
static bool dm_prepareGpuPhoto(void){
 if(!dm_photoOnly||dm_signalOnly||dm_fallback||osGetTime()<dm_photoRetry)return false;
 while(dm_photoAltN<2){int e=dm_photoAltN;if(!C3D_TexInit(&dm_photoAlt[e],DM_TW,DM_TH,GPU_RGBA8)){dm_photoFree();dm_photoRetry=osGetTime()+3000;return false;}dm_photoAltN++;C3D_TexSetFilter(&dm_photoAlt[e],GPU_NEAREST,GPU_NEAREST);}
 int radius=sw_fireworks?fw_photoBlur:bl_blur,passes=sw_fireworks?2:bl_blurPasses,brightness=sw_fireworks?fw_brightness:bl_brightness;
 if(wpu_qualityTier&&passes>1)passes=1;
 if(radius&&!dm_blurStorage){dm_blurStorage=malloc(DM_N*5);if(!dm_blurStorage){dm_photoFree();dm_photoRetry=osGetTime()+3000;return false;}}
 if(radius!=dm_prepRadius||passes!=dm_prepPasses||brightness!=dm_prepBrightness){dm_photoReady[0]=dm_photoReady[1]=0;dm_prepSlot=-1;dm_blurValid[0]=dm_blurValid[1]=0;dm_prepRadius=radius;dm_prepPasses=passes;dm_prepBrightness=brightness;dm_blurRadius=radius;dm_blurPass=passes;dm_blurBrightness=brightness;}
 dm_gpuPhotos=true;unsigned need=osGet3DSliderState()*slsocial_flatten>.001f?3u:1u;
 int slot=-1,eye=0;for(int n=0;n<(dm_pending?2:1);n++){int k=n?1-dm_slot:dm_slot;unsigned missing=need&~dm_photoReady[k];if(missing){slot=k;eye=(missing&1)?0:1;break;}}
 if(slot<0){dm_dirty=false;return true;}
 if(dm_prepSlot!=slot||dm_prepEye!=eye){dm_prepSlot=slot;dm_prepEye=eye;dm_prepPass=dm_prepLine=0;}
 const uint8_t *source=dm_rgb[slot][eye];
 if(radius&&slot==dm_slot&&!(dm_photoShown[slot]&(1u<<eye))){memcpy(dm_out,source,DM_N);if(brightness<100)for(int j=0;j<DM_N;j++)dm_out[j]=(uint8_t)(dm_out[j]*brightness/100);C3D_Tex*tex=dm_photoTexture(slot,eye);SLBENCH_CALL(dm_uploadField,dm_uploadField(tex->data,dm_out));C3D_TexFlush(tex);dm_photoShown[slot]|=1u<<eye;return true;}
 if(radius){uint8_t *dst=dm_blurStorage+(slot*2+eye)*DM_N,*temp=dm_blurStorage+4*DM_N;bool vertical=(dm_prepPass&1)!=0;int lines=vertical?DM_W:DM_H;const uint8_t *src=vertical?temp:dm_prepPass?dst:source;
  dm_boxPassRange(src,vertical?dst:temp,radius,vertical,dm_prepLine,12);dm_prepLine+=12;
  if(dm_prepLine>=lines){dm_prepLine=0;++dm_prepPass;}
  if(dm_prepPass<2*passes)return true;
  source=dst;dm_blurValid[slot]|=1u<<eye;
 }
 memcpy(dm_out,source,DM_N);if(brightness<100)for(int j=0;j<DM_N;j++)dm_out[j]=(uint8_t)(dm_out[j]*brightness/100);
 C3D_Tex *tex=dm_photoTexture(slot,eye);SLBENCH_CALL(dm_uploadField,dm_uploadField(tex->data,dm_out));C3D_TexFlush(tex);
 dm_photoReady[slot]|=1u<<eye;dm_photoShown[slot]|=1u<<eye;dm_prepSlot=-1;dm_dirty=false;return true;
}
static void dm_update(bool new3ds){
 if(!dm_current||!dm_ensureTextures())return;
 bool prepared;SLBENCH_RESULT(dm_prepareGpuPhoto,prepared,dm_prepareGpuPhoto());if(prepared)return;
 int radius=sw_fireworks?fw_photoBlur:bl_blur,passes=sw_fireworks?2:bl_blurPasses,brightness=sw_fireworks?fw_brightness:bl_brightness;if(wpu_qualityTier&&passes>1)passes=1;
 if(dm_photoOnly&&!dm_signalOnly&&(dm_blurRadius!=radius||dm_blurPass!=passes||dm_blurBrightness!=brightness)){dm_dirty=true;dm_blurBrightness=brightness;if(!radius){dm_blurRadius=0;dm_blurPass=passes;dm_blurValid[0]=dm_blurValid[1]=false;}}
 bool stereo=osGet3DSliderState()*slsocial_flatten>.001f;
 if(stereo!=dm_renderStereo){dm_dirty=true;if(stereo&&dm_historyReady){memcpy(dm_history[1],dm_rgb[dm_slot][1],DM_N);dm_localReset();}dm_renderStereo=stereo;}
 u64 now=osGetTime();if(!dm_dirty&&dm_lastRender&&(dm_fallback||(dm_photoOnly&&(!dm_pending||dm_blendAge<=0))||now-dm_lastRender<(unsigned)(!dm_photoOnly&&dm_fpsCap?1000/dm_fpsCap:new3ds?17:50)))return;
 float renderDt=dm_lastRender?wfx_clamp((now-dm_lastRender)*.001f,0,.5f):.066f;dm_lastRender=now;if(!dm_fpsSince)dm_fpsSince=now;dm_fieldFrames++;if(now-dm_fpsSince>=1000){dm_fieldFps=dm_fieldFrames*1000.f/(now-dm_fpsSince);dm_fieldFrames=0;dm_fpsSince=now;}dm_dirty=false;float progress=dm_pending?wfx_clamp(dm_blendAge/fmaxf(.001f,dm_transitionDuration()),0,1):0,blend=wfx_smooth(progress);
 int motion=wfx_stickPower>.08f?0:dm_motion;
 float angle=motion==1?(wfx_hash((unsigned)floorf(dm_age/12.f)+345u)&65535)*.000095875f:dm_age*.12f;
 float dirX=-cosf(angle),dirY=-sinf(angle)*.525f;
 if(dm_mode==1||dm_mode==4)dirY=0;
 bool targeted=!dm_photoOnly&&!dm_fallback&&dm_transitionStyle&&dm_pending&&progress>0;
 unsigned targetSeed=0;float targetCos=0,targetSin=0;
 if(!dm_photoOnly&&!dm_fallback){if(dm_analyzedBands!=dm_bands){dm_analyze(dm_rgb[dm_slot][0],dm_band,dm_bands);dm_analyzedBands=dm_bands;}++dm_tickNo;float env=dm_motionEnvelope(dm_age,dm_motion),speed=dm_speed*(1+3*wfx_stickPower)+wfx_stickPower*.65f;int corrupt=wfx_ic(dm_corrupt+(int)(40*wfx_stickPower),100);speed*=renderDt*15.f;float strength=speed*(dm_smearOn?dm_smear:0)*(motion==0?1:env);dm_travelX-=dirX*.8f*strength*(dm_mode==1?.6f:1);dm_travelY-=dirY*.8f*strength;
  SLBENCH_CALL(dm_motionFieldEx,dm_motionFieldEx(dm_motionPlan,dm_band,dm_bands,dm_age,blend,dm_mode,speed,motion,dm_blockSize,dm_thresholdTarget?wfx_ic(corrupt*2,100):corrupt,dm_smearOn?dm_smear:0,dm_channel,dm_blockStretch,dm_advect,dm_travelX,dm_travelY));
  if(dm_thresholdTarget){dm_getGroups(dm_slot);dm_biasField(dm_motionPlan,dm_groups[dm_slot],dm_groupTarget[dm_slot],dm_blockSize,dm_blockStretch,dm_advect?dm_travelX:0,dm_advect?dm_travelY:0,corrupt);}
  if(!targeted&&(dm_smearLimit||wpu_qualityTier>=2)){int budget=dm_smearLimit?dm_smearBlocks:100;if(wpu_qualityTier>=3)budget=budget>24?24:budget;dm_limitSmear(dm_motionPlan,dm_blockSize,dm_blockStretch,budget,(unsigned)(dm_age/(dm_smearInterval*.1f)));}
  if(targeted){dm_getGroups(1-dm_slot);targetSeed=dm_checksum(dm_groups[1-dm_slot],DM_BLOCKS);float a=(wfx_hash(targetSeed)&65535)*.000095875f;targetCos=cosf(a);targetSin=sinf(a);dm_localTick(renderDt,-targetCos,-targetSin*.525f);}else dm_localTick(renderDt,dirX,dirY);if(!targeted&&dm_trailMode)dm_motionMask(dm_activeMask,dm_motionPlan,dm_blockSize,dm_blockStretch,dm_advect,dm_travelX,dm_travelY);
 }
 for(int eye=0;eye<(stereo?2:1);eye++){
  if(dm_fallback)memcpy(dm_out,dm_rgb[dm_slot][eye],DM_N);
  else if(dm_photoOnly){const uint8_t*a=dm_blurred(dm_slot,eye);if(blend<=0)memcpy(dm_out,a,DM_N);else {const uint8_t*b=dm_blurred(1-dm_slot,eye);int mix=(int)(blend*256+.5f);for(int j=0;j<DM_N;j++)dm_out[j]=(uint8_t)dm_mix8(a[j],b[j],mix);}if(brightness<100)for(int j=0;j<DM_N;j++)dm_out[j]=(uint8_t)(dm_out[j]*brightness/100);}
  else if(targeted){/* Stable direction for the entire incoming photo. */SLBENCH_CALL(dm_returnFrameEx,dm_returnFrameEx(dm_rgb[dm_slot][eye],dm_rgb[1-dm_slot][eye],dm_historyReady?dm_history[eye]:NULL,dm_out,dm_groups[1-dm_slot],dm_groupTarget[1-dm_slot],dm_blockSize,dm_blockStretch,wfx_ic(dm_corrupt+(int)(40*wfx_stickPower),100),progress,targetCos*(1+.65f*wfx_stickPower),targetSin*.525f*(1+.65f*wfx_stickPower),dm_arrival,dm_lateChance,dm_backgroundFade,targetSeed,eye==0?dm_activeMask:NULL,dm_resolveSpread/dm_transitionDuration()));}
  else SLBENCH_CALL(dm_renderMotionQuality,dm_renderMotionQuality(dm_rgb[dm_slot][eye],dm_rgb[1-dm_slot][eye],dm_historyReady?dm_history[eye]:NULL,dm_out,dm_motionPlan,dm_blockSize,dm_noise*(1+wfx_stickPower),dm_tickNo,dm_blockStretch,dm_advect,dm_travelX,dm_travelY,(wpu_qualityTier>=3&&dm_smearQuality==0)?1:dm_smearQuality,dm_smearOn&&dm_smearPermanent));
  if(!dm_photoOnly&&!dm_fallback&&dm_historyReady&&progress<.96f)SLBENCH_CALL(dm_applyTrail,dm_applyTrail(dm_out,dm_history[eye],dm_activeMask,dm_trailMode,dm_onion,dm_trail,eye==0));
  if(!dm_photoOnly&&!dm_fallback)SLBENCH_CALL(dm_localDraw,dm_localDraw(eye,dm_out));
  memcpy(dm_history[eye],dm_out,DM_N);SLBENCH_CALL(dm_uploadField,dm_uploadField(dm_tex[eye].data,dm_out));C3D_TexFlush(&dm_tex[eye]);
 }if(!stereo)memcpy(dm_history[1],dm_history[0],DM_N);dm_historyReady=true;
}
static void dm_draw(bool right){C2D_DrawRectSolid(0,0,.01f,400,240,C2D_Color32(0,0,0,255));if(!dm_current||dm_texN!=2)return;bool crop=!dm_photoOnly&&dm_clip&&slpng_showFrame&&slsocial_frameZoom<=1.001f;C2D_Flush();if(crop)C3D_SetScissor(GPU_SCISSOR_NORMAL,SLPNG_SCISSOR_GPU_LEFT,SLPNG_SCISSOR_GPU_TOP,SLPNG_SCISSOR_GPU_RIGHT,SLPNG_SCISSOR_GPU_BOTTOM);Tex3DS_SubTexture sub={DM_W,DM_H,0,1,(float)DM_W/DM_TW,1-(float)DM_H/DM_TH};int eye=right&&osGet3DSliderState()*slsocial_flatten>.001f?1:0;if(dm_gpuPhotos){int e=(dm_photoShown[dm_slot]&(1u<<eye))?eye:0;if(dm_photoShown[dm_slot]&(1u<<e)){C2D_Image im={dm_photoTexture(dm_slot,e),&sub};C2D_DrawImageAt(im,0,0,.02f,NULL,2.5f,2.5f);float fade=wfx_smooth(wfx_clamp(dm_blendAge/fmaxf(.001f,dm_transitionDuration()),0,1));if(dm_pending&&fade>0&&(dm_photoShown[1-dm_slot]&(1u<<e))){C2D_Image incoming={dm_photoTexture(1-dm_slot,e),&sub};C2D_ImageTint tint;C2D_PlainImageTint(&tint,C2D_Color32(255,255,255,(unsigned)(fade*255+.5f)),0);C2D_DrawImageAt(incoming,0,0,.021f,&tint,2.5f,2.5f);}}}else{C2D_Image im={&dm_tex[eye],&sub};C2D_DrawImageAt(im,0,0,.02f,NULL,2.5f,2.5f);}C2D_Flush();if(crop)C3D_SetScissor(GPU_SCISSOR_DISABLE,0,0,0,0);sw_drawBlackFade();}
/* Static signal: local photo hues on two noise planes, configurable
 * envelope and probability. A forced test bypasses probability. */
#define DS_W 200
#define DS_H 120
static void dm_signalUpdate(void){
 if(!dm_current||dm_fallback||!dm_ensureTextures()){sw_signalStatus=0;return;}
 u64 now=osGetTime();dm_signalInterval=sw_signalDuration;if(sw_signalForce){dm_age=0;dm_signalChosen=true;dm_signalInterval=sw_signalDuration;dm_signalLastAge=-1;dm_dirty=true;}if(!dm_dirty&&dm_lastRender&&now-dm_lastRender<(unsigned)(55-30*wfx_stickPower))return;
 bool force=dm_dirty;dm_dirty=false;dm_lastRender=now;unsigned seed=wfx_hash((unsigned)(now/(unsigned)(55-30*wfx_stickPower)));
 float duration=sw_signalDuration,fade=fminf(sw_signalFade,duration*.49f);if(dm_signalLastChance!=sw_signalChance){dm_signalLastChance=sw_signalChance;dm_signalChosen=sw_signalChance>0;}
 float phase=fmodf(dm_age,duration+4);if(dm_signalLastAge>=0&&phase<dm_signalLastAge){dm_signalChosen=dm_random()%100<(unsigned)sw_signalChance;dm_signalForced=false;}dm_signalLastAge=phase;
 float a=phase>=duration?0:fade>0?wfx_smooth(phase/fade)*wfx_smooth((duration-phase)/fade):1;
 if(sw_signalForce){sw_signalForce=false;dm_signalChosen=true;dm_signalForced=true;dm_age=fade;dm_blendAge=0;dm_signalLastAge=fade;a=1;}else if(!dm_signalForced&&(!dm_signalChosen||sw_signalChance==0))a=0;
 int density=(int)lroundf(fminf(sw_signalMinDensity,sw_signalDensity)+(sw_signalDensity-fminf(sw_signalMinDensity,sw_signalDensity))*a);
 int visibility=dm_signalForced&&sw_signalStrength<80?80:sw_signalStrength;sw_signalStatus=a>.001f&&visibility>0&&sw_signalDensity>0&&sw_signalOpacity>0?2:1;
 const uint8_t*rgb=dm_rgb[dm_slot][0];
 static bool wasActive=false;bool active=!dm_fallback&&a>.001f&&visibility>0&&sw_signalDensity>0&&sw_signalOpacity>0;if(!force&&!active&&!wasActive)return;wasActive=active;
 for(int e=0;e<2;e++)memset(dm_tex[e].data,0,DM_TW*DM_TH*4);
 if(active&&dm_signalColorSlot!=dm_slot){unsigned reciprocal[256];for(unsigned i=0;i<256;i++)reciprocal[i]=(65536u+i+23)/(i+24);for(int j=0;j<DM_N;j+=3){const uint8_t*c=rgb+j;unsigned mx=c[0]>c[1]?c[0]:c[1];if(c[2]>mx)mx=c[2];for(int k=0;k<3;k++){unsigned num=(unsigned)c[k]*220,v=(num*reciprocal[mx])>>16;if(v*(mx+24)>num)--v;dm_signalColor[j+k]=(uint8_t)(22+v);}}dm_signalColorSlot=dm_slot;}
 uint8_t opacity[96];for(int i=0;i<96;i++)opacity[i]=(uint8_t)(a*(160+i)*(sw_signalOpacity*.01f)*(visibility*.01f));
 unsigned cutoff=(unsigned)(density*256/100);
 if(wpu_qualityTier>=2)cutoff=cutoff*(wpu_qualityTier>=4?65:85)/100;
 /* Hoist Morton coordinates, source offsets and hash coordinate terms out of the hot loop. */
 static unsigned short sx[DS_W],sy[DS_H];static unsigned char mx[64],my[64];static unsigned terms[64];static bool mapped=false;
 if(!mapped){for(int xx=0;xx<DS_W;xx++)sx[xx]=3*(xx*DM_W/DS_W);for(int yy=0;yy<DS_H;yy++)sy[yy]=3*((yy*DM_H/DS_H)*DM_W);for(int k=0;k<64;k++){mx[k]=(k&1)|((k>>1)&2)|((k>>2)&4);my[k]=((k>>1)&1)|((k>>2)&2)|((k>>3)&4);terms[k]=mx[k]*353u+my[k]*1193u;}mapped=true;}
 if(active)for(int ty=0;ty<DS_H/8;ty++)for(int tx=0;tx<DS_W/8;tx++)for(int k=0;k<64;k++){
  unsigned h=wfx_hash(seed+(unsigned)tx*8u*353u+(unsigned)ty*8u*1193u+terms[k]);if((h&255)>=cutoff)continue;
  const uint8_t*c=dm_signalColor+sy[ty*8+my[k]]+sx[tx*8+mx[k]];
  unsigned i=((ty*(DM_TW/8)+tx)*64+k)*4;
  uint8_t*d=(uint8_t*)dm_tex[(h>>8)&1].data+i;
  d[0]=opacity[(h>>16)%96];
  /* Preserve local hue but remove luminance silhouette; dark image areas
   * still contribute colored noise, not a faint rectangular picture. */
  d[1]=c[2];d[2]=c[1];d[3]=c[0];
 }
 for(int e=0;e<2;e++)C3D_TexFlush(&dm_tex[e]);
}
static void dm_signalDraw(bool right,float depth){if(!dm_current||dm_fallback||dm_texN!=2)return;
 static const Tex3DS_SubTexture sub={DS_W,DS_H,0,1,(float)DS_W/DM_TW,1-(float)DS_H/DM_TH};
 float half=(right?-.5f:.5f)*osGet3DSliderState()*slsocial_flatten*depth;
 for(int e=0;e<2;e++){C2D_Image im={&dm_tex[e],&sub};C2D_DrawImageAt(im,half*(e?.25f:-.25f),0,.43f+e*.02f,NULL,2,2);}
}
/* Lattice geometry, normals approximated in projected space; bounded grid.
 * Same mesh for both eyes, no texture or per-eye noise evaluation. */
typedef struct {int i,j;float z;} LfCell;
static LfCell lf_cells[(LX_MAX-1)*(LY_MAX-1)];static int lf_cellN;
static int lf_compareCell(const void*a,const void*b){float x=((const LfCell*)a)->z,y=((const LfCell*)b)->z;return x<y?-1:x>y;}
static LfVertex lf_v[LX_MAX*LY_MAX],lf_other[LX_MAX*LY_MAX];static int lf_activeMode;static int lf_nx,lf_ny;static float lf_t,lf_fieldFps;static u64 lf_last,lf_lastBuild,lf_fpsStart;static unsigned lf_fieldFrames;
static void lf_close(void){lf_last=lf_lastBuild=lf_fpsStart=0;lf_fieldFrames=0;lf_fieldFps=0;lf_nx=lf_ny=lf_cellN=0;}
static void lf_tick(bool n3ds,float boost){u64 now=osGetTime();float dt=lf_last?wfx_clamp((now-lf_last)*.001f,0,.1f):0;lf_last=now;lf_t+=dt*lf_speed*boost;unsigned period=lf_fieldCap?1000u/(unsigned)lf_fieldCap:(n3ds?17u:50u);if(lf_lastBuild&&now-lf_lastBuild<period)return;lf_lastBuild=now;if(!lf_fpsStart)lf_fpsStart=now;lf_fieldFrames++;if(now-lf_fpsStart>=1000){lf_fieldFps=lf_fieldFrames*1000.f/(now-lf_fpsStart);lf_fieldFrames=0;lf_fpsStart=now;}int cap=n3ds?(lf_style==2?23:29):19;lf_nx=lf_density>cap?cap:lf_density;lf_ny=(lf_nx*2)/3+1;lf_activeMode=lf_mode;
 if(lf_morph&&(lf_mode==2||lf_mode==3||lf_mode>=5)){static const int choices[]={2,3,5,6,7,8,9,10,11,12};int start=0;for(int i=0;i<10;i++)if(choices[i]==lf_mode)start=i;float phase=lf_t/lf_morphSeconds;int cycle=(int)floorf(phase);int a=(start+cycle%10+10)%10,b=(a+1)%10;float blend=wfx_smooth((phase-floorf(phase)-.65f)/.35f);lf_activeMode=choices[a];lf_grid(lf_v,lf_nx,lf_ny,lf_activeMode,lf_t,lf_wave,lf_drift);if(blend>0){lf_grid(lf_other,lf_nx,lf_ny,choices[b],lf_t,lf_wave,lf_drift);for(int i=0;i<lf_nx*lf_ny;i++){LfVertex*p=&lf_v[i],*q=&lf_other[i];p->x+=(q->x-p->x)*blend;p->y+=(q->y-p->y)*blend;p->z+=(q->z-p->z)*blend;p->shade+=(q->shade-p->shade)*blend;}}}else lf_grid(lf_v,lf_nx,lf_ny,lf_mode,lf_t,lf_wave,lf_drift);
 if(lf_ortho&&(lf_activeMode==2||lf_activeMode==3||lf_activeMode>=5))for(int i=0;i<lf_nx*lf_ny;i++){LfVertex*p=&lf_v[i];p->x=200+(p->x-200)/(1+.13f*p->z);p->y=120+(p->y-120-p->z*35)/(1+.13f*p->z)+p->z*35;}
 lf_cellN=0;for(int j=0;j<lf_ny-1;j++)for(int i=0;i<lf_nx-1;i++){const LfVertex*a=&lf_v[j*lf_nx+i];lf_cells[lf_cellN++]=(LfCell){i,j,(a->z+(a+1)->z+(a+lf_nx)->z+(a+lf_nx+1)->z)*.25f};}if(lf_style!=0)qsort(lf_cells,lf_cellN,sizeof *lf_cells,lf_compareCell);}
static u32 lf_color(float shade,bool wire){float a=wfx_clamp(shade*lf_fresnel,0,1),r,g,b;float v=(wire?1.8f:.3f)+a*(wire?2.2f:3.5f);int s=(int)v;if(s>3)s=3;float f=wfx_clamp(v-s,0,1);int p=lf_palette<0?slbm_fromPal:lf_palette;int q=lf_palette<0?slbm_toPal:p;float m=lf_palette<0?slbm_mix:0;float rgb[3];for(int k=0;k<3;k++){float l=slbm_palettes[p][s][k]*(1-m)+slbm_palettes[q][s][k]*m,h=slbm_palettes[p][s+1][k]*(1-m)+slbm_palettes[q][s+1][k]*m;rgb[k]=l+(h-l)*f;}r=rgb[0];g=rgb[1];b=rgb[2];return C2D_Color32((int)r,(int)g,(int)b,(int)roundf(255*(1-sw_blackFade())));}
static u32 lf_wireColor[LX_MAX*LY_MAX],lf_fillColor[LX_MAX*LY_MAX];
static float lf_x(const LfVertex*p,float half){return p->x+half*p->z;}
static void lf_line(const LfVertex*a,const LfVertex*b,float half){float x=lf_x(a,half),y=lf_x(b,half),m=lf_wire+2;if((x< -m&&y< -m)||(x>400+m&&y>400+m)||(a->y< -m&&b->y< -m)||(a->y>240+m&&b->y>240+m))return;C2D_DrawLine(x,a->y,lf_wireColor[a-lf_v],y,b->y,lf_wireColor[b-lf_v],lf_wire,.04f);}
static void lf_tri(const LfVertex*a,const LfVertex*b,const LfVertex*c,float half){float x=lf_x(a,half),y=lf_x(b,half),z=lf_x(c,half);if((x<0&&y<0&&z<0)||(x>400&&y>400&&z>400)||(a->y<0&&b->y<0&&c->y<0)||(a->y>240&&b->y>240&&c->y>240))return;C2D_DrawTriangle(x,a->y,lf_fillColor[a-lf_v],y,b->y,lf_fillColor[b-lf_v],z,c->y,lf_fillColor[c-lf_v],.03f);}
static void lf_contour(const LfVertex*a,const LfVertex*b,const LfVertex*c,float half){const LfVertex*v[3]={a,b,c};for(int l=-4;l<=4;l++){float h=l*.18f,x[2],y[2];int n=0;for(int k=0;k<3;k++){const LfVertex*p=v[k],*q=v[(k+1)%3];if((p->z<h)==(q->z<h))continue;float t=(h-p->z)/(q->z-p->z);if(n<2){x[n]=lf_x(p,half)+(lf_x(q,half)-lf_x(p,half))*t;y[n++]=p->y+(q->y-p->y)*t;}}if(n==2){u32 color=lf_color(.45f+.35f*h,true);C2D_DrawLine(x[0],y[0],color,x[1],y[1],color,lf_wire,.04f);}}}
static void lf_draw(bool right){
 int p=lf_palette<0?slbm_fromPal:lf_palette,q=lf_palette<0?slbm_toPal:p;
 static const unsigned logoRgb[11]={0xd94849,0xe88931,0xe88931,0xe3c238,0x43a65b,0x43a65b,0x43a65b,0x02a6ce,0x02a6ce,0xd862a1,0x8054be};
 float mix=lf_palette<0?wfx_smooth(slbm_mix*slbm_transitionSeconds/fmaxf(.25f,slpng_logoFadeSeconds)):0;
 unsigned a=logoRgb[p],b=logoRgb[q];int rgb[3];for(int k=0;k<3;k++){int shift=(2-k)*8;rgb[k]=(int)(((a>>shift)&255)*(1-mix)+((b>>shift)&255)*mix);}
 u32 dark=C2D_Color32(rgb[0]/5,rgb[1]/5,rgb[2]/5,255),light=C2D_Color32(rgb[0],rgb[1],rgb[2],255);
 C2D_DrawTriangle(0,0,dark,400,0,dark,0,240,light,.01f);C2D_DrawTriangle(400,0,dark,400,240,light,0,240,light,.01f);if(!lf_nx)return;bool crop=lf_clip&&slpng_showFrame&&slsocial_frameZoom<=1.001f;C2D_Flush();if(crop)C3D_SetScissor(GPU_SCISSOR_NORMAL,SLPNG_SCISSOR_GPU_LEFT,SLPNG_SCISSOR_GPU_TOP,SLPNG_SCISSOR_GPU_RIGHT,SLPNG_SCISSOR_GPU_BOTTOM);if(!right)for(int i=0;i<lf_nx*lf_ny;i++){lf_wireColor[i]=lf_color(lf_v[i].shade,true);lf_fillColor[i]=lf_color(lf_v[i].shade,false);}float half=(right?-.5f:.5f)*lf_depth*osGet3DSliderState()*slsocial_flatten;for(int k=0;k<lf_cellN;k++){int i=lf_cells[k].i,j=lf_cells[k].j;const LfVertex*a=&lf_v[j*lf_nx+i],*b=a+1,*c=a+lf_nx,*d=c+1;if(lf_activeMode==11&&!lf_morph&&j%4==3)continue;if(lf_style!=0){lf_tri(a,b,c,half);lf_tri(b,d,c,half);}if(lf_style!=1){if(lf_activeMode==9&&!lf_morph){lf_contour(a,b,c,half);lf_contour(b,d,c,half);}else{lf_line(a,b,half);lf_line(a,c,half);if(lf_topology==2||(!lf_topology&&(lf_activeMode==2||lf_activeMode==8||lf_activeMode==10||lf_activeMode==12)))lf_line(b,c,half);if(i==lf_nx-2)lf_line(b,d,half);if(j==lf_ny-2||lf_activeMode==11)lf_line(c,d,half);}}}C2D_Flush();if(crop)C3D_SetScissor(GPU_SCISSOR_DISABLE,0,0,0,0);}
