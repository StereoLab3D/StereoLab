/* Persistent inventory and incremental gallery preparation.
 * Internal implementation: include from main.c in dependency order. */
/* .35.17: gallery snapshots contain only media records, never GPU handles,
   decoder state or private marks. Favorites and Hidden are reloaded separately. */
#define INVENTORY_FILE "sdmc:/3ds/StereoLab/cache/gallery/gallery_inventory_v1.bin"
#define INVENTORY_MAGIC 0x534C4931u
/* v3 invalidates cached v2 dates that may have been inferred from exports. */
#define INVENTORY_VERSION 3u
#define INVENTORY_DEPTH 4
static unsigned inventoryChecksum(const void *data,size_t bytes){
 const unsigned char *p=data;unsigned h=2166136261u;
 while(bytes--){h^=*p++;h*=16777619u;}return h;
}
/* Camera exports use HNI names and Nintendo-compatible EXIF, so use the
   existing export tag rather than guessing from a photo's date or name. */
/* Read the export sidecar directory once instead of seeking for each
   candidate photo. Fall back to individual checks if enumeration fails. */
static unsigned inventoryExportTags[MAX_PHOTOS];
static size_t inventoryExportTagCount;
static bool inventoryExportTagsReady;
static int inventoryHashCompare(const void *a,const void *b){
    unsigned x=*(const unsigned *)a,y=*(const unsigned *)b;
    return (x>y)-(x<y);
}
static void inventoryReadExportTags(void){
    inventoryExportTagCount=0;inventoryExportTagsReady=false;
    DIR *d=opendir("sdmc:/3ds/StereoLab/exports");
    if(!d){inventoryExportTagsReady=errno==ENOENT;return;}
    bool ok=true;struct dirent *e;
    while(!galleryProgressExit){
        errno=0;e=readdir(d);if(!e){ok=errno==0;break;}
        galleryProgress("Checking export tags",(int)inventoryExportTagCount,0,false);
        const char *name=e->d_name;
        if(strlen(name)!=15||strncasecmp(name,"sl_",3)||strcasecmp(name+11,".tag"))continue;
        unsigned h=0;bool valid=true;
        for(int k=3;k<11;k++){
            unsigned char c=name[k];unsigned v;
            if(c>='0'&&c<='9')v=c-'0';
            else if(c>='A'&&c<='F')v=c-'A'+10;
            else if(c>='a'&&c<='f')v=c-'a'+10;
            else{valid=false;break;}
            h=(h<<4)|v;
        }
        if(!valid)continue;
        if(inventoryExportTagCount==MAX_PHOTOS){ok=false;break;}
        inventoryExportTags[inventoryExportTagCount++]=h;
    }
    closedir(d);
    if(ok&&!galleryProgressExit){
        qsort(inventoryExportTags,inventoryExportTagCount,sizeof(unsigned),inventoryHashCompare);
        inventoryExportTagsReady=true;
    }
}
static bool inventoryHasExportTag(const char *path,size_t len){
    unsigned hash=inventoryChecksum(path,len);
    if(inventoryExportTagsReady)return bsearch(&hash,inventoryExportTags,inventoryExportTagCount,sizeof(unsigned),inventoryHashCompare)!=NULL;
    char tag[160];
    snprintf(tag,sizeof(tag),"sdmc:/3ds/StereoLab/exports/sl_%08lX.tag",(unsigned long)hash);
    return access(tag,F_OK)==0;
}
static bool inventoryDateAnchorIsExport(const Photo *p){
    if(p->slExport||!strncasecmp(p->name,"SL_",3))return true;
    if(inventoryHasExportTag(p->stem,strlen(p->stem)))return true;
    if(p->hasMpo){
        const char *dot=strrchr(p->mpo,'.');
        if(dot&&inventoryHasExportTag(p->mpo,(size_t)(dot-p->mpo)))return true;
    }
    return false;
}
static void inventoryRepairDates(void){
    /* Missing AVI dates are estimates from original nearby captures only.
       Never infer capture time from a newly created edited export. Cache
       tag checks for this scan to avoid repeated SD accesses per video. */
    static unsigned char anchor[MAX_PHOTOS]; /* 0 unknown, 1 original, 2 export */
    bool needsRepair=false;
    for(int v=0;v<photoCount;v++)if(photos[v].isVideo&&!photos[v].hasDate){needsRepair=true;break;}
    if(!needsRepair)return;
    inventoryReadExportTags();
    memset(anchor,0,(size_t)photoCount);
    for(int v=0;v<photoCount&&!galleryProgressExit;v++)if(photos[v].isVideo&&!photos[v].hasDate){
        galleryProgress("Estimating video dates",v,photoCount,false);
        int best=-1,bestDistance=0x7fffffff;
        const char *vp=strrchr(photos[v].avi,'/');
        if(!vp)continue;
        size_t dirLen=(size_t)(vp-photos[v].avi+1);
        for(int j=0;j<photoCount;j++){
            if((j&31)==0){galleryProgress("Estimating video dates",v,photoCount,false);if(galleryProgressExit)return;}
            const Photo *p=&photos[j];
            if(p->isVideo||!p->hasDate)continue;
            const char *jp=strrchr(p->stem,'/');
            if(!jp||(size_t)(jp-p->stem+1)!=dirLen||strncasecmp(photos[v].avi,p->stem,dirLen))continue;
            int a=atoi(photos[v].name+((strlen(photos[v].name)>4)?4:0));
            int b=atoi(p->name+((strlen(p->name)>4)?4:0));
            int dist=abs(a-b);
            if(dist>bestDistance)continue;
            if(!anchor[j])anchor[j]=inventoryDateAnchorIsExport(p)?2:1;
            if(anchor[j]==2)continue;
            /* Stable tie-break even when filesystem enumeration order differs. */
            if(dist<bestDistance||best<0||strcasecmp(p->stem,photos[best].stem)<0){
                best=j;bestDistance=dist;
            }
        }
        if(best>=0){memcpy(photos[v].timestamp,photos[best].timestamp,20);photos[v].hasDate=true;}
        else {memcpy(photos[v].timestamp,"0000:00:00 00:00:00",20);photos[v].hasDate=false;}
    }
}
typedef struct {unsigned magic,version,recordSize,count,checksum;} InventoryHeader;
static bool inventoryString(const char *s,size_t n){return memchr(s,0,n)!=NULL;}
static bool inventoryMediaPath(const char *s){return !strncmp(s,"sdmc:/DCIM/",11)&&!strstr(s,"/../")&&!strstr(s,"/./");}
static bool inventoryRecordValid(const Photo *p){
 if(!inventoryString(p->stem,sizeof(p->stem))||!inventoryString(p->name,sizeof(p->name))||
    !inventoryString(p->jpg,sizeof(p->jpg))||!inventoryString(p->mpo,sizeof(p->mpo))||
    !inventoryString(p->avi,sizeof(p->avi))||!inventoryString(p->videoRight,sizeof(p->videoRight))||
    !inventoryString(p->timestamp,sizeof(p->timestamp))||!inventoryMediaPath(p->stem))return false;
 if(p->isVideo)return inventoryMediaPath(p->avi)&&p->hasJpg&&
    !strncmp(p->jpg,"sdmc:/3ds/StereoLab/cache/video_frames/",sizeof("sdmc:/3ds/StereoLab/cache/video_frames/")-1)&&
    (!p->videoRight[0]||!strncmp(p->videoRight,"sdmc:/3ds/StereoLab/cache/video_frames/",sizeof("sdmc:/3ds/StereoLab/cache/video_frames/")-1));
 return (p->hasJpg||p->hasMpo)&&(!p->hasJpg||inventoryMediaPath(p->jpg))&&(!p->hasMpo||inventoryMediaPath(p->mpo));
}
static bool inventoryReadFile(const char *path){
 FILE *f=fopen(path,"rb");if(!f)return false;
 InventoryHeader h;bool ok=fread(&h,sizeof(h),1,f)==1 && h.magic==INVENTORY_MAGIC &&
 h.version==INVENTORY_VERSION && h.recordSize==sizeof(Photo) && h.count<=MAX_PHOTOS;
 if(ok)ok=photoReserve((int)h.count);
 if(ok){size_t bytes=(size_t)h.count*sizeof(Photo);
  for(unsigned i=0;i<h.count&&ok;){unsigned n=h.count-i;if(n>64)n=64;ok=fread(galleryPhotos+i,sizeof(Photo),n,f)==n;i+=n;galleryProgress("Reading saved gallery",i,h.count,false);if(galleryProgressExit)ok=false;}
  if(ok)ok=fgetc(f)==EOF&&!ferror(f)&&inventoryChecksum(galleryPhotos,bytes)==h.checksum;
 }
 if(ok)for(unsigned i=0;i<h.count;i++){if(!inventoryRecordValid(&galleryPhotos[i])){ok=false;break;}if((i&63)==0){galleryProgress("Checking saved gallery",i,h.count,false);if(galleryProgressExit){ok=false;break;}}}
 fclose(f);if(ok){photos=galleryPhotos;photoCount=(int)h.count;photoMapCount=-1;}return ok;
}
static void inventorySave(void){
 if(!galleryInventoryReady||photos!=galleryPhotos)return;
 mkdir("sdmc:/3ds/StereoLab",0777);
 size_t bytes=(size_t)photoCount*sizeof(Photo);
 InventoryHeader h={INVENTORY_MAGIC,INVENTORY_VERSION,sizeof(Photo),(unsigned)photoCount,inventoryChecksum(photos,bytes)};
 FILE *f=fopen(INVENTORY_FILE ".tmp","wb");if(!f)return;
 bool ok=fwrite(&h,sizeof(h),1,f)==1&&fwrite(photos,1,bytes,f)==bytes;
 if(fclose(f)!=0)ok=false;
 if(ok){remove(INVENTORY_FILE ".bak");bool backup=rename(INVENTORY_FILE,INVENTORY_FILE ".bak")==0;
  if(rename(INVENTORY_FILE ".tmp",INVENTORY_FILE)==0)remove(INVENTORY_FILE ".bak");
  else if(backup)rename(INVENTORY_FILE ".bak",INVENTORY_FILE);}
 remove(INVENTORY_FILE ".tmp");
}
/* Restore an empty saved filter on entry only, never reveal Hidden media.
   The explicit in-gallery filter UI can still show an intentionally empty set. */
static bool inventoryRecoverFilter(void){
 if(hiddenMode||cellCount||!photoCount||!(filterMask||dateMonthMask||dateYearMask))return false;
 bool allowed=false;for(int i=0;i<photoCount;i++)if(hiddenAllowed(i)){allowed=true;break;}
 if(!allowed)return false;
 filterMask=draftFilterMask=dateMonthMask=dateYearMask=draftMonthMask=draftYearMask=0;
 rebuildCells();saveFilterMask();return true;
}
static void inventoryLoadMetadata(bool recoverFilter){
 galleryProgress("Reading favorites and hidden marks",0,0,true);
 loadFavorites();loadHidden();thumbCachePurgeHiddenAll();
 memset(badgesChecked,0,sizeof(badgesChecked));memset(viewSaved,0,sizeof(viewSaved));memset(viewLocked,0,sizeof(viewLocked));
 /* A saved edited/export/view filter requires its metadata before rebuilding. */
 if(filterMask&(1u|8u|16u))loadFilterBadges();
 galleryProgress("Building gallery layout",0,0,true);
 rebuildCells();if(recoverFilter)inventoryRecoverFilter();
 loadGradientCache();if(photoCount&&cellCount)prefer3D=photos[selected].hasMpo&&photos[selected].mode3D;
 galleryPreviewRequest=-1;gallerySyncScroll();
}
static bool inventoryLoad(void){
 u64 start=osGetTime();
 if(!inventoryReadFile(INVENTORY_FILE)&&!inventoryReadFile(INVENTORY_FILE ".bak")){photoCount=0;return false;}
 galleryInventoryReady=true;inventoryNeedsVerify=true;
 inventoryLoadMetadata(true);
 FILE *f=fopen("sdmc:/3ds/StereoLab/cache/diagnostics/gallery_inventory_profile.txt","w");
 if(f){fprintf(f,"cache_load_ms=%llu\nphotos=%d\nvisible_cells=%d\nfilter_mask=%u\n",(unsigned long long)(osGetTime()-start),photoCount,cellCount,filterMask);fclose(f);}
 return true;
}
/* Cooperative verification: one directory entry per idle frame. The staged
   catalog is never visible to the renderer, and no GPU work runs against it.
   Pause while scrolling, decoding the selected photo, editing or sharing. */
typedef struct {DIR *dir;char path[PATH_LEN];} InventoryDir;
static InventoryDir inventoryDirs[INVENTORY_DEPTH];
static Photo *inventoryStage=NULL;
static int inventoryDepth=0,inventoryCount=0,inventoryCapacity=0;
static bool inventoryFailed=false;
static u64 inventoryStart=0;
static void inventoryCancel(void){
 for(int i=0;i<inventoryDepth;i++)if(inventoryDirs[i].dir)closedir(inventoryDirs[i].dir);
 inventoryDepth=0;free(inventoryStage);inventoryStage=NULL;inventoryCount=0;inventoryCapacity=0;
 if(dateCache){free(dateCache);dateCache=NULL;dateCacheCount=0;}
 inventoryFailed=false;inventoryNeedsVerify=false;
}
static bool inventoryPush(const char *path){
 if(inventoryDepth>=INVENTORY_DEPTH)return true;
 DIR *d=opendir(path);if(!d)return false;
 inventoryDirs[inventoryDepth].dir=d;
 snprintf(inventoryDirs[inventoryDepth].path,PATH_LEN,"%s",path);inventoryDepth++;return true;
}
static bool inventorySame(const Photo *a,const Photo *b){
 return a->hasJpg==b->hasJpg&&a->hasMpo==b->hasMpo&&a->isVideo==b->isVideo&&a->hasDate==b->hasDate&&
 !strcmp(a->stem,b->stem)&&!strcmp(a->jpg,b->jpg)&&!strcmp(a->mpo,b->mpo)&&!strcmp(a->avi,b->avi)&&
 !strcmp(a->videoRight,b->videoRight)&&!strcmp(a->timestamp,b->timestamp)&&
 (!a->jpgSize||(a->jpgSize==b->jpgSize&&a->jpgMtime==b->jpgMtime))&&(!a->mpoSize||(a->mpoSize==b->mpoSize&&a->mpoMtime==b->mpoMtime))&&
 a->aviSize==b->aviSize&&a->aviMtime==b->aviMtime;
}
static void inventoryCommit(void){
 Photo *live=photos;int liveCount=photoCount,liveCapacity=photoCapacity;
 photos=inventoryStage;photoCount=inventoryCount;photoCapacity=inventoryCapacity;inventoryRepairDates();if(photoCount>1)qsort(photos,photoCount,sizeof(Photo),sortPhotos);photoMapCount=-1;
 photos=live;photoCount=liveCount;photoCapacity=liveCapacity;photoMapCount=-1;
 bool changed=inventoryCount!=photoCount;bool fingerprintsUpdated=false;
 for(int i=0;!changed&&i<photoCount;i++)if(!inventorySame(&photos[i],&inventoryStage[i]))changed=true;
 if(changed){
  char selectedStem[PATH_LEN]="",anchor[PATH_LEN]="";
  if(selected>=0&&selected<photoCount)snprintf(selectedStem,sizeof(selectedStem),"%s",photos[selected].stem);
  for(int c=first;c<cellCount;c++)if(galleryCells[c]>=0){snprintf(anchor,sizeof(anchor),"%s",photos[galleryCells[c]].stem);break;}
  /* Preserve runtime 3D toggles and already-known flags by stable identity. */
  for(int i=0;i<inventoryCount;i++){int j=photoFindStem(inventoryStage[i].stem);if(j>=0){
   inventoryStage[i].mode3D=inventoryStage[i].hasMpo&&photos[j].mode3D;
   inventoryStage[i].slExport=photos[j].slExport;inventoryStage[i].hasSavedEdits=photos[j].hasSavedEdits;}}
  releaseHeldPreview();clearPreview();clearThumbs();thumbCacheBuildPhoto=-1;thumbCacheBackgroundIndex=0;thumbCacheDone=0;
  free(galleryPhotos);galleryPhotos=photos=inventoryStage;photoCapacity=galleryCapacity=inventoryCapacity;inventoryStage=NULL;photoCount=inventoryCount;photoMapCount=-1;
  inventoryLoadMetadata(false);
  for(int c=0;c<cellCount;c++)if(galleryCells[c]>=0){int pi=galleryCells[c];
   if(!strcasecmp(photos[pi].stem,selectedStem)){selected=pi;selectedCell=c;}
   if(!strcasecmp(photos[pi].stem,anchor))first=(c/cols[density])*cols[density];}
  int maxFirst=(int)galleryMaxRows()*cols[density];if(first>maxFirst)first=maxFirst;
  ensureVisible();gallerySyncScroll();galleryPreviewRequest=-1;
 }else{
  for(int i=0;i<photoCount;i++){Photo *a=&photos[i],*b=&inventoryStage[i];
   if(a->jpgSize!=b->jpgSize||a->mpoSize!=b->mpoSize){fingerprintsUpdated=true;a->jpgSize=b->jpgSize;a->jpgMtime=b->jpgMtime;a->mpoSize=b->mpoSize;a->mpoMtime=b->mpoMtime;}}
 }
 endDateCache();
 if(changed||fingerprintsUpdated)inventorySave();
 FILE *f=fopen("sdmc:/3ds/StereoLab/cache/diagnostics/gallery_inventory_profile.txt","a");
 if(f){fprintf(f,"verify_elapsed_ms=%llu\nverified_photos=%d\nchanged=%d\n",(unsigned long long)(osGetTime()-inventoryStart),photoCount,changed?1:0);fclose(f);}
 inventoryCancel();
}
static void inventoryStep(void){
 if(!inventoryNeedsVerify)return;
 if(!inventoryStage){
  inventoryCapacity=64;inventoryStage=calloc(inventoryCapacity,sizeof(Photo));if(!inventoryStage){inventoryCancel();return;}
  inventoryStart=osGetTime();if(!inventoryPush("sdmc:/DCIM")){inventoryCancel();return;}
  memset(&galleryScanProfile,0,sizeof(galleryScanProfile));beginDateCache();return;
 }
 if(inventoryFailed){inventoryCancel();return;}
 if(!inventoryDepth){if(!inventoryFailed)inventoryCommit();else inventoryCancel();return;}
 InventoryDir *frame=&inventoryDirs[inventoryDepth-1];errno=0;struct dirent *e=readdir(frame->dir);
 if(!e){if(errno)inventoryFailed=true;closedir(frame->dir);inventoryDepth--;return;}
 if(!strcmp(e->d_name,".")||!strcmp(e->d_name,".."))return;
 char path[PATH_LEN];int n=snprintf(path,sizeof(path),"%s/%s",frame->path,e->d_name);
 if(n<0||n>=PATH_LEN)return;
 const char *ext=extension(e->d_name);
 bool media=!strcasecmp(ext,".jpg")||!strcasecmp(ext,".jpeg")||!strcasecmp(ext,".mpo")||!strcasecmp(ext,".avi");
 #if defined(DT_REG) && defined(DT_DIR)
 if(e->d_type==DT_DIR){if(!inventoryPush(path))inventoryFailed=true;return;}
 if(e->d_type==DT_REG&&!media)return;
 #endif
 struct stat st;if(stat(path,&st)!=0){inventoryFailed=true;return;}
 if(S_ISDIR(st.st_mode)){if(!inventoryPush(path))inventoryFailed=true;return;}
 if(!S_ISREG(st.st_mode)||!media)return;
 Photo *live=photos;int count=photoCount,cap=photoCapacity;photos=inventoryStage;photoCount=inventoryCount;photoCapacity=inventoryCapacity;
 photoAllocFailed=false;addFile(path,e->d_name,&st);if(photoAllocFailed)inventoryFailed=true;inventoryStage=photos;inventoryCapacity=photoCapacity;inventoryCount=photoCount;photos=live;photoCount=count;photoCapacity=cap;
}
static u64 galleryProgressStart=0,galleryProgressLast=0;
static void scanMedia(void) {
    if(sl_app_closing){galleryProgressExit=true;return;}
    galleryProgressExit=false;galleryProgressStart=osGetTime();galleryProgressLast=0;
    galleryProgress("Reading date cache",0,0,true);
    if(galleryProgressExit){galleryProgressStart=0;return;}
    inventoryCancel();
    u64 start=osGetTime();
    memset(&galleryScanProfile,0,sizeof(galleryScanProfile));
    releaseHeldPreview();
    clearPreview();
    clearThumbs();
    galleryPreviewRequest=-1;
    thumbCacheBuildPhoto=-1;
    thumbCacheBackgroundIndex=0;thumbCacheDone=0;
    photoCount = 0;photoMapCount=-1;photoAllocFailed=false;
    selected = 0;
    first = 0;
    popup = false;
    idleFrames = 0;
    u64 cacheStart=osGetTime();
    beginDateCache();
    u64 dirStart=osGetTime();
    bool rootOpened=scanDir("sdmc:/DCIM", 0)&&!photoAllocFailed;
    u64 dirEnd=osGetTime();
    if(galleryProgressExit){inventoryCancel();galleryInventoryReady=false;galleryProgressStart=0;return;}
    galleryProgress("Saving date cache",photoCount,0,true);
    if(rootOpened&&!galleryProgressExit)endDateCache();
    else {free(dateCache);dateCache=NULL;dateCacheCount=0;}
    u64 cacheEnd=osGetTime();
    cacheRefreshMode=0; cacheBuilding=false;
    if(galleryProgressExit){galleryInventoryReady=false;galleryProgressStart=0;return;}
    galleryProgress("Estimating video dates",0,photoCount,true);
    inventoryRepairDates();
    if(galleryProgressExit){galleryInventoryReady=false;galleryProgressStart=0;return;}
    galleryProgress("Sorting media",photoCount,0,true);
    if(galleryProgressExit){galleryInventoryReady=false;galleryProgressStart=0;return;}
    if(photoCount>1)qsort(photos, photoCount, sizeof(Photo), sortPhotos);
    photoMapCount=-1;
    galleryProgress("Reading favorites and hidden marks",0,0,true);
    loadFavorites();
    loadHidden();
    u64 marksEnd=osGetTime();
    if(!galleryProgressExit)thumbCachePurgeHiddenAll();
    u64 purgeEnd=osGetTime();
    memset(badgesChecked,0,sizeof(badgesChecked));
    memset(viewSaved,0,sizeof(viewSaved));memset(viewLocked,0,sizeof(viewLocked));
    if(filterMask&(1u|8u|16u)){galleryProgress("Checking saved edits and views",0,0,true);loadFilterBadges();}
    u64 badgesEnd=osGetTime();
    if(galleryProgressExit){galleryInventoryReady=false;galleryProgressStart=0;return;}
    galleryProgress("Building gallery layout",0,0,true);
    rebuildCells();
    loadGradientCache();
    u64 layoutEnd=osGetTime();
    if (photoCount) prefer3D = photos[selected].hasMpo && photos[selected].mode3D;
    gallerySyncScroll();
    galleryInventoryReady=rootOpened&&!galleryProgressExit;
    bool recoveredFilter=inventoryRecoverFilter();
    galleryProgress("Saving gallery inventory",photoCount,0,true);
    if(galleryInventoryReady&&!galleryProgressExit)inventorySave();
    u64 finish=osGetTime();
    galleryProgressStart=0;
    /* Overwrite only after a real scan, not on the fast splash/gallery transition. */
    FILE *profile=fopen("sdmc:/3ds/StereoLab/cache/diagnostics/gallery_profile.txt","w");
    if(profile){
        fprintf(profile,"StereoLab .35.34 gallery scan\nphotos=%d root_opened=%d visible_cells=%d filter_recovered=%d filter_mask=%u\n",photoCount,rootOpened?1:0,cellCount,recoveredFilter?1:0,filterMask);
        fprintf(profile,"total_ms=%llu\nreset_ms=%llu\ndate_cache_read_ms=%llu\ndirectory_scan_ms=%llu\ndate_cache_finish_ms=%llu\nsort_and_metadata_ms=%llu\n",
            (unsigned long long)(finish-start),(unsigned long long)(cacheStart-start),
            (unsigned long long)(dirStart-cacheStart),(unsigned long long)(dirEnd-dirStart),
            (unsigned long long)(cacheEnd-dirEnd),(unsigned long long)(finish-cacheEnd));
        fprintf(profile,"stat_calls=%u stat_ms=%llu paired_stats_skipped=%u\nexif_cache_hits=%u exif_reads=%u exif_ms=%llu\nvideo_files=%u video_ms=%llu\n",
            galleryScanProfile.statCalls,(unsigned long long)galleryScanProfile.statMs,galleryScanProfile.skippedStats,
            galleryScanProfile.exifHits,galleryScanProfile.exifReads,(unsigned long long)galleryScanProfile.exifMs,
            galleryScanProfile.videoFiles,(unsigned long long)galleryScanProfile.videoMs);
        fprintf(profile,"marks_ms=%llu\nhidden_purge_ms=%llu\nbadges_ms=%llu\nlayout_gradient_ms=%llu\ninventory_save_and_recovery_ms=%llu\n",(unsigned long long)(marksEnd-cacheEnd),(unsigned long long)(purgeEnd-marksEnd),(unsigned long long)(badgesEnd-purgeEnd),(unsigned long long)(layoutEnd-badgesEnd),(unsigned long long)(finish-layoutEnd));
        fclose(profile);
    }
}

static void galleryProgress(const char *stage,int done,int total,bool force){
    if(!galleryProgressStart||galleryProgressExit)return;
    if(sl_app_closing){galleryProgressExit=true;return;}
    u64 now=osGetTime();if(!force&&now-galleryProgressLast<66)return;galleryProgressLast=now;
    if(!sl_app_poll()){galleryProgressExit=true;return;}
    char info[100];
    if(total>0)snprintf(info,sizeof(info),"%d / %d checked",done,total);
    else if(!strcmp(stage,"Reading date cache"))snprintf(info,sizeof(info),"%d records",done);
    else if(!strcmp(stage,"Finding photos and videos"))snprintf(info,sizeof(info),"%d media found",photoCount);
    else info[0]=0;
    slload_update(stage,info,done,total,true);
    if(sl_app_closing)galleryProgressExit=true;
}

static void showPreparingKind(bool videos) {
    slload_begin(videos?1:!inGallery?0:cacheBuilding?2:3,!inGallery&&!uploadPicker&&!slload_socialEntry);
    slload_update(videos?"Finding AVI files":cacheBuilding?"Reading photo dates":"Finding photos and videos",NULL,0,0,true);
}
static void showPreparing(void){showPreparingKind(false);}

static void enterGallery(void){
    slwall_releaseForGallery();
    if(!videoAudioInitialized)videoAudioInitialized=(ndspInit()==0);
    if(!galleryInventoryReady){
        cacheBuilding=(access(DATE_CACHE_FILE,F_OK)!=0);showPreparing();
        if(sl_app_closing){slload_end();return;}
        galleryProgressExit=false;galleryProgressStart=osGetTime();galleryProgressLast=0;
        galleryProgress("Reading saved gallery",0,0,true);
        bool cached=!galleryProgressExit&&inventoryLoad();galleryProgressStart=0;
        if(!cached&&!galleryProgressExit)scanMedia();
        slload_end();
        if(galleryProgressExit||sl_app_closing)return;
    }else inventoryNeedsVerify=true;
    /* Inventory, selection, previews, and resident thumbnails remain valid
       until an explicit refresh or an existing in-app media mutation. */
    if(inventoryRecoverFilter())galleryPreviewRequest=-1;
    if(cellCount>0 && (selectedCell<0||selectedCell>=cellCount||galleryCells[selectedCell]!=selected||!filterMatch(selected))){
        for(int c=0;c<cellCount;c++)if(galleryCells[c]>=0){selectedCell=c;selected=galleryCells[c];break;}
        galleryPreviewRequest=-1;ensureVisible();gallerySyncScroll();
    }
    inGallery=true;
    if(!thumbCacheAsked&&!slload_socialEntry)thumbCachePrompt=true;
    if(cellCount>0&&!previewReady)galleryPreviewRequest=selected;
    idleFrames=0;
}

static void findNewestDcimFolder(void) {
    newestDcimFolder[0]=0;
    DIR *d=opendir("sdmc:/DCIM"); if(!d)return;
    struct dirent *e; int best=-1;
    while((e=readdir(d))) {
        int num=-1; char suffix[16]={0};
        if(sscanf(e->d_name,"%3d%15s",&num,suffix)==2 && num>=100 && num<=999 &&
           !strncasecmp(suffix,"NIN",3) && num>best) {
            char full[PATH_LEN];
            snprintf(full,sizeof(full),"sdmc:/DCIM/%s",e->d_name);
            struct stat st;
            if(!stat(full,&st) && S_ISDIR(st.st_mode)) {
                if(strlen(full)+2<=sizeof(newestDcimFolder)) {
                    best=num;
                    memcpy(newestDcimFolder,full,strlen(full));
                    newestDcimFolder[strlen(full)]='/';
                    newestDcimFolder[strlen(full)+1]='\0';
                }
            }
        }
    }
    closedir(d);
}

static void refreshDateCache(int mode) {
    cacheRefreshMode=mode;
    if(mode==2)findNewestDcimFolder();
    cacheBuilding=true;
    showPreparing();
    scanMedia();slload_end();
}

