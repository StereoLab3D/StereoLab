/* Media badges and camera export registration.
 * Internal implementation: include from main.c in dependency order. */
static void refreshPhotoBadge(int i) {
        if(i<0 || i>=photoCount || badgesChecked[i])return;
        badgesChecked[i]=true;
        loadViewForPhoto(i);
        Photo *p=&photos[i];
        const unsigned char *key=(const unsigned char *)p->stem;
        unsigned hash=2166136261u;
        while(*key){hash^=*key++;hash*=16777619u;}
        char path[160];
        snprintf(path,sizeof(path),"sdmc:/3ds/StereoLab/data/edits/%08lX.dat",(unsigned long)hash);
        p->hasSavedEdits=(access(path,F_OK)==0);
        /* This sidecar distinguishes edited camera-compatible HNI files
           without changing the Nintendo EXIF Software field (00204). */
        snprintf(path,sizeof(path),"sdmc:/3ds/StereoLab/exports/sl_%08lX.tag",(unsigned long)hash);
        p->slExport=(access(path,F_OK)==0);
        if(!p->slExport && strncmp(p->name,"SL_",3)==0)p->slExport=true;
        /* Camera MPO tags are keyed by the MPO path, which may differ from
           the grouped JPEG stem in unusual DCIM collections. */
        if(!p->slExport && p->hasMpo) {
            const char *mp=p->mpo;
            size_t length=strlen(mp);if(length>=4)length-=4;
            unsigned mh=2166136261u;
            for(size_t j=0;j<length;j++){mh^=(unsigned char)mp[j];mh*=16777619u;}
            snprintf(path,sizeof(path),"sdmc:/3ds/StereoLab/exports/sl_%08lX.tag",(unsigned long)mh);
            p->slExport=(access(path,F_OK)==0);
        }
}
/* Only existing sidecars need an open. A per-record fallback preserves the
   previous behaviour if directory enumeration is unsupported or fails. */
static bool badgeNameHash(const char *name,const char *prefix,const char *suffix,unsigned *hash){
 size_t a=strlen(prefix),b=strlen(suffix);if(strlen(name)!=a+8+b||strncasecmp(name,prefix,a)||strcasecmp(name+a+8,suffix))return false;
 unsigned h=0;for(int i=0;i<8;i++){unsigned char c=name[a+i];unsigned v;
  if(c>='0'&&c<='9')v=c-'0';else if(c>='a'&&c<='f')v=c-'a'+10;else if(c>='A'&&c<='F')v=c-'A'+10;else return false;
  h=(h<<4)|v;}*hash=h;return true;
}
static unsigned badgeMpoHash(const Photo *p){
 unsigned h=2166136261u;size_t n=strlen(p->mpo);if(n>=4)n-=4;
 for(size_t j=0;j<n;j++){h^=(unsigned char)p->mpo[j];h*=16777619u;}return h;
}
static bool scanBadgeDirectory(const char *path,bool exports,const unsigned *hashes,const unsigned *mpoHashes){
 DIR *d=opendir(path);if(!d)return errno==ENOENT;
 struct dirent *e;bool ok=true;
 while(!galleryProgressExit){errno=0;e=readdir(d);if(!e){ok=errno==0;break;}
  galleryProgress("Reading saved edits and views",0,0,false);
  unsigned h=0;int kind=0;
  if(exports){if(badgeNameHash(e->d_name,"sl_",".tag",&h))kind=3;}
  else if(badgeNameHash(e->d_name,"",".dat",&h))kind=1;
  else if(badgeNameHash(e->d_name,"",".view",&h))kind=2;
  if(!kind)continue;
  for(int i=0;i<photoCount;i++)if(hashes[i]==h||(kind==3&&photos[i].hasMpo&&mpoHashes[i]==h)){
   if(kind==1)photos[i].hasSavedEdits=true;
   else if(kind==2)loadViewForPhoto(i);
   else photos[i].slExport=true;
  }
 }
 closedir(d);return ok&&!galleryProgressExit;
}
static void loadFilterBadges(void){
 static unsigned hashes[MAX_PHOTOS],mpoHashes[MAX_PHOTOS];
 for(int i=0;i<photoCount;i++){
  hashes[i]=photoHash(i);mpoHashes[i]=badgeMpoHash(&photos[i]);
  photos[i].hasSavedEdits=false;photos[i].slExport=strncmp(photos[i].name,"SL_",3)==0;
  viewSaved[i]=viewLocked[i]=false;
 }
 bool ok=scanBadgeDirectory("sdmc:/3ds/StereoLab/data/edits",false,hashes,mpoHashes);
 if(ok)ok=scanBadgeDirectory("sdmc:/3ds/StereoLab/exports",true,hashes,mpoHashes);
 for(int i=0;i<photoCount&&!galleryProgressExit;i++){
  if(ok)badgesChecked[i]=true;
  else{galleryProgress("Checking saved edits and views",i,photoCount,false);badgesChecked[i]=false;refreshPhotoBadge(i);}
 }
}
/* Check at most one visible badge per frame, avoiding hundreds of SD seeks at startup. */
static void updateVisibleBadge(void){
    if(!inGallery || settings || !photoCount)return;
    int count=cols[density]*rows[density];
    for(int k=0;k<count;k++){
        int cell=first+k;
        if(cell>=cellCount)break;
        int idx=galleryCells[cell];
        if(idx>=0 && !badgesChecked[idx]){refreshPhotoBadge(idx);break;}
    }
}
static void markStereoLabExport(const char *path) {
    const char *dot=strrchr(path,'.');
    size_t len=dot?(size_t)(dot-path):strlen(path);
    unsigned hash=2166136261u;
    for(size_t i=0;i<len;i++){hash^=(unsigned char)path[i];hash*=16777619u;}
    mkdir("sdmc:/3ds/StereoLab",0777);
    mkdir("sdmc:/3ds/StereoLab/exports",0777);
    char tag[160];
    snprintf(tag,sizeof(tag),"sdmc:/3ds/StereoLab/exports/sl_%08lX.tag",(unsigned long)hash);
    FILE *f=fopen(tag,"wb");
    if(f){fputs("StereoLab exported MPO\n",f);fclose(f);}
}

/* Insert only the newly exported MPO into the in-memory gallery.
   No 400-photo DCIM rescan or thumbnail decode during export. */
static void registerCameraExport(const char *path,const Photo *original) {
    if(!path || strlen(path)>=PHOTO_PATH_LEN || photoCount>=MAX_PHOTOS)return;
    Photo originalCopy=*original;original=&originalCopy;if(!photoReserve(photoCount+1))return;
    char stem[PATH_LEN];
    size_t len=strlen(path);
    if(len<5 || len-4>=sizeof(stem))return;
    memcpy(stem,path,len-4);stem[len-4]=0;
    for(int i=0;i<photoCount;i++)
        if(!strcasecmp(photos[i].stem,stem))return;
    inventoryCancel();
    /* Save the source identity before sorting, which invalidates its pointer. */
    char originalStem[PATH_LEN];
    if(!slstorage_copyPath(originalStem,sizeof originalStem,original->stem))return;
    Photo *newPhoto=&photos[photoCount++];
    memset(newPhoto,0,sizeof(*newPhoto));
    if(!slstorage_copyPath(newPhoto->stem,sizeof newPhoto->stem,stem)){--photoCount;return;}
    const char *base=strrchr(stem,'/');base=base?base+1:stem;
    snprintf(newPhoto->name,sizeof(newPhoto->name),"%.*s",(int)sizeof(newPhoto->name)-1,base);
    snprintf(newPhoto->mpo,sizeof(newPhoto->mpo),"%s",path);
    newPhoto->hasMpo=true;newPhoto->mode3D=true;newPhoto->slExport=true;
    if(exportOriginalTime&&original->hasDate){
        newPhoto->hasDate=true;
        memcpy(newPhoto->timestamp,original->timestamp,20);
    }else newPhoto->hasDate=readExifDate(path,newPhoto->timestamp);
    /* Insert in the already-sorted catalog rather than sorting the entire
       array and leaving its parallel view/lock records at old indices. */
    Photo added=*newPhoto;
    int pos=photoCount-1;
    while(pos>0 && sortPhotos(&photos[pos-1],&added)>0)--pos;
    size_t moved=(size_t)(photoCount-1-pos);
    memmove(photos+pos+1,photos+pos,moved*sizeof(*photos));
    photos[pos]=added;
    memmove(viewSaved+pos+1,viewSaved+pos,moved*sizeof(*viewSaved));
    memmove(viewLocked+pos+1,viewLocked+pos,moved*sizeof(*viewLocked));
    memmove(viewSavedZoom+pos+1,viewSavedZoom+pos,moved*sizeof(*viewSavedZoom));
    memmove(viewSavedShift+pos+1,viewSavedShift+pos,moved*sizeof(*viewSavedShift));
    viewSaved[pos]=viewLocked[pos]=false;
    viewSavedZoom[pos]=viewSavedShift[pos]=0.f;
    photoMapCount=-1;
    loadFavorites();loadHidden();
    rebuildCells();
    memset(gradientReady,0,sizeof(gradientReady));
    loadGradientCache();
    memset(badgesChecked,0,sizeof(badgesChecked));
    int sourceIndex=0;
    for(int i=0;i<photoCount;i++){
        if(!strcasecmp(photos[i].stem,originalStem))sourceIndex=i;
        if(!strcasecmp(photos[i].stem,stem)){
            photos[i].slExport=true;
            badgesChecked[i]=true;
        }
    }
    /* The catalog sort changes numeric indices, not the loaded image.
       Rebind the already-decoded editor preview to its original photo. */
    selected=sourceIndex;
    galleryPreviewRequest=sourceIndex;
    previewSelected=sourceIndex;
    previewSelectionTracked=sourceIndex;
    previewSelectionFrames=1000;
    for(int i=0;i<cellCount;i++){
        if(galleryCells[i]==selected){selectedCell=i;break;}
    }
    clearThumbs();
    ensureVisible();
    inventorySave();inventoryNeedsVerify=true;
    /* Existing editor remains on the original photo. The new MPO is
       immediately available in the gallery without another preparation. */
}

