#!/usr/bin/env python3
"""A new Camera MPO must not invalidate the currently edited photo."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
s=(root/'source/slgallery_badges.h').read_text().split('static void registerCameraExport(',1)[1]
pre=r'''
#include <stdbool.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#define MAX_PHOTOS 8
#define PHOTO_PATH_LEN 160
#define PATH_LEN 160
typedef struct{char stem[160],mpo[160],name[32],timestamp[20];bool hasMpo,mode3D,slExport,hasDate;} Photo;
static Photo photos[MAX_PHOTOS];static int photoCount=2;
static int selected=1,selectedCell=1,previewSelected=1,galleryPreviewRequest=1,previewSelectionTracked=1,previewSelectionFrames=5,photoMapCount=2,cellCount,galleryCells[MAX_PHOTOS];
static bool exportOriginalTime=false,viewSaved[MAX_PHOTOS]={true,true},viewLocked[MAX_PHOTOS]={false,true},gradientReady[MAX_PHOTOS],badgesChecked[MAX_PHOTOS],inventoryNeedsVerify;
static float viewSavedZoom[MAX_PHOTOS]={.25f,1.5f},viewSavedShift[MAX_PHOTOS]={3,9};
static bool photoReserve(int n){return n<=MAX_PHOTOS;}
static bool slstorage_copyPath(char*d,size_t n,const char*s){if(strlen(s)>=n)return false;strcpy(d,s);return true;}
static bool readExifDate(const char*p,char*out){(void)p;strcpy(out,"2026:12:13 12:00:00");return true;}
static void inventoryCancel(void){}static void loadFavorites(void){}static void loadHidden(void){}static void loadGradientCache(void){}static void clearThumbs(void){}static void ensureVisible(void){}static void inventorySave(void){}
static int sortPhotos(const void*a,const void*b){const Photo*p=a,*q=b;if(p->hasDate!=q->hasDate)return q->hasDate-p->hasDate;int c=strcmp(q->timestamp,p->timestamp);return c?c:strcasecmp(p->stem,q->stem);}
static void rebuildCells(void){cellCount=photoCount;for(int i=0;i<photoCount;i++)galleryCells[i]=i;selected=0;selectedCell=0;}
'''
post=r'''
int main(void){
 strcpy(photos[0].stem,"sdmc:/DCIM/100NIN03/HNI_0001");strcpy(photos[1].stem,"sdmc:/DCIM/100NIN03/HNI_0002");
 for(int i=0;i<2;i++){photos[i].hasDate=true;strcpy(photos[i].timestamp,"2026:12:12 12:00:00");}
 registerCameraExport("sdmc:/DCIM/100NIN03/HNI_0003.MPO",&photos[1]);
 assert(photoCount==3&&photos[0].slExport&&selected==2&&selectedCell==2&&previewSelected==2&&galleryPreviewRequest==2&&previewSelectionTracked==2&&previewSelectionFrames==1000);
 assert(strstr(photos[selected].stem,"0002")&&viewSaved[2]&&viewLocked[2]&&viewSavedZoom[2]==1.5f&&viewSavedShift[2]==9);
 assert(viewSaved[1]&&!viewLocked[1]&&viewSavedZoom[1]==.25f&&viewSavedShift[1]==3);
 assert(!viewSaved[0]&&!viewLocked[0]&&inventoryNeedsVerify);
 puts("PASS Camera export insertion preserves original preview, selected cell and saved view/lock indices");return 0;
}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d);(p/'test.c').write_text(pre+'static void registerCameraExport('+s+post)
 subprocess.run(['cc','-std=c11','-Wall','-Wextra',str(p/'test.c'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
