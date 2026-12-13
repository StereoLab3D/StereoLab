/* Temporary gallery state for community uploads.
 * Internal implementation: include from main.c in dependency order. */
static int uploadSavedSelected,uploadSavedDensity,uploadSavedFirst,uploadSavedPopupX;
static float uploadSavedRows;
static bool uploadSavedPrefer,uploadSavedHiddenMode;
static int uploadSavedCount,uploadSavedYearCount,uploadSavedYears[32];
static unsigned uploadSavedMask,uploadSavedMonth,uploadSavedYear;
/* The normal inventory remains DCIM-only. Add recognized StereoLab exports
   temporarily without changing Photo layout or persisting synthetic records. */
static void uploadAppendExports(void){
 const char *dir="sdmc:/3ds/StereoLab/exports";DIR*d=opendir(dir);if(!d)return;struct dirent*e;
 while(photoCount<MAX_PHOTOS&&(e=readdir(d))){
  const char*n=e->d_name;if(strncmp(n,"SL_",3))continue;size_t len=strlen(n);bool pair=len>6&&!strcasecmp(n+len-6,"_L.JPG"),mpo=len>4&&!strcasecmp(n+len-4,".MPO");if(!pair&&!mpo)continue;
  char stem[PATH_LEN],left[PATH_LEN],right[PATH_LEN],packed[PATH_LEN];size_t base=len-(pair?6:4);if(base>240)continue;
  snprintf(stem,sizeof(stem),"%s/%.*s",dir,(int)base,n);snprintf(left,sizeof(left),"%s/%s",dir,n);if(!slstorage_joinSuffix(packed,sizeof packed,stem,".MPO")||!slstorage_joinSuffix(right,sizeof right,stem,"_R.JPG"))continue;
  struct stat st,rs;if(stat(left,&st)||!S_ISREG(st.st_mode))continue;
  if(pair&&(access(packed,F_OK)==0||stat(right,&rs)||!S_ISREG(rs.st_mode)||rs.st_size<4))continue;
  if(st.st_size<4)continue;
  if(strlen(stem)>=PHOTO_PATH_LEN||strlen(left)>=PHOTO_PATH_LEN||(pair&&strlen(right)>=PHOTO_PATH_LEN)||!photoReserve(photoCount+1))continue;
  int i=photoCount++;Photo*p=&photos[i];memset(p,0,sizeof(*p));snprintf(p->stem,sizeof(p->stem),"%s",stem);snprintf(p->name,sizeof(p->name),"%.*s",(int)base,n);snprintf(p->mpo,sizeof(p->mpo),"%s",left);p->hasMpo=p->mode3D=p->slExport=true;p->mpoSize=st.st_size;p->mpoMtime=st.st_mtime;
  if(pair){p->hasJpg=true;snprintf(p->jpg,sizeof(p->jpg),"%s",left);snprintf(p->videoRight,sizeof(p->videoRight),"%s",right);p->jpgSize=st.st_size;p->jpgMtime=st.st_mtime;}
  p->hasDate=readExifDate(left,p->timestamp);favorite[i]=false;hiddenPhoto[i]=false;viewSaved[i]=viewLocked[i]=false;badgesChecked[i]=true;gradientReady[i]=false;
 }
 closedir(d);
}
static void uploadPickerEnter(void){if(uploadPicker||uploadPickerQueuedAt||slf_busy())return;uploadPickerQueuedAt=osGetTime()+220;slr_post("Loading gallery...",true);}
static void uploadPickerEnterNow(void){
 if(uploadPicker||!sld_open||slf_busy()){slr_post("Gallery loading cancelled",false);return;}
 slfilm_stopMic();
 if(!uiReady[20]&&!loadUiSheet(20,"romfs:/social/upload-bg.rgba")){snprintf(slf_status,sizeof(slf_status),"Upload background unavailable");slr_post(slf_status,false);sld_feedbackUntil=osGetTime()+5000;return;}
 slload_socialEntry=true;enterGallery();slload_socialEntry=false;if(galleryProgressExit){slr_post("Gallery loading cancelled",false);return;}
 if(favoriteSavePending){saveFavorites();favoriteSavePending=false;}if(hiddenSavePending){if(!saveHidden()){inGallery=false;snprintf(slf_status,sizeof(slf_status),"Could not save hidden list");slr_post(slf_status,false);sld_feedbackUntil=osGetTime()+5000;return;}hiddenSavePending=false;}favoriteFilterRefreshPending=0;
 loadFilterBadges();if(galleryProgressExit){slr_post("Gallery loading cancelled",false);return;}
 uploadSavedSelected=selected;uploadSavedDensity=density;uploadSavedFirst=first;uploadSavedRows=galleryRowsPos;uploadSavedPrefer=prefer3D;uploadSavedPopupX=popupLastX;
 uploadSavedCount=photoCount;uploadSavedMask=filterMask;uploadSavedMonth=dateMonthMask;uploadSavedYear=dateYearMask;uploadSavedYearCount=dateYearCount;memcpy(uploadSavedYears,dateYearList,sizeof(dateYearList));uploadSavedHiddenMode=hiddenMode;hiddenMode=false;filterMask=dateMonthMask=dateYearMask=0;
 uploadPicker=true;uploadPickerNoticeUntil=0;sld_releaseArt();uploadAppendExports();popup=false;settings=false;filterOpen=false;dateSelectorOpen=false;draggingScroll=false;galleryKinetic=false;galleryTouchCandidate=false;galleryTapSnap=false;heartDragging=false;heartFalling=false;heartRespawning=false;heartBlipFrames=0;
 rebuildCells();clearThumbs();clearPreview();releaseHeldPreview();galleryPreviewRequest=-1;gallerySyncScroll();ensureVisible();galleryDpadRepeat=(SLDpadRepeat){0};lastTappedPhotoCell=-1;if(cellCount)commitGalleryPreview();slr_post("Gallery ready",false);
}
static void uploadPickerExit(void){
 photoCount=uploadSavedCount;filterMask=uploadSavedMask;dateMonthMask=uploadSavedMonth;dateYearMask=uploadSavedYear;dateYearCount=uploadSavedYearCount;memcpy(dateYearList,uploadSavedYears,sizeof(dateYearList));hiddenMode=uploadSavedHiddenMode;uploadPicker=false;popup=false;popupConfirm=false;popupHeldSource=0;popupHeldTarget=-1;popupDrag=false;settings=false;filterOpen=false;dateSelectorOpen=false;draggingScroll=false;galleryKinetic=false;galleryTouchCandidate=false;galleryTapSnap=false;density=uploadSavedDensity;popupLastX=uploadSavedPopupX;
 rebuildCells();for(int i=0;i<cellCount;i++)if(galleryCells[i]==uploadSavedSelected){selectedCell=i;selected=uploadSavedSelected;break;}
 first=uploadSavedFirst;galleryRowsPos=uploadSavedRows;galleryRowsVelocity=0;prefer3D=uploadSavedPrefer;ensureVisible();clearThumbs();clearPreview();releaseHeldPreview();galleryPreviewRequest=-1;lastTappedPhotoCell=-1;galleryDpadRepeat=(SLDpadRepeat){0};inGallery=false;if(uiReady[20]){C3D_TexDelete(&uiTex[20]);uiReady[20]=false;}if(sld_open&&!sld_loadArt()){sld_leave();sls_detailFailed=true;sls_refreshUntil=osGetTime()+120000;}sls_clock=osGetTime();sld_feedbackUntil=osGetTime()+120000;
}
static void uploadPickerSubmit(void){
 if(!uploadPicker||selected<0||selected>=photoCount||!filterMatch(selected))return;
 if(slf_busy()){snprintf(slf_status,sizeof(slf_status),"Network busy; try again");uploadPickerExit();return;}
 bool bake=!photos[selected].slExport&&(photos[selected].hasSavedEdits||viewSaved[selected]);
 if(bake&&(!previewReady||previewSelected!=selected||!rightPreviewReady)){snprintf(uploadPickerNotice,sizeof(uploadPickerNotice),"Wait for both preview eyes, then retry");uploadPickerNoticeUntil=osGetTime()+5000;return;}
 char path[PATH_LEN],title[129]={0},comment[561]={0};snprintf(path,sizeof(path),"%s",photos[selected].mpo);
 SwkbdState kbd;swkbdInit(&kbd,SWKBD_TYPE_NORMAL,2,32);swkbdSetHintText(&kbd,"Photo title (32 characters max)");if(swkbdInputText(&kbd,title,sizeof(title))!=SWKBD_BUTTON_RIGHT||!title[0])return;
 swkbdInit(&kbd,SWKBD_TYPE_NORMAL,2,140);swkbdSetHintText(&kbd,"Optional comment (140 max; Cancel to skip)");if(swkbdInputText(&kbd,comment,sizeof(comment))!=SWKBD_BUTTON_RIGHT)comment[0]=0;
 bool edited=photos[selected].slExport;bool temp=false;
 if(bake){const char*l="sdmc:/3ds/StereoLab/cache/share/social_upload_l.jpg",*rr="sdmc:/3ds/StereoLab/cache/share/social_upload_r.jpg",*mp="sdmc:/3ds/StereoLab/cache/share/social_upload.tmp.mpo";long off=secondJpegOffset(path);showExportSaving();if(sl_app_closing){slload_end();return;}clearExportSpoolCache();bool ok=off>=0&&exportFullEye(path,editMirror?off:0,l,"sdmc:/3ds/StereoLab/social_upload_l.rgb",false)&&exportFullEye(path,editMirror?0:off,rr,"sdmc:/3ds/StereoLab/social_upload_r.rgb",false)&&makeStereoMpo(l,rr,mp,NULL);slload_end();clearExportSpoolCache();remove(l);remove(rr);if(!ok){remove(mp);snprintf(uploadPickerNotice,sizeof(uploadPickerNotice),"Could not render saved edits");uploadPickerNoticeUntil=osGetTime()+5000;return;}snprintf(path,sizeof(path),"%s",mp);temp=true;edited=true;}

 if(photos[selected].videoRight[0]){const char*tmp="sdmc:/3ds/StereoLab/cache/share/social_upload.tmp.mpo";if(!makeStereoMpo(path,photos[selected].videoRight,tmp,NULL)){snprintf(slf_status,sizeof(slf_status),"Could not package stereo JPEG pair");slr_post(slf_status,false);uploadPickerExit();return;}snprintf(path,sizeof(path),"%s",tmp);temp=true;edited=true;}
 if(!slf_submitEdited(path,title,comment,sls_localNick,edited,temp)){if(temp)remove(path);snprintf(slf_status,sizeof(slf_status),"Could not queue submission");slr_post(slf_status,false);}uploadPickerExit();
}


