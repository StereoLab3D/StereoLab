/* DCIM media discovery and sorting.
 * Internal implementation: include from main.c in dependency order. */
static void addVideoFile(const char *path,const char *filename,const struct stat *st){
    if(strlen(path)+6>=PHOTO_PATH_LEN||!photoReserve(photoCount+1))return;
    mkdir("sdmc:/3ds/StereoLab",0777);
    mkdir("sdmc:/3ds/StereoLab/cache/video_frames",0777);
    unsigned hash=2166136261u;
    for(const unsigned char *p=(const unsigned char*)path;*p;p++){hash^=*p;hash*=16777619u;}
    char left[PATH_LEN],right[PATH_LEN];
    snprintf(left,sizeof(left),"sdmc:/3ds/StereoLab/cache/video_frames/%08lX_L.jpg",(unsigned long)hash);
    snprintf(right,sizeof(right),"sdmc:/3ds/StereoLab/cache/video_frames/%08lX_R.jpg",(unsigned long)hash);
    struct stat ls;
    bool cached=stat(left,&ls)==0 && ls.st_size>128 && ls.st_mtime>=st->st_mtime;
    if(!cached){remove(left);remove(right);if(!aviFirstFrames(path,left,right))return;}
    Photo *p=&photos[photoCount++];memset(p,0,sizeof(*p));
    snprintf(p->stem,sizeof(p->stem),"%s#VIDEO",path);
    snprintf(p->name,sizeof(p->name),"%s",filename);
    char *dot=strrchr(p->name,'.');if(dot)*dot=0;
    snprintf(p->avi,sizeof(p->avi),"%s",path);
    if(!slstorage_copyPath(p->jpg,sizeof p->jpg,left)){--photoCount;return;}p->hasJpg=true;p->isVideo=true;
    p->aviSize=(long long)st->st_size;p->aviMtime=(long long)st->st_mtime;
    if(stat(right,&ls)==0 && ls.st_size>128){if(slstorage_copyPath(p->videoRight,sizeof p->videoRight,right)){p->hasMpo=true;p->mode3D=true;}}
    /* FAT timestamps on the 3DS may be zero (1970). Use a plausible
       filesystem date if present; otherwise resolve against nearby photos
       after the complete DCIM scan. */
    struct tm *t=localtime(&st->st_mtime);
    if(t && t->tm_year>=100 && t->tm_year<=150){strftime(p->timestamp,sizeof(p->timestamp),"%Y:%m:%d %H:%M:%S",t);p->hasDate=true;}

}

static void addFile(const char *path, const char *filename, const struct stat *st) {
    const char *ext = extension(filename);
    if(!strcasecmp(ext,".avi")){u64 t=osGetTime();galleryScanProfile.videoFiles++;addVideoFile(path,filename,st);galleryScanProfile.videoMs+=osGetTime()-t;return;}
    if(strlen(path)>=PHOTO_PATH_LEN)return;
    bool mpo = !strcasecmp(ext, ".mpo");
    bool jpg = !strcasecmp(ext, ".jpg") || !strcasecmp(ext, ".jpeg");
    if (!mpo && !jpg) return;

    char stem[PHOTO_PATH_LEN];
    size_t n = strlen(path) - strlen(ext);
    if (n >= sizeof(stem)) return;
    memcpy(stem, path, n);
    stem[n] = '\0';

    int idx = photoFindStem(stem);
    if (idx < 0) {
        if (!photoReserve(photoCount+1)) return;
        idx = photoCount++;
        memset(&photos[idx], 0, sizeof(photos[idx]));
        snprintf(photos[idx].stem, sizeof(photos[idx].stem), "%s", stem);
        snprintf(photos[idx].name, sizeof(photos[idx].name), "%s", filename);
        char *dot = strrchr(photos[idx].name, '.');
        if (dot) *dot = '\0';
        photoMapAdded();
    }
    if (mpo) {
        snprintf(photos[idx].mpo, sizeof(photos[idx].mpo), "%s", path);
        photos[idx].hasMpo = true;
        if(st->st_size>0){photos[idx].mpoSize=st->st_size;photos[idx].mpoMtime=st->st_mtime;}
        photos[idx].mode3D = true;
        if (!photos[idx].hasDate) photos[idx].hasDate=cachedExifDate(path,st,photos[idx].timestamp);
    } else {
        snprintf(photos[idx].jpg, sizeof(photos[idx].jpg), "%s", path);
        photos[idx].hasJpg = true;
        if(st->st_size>0){photos[idx].jpgSize=st->st_size;photos[idx].jpgMtime=st->st_mtime;}
        if (!photos[idx].hasDate) photos[idx].hasDate=cachedExifDate(path,st,photos[idx].timestamp);
    }
}

#if defined(DT_REG) && defined(DT_DIR)
static bool scanAlreadyDatedPair(const char *path,const char *filename){
    const char *ext=extension(filename);
    if(strcasecmp(ext,".jpg") && strcasecmp(ext,".jpeg") && strcasecmp(ext,".mpo"))return false;
    size_t n=strlen(path)-strlen(ext);
    if(n>=PHOTO_PATH_LEN)return false;
    char stem[PHOTO_PATH_LEN];memcpy(stem,path,n);stem[n]=0;int i=photoFindStem(stem);if(i>=0&&photos[i].hasDate)return true;
    return false;
}
#endif
static bool scanDir(const char *folder, int depth) {
    if (depth > 3) return true;
    DIR *d = opendir(folder);
    if (!d) return false;
    struct dirent *e;bool ok=true;
    while (!galleryProgressExit && (errno=0,(e = readdir(d)))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        galleryProgress("Finding photos and videos",photoCount,0,false);
        char path[PATH_LEN];
        int n = snprintf(path, sizeof(path), "%s/%s", folder, e->d_name);
        if (n < 0 || n >= (int)sizeof(path)) continue;
#if defined(DT_REG) && defined(DT_DIR)
        /* Only trust an explicit type. Unknown entries retain the old stat path. */
        if(e->d_type==DT_DIR){if(!scanDir(path,depth+1))ok=false;continue;}
        if(e->d_type==DT_REG){
            const char *ext=extension(e->d_name);
            if(strcasecmp(ext,".jpg") && strcasecmp(ext,".jpeg") && strcasecmp(ext,".mpo") && strcasecmp(ext,".avi"))continue;
            if(scanAlreadyDatedPair(path,e->d_name)){
                /* addFile only reads st when it needs EXIF (not for an already-dated pair). */
                struct stat unused={0};
                galleryScanProfile.skippedStats++;
                addFile(path,e->d_name,&unused);continue;
            }
        }
#endif
        struct stat st;
        u64 start=osGetTime();
        int result=stat(path,&st);
        galleryScanProfile.statCalls++;
        galleryScanProfile.statMs+=osGetTime()-start;
        if(result){ok=false;continue;}
        if (S_ISDIR(st.st_mode)){if(!scanDir(path, depth + 1))ok=false;}
        else if (S_ISREG(st.st_mode)) addFile(path, e->d_name, &st);
    }
    if(errno||galleryProgressExit)ok=false;
    closedir(d);
    return ok;
}

static int sortPhotos(const void *a, const void *b) {
    const Photo *pa = a, *pb = b;
    /* Chronological order, most recent first. Undated photos last. */
    if (pa->hasDate != pb->hasDate) return pb->hasDate - pa->hasDate;
    if (pa->hasDate) {
        int cmp = strcmp(pb->timestamp, pa->timestamp);
        if (cmp) return cmp;
    }
    return strcasecmp(pa->stem, pb->stem);
}

