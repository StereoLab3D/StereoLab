/* Persistent EXIF date index.
 * Internal implementation: include from main.c in dependency order. */
/* Persistent EXIF date index: SD reads during every launch were the major
   remaining preparation cost. This is an optimization only; the source photos
   remain the authority and stale records are rejected by size + modification time. */
#define DATE_CACHE_FILE "sdmc:/3ds/StereoLab/cache/gallery/date_index_v1.tsv"
typedef struct { char path[PHOTO_PATH_LEN]; long long size,mtime; char date[20]; bool seen; } DateCacheEntry;
static DateCacheEntry *dateCache=NULL;
static int dateCacheCount=0;
static bool dateCacheDirty=false;
static int dateMap[65536],dateCacheCapacity=0;
static bool dateReserve(void){if(dateCacheCount<dateCacheCapacity)return true;int cap=dateCacheCapacity?dateCacheCapacity+dateCacheCapacity/2:128;if(cap>MAX_PHOTOS*2)cap=MAX_PHOTOS*2;if(cap<=dateCacheCount)return false;DateCacheEntry *p=realloc(dateCache,(size_t)cap*sizeof(*p));if(!p)return false;dateCache=p;dateCacheCapacity=cap;return true;}
static void dateInsert(int i){unsigned k=photoStemKey(dateCache[i].path)&65535;while(dateMap[k])k=(k+1)&65535;dateMap[k]=i+1;}

static void beginDateCache(void) {
    dateCacheCount=0;
    dateCacheDirty=false;
    dateCache=NULL;dateCacheCapacity=0;memset(dateMap,0,sizeof dateMap);
    FILE *f=cacheRefreshMode==1?NULL:fopen(DATE_CACHE_FILE,"rb");
    if(!f && cacheRefreshMode!=1){f=fopen("sdmc:/3ds/StereoLab/cache/gallery/date_index_v1.bak","rb");if(f)dateCacheDirty=true;}
    if(f) {
        char line[1024];
        while(!galleryProgressExit&&dateCacheCount<MAX_PHOTOS*2 && fgets(line,sizeof(line),f)) {
            galleryProgress("Reading date cache",dateCacheCount,0,false);
            if(!dateReserve())break;
            DateCacheEntry *e=&dateCache[dateCacheCount];memset(e,0,sizeof *e);
            if(sscanf(line,"%191[^\t]\t%lld\t%lld\t%19[^\n]",e->path,&e->size,&e->mtime,e->date)==4){dateInsert(dateCacheCount);dateCacheCount++;}
            else dateCacheDirty=true;
        }
    } else dateCacheDirty=true;
    if(f)fclose(f);
}
static bool cachedExifDate(const char *path,const struct stat *st,char out[20]) {
    long long size=(long long)st->st_size,mtime=(long long)st->st_mtime;
    bool force=cacheRefreshMode==1 || (cacheRefreshMode==2 && newestDcimFolder[0] && strstr(path,newestDcimFolder)==path);
    DateCacheEntry *entry=NULL;
    unsigned k=photoStemKey(path)&65535;while(dateMap[k]){DateCacheEntry *e=&dateCache[dateMap[k]-1];if(!strcmp(e->path,path)){entry=e;break;}k=(k+1)&65535;}
    if(entry && !force && entry->size==size && entry->mtime==mtime) {
        entry->seen=true;
        galleryScanProfile.exifHits++;
        if(strcmp(entry->date,"-")) {memcpy(out,entry->date,20);return true;}
        return false;
    }
    u64 start=osGetTime();
    galleryProgress("Reading photo dates",photoCount,0,false);
    bool found=readExifDate(path,out);
    galleryScanProfile.exifMs+=osGetTime()-start;
    galleryScanProfile.exifReads++;
    dateCacheDirty=true;
    if(!entry && strlen(path)<PHOTO_PATH_LEN && dateReserve()){entry=&dateCache[dateCacheCount];memset(entry,0,sizeof *entry);snprintf(entry->path,sizeof entry->path,"%s",path);dateInsert(dateCacheCount++);}
    if(entry){
        snprintf(entry->path,sizeof(entry->path),"%s",path);
        entry->size=size;entry->mtime=mtime;entry->seen=true;
        snprintf(entry->date,sizeof(entry->date),"%s",found?out:"-");
    }
    return found;
}
static void endDateCache(void) {
    for(int i=0;i<dateCacheCount;i++)if(!dateCache[i].seen)dateCacheDirty=true;
    /* Most warm scans see precisely the same cache records. Avoid rewriting
       the entire index, and leave the existing cache intact on allocation failure. */
    if(dateCache && dateCacheDirty){
        mkdir("sdmc:/3ds/StereoLab",0777);
        const char *tmp="sdmc:/3ds/StereoLab/cache/gallery/date_index_v1.tmp";
        const char *bak="sdmc:/3ds/StereoLab/cache/gallery/date_index_v1.bak";
        FILE *f=fopen(tmp,"wb");
        if(f){
            bool ok=true;
            for(int i=0;i<dateCacheCount;i++)if(dateCache[i].seen){
                galleryProgress("Saving date cache",i,dateCacheCount,false);
                if(galleryProgressExit){ok=false;break;}
                DateCacheEntry *e=&dateCache[i];
                if(fprintf(f,"%s\t%lld\t%lld\t%s\n",e->path,e->size,e->mtime,e->date)<0)ok=false;
            }
            if(fclose(f)!=0)ok=false;
            if(ok){
                remove(bak);
                bool backedUp=rename(DATE_CACHE_FILE,bak)==0;
                if(rename(tmp,DATE_CACHE_FILE)==0)remove(bak);
                else if(backedUp)rename(bak,DATE_CACHE_FILE);
            }
            remove(tmp);
        }
    }
    free(dateCache);dateCache=NULL;dateCacheCount=0;
}

