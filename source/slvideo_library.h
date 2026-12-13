/* Direct Home video catalog and restoration.
 * Internal implementation: include from main.c in dependency order. */
/* Direct Home video library: isolated from the photo catalog and filters. */
static int directVideoSavedCount=0,directVideoSavedSelection=0;
static unsigned directHidden[HIDDEN_HASH_CAP];static int directHiddenCount=0;
static void directVideoScan(const char *folder,int depth){
 if(sl_app_closing||depth>3||photoCount>=MAX_PHOTOS)return;
 DIR *d=opendir(folder);if(!d)return;
 struct dirent *e;while(!sl_app_closing&&photoCount<MAX_PHOTOS&&(e=readdir(d))){
  if(slload_active){char info[40];snprintf(info,sizeof(info),"%d videos found",photoCount);slload_update("Finding AVI files",info,0,0,false);}
  if(sl_app_closing)break;
  if(!strcmp(e->d_name,".")||!strcmp(e->d_name,".."))continue;
  char path[PATH_LEN];int n=snprintf(path,sizeof(path),"%s/%s",folder,e->d_name);if(n<0||n>=PATH_LEN)continue;
  const char *ext=extension(e->d_name);bool avi=!strcasecmp(ext,".avi");
 #if defined(DT_DIR) && defined(DT_REG)
  if(e->d_type==DT_DIR){directVideoScan(path,depth+1);continue;}
  if(e->d_type==DT_REG&&!avi)continue;
 #endif
  /* Unknown-type camera directories are extensionless. Do not stat JPG/MPO. */
  if(!avi&&*ext)continue;
  struct stat st;if(stat(path,&st)!=0)continue;
  if(S_ISDIR(st.st_mode)){directVideoScan(path,depth+1);continue;}
  if(!avi||!S_ISREG(st.st_mode))continue;
  if(strlen(path)+6>=PHOTO_PATH_LEN||!photoReserve(photoCount+1))break;
  Photo *p=&photos[photoCount];memset(p,0,sizeof(*p));
  if(snprintf(p->stem,sizeof(p->stem),"%s#VIDEO",path)>=(int)sizeof(p->stem))continue;
  unsigned hash=inventoryChecksum(p->stem,strlen(p->stem));bool hidden=false;
  for(int k=0;k<directHiddenCount;k++)if(directHidden[k]==hash){hidden=true;break;}
  if(hidden&&!showHiddenInFavorites)continue;
  snprintf(p->avi,sizeof(p->avi),"%s",path);snprintf(p->name,sizeof(p->name),"%s",e->d_name);
  char *dot=strrchr(p->name,'.');if(dot)*dot=0;
  p->isVideo=true;p->mode3D=true;p->aviSize=st.st_size;p->aviMtime=st.st_mtime;
  struct tm *t=localtime(&st.st_mtime);if(t&&t->tm_year>=100&&t->tm_year<=150){strftime(p->timestamp,sizeof(p->timestamp),"%Y:%m:%d %H:%M:%S",t);p->hasDate=true;}
  photoCount++;
 }closedir(d);
}
static void directVideoRestore(void){
 if(photos!=galleryPhotos)free(photos);
 photos=galleryPhotos;photoCapacity=galleryCapacity;photoMapCount=-1;photoCount=directVideoSavedCount;selected=directVideoSavedSelection;
 if(selected<0||selected>=photoCount)selected=0;
 galleryPreviewRequest=-1;previewSelectionTracked=-1;
 if(photoCount)prefer3D=photos[selected].hasMpo&&photos[selected].mode3D;
 inGallery=false;
}
static bool directVideoOpen(void){
 if(photos!=galleryPhotos)return false;
 slwall_releaseForGallery();
 if(favoriteSavePending){saveFavorites();favoriteSavePending=false;}
 if(hiddenSavePending){if(!saveHidden())return false;hiddenSavePending=false;hiddenSaveError=false;}
 if(favoriteFilterRefreshPending){hiddenReflowOnePhoto();favoriteFilterRefreshPending=0;}
 Photo *list=calloc(64,sizeof(Photo));if(!list)return false;
 if(!videoAudioInitialized)videoAudioInitialized=(ndspInit()==0);
 showPreparingKind(true);
 if(sl_app_closing){free(list);slload_end();return false;}
 directVideoSavedCount=photoCount;directVideoSavedSelection=selected;
 /* Read hidden IDs without modifying the live gallery's per-index metadata. */
 directHiddenCount=0;FILE *f=fopen(HIDDEN_FILE,"rb");if(!f)f=fopen(HIDDEN_FILE ".bak","rb");
 if(f){directHiddenCount=(int)fread(directHidden,sizeof(unsigned),HIDDEN_HASH_CAP,f);fclose(f);}
 cancelPreviewJob();clearPreview();releaseHeldPreview();
 if(thumbJob.active){int slot=thumbJob.slot;cancelThumbJob();if(slot>=0&&slot<PAGE_SIZE){thumbCell[slot]=-1;thumbReady[slot]=false;thumbFailed[slot]=false;}thumbCacheBuildPhoto=-1;}
 photos=list;photoCapacity=64;photoCount=0;selected=0;directVideoScan("sdmc:/DCIM",0);
 /* Reuse the exact video's indexed date only; never borrow an unrelated photo date. */
 for(int i=0;i<photoCount;i++)if(!photos[i].hasDate){for(int j=0;j<directVideoSavedCount;j++){const Photo*q=&galleryPhotos[j];if(q->hasDate&&q->isVideo&&!strcmp(q->avi,photos[i].avi)){memcpy(photos[i].timestamp,q->timestamp,sizeof photos[i].timestamp);photos[i].hasDate=true;break;}}}
 if(photoCount>1)qsort(photos,photoCount,sizeof(Photo),sortPhotos);
 photoMapCount=-1;popup=false;
 for(int i=0;!sl_app_closing&&i<photoCount;i++){char info[48];snprintf(info,sizeof(info),"%d / %d",i+1,photoCount);slload_update("Opening video",info,i+1,photoCount,false);if(sl_app_closing)break;selected=i;videoStart();if(videoPlayer){inGallery=true;slload_end();return true;}}
 slload_end();directVideoRestore();return false;
}

