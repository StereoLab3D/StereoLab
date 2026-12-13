/* Incremental thumbnail jobs and cache.
 * Internal implementation: include from main.c in dependency order. */
/* v1.4.18: Independent incremental thumbnail decoder. This allows a few
   thumbnail scanlines and a few preview scanlines to advance each frame. */
typedef struct {
    FILE *fp;
    struct jpeg_decompress_struct jpg;
    struct JpegError error;
    bool created,active;
    int slot,photo,phase;
    unsigned w,h,convertY;
    unsigned char *pixels,*gpu;
} ThumbJob;
static ThumbJob thumbJob;
/* Persistent thumbnail cache: raw 64x64 RGBA8 Morton-tiled GPU bytes.
   This is an SD cache, not 100 resident GPU textures. */
#define THUMB_CACHE_DIR "sdmc:/3ds/StereoLab/cache/thumbnails"
#define THUMB_CACHE_PREFS "sdmc:/3ds/StereoLab/data/settings/thumb_cache_mode.txt"
#define THUMB_CACHE_MAX 100
static int thumbCacheMode=0,thumbCachePending=1; /* 0 off, 1 recent 100, 2 all */
static unsigned thumbCacheHashes[THUMB_CACHE_MAX];
static unsigned thumbCacheUsed[THUMB_CACHE_MAX];
static unsigned thumbCacheClock=1;
static bool thumbCacheIndexDirty=false;
static unsigned thumbCacheLastSave=0;
static int thumbCacheBuildPhoto=-1;
static int thumbCacheFailures=0;
static int thumbCacheBackgroundIndex=0;
static int thumbCacheDone=0;
static bool thumbCacheApplying=false;
static bool thumbCacheAtlas=true,thumbCacheAtlasPending=true,thumbCacheAsked=false,thumbCachePrompt=false;
#include "slgallery_atlas.h"
static void thumbCacheSavePrefs(void){FILE*f=fopen(THUMB_CACHE_PREFS ".tmp","w");if(!f)return;bool ok=fprintf(f,"%d %d 1\n",thumbCacheMode,thumbCacheAtlas)>=0;if(fclose(f))ok=false;if(ok){remove(THUMB_CACHE_PREFS ".bak");if(access(THUMB_CACHE_PREFS,F_OK)==0)rename(THUMB_CACHE_PREFS,THUMB_CACHE_PREFS ".bak");if(rename(THUMB_CACHE_PREFS ".tmp",THUMB_CACHE_PREFS))rename(THUMB_CACHE_PREFS ".bak",THUMB_CACHE_PREFS);else remove(THUMB_CACHE_PREFS ".bak");}remove(THUMB_CACHE_PREFS ".tmp");}

static void thumbCachePath(unsigned hash,char *path,size_t cap){
    snprintf(path,cap,THUMB_CACHE_DIR "/%08lx.tmb",(unsigned long)hash);
}
static void thumbCacheSaveIndex(void){
    if(!thumbCacheMode||thumbCacheAtlas)return;
    FILE *f=fopen(THUMB_CACHE_DIR "/recent.idx","wb");if(!f)return;
    fwrite(thumbCacheHashes,sizeof(thumbCacheHashes),1,f);
    fwrite(thumbCacheUsed,sizeof(thumbCacheUsed),1,f);
    fwrite(&thumbCacheClock,sizeof(thumbCacheClock),1,f);
    fclose(f);thumbCacheIndexDirty=false;thumbCacheLastSave=thumbCacheClock;
}
static void thumbCacheLoadSettings(void){
    mkdir(THUMB_CACHE_DIR,0777);
    FILE *f=fopen(THUMB_CACHE_PREFS,"r");if(!f)f=fopen(THUMB_CACHE_PREFS ".bak","r");
    if(f){int v=0,a=1,asked=1;int n=fscanf(f,"%d %d %d",&v,&a,&asked);if(n>=1&&v>=0&&v<=2){thumbCacheMode=v;thumbCacheAtlas=a!=0;thumbCacheAsked=asked!=0;}fclose(f);}
    thumbCachePending=thumbCacheAsked?thumbCacheMode:1;thumbCacheAtlasPending=thumbCacheAtlas;
    thumbCacheApplying=thumbCacheMode==2;
    f=fopen(THUMB_CACHE_DIR "/recent.idx","rb");
    if(f){
        if(fread(thumbCacheHashes,sizeof(thumbCacheHashes),1,f)!=1 ||
           fread(thumbCacheUsed,sizeof(thumbCacheUsed),1,f)!=1 ||
           fread(&thumbCacheClock,sizeof(thumbCacheClock),1,f)!=1){
            memset(thumbCacheHashes,0,sizeof(thumbCacheHashes));
            memset(thumbCacheUsed,0,sizeof(thumbCacheUsed));thumbCacheClock=1;
        }
        fclose(f);
    }
}
static void thumbCacheTouch(unsigned hash){
    if(thumbCacheMode!=1||thumbCacheAtlas)return;
    int slot=-1;unsigned oldest=~0u;int victim=0;
    for(int i=0;i<THUMB_CACHE_MAX;i++){
        if(thumbCacheHashes[i]==hash){slot=i;break;}
        if(!thumbCacheHashes[i]){victim=i;oldest=0;}
        else if(oldest && thumbCacheUsed[i]<oldest){oldest=thumbCacheUsed[i];victim=i;}
    }
    if(slot<0){
        slot=victim;
        if(thumbCacheHashes[slot]){char old[128];thumbCachePath(thumbCacheHashes[slot],old,sizeof(old));remove(old);}
        thumbCacheHashes[slot]=hash;
    }
    thumbCacheUsed[slot]=++thumbCacheClock;
    thumbCacheIndexDirty=true;
    /* Batch SD writes rather than rewriting recent.idx on every cache hit. */
    /* Persist the LRU index on idle/exit, not during a cache hit. */
}
static bool thumbCacheValid(int photo,char *path,size_t cap){
    if(hiddenIsListed(photo))return false;
    if(thumbCacheMode==0||photo<0||photo>=photoCount)return false;
    if(thumbCacheAtlas){ga_open(thumbCacheMode);return ga_valid(photo);}
    unsigned hash=photoHash(photo);
    if(thumbCacheMode==1){
        bool known=false;
        for(int i=0;i<THUMB_CACHE_MAX;i++)if(thumbCacheHashes[i]==hash){known=true;break;}
        if(!known)return false;
    }
    thumbCachePath(hash,path,cap);
    struct stat source,stored;
    const char *src=photos[photo].hasJpg?photos[photo].jpg:photos[photo].mpo;
    if(stat(src,&source)!=0||stat(path,&stored)!=0)return false;
    if(stored.st_size!=(off_t)(sizeof(unsigned)*3+THUMB_W*THUMB_H*4))return false;
    FILE *f=fopen(path,"rb");if(!f)return false;
    unsigned hdr[3];bool ok=fread(hdr,sizeof(hdr),1,f)==1;fclose(f);
    return ok && hdr[0]==0x534C5431u && hdr[1]==(unsigned)source.st_size && hdr[2]==(unsigned)source.st_mtime;
}
static bool thumbCacheLoad(int photo,int slot){
    if(photo<0||photo>=photoCount||thumbCacheMode==0||hiddenIsListed(photo))return false;
    if(thumbCacheAtlas){ga_open(thumbCacheMode);if(ga_load(photo,slot))return true;/* Decode or import a legacy tile on miss. */}
    unsigned hash=photoHash(photo);
    if(thumbCacheMode==1){bool known=false;for(int i=0;i<THUMB_CACHE_MAX;i++)if(thumbCacheHashes[i]==hash){known=true;break;}if(!known)return false;}
    char path[128];thumbCachePath(hash,path,sizeof(path));
    FILE *f=fopen(path,"rb");if(!f)return false;
    const char *src=photos[photo].hasJpg?photos[photo].jpg:photos[photo].mpo;
    struct stat source,stored;
    unsigned hdr[3];unsigned char *gpu=NULL;
    bool ok=stat(src,&source)==0 && fstat(fileno(f),&stored)==0 && stored.st_size==(off_t)(sizeof(hdr)+THUMB_W*THUMB_H*4) && fread(hdr,sizeof(hdr),1,f)==1 && hdr[0]==0x534C5431u && hdr[1]==(unsigned)source.st_size && hdr[2]==(unsigned)source.st_mtime;
    if(ok){gpu=linearAlloc(THUMB_W*THUMB_H*4);ok=gpu && fread(gpu,1,THUMB_W*THUMB_H*4,f)==THUMB_W*THUMB_H*4;}
    fclose(f);
    if(ok)ok=C3D_TexInit(&thumbs[slot],THUMB_W,THUMB_H,GPU_RGBA8);
    if(ok){
        C3D_TexUpload(&thumbs[slot],gpu);
        C3D_TexSetFilter(&thumbs[slot],GPU_LINEAR,GPU_LINEAR);
        thumbSubs[slot].left=0;thumbSubs[slot].right=1;
        thumbSubs[slot].top=1;thumbSubs[slot].bottom=0;
        thumbSubs[slot].width=THUMB_W;thumbSubs[slot].height=THUMB_H;
        thumbReady[slot]=true;
        if(thumbCacheAtlas){if(!uploadPicker)ga_store(photo,gpu);}else thumbCacheTouch(photoHash(photo));
    }
    if(gpu)linearFree(gpu);
    return ok;
}
static bool thumbCacheStore(int photo,const unsigned char *gpu){
    if(hiddenIsListed(photo))return false;
    if(thumbCacheMode==0||photo<0||photo>=photoCount||!gpu||uploadPicker)return false;
    mkdir(THUMB_CACHE_DIR,0777);
    if(thumbCacheAtlas){ga_open(thumbCacheMode);return ga_store(photo,gpu);}
    char path[128];thumbCachePath(photoHash(photo),path,sizeof(path));
    const char *src=photos[photo].hasJpg?photos[photo].jpg:photos[photo].mpo;
    struct stat st;if(stat(src,&st)!=0)return false;
    char tmp[144];snprintf(tmp,sizeof tmp,"%s.tmp",path);FILE *f=fopen(tmp,"wb");if(!f)return false;
    unsigned hdr[3]={0x534C5431u,(unsigned)st.st_size,(unsigned)st.st_mtime};
    bool ok=fwrite(hdr,sizeof(hdr),1,f)==1;
    ok=fwrite(gpu,1,THUMB_W*THUMB_H*4,f)==THUMB_W*THUMB_H*4 && ok;
    if(fclose(f)!=0)ok=false;
    if(!ok||rename(tmp,path)){remove(tmp);return false;}
    thumbCacheTouch(photoHash(photo));
    return true;
}
static void hiddenPurgeLegacy(int photo){
 if(photo<0||photo>=photoCount)return;
 unsigned hash=photoHash(photo);
 char path[128];thumbCachePath(hash,path,sizeof(path));remove(path);
 for(int i=0;i<THUMB_CACHE_MAX;i++)if(thumbCacheHashes[i]==hash){
    thumbCacheHashes[i]=0;thumbCacheUsed[i]=0;thumbCacheIndexDirty=true;
 }
}
static void hiddenPurgeDiskCache(int photo){if(photo<0||photo>=photoCount)return;ga_purge(photo);hiddenPurgeLegacy(photo);}
static void thumbCachePurgeHiddenAll(void){static uint64_t keys[MAX_PHOTOS];int n=0;for(int i=0;i<photoCount;i++)if(hiddenPhoto[i]){keys[n++]=ga_key(i);hiddenPurgeLegacy(i);}ga_purgeKeys(keys,n);}
static int thumbCacheEligibleCount(void){
 int n=0;for(int i=0;i<photoCount;i++)if(!hiddenIsListed(i))n++;
 return n;
}
static void thumbCacheApply(void){
    if(thumbCacheMode&&thumbCacheAtlas&&thumbCachePending&&!ga_flush())thumbCacheFailures++;
    if(thumbCacheMode&&!thumbCacheAtlas&&thumbCachePending&&thumbCacheIndexDirty)thumbCacheSaveIndex();
    thumbCacheMode=thumbCachePending;thumbCacheAtlas=thumbCacheAtlasPending;thumbCacheAsked=true;
    ga_open(thumbCacheMode&&thumbCacheAtlas?thumbCacheMode:0);thumbCacheSavePrefs();
    thumbCacheBackgroundIndex=0;thumbCacheDone=0;thumbCacheFailures=0;thumbCacheBuildPhoto=-1;
    thumbCacheApplying=thumbCacheMode==2;
}
/* Explicit cache-only removal; leaves inventory, source media, settings and edits untouched. */
static void cancelThumbJob(void) {
    if(thumbJob.created)jpeg_destroy_decompress(&thumbJob.jpg);
    if(thumbJob.fp)fclose(thumbJob.fp);
    free(thumbJob.pixels);
    if(thumbJob.gpu)linearFree(thumbJob.gpu);
    memset(&thumbJob,0,sizeof(thumbJob));
}
static bool beginThumbJob(const char *path,int slot,int photo) {
    cancelThumbJob();
    if(slot<0||slot>=PAGE_SIZE||photo<0||photo>=photoCount||!path||!*path)return false;
    ThumbJob *j=&thumbJob;
    j->slot=slot;j->photo=photo;
    j->fp=fopen(path,"rb");
    if(!j->fp)return false;
    j->jpg.err=jpeg_std_error(&j->error.pub);
    j->error.pub.error_exit=jpegFail;
    if(setjmp(j->error.jump)){cancelThumbJob();return false;}
    jpeg_create_decompress(&j->jpg);j->created=true;
    jpeg_stdio_src(&j->jpg,j->fp);
    if(jpeg_read_header(&j->jpg,TRUE)!=JPEG_HEADER_OK){cancelThumbJob();return false;}
    j->jpg.scale_num=1;j->jpg.scale_denom=8;
    j->jpg.out_color_space=JCS_RGB;
    j->jpg.dct_method=JDCT_IFAST;
    j->jpg.do_fancy_upsampling=FALSE;
    j->jpg.do_block_smoothing=FALSE;
    jpeg_calc_output_dimensions(&j->jpg);
    if(!j->jpg.output_width||!j->jpg.output_height||j->jpg.output_width>4096||j->jpg.output_height>4096){cancelThumbJob();return false;}
    if(!jpeg_start_decompress(&j->jpg)){cancelThumbJob();return false;}
    j->w=j->jpg.output_width;j->h=j->jpg.output_height;
    if(!j->w||!j->h||j->w>4096||j->h>4096||j->jpg.output_components!=3){cancelThumbJob();return false;}
    j->pixels=malloc((size_t)j->w*j->h*3);
    if(!j->pixels){cancelThumbJob();return false;}
    j->phase=1;j->active=true;
    return true;
}
static void stepThumbJob(void) {
    ThumbJob *j=&thumbJob;
    if(!j->active)return;
    if(j->phase==1){
        if(setjmp(j->error.jump)){thumbFailed[j->slot]=true;if(thumbCacheBuildPhoto==j->photo){thumbCacheFailures++;thumbCacheBuildPhoto=-1;}cancelThumbJob();return;}
        unsigned count=0;
        while(j->jpg.output_scanline<j->h && count++<16){
            JSAMPROW row=j->pixels+(size_t)j->jpg.output_scanline*j->w*3;
            if(jpeg_read_scanlines(&j->jpg,&row,1)!=1){thumbFailed[j->slot]=true;if(thumbCacheBuildPhoto==j->photo){thumbCacheFailures++;thumbCacheBuildPhoto=-1;}cancelThumbJob();return;}
        }
        if(j->jpg.output_scanline<j->h)return;
        if(!jpeg_finish_decompress(&j->jpg)){thumbFailed[j->slot]=true;if(thumbCacheBuildPhoto==j->photo){thumbCacheFailures++;thumbCacheBuildPhoto=-1;}cancelThumbJob();return;}
        jpeg_destroy_decompress(&j->jpg);j->created=false;
        fclose(j->fp);j->fp=NULL;
        if(j->photo>=0&&!gradientReady[j->photo]){
            unsigned long rr=0,gg=0,bb=0,n=0;
            for(unsigned y=2;y<j->h;y+=8)for(unsigned x=2;x<j->w;x+=8){
                unsigned char *q=j->pixels+((size_t)y*j->w+x)*3;
                rr+=q[0];gg+=q[1];bb+=q[2];n++;
            }
            if(n)saveGradientColor(j->photo,(unsigned char)(rr/n),(unsigned char)(gg/n),(unsigned char)(bb/n));
        }
        j->gpu=linearAlloc(THUMB_W*THUMB_H*4);
        if(!j->gpu){thumbFailed[j->slot]=true;if(thumbCacheBuildPhoto==j->photo){thumbCacheFailures++;thumbCacheBuildPhoto=-1;}cancelThumbJob();return;}
        memset(j->gpu,0,THUMB_W*THUMB_H*4);
        j->phase=2;j->convertY=0;
        return;
    }
    unsigned stop=j->convertY+32;
    if(stop>THUMB_H)stop=THUMB_H;
    for(unsigned y=j->convertY;y<stop;y++)for(unsigned x=0;x<THUMB_W;x++){
        unsigned sx=x*j->w/THUMB_W,sy=y*j->h/THUMB_H;
        unsigned char *rgb=j->pixels+((size_t)sy*j->w+sx)*3;
        unsigned m=0;
        for(unsigned bit=0;bit<3;bit++){
            m|=((x>>bit)&1)<<(bit*2);
            m|=((y>>bit)&1)<<(bit*2+1);
        }
        unsigned off=(((y/8)*(THUMB_W/8)+(x/8))*64+m)*4;
        j->gpu[off]=255;j->gpu[off+1]=rgb[2];j->gpu[off+2]=rgb[1];j->gpu[off+3]=rgb[0];
    }
    j->convertY=stop;
    if(stop<THUMB_H)return;
    int slot=j->slot;
    if(C3D_TexInit(&thumbs[slot],THUMB_W,THUMB_H,GPU_RGBA8)){
        C3D_TexUpload(&thumbs[slot],j->gpu);
        C3D_TexSetFilter(&thumbs[slot],GPU_LINEAR,GPU_LINEAR);
        thumbSubs[slot].left=0;thumbSubs[slot].right=1;
        thumbSubs[slot].top=1;thumbSubs[slot].bottom=0;
        thumbSubs[slot].width=THUMB_W;thumbSubs[slot].height=THUMB_H;
        thumbReady[slot]=true;
        bool saved=thumbCacheStore(j->photo,j->gpu);
        if(thumbCacheBuildPhoto==j->photo){if(saved)thumbCacheDone++;else thumbCacheFailures++;thumbCacheBuildPhoto=-1;}
    }else {thumbFailed[slot]=true;if(thumbCacheBuildPhoto==j->photo){thumbCacheFailures++;thumbCacheBuildPhoto=-1;}}
    cancelThumbJob();
}

static void clearThumbs(void) {
    cancelThumbJob();
    for (int i=0;i<PAGE_SIZE;i++) {
        ga_release(i);
        thumbReady[i]=false;
        thumbFailed[i]=false;
        thumbCell[i]=-1;
        thumbAge[i]=0;
    }
    ga_clearGpu();
    cacheClock=0;
}
/* Full settings/mode changes can invalidate the view. Single-photo changes use
   hiddenReflowOnePhoto below to keep live GPU thumbnail textures intact. */
static void hiddenRebuildGallery(void){
    int before=selected;
    bool stillAvailable=before>=0 && before<photoCount && filterMatch(before);
    applyFilterAndKeepSelection();
    if(!stillAvailable || !cellCount || selected!=before){
        releaseHeldPreview();clearPreview();galleryPreviewRequest=-1;
    }
    thumbCacheBackgroundIndex=0;
}
/* Preserve thumbnail GPU slots by photo identity instead of stale gallery-cell
   indices. Date dividers and empty album cells are NOT thumbnail identities.
   The top visible PHOTO is the scroll anchor, not the old cell ordinal. */
static void hiddenReflowOnePhoto(void){
    int oldTopPhoto=-1, oldFirst=first, oldSelected=selected;
    int oldSlotPhoto[PAGE_SIZE];
    for(int i=0;i<PAGE_SIZE;i++){
        int c=thumbCell[i];
        oldSlotPhoto[i]=(c>=0&&c<cellCount)?galleryCells[c]:-1;
    }
    for(int c=oldFirst;c<cellCount;c++)if(galleryCells[c]>=0){
        oldTopPhoto=galleryCells[c];break;
    }
    cancelThumbJob();
    rebuildCells();
    int mapped[PAGE_SIZE];
    for(int i=0;i<PAGE_SIZE;i++)mapped[i]=-1;
    int oldTopCell=-1,selectedMatch=-1;
    for(int c=0;c<cellCount;c++){
        int pi=galleryCells[c];
        if(pi<0)continue;
        if(pi==oldTopPhoto)oldTopCell=c;
        if(pi==oldSelected)selectedMatch=c;
        for(int i=0;i<PAGE_SIZE;i++)if(oldSlotPhoto[i]==pi)mapped[i]=c;
    }
    for(int i=0;i<PAGE_SIZE;i++){
        if(mapped[i]>=0){thumbCell[i]=mapped[i];continue;}
        ga_release(i);
        thumbReady[i]=false;thumbFailed[i]=false;thumbCell[i]=-1;thumbAge[i]=0;
    }
    /* No unexpected row jump at the top, including a date divider at (0,0). */
    int c=cols[density];
    if(oldFirst==0)first=0;
    else if(oldTopCell>=0)first=(oldTopCell/c)*c;
    else{
        int fallback=-1;
        for(int j=0;j<cellCount;j++)if(galleryCells[j]>=oldTopPhoto && galleryCells[j]>=0){fallback=j;break;}
        if(fallback<0)fallback=cellCount>0?cellCount-1:0;
        first=(fallback/c)*c;
    }
    int maxFirst=(int)galleryMaxRows()*c;
    if(first>maxFirst)first=maxFirst;
    if(first<0)first=0;
    gallerySyncScroll();
    if(selectedMatch>=0){selected=oldSelected;selectedCell=selectedMatch;}
    else{
        selectedCell=-1;
        for(int j=first;j<cellCount;j++)if(galleryCells[j]>=0){selectedCell=j;break;}
        if(selectedCell<0)for(int j=0;j<first;j++)if(galleryCells[j]>=0){selectedCell=j;break;}
        selected=selectedCell>=0?galleryCells[selectedCell]:-1;
        releaseHeldPreview();clearPreview();galleryPreviewRequest=-1;
    }
    thumbCacheBackgroundIndex=0;
}
static int visibleCount(void) { return cols[density]*rows[density]; }
static int findThumb(int cell) {
    for(int i=0;i<PAGE_SIZE;i++) if(thumbCell[i]==cell) return i;
    return -1;
}
/* One decode per idle opportunity. Prioritize visible cells, never preload offscreen while navigating.
   Do not evict a currently visible thumbnail while scrolling. */
static bool visibleThumbsSettled(void){
    int n=cols[density]*rows[density];for(int k=0;k<n&&first+k<cellCount;k++){int c=first+k;if(galleryCells[c]>=0){int slot=findThumb(c);if(slot<0||(!thumbReady[slot]&&!thumbFailed[slot]))return false;}}return true;
}
static void loadOneVisible(void) {
    if(thumbJob.active)return;
    int start=first, end=first+visibleCount();
    if(end>cellCount) end=cellCount;
    int seen=0;
    while(start>0 && seen<CACHE_MARGIN) {
        start--;
        if(galleryCells[start]>=0) seen++;
    }
    seen=0;
    while(end<cellCount && seen<CACHE_MARGIN) {
        if(galleryCells[end]>=0) seen++;
        end++;
    }
    int target=-1;
    /* Selected photo first, then visible cells. */
    if(selectedCell>=0&&selectedCell<cellCount&&galleryCells[selectedCell]==selected&&findThumb(selectedCell)<0)target=selectedCell;
    for(int cell=first;target<0 && cell<first+visibleCount() && cell<cellCount;cell++) {
        if(galleryCells[cell]>=0 && findThumb(cell)<0) { target=cell; break; }
    }
    /* Cache the immediately adjacent row after the visible page is complete.
       Never do this during navigation; the caller enforces an idle delay. */
    if(target<0 && idleFrames>=30) {
        int c=cols[density];
        for(int k=0;k<c && target<0;k++) {
            int cell=first+visibleCount()+k;
            if(cell<cellCount && galleryCells[cell]>=0 && findThumb(cell)<0) target=cell;
        }
        for(int k=1;k<=c && target<0;k++) {
            int cell=first-k;
            if(cell>=0 && galleryCells[cell]>=0 && findThumb(cell)<0) target=cell;
        }
    }
    if(target<0) return;
    int slot=-1;
    for(int i=0;i<PAGE_SIZE;i++) if(thumbCell[i]==-1) {slot=i;break;}
    if(slot<0) {
        unsigned oldest=~0u;
        for(int i=0;i<PAGE_SIZE;i++) {
            int cell=thumbCell[i];
            if(cell>=first && cell<first+visibleCount()) continue;
            if(cell<start || cell>=end) {slot=i;break;}
            if(thumbAge[i]<oldest) {oldest=thumbAge[i];slot=i;}
        }
    }
    if(slot<0) return;
    ga_release(slot);
    thumbReady[slot]=false;
    thumbFailed[slot]=false;
    thumbCell[slot]=target;
    thumbAge[slot]=++cacheClock;
    int idx=galleryCells[target];
    const char *path=photos[idx].hasJpg?photos[idx].jpg:photos[idx].mpo;
    if(!thumbCacheLoad(idx,slot) && !beginThumbJob(path,slot,idx))thumbFailed[slot]=true;
}
/* Background cache builder yields to gallery input and visible thumbnails. */
static void thumbCacheBackgroundStep(void){
    if(!thumbCacheApplying || thumbJob.active || thumbCacheBuildPhoto>=0)return;
    if(!settings && idleFrames<50)return;
    int goal=thumbCacheMode==1?(photoCount<100?photoCount:100):photoCount;
    if(thumbCacheBackgroundIndex>=goal){thumbCacheApplying=false;if(thumbCacheAtlas){if(!ga_flush())thumbCacheFailures++;}else if(thumbCacheIndexDirty)thumbCacheSaveIndex();return;}
    int photo=thumbCacheBackgroundIndex++;
    if(hiddenIsListed(photo))return; /* Hidden thumbnails are transient, never persisted. */
    char path[128];
    if(thumbCacheValid(photo,path,sizeof(path))){thumbCacheDone++;return;}
    int slot=-1;
    for(int i=0;i<PAGE_SIZE;i++)if(thumbCell[i]<0){slot=i;break;}
    /* Do not evict warm thumbnail textures to build the SD cache. Preserve
       nearby pages in GPU memory; background building waits for a free slot. */
    if(slot<0){for(int i=0;i<PAGE_SIZE;i++)if(thumbCell[i]<first||thumbCell[i]>=first+visibleCount()){slot=i;break;}}
    if(slot<0){thumbCacheBackgroundIndex--;return;}
    ga_release(slot);
    thumbReady[slot]=false;thumbFailed[slot]=false;
    thumbCell[slot]=-2; /* Invisible cache-build slot. */
    const char *src=photos[photo].hasJpg?photos[photo].jpg:photos[photo].mpo;
    if(!beginThumbJob(src,slot,photo)){thumbFailed[slot]=true;thumbCacheFailures++;}
    else thumbCacheBuildPhoto=photo;
}
