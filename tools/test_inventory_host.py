#!/usr/bin/env python3
"""Host regression tests for the actual catalog, incremental scanner and direct AVI path.
GPU, AVI decoder, SD timing, and gallery renderer are stubbed, not tested here."""
from pathlib import Path
from source_view import main_source
import subprocess, tempfile
root=Path(__file__).resolve().parents[1]
s=main_source(root)
s=s.replace('#include "slphoto_zoom.h"', "")
s=s.replace('#include "sledit_framing.h"', "")
s=s.replace('#include "slphoto_catalog.h"', (Path(__file__).resolve().parents[1]/"source/slphoto_catalog.h").read_text())
def between(a,b): return s[s.index(a):s.index(b,s.index(a))]
pre=r'''
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdint.h>
#include <stdbool.h>
#include <sys/stat.h>
#include <unistd.h>
#include <dirent.h>
#include <time.h>
#include <errno.h>
#include <assert.h>
typedef uint64_t u64;
static u64 osGetTime(void){static u64 now=0;return ++now;}
'''
mock=r'''
static bool sl_app_closing=false;
static int cacheRefreshMode=0;
static char newestDcimFolder[PATH_LEN]="";
static int exifCount=0, videoPrepCount=0;
static bool readExifDate(const char *p,char out[20]){(void)p;exifCount++;strcpy(out,"2026:11:24 00:00:00");return true;}
static bool hiddenMode=false,showHiddenInFavorites=false,hiddenPhoto[MAX_PHOTOS],favorite[MAX_PHOTOS];
static bool badgesChecked[MAX_PHOTOS],viewSaved[MAX_PHOTOS],viewLocked[MAX_PHOTOS];
static bool inGallery=false,prefer3D=false,popup=false;
static int galleryCells[MAX_PHOTOS*2],cellCount=0,selectedCell=0,first=0,density=0,cols[]={3};
static int galleryPreviewRequest=-1,previewSelectionTracked=-1,thumbCacheBuildPhoto=-1,thumbCacheBackgroundIndex=0,thumbCacheDone=0;
static unsigned filterMask=0,draftFilterMask=0,dateMonthMask=0,dateYearMask=0,draftMonthMask=0,draftYearMask=0;
static bool hiddenAllowed(int i){return hiddenMode||showHiddenInFavorites||!hiddenPhoto[i];}
#define HIDDEN_HASH_CAP 1024
#define HIDDEN_FILE "sdmc:/3ds/StereoLab/data/gallery/hidden_v1.bin"
static bool favoriteSavePending=false,hiddenSavePending=false,hiddenSaveError=false;
static int favoriteFilterRefreshPending=0;
static bool videoAudioInitialized=false,videoPlayer=false;
static int ndspInit(void){return 0;}
static int scanMode=0,videoStarts=0;
static void slload_update(const char *stage,const char *info,int done,int total,bool force){(void)stage;(void)info;(void)done;(void)total;(void)force;}
static void slload_end(void){}
static void showPreparingKind(bool video){assert(video);scanMode=1;}
static void videoStart(void){assert(photos!=galleryPhotos);assert(photos[selected].isVideo);assert(!photos[selected].hasJpg);videoStarts++;videoPlayer=true;}
#define PAGE_SIZE 44
static struct {bool active;int slot;} thumbJob;
static bool thumbReady[PAGE_SIZE],thumbFailed[PAGE_SIZE];static int thumbCell[PAGE_SIZE];
static void slwall_releaseForGallery(void){}
static void cancelPreviewJob(void){} static void cancelThumbJob(void){thumbJob.active=false;}
static void releaseHeldPreview(void){} static void clearPreview(void){} static void clearThumbs(void){}
static void saveFavorites(void){} static bool saveHidden(void){return true;} static void hiddenReflowOnePhoto(void){}
static void saveFilterMask(void){} static void loadFavorites(void){} static void loadHidden(void){} static void loadGradientCache(void){}
static void refreshPhotoBadge(int i){(void)i;}
static void loadFilterBadges(void){}
static void thumbCachePurgeHiddenAll(void){}
static void rebuildCells(void){cellCount=0;first=selected=selectedCell=0;for(int i=0;i<photoCount;i++)if(hiddenAllowed(i)&&!filterMask)galleryCells[cellCount++]=i;if(cellCount)selected=galleryCells[0];}
static void gallerySyncScroll(void){} static void ensureVisible(void){} static float galleryMaxRows(void){return 100;}
static void addVideoFile(const char *path,const char *name,const struct stat *st){
 if(!photoReserve(photoCount+1))return;videoPrepCount++;Photo *p=&photos[photoCount++];memset(p,0,sizeof(*p));
 snprintf(p->stem,sizeof(p->stem),"%s#VIDEO",path);snprintf(p->avi,sizeof(p->avi),"%s",path);snprintf(p->name,sizeof(p->name),"%s",name);
 strcpy(p->jpg,"sdmc:/3ds/StereoLab/cache/video_frames/test_L.jpg");p->hasJpg=true;p->isVideo=true;p->aviSize=st->st_size;p->aviMtime=st->st_mtime;}
'''
post=r'''
static void put(const char *p,const char *v){FILE *f=fopen(p,"wb");assert(f);fputs(v,f);fclose(f);}
static void verify(void){int count=0;while(inventoryNeedsVerify&&count++<500)inventoryStep();assert(count<500);assert(photos==galleryPhotos);}
int main(void){
 mkdir("sdmc:",0777);mkdir("sdmc:/3ds",0777);mkdir("sdmc:/3ds/StereoLab",0777);mkdir("sdmc:/3ds/StereoLab/cache",0777);mkdir("sdmc:/3ds/StereoLab/cache/gallery",0777);mkdir("sdmc:/3ds/StereoLab/cache/diagnostics",0777);mkdir("sdmc:/3ds/StereoLab/data",0777);mkdir("sdmc:/3ds/StereoLab/data/gallery",0777);mkdir("sdmc:/DCIM",0777);mkdir("sdmc:/DCIM/100NIN03",0777);
 const char *jpg="sdmc:/DCIM/100NIN03/HNI_0001.JPG",*mpo="sdmc:/DCIM/100NIN03/HNI_0001.MPO",*avi="sdmc:/DCIM/100NIN03/HNI_0002.AVI";
 put(jpg,"jpeg");put(mpo,"mpo");put(avi,"avi");
 beginDateCache();assert(scanDir("sdmc:/DCIM",0));endDateCache();inventoryRepairDates();qsort(photos,photoCount,sizeof(Photo),sortPhotos);assert(photoCount==2);galleryInventoryReady=true;inventorySave();
 assert(access(INVENTORY_FILE,F_OK)==0);int before=exifCount,prep=videoPrepCount;photoCount=0;assert(inventoryLoad());assert(photoCount==2&&exifCount==before&&videoPrepCount==prep);
 // Verify only a staged catalog is mutated until final commit.
 inventoryStep();assert(photoCount==2&&inventoryStage!=NULL);verify();assert(photoCount==2);
 // New and deleted photo, modified file fingerprints, stable identity.
 put("sdmc:/DCIM/100NIN03/HNI_0003.JPG","new");put(jpg,"changed JPEG");inventoryNeedsVerify=true;verify();assert(photoCount==3);
 int changed=-1;for(int i=0;i<photoCount;i++)if(!strcmp(photos[i].jpg,jpg))changed=i;
 assert(changed>=0&&photos[changed].jpgSize==12);selected=changed;remove(mpo);remove("sdmc:/DCIM/100NIN03/HNI_0003.JPG");inventoryNeedsVerify=true;verify();assert(photoCount==2&&!photos[selected].hasMpo);
 // Saved empty filter recovery does not expose hidden photos.
 filterMask=64;rebuildCells();hiddenPhoto[0]=true;assert(inventoryRecoverFilter());assert(cellCount==1&&galleryCells[0]==1);hiddenPhoto[0]=false;
 // Direct home video scans AVI only and does not modify photo gallery state.
 int saved=selected;prep=videoPrepCount;before=exifCount;assert(directVideoOpen());assert(photoCount==1&&videoStarts==1&&scanMode==1&&photos[0].isVideo);assert(videoPrepCount==prep&&exifCount==before);directVideoRestore();assert(photoCount==2&&selected==saved&&photos==galleryPhotos);
 // A hidden AVI is not offered by the direct video list by default.
 unsigned hash=inventoryChecksum("sdmc:/DCIM/100NIN03/HNI_0002.AVI#VIDEO",strlen("sdmc:/DCIM/100NIN03/HNI_0002.AVI#VIDEO"));FILE *f=fopen(HIDDEN_FILE,"wb");assert(f);fwrite(&hash,sizeof(hash),1,f);fclose(f);assert(!directVideoOpen());assert(photoCount==2&&photos==galleryPhotos);
 // Interrupted or corrupt file falls back to known-good backup; both corrupt fail.
 assert(rename(INVENTORY_FILE,INVENTORY_FILE ".bak")==0);put(INVENTORY_FILE,"bad");assert(inventoryLoad());assert(photoCount==2);inventoryCancel();put(INVENTORY_FILE ".bak","bad");assert(!inventoryLoad());assert(photoCount==0);
 puts("PASS: snapshot restore without EXIF/AVI preparation, incremental staging, new/deleted/changed media, empty filter recovery with Hidden exclusion, isolated direct AVI list, corrupt snapshot and backup fallback");return 0;
}
'''
code=pre+between('#define MAX_PHOTOS','/* v1.5.9.3.35.12:')+mock+between('static const char *extension','/* Read EXIF')+between('#define DATE_CACHE_FILE','/* Stage 1:')+between('static void addFile','static void rebuildCells(void) {')+between('/* .35.17: gallery snapshots','static void scanMedia(void) {')+between('/* Direct Home video library:','#include "slhome.h"')+post
code=code.replace('static void galleryProgress(const char *stage,int done,int total,bool force);','static void galleryProgress(const char *stage,int done,int total,bool force){(void)stage;(void)done;(void)total;(void)force;}')
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'test.c';p.write_text(code);subprocess.run(['gcc','-std=gnu11','-O2','-Wall','-Wextra',str(p),'-o',d+'/test'],check=True);subprocess.run([d+'/test'],cwd=d,check=True)
